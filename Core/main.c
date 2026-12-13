/**
 * @file    main.c
 * @brief   Application entry point.
 *
 * Milestone 11 (Day 11): system diagnostics and Sleep mode. After
 * initialisation the main loop runs one scheduler pass and then sleeps
 * (WFI) until the next interrupt - at the latest the 1 ms SysTick. All
 * work happens in tasks (app_tasks.c); interrupts only set flags, count,
 * or buffer UART data.
 *
 *   Boot sequence:
 *     1. system_init   clocks (48 MHz), LED pin, reset-cause capture
 *     2. SysTick       1 ms timebase
 *     3. console       USART2 115200 8N1 + interrupt RX buffer
 *     4. peripherals   button/EXTI, LED modes, ADC, PWM
 *     5. banner + CLI prompt
 *     6. app tasks     TIM6 + scheduler task table (last, so no task
 *                      starts "late"), then the scheduler loop forever
 *
 *   Robustness (Day 12): HardFaults are captured (fault.c) and reported
 *   after the automatic reset; an independent watchdog (~2 s) resets the
 *   MCU if the main loop ever stops completing scheduler passes.
 *
 *   Clock fault (no 48 MHz): LD2 blinks at 5 Hz and nothing else runs.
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
#include "button.h"
#include "console.h"
#include "led_control.h"
#include "analog.h"
#include "pwm_control.h"
#include "app_tasks.h"
#include "system_monitor.h"
#include "fault.h"
#include "iwdg.h"
#include "cli.h"
#include "soft_timer.h"

#define TICK_HZ                     1000U
#define FAULT_BLINK_HALF_PERIOD_MS  100U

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
    if ((system_reset_flags() & RCC_CSR_IWDGRSTF) != 0U)
    {
        console_writeln("[!] previous run was reset by the WATCHDOG (main loop stalled)");
    }
    if (fault_has_record())
    {
        const fault_record_t *f = fault_get_record();
        console_write("[!] previous run ended in a HARDFAULT at PC=");
        console_write_hex(f->pc);
        console_write(" LR=");
        console_write_hex(f->lr);
        console_writeln("  - see 'fault'");
    }
}

static void warn_if_failed(fw_status_t st, const char *what)
{
    system_monitor_report_init(what, st);
    if (st != FW_OK)
    {
        console_write("[WARN] ");
        console_write(what);
        console_writeln(" init failed");
    }
}

int main(void)
{
    stack_paint();                              /* first: measure all later stack use */
    fault_init();                               /* pick up a HardFault record, if any */
    (void)system_init();
    (void)systick_init(SystemCoreClock, TICK_HZ);

    if (!system_clock_ok())
    {
        fault_blink_forever();                  /* UART baud would be wrong too */
    }
    if (console_init() != FW_OK)
    {
        fault_blink_forever();
    }

    system_monitor_init();
    const fw_status_t btn_st = button_init(systick_get_ms());
    led_control_init();
    const fw_status_t adc_st = analog_init();
    const fw_status_t pwm_st = pwm_control_init();

    print_banner();
    warn_if_failed(btn_st, "button");
    warn_if_failed(adc_st, "ADC");
    warn_if_failed(pwm_st, "PWM");
    cli_init();

    /* Register the tasks LAST, immediately before the scheduler loop. The
     * banner above takes ~35 ms of blocking UART TX; registering earlier
     * would make the first run of every short-period task "late". */
    if (app_tasks_init(systick_get_ms()) != FW_OK)
    {
        console_writeln("[ERROR] scheduler / TIM6 init failed");
        fault_blink_forever();
    }
    led_control_set_mode(LED_MODE_BLINK, systick_get_ms());

    /* Watchdog last: from here on the main loop must keep running. */
    warn_if_failed(iwdg_start(), "watchdog");
    system_monitor_set_running();

    for (;;)
    {
        app_tasks_run(systick_get_ms());
        iwdg_refresh();                     /* proves a full scheduler pass ran */
        system_monitor_idle();              /* WFI until the next interrupt */
    }
}
