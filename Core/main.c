/**
 * @file    main.c
 * @brief   Application entry point.
 *
 * Milestone 2 (Day 2): EXTI button input with software debouncing.
 *   - Each debounced press of B1 toggles LD2 exactly once.
 *   - If the 48 MHz clock setup failed, LD2 blinks fast (100 ms) instead,
 *     as a visible fault indicator.
 *
 * The main loop is non-blocking: it never waits, it only reacts to the
 * millisecond tick and to flags set by interrupts.
 */
#include <stdint.h>
#include "stm32f0xx.h"
#include "board.h"
#include "system_init.h"
#include "gpio.h"
#include "systick.h"
#include "button.h"
#include "time_utils.h"

#define TICK_HZ                     1000U
#define FAULT_BLINK_HALF_PERIOD_MS  100U

/* Clock fault: no application, just a visible non-blocking fast blink. */
static void fault_blink_forever(void)
{
    uint32_t last_ms = systick_get_ms();

    for (;;)
    {
        const uint32_t now = systick_get_ms();
        if (time_has_elapsed(now, last_ms, FAULT_BLINK_HALF_PERIOD_MS))
        {
            last_ms = now;
            gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
        }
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

    for (;;)
    {
        if (button_process(systick_get_ms()) == BUTTON_EVENT_PRESSED)
        {
            gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
        }
    }
}
