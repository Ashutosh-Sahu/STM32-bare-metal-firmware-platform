/**
 * @file    main.c
 * @brief   Program start: set up the board, then run the scheduler forever.
 *
 * Start-up order
 *   1. Clock to 48 MHz and LED pin          (system_init)
 *   2. SysTick 1 ms tick                    (systick_init)
 *   3. UART console 115200 baud             (console_init)
 *   4. Button, ADC, PWM
 *   5. Welcome text and CLI prompt
 *   6. TIM6 500 ms interrupt, scheduler tasks, main loop
 *
 * Tasks (run by the scheduler, in this order of priority):
 *   cli     every 2 ms   read typed characters and run commands
 *   button  every 5 ms   debounce B1; a press toggles the LED
 *   led     every 10 ms  blink LD2 when TIM6 says 500 ms have passed
 *
 * Interrupts never do real work: they only count, set a flag, or store a
 * received byte. The tasks in the main loop do the work.
 */
#include <stdbool.h>
#include <stdint.h>
#include "stm32f0xx.h"
#include "board.h"
#include "version.h"
#include "system_init.h"
#include "gpio.h"
#include "systick.h"
#include "tim6.h"
#include "pwm.h"
#include "console.h"
#include "button.h"
#include "led_control.h"
#include "analog.h"
#include "scheduler.h"
#include "cli.h"

#define LED_BLINK_HALF_PERIOD_MS    500U    /* toggle every 500 ms = 1 Hz blink */
#define TIM6_IRQ_PRIORITY           1U

/* Set by the TIM6 interrupt, cleared by the led task. */
static volatile bool s_tim6_event = false;

static void on_tim6(void)
{
    s_tim6_event = true;
}

/* ---- tasks ---------------------------------------------------------- */

static void task_cli(uint32_t now_ms)
{
    cli_service(now_ms);
}

static void task_button(uint32_t now_ms)
{
    if (button_process(now_ms))
    {
        led_control_toggle();
        cli_print_event("[B1] press #", button_get_press_count());
    }
}

static void task_led(uint32_t now_ms)
{
    (void)now_ms;
    if (s_tim6_event)
    {
        s_tim6_event = false;
        led_control_blink_tick();
    }
}

/* ---- start-up --------------------------------------------------------- */

/* Something basic failed: blink LD2 fast forever so it is visible. */
static void error_blink_forever(void)
{
    for (;;)
    {
        gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
        for (volatile uint32_t i = 0U; i < 200000U; i++)
        {
        }
    }
}

static void warn_if_failed(fw_status_t st, const char *what)
{
    if (st != FW_OK)
    {
        console_write("[WARN] ");
        console_write(what);
        console_writeln(" init failed");
    }
}

int main(void)
{
    (void)system_init();
    if (!system_clock_ok())
    {
        error_blink_forever();          /* wrong clock = wrong UART baud rate */
    }
    if ((systick_init(SystemCoreClock) != FW_OK) || (console_init() != FW_OK))
    {
        error_blink_forever();
    }

    const fw_status_t button_st = button_init(systick_get_ms());
    const fw_status_t adc_st    = analog_init();
    const fw_status_t pwm_st    = pwm_init();

    console_writeln("");
    console_writeln("==============================================");
    console_write(FW_NAME);
    console_write(" v");
    console_writeln(FW_VERSION_STRING);
    console_writeln(FW_TARGET);
    console_writeln("==============================================");
    warn_if_failed(button_st, "button");
    warn_if_failed(adc_st, "ADC");
    warn_if_failed(pwm_st, "PWM");
    cli_init();

    /* Start timing last, right before the loop. */
    warn_if_failed(tim6_start_periodic(LED_BLINK_HALF_PERIOD_MS, on_tim6, TIM6_IRQ_PRIORITY),
                   "TIM6");
    led_control_set_mode(LED_MODE_BLINK);

    const uint32_t now = systick_get_ms();
    sched_init();
    (void)sched_add("cli",    task_cli,    2U,  now);
    (void)sched_add("button", task_button, 5U,  now);
    (void)sched_add("led",    task_led,    10U, now);

    for (;;)
    {
        (void)sched_run(systick_get_ms());

        /* Nothing to do until the next interrupt: stop the CPU clock to save
         * power. Any interrupt wakes it (SysTick at the latest after 1 ms). */
        __WFI();
    }
}
