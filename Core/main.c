/**
 * @file    main.c
 * @brief   Application entry point.
 *
 * Milestone 8 (Day 8): TIM3 hardware PWM on PA6 (D12) with self-measurement
 * and optional LD2 brightness mirror; ADC (Day 7) and the UART CLI (Day 6).
 *
 *   - Boot banner at 115200 8N1 (version, reset flags, clock), then a
 *     "> " prompt. Type 'help' for the command list.
 *   - B1 press toggles LD2 (static on/off) and prints an asynchronous
 *     notice without disturbing the line being typed.
 *   - LD2 starts in 1 Hz blink mode (TIM6).
 *   - TIM6 vs SysTick cross-check every 10 s; on failure a message is
 *     printed and LD2 is held ON.
 *
 * Main loop: a super-loop of non-blocking services. Interrupts only set
 * flags, count, or move UART bytes into the RX ring buffer.
 */
#include <stdbool.h>
#include <stdint.h>
#include "stm32f0xx.h"
#include "board.h"
#include "version.h"
#include "system_init.h"
#include "rcc.h"
#include "gpio.h"
#include "systick.h"
#include "timer_periodic.h"
#include "button.h"
#include "console.h"
#include "led_control.h"
#include "analog.h"
#include "pwm_control.h"
#include "cli.h"
#include "soft_timer.h"

#define TICK_HZ                     1000U
#define FAULT_BLINK_HALF_PERIOD_MS  100U
#define TIM6_PERIOD_US              500000U
#define TIM6_NVIC_PRIORITY          1U
#define CROSSCHECK_WINDOW_MS        10000U
#define CROSSCHECK_EXPECTED         (CROSSCHECK_WINDOW_MS / (TIM6_PERIOD_US / 1000U))
#define CROSSCHECK_TOLERANCE        1U

static volatile bool s_tim6_event = false;      /* ISR sets, main clears. */

static void on_tim6_period(void)
{
    s_tim6_event = true;
}

static void fault_blink_forever(void)
{
    soft_timer_t blink;
    soft_timer_start(&blink, systick_get_ms(), FAULT_BLINK_HALF_PERIOD_MS, SOFT_TIMER_PERIODIC);
    for (;;)
    {
        if (soft_timer_expired(&blink, systick_get_ms()))
        {
            gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
        }
    }
}

static void crosscheck_failed_forever(uint32_t delta)
{
    timer_periodic_stop();
    gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, true);
    console_write("\r\n[SELFTEST FAIL] TIM6 events in 10 s: ");
    console_write_u32(delta);
    console_write(" (expected ");
    console_write_u32(CROSSCHECK_EXPECTED);
    console_writeln(")");
    for (;;)
    {
    }
}

static void print_banner(void)
{
    console_writeln("");
    console_writeln("==================================================");
    console_write(FW_NAME);
    console_write(" v");
    console_writeln(FW_VERSION_STRING);
    console_writeln(FW_TARGET);
    console_writeln("==================================================");
    console_write("Reset flags (RCC_CSR): ");
    console_write_hex(system_reset_flags());
    console_writeln("  - decoded by 'status'");
    console_write_kv("SYSCLK [Hz]: ", rcc_get_sysclk_hz());
}

int main(void)
{
    (void)system_init();                        /* also captures reset flags */
    (void)systick_init(SystemCoreClock, TICK_HZ);

    if (!system_clock_ok())
    {
        fault_blink_forever();                  /* UART baud would be wrong too */
    }
    if (console_init() != FW_OK)
    {
        fault_blink_forever();
    }

    (void)button_init(systick_get_ms());
    led_control_init();
    const fw_status_t adc_status = analog_init();
    const fw_status_t pwm_status = pwm_control_init();

    if (timer_periodic_init(TIM6_PERIOD_US, on_tim6_period, TIM6_NVIC_PRIORITY) != FW_OK)
    {
        console_writeln("[ERROR] TIM6 init failed");
        fault_blink_forever();
    }
    timer_periodic_start();
    led_control_set_mode(LED_MODE_BLINK, systick_get_ms());

    print_banner();
    if (adc_status != FW_OK)
    {
        console_writeln("[WARN] ADC init failed - 'adc' commands unavailable");
    }
    if (pwm_status != FW_OK)
    {
        console_writeln("[WARN] PWM init failed - 'pwm' commands unavailable");
    }
    cli_init();

    soft_timer_t crosscheck;
    uint32_t     crosscheck_base = timer_periodic_get_count();
    soft_timer_start(&crosscheck, systick_get_ms(), CROSSCHECK_WINDOW_MS, SOFT_TIMER_PERIODIC);

    for (;;)
    {
        const uint32_t now = systick_get_ms();

        /* 1. Command line. */
        cli_service(now);

        /* 2. Button: toggle LED, notify. */
        if (button_process(now) == BUTTON_EVENT_PRESSED)
        {
            led_control_toggle(now);
            cli_print_async_u32("[B1] press #", button_get_press_count());
        }

        /* 3. LED. The TIM6 flag is consumed every pass, whatever the mode. */
        const bool tim6_event = s_tim6_event;
        if (tim6_event)
        {
            s_tim6_event = false;
        }
        led_control_service(now, tim6_event);

        /* 4. TIM6 vs SysTick cross-check. */
        if (soft_timer_expired(&crosscheck, now))
        {
            const uint32_t count = timer_periodic_get_count();
            const uint32_t delta = count - crosscheck_base;
            crosscheck_base = count;

            if ((delta + CROSSCHECK_TOLERANCE < CROSSCHECK_EXPECTED) ||
                (delta > CROSSCHECK_EXPECTED + CROSSCHECK_TOLERANCE))
            {
                crosscheck_failed_forever(delta);
            }
        }
    }
}
