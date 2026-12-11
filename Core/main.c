/**
 * @file    main.c
 * @brief   Application entry point.
 *
 * Milestone 3 (Day 3): TIM6 periodic interrupt + non-blocking soft timers.
 *
 *   Mode A (power-up): LD2 toggled by the TIM6 interrupt every 500 ms -> 1 Hz.
 *   Mode B:            LD2 toggled by a SysTick soft timer every 125 ms -> 4 Hz.
 *   Each debounced press of B1 switches between mode A and mode B.
 *
 *   Self-test: every 10 s the number of TIM6 interrupts is compared with
 *   the SysTick time that passed (two independent timer peripherals). It
 *   must be 20 +/- 1. On a mismatch LD2 is held ON permanently.
 *
 *   Clock fault (no 48 MHz): LD2 blinks at 5 Hz and nothing else runs.
 */
#include <stdbool.h>
#include <stdint.h>
#include "stm32f0xx.h"
#include "board.h"
#include "system_init.h"
#include "gpio.h"
#include "systick.h"
#include "timer_periodic.h"
#include "button.h"
#include "soft_timer.h"

#define TICK_HZ                     1000U
#define FAULT_BLINK_HALF_PERIOD_MS  100U
#define TIM6_PERIOD_US              500000U     /* 500 ms */
#define TIM6_NVIC_PRIORITY          1U          /* below SysTick (0), above EXTI (2) */
#define SOFT_BLINK_HALF_PERIOD_MS   125U
#define CROSSCHECK_WINDOW_MS        10000U
#define CROSSCHECK_EXPECTED         (CROSSCHECK_WINDOW_MS / (TIM6_PERIOD_US / 1000U))
#define CROSSCHECK_TOLERANCE        1U

typedef enum
{
    LED_SOURCE_TIM6 = 0,
    LED_SOURCE_SOFT_TIMER
} led_source_t;

static volatile bool s_tim6_event = false;      /* ISR sets, main clears. */

/* TIM6 ISR context: just raise a flag. */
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

static void crosscheck_failed_forever(void)
{
    timer_periodic_stop();
    gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, true);
    for (;;)
    {
    }
}

int main(void)
{
    (void)system_init();
    (void)systick_init(SystemCoreClock, TICK_HZ);

    if (!system_clock_ok())
    {
        fault_blink_forever();
    }

    (void)button_init(systick_get_ms());

    if (timer_periodic_init(TIM6_PERIOD_US, on_tim6_period, TIM6_NVIC_PRIORITY) != FW_OK)
    {
        fault_blink_forever();
    }
    timer_periodic_start();

    led_source_t source = LED_SOURCE_TIM6;
    soft_timer_t soft_blink = { 0 };          /* not running until mode B */
    soft_timer_t crosscheck;
    uint32_t     crosscheck_base = timer_periodic_get_count();
    soft_timer_start(&crosscheck, systick_get_ms(), CROSSCHECK_WINDOW_MS, SOFT_TIMER_PERIODIC);

    for (;;)
    {
        const uint32_t now = systick_get_ms();

        /* 1. Button: switch LED timing source. */
        if (button_process(now) == BUTTON_EVENT_PRESSED)
        {
            if (source == LED_SOURCE_TIM6)
            {
                source = LED_SOURCE_SOFT_TIMER;
                soft_timer_start(&soft_blink, now, SOFT_BLINK_HALF_PERIOD_MS, SOFT_TIMER_PERIODIC);
            }
            else
            {
                source = LED_SOURCE_TIM6;
                soft_timer_stop(&soft_blink);
            }
        }

        /* 2. TIM6 event (the flag is consumed in every mode). */
        if (s_tim6_event)
        {
            s_tim6_event = false;
            if (source == LED_SOURCE_TIM6)
            {
                gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
            }
        }

        /* 3. Soft-timer blink. */
        if (soft_timer_expired(&soft_blink, now))
        {
            gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
        }

        /* 4. Cross-check TIM6 against SysTick every 10 s. */
        if (soft_timer_expired(&crosscheck, now))
        {
            const uint32_t count = timer_periodic_get_count();
            const uint32_t delta = count - crosscheck_base;
            crosscheck_base = count;

            if ((delta + CROSSCHECK_TOLERANCE < CROSSCHECK_EXPECTED) ||
                (delta > CROSSCHECK_EXPECTED + CROSSCHECK_TOLERANCE))
            {
                crosscheck_failed_forever();
            }
        }
    }
}
