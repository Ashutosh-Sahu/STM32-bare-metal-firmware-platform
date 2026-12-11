/**
 * @file    main.c
 * @brief   Application entry point.
 *
 * Milestone 1 (Day 1): clock + GPIO bring-up test.
 *   - LED LD2 toggles every 500 ms (1 Hz blink) when SYSCLK = 48 MHz.
 *   - LED toggles every 100 ms (fast 5 Hz blink) if the clock setup failed
 *     and the MCU fell back to HSI 8 MHz.
 *
 * NOTE: day1_delay_ms() is a TEMPORARY polled SysTick delay used only for
 * this bring-up test. It is replaced by the interrupt-driven, non-blocking
 * SysTick timebase in the Day 3 milestone.
 */
#include <stdint.h>
#include "stm32f0xx.h"
#include "board.h"
#include "system_init.h"
#include "gpio.h"

#define BLINK_OK_HALF_PERIOD_MS     500U
#define BLINK_FAIL_HALF_PERIOD_MS   100U

/* Temporary: busy-wait using SysTick's COUNTFLAG (1 ms per reload). */
static void day1_delay_ms(uint32_t ms)
{
    SysTick->CTRL = 0U;
    SysTick->LOAD = (SystemCoreClock / 1000U) - 1U;   /* 1 ms period, CPU clock source */
    SysTick->VAL  = 0U;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;

    while (ms > 0U)
    {
        if ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) != 0U)   /* reading clears the flag */
        {
            ms--;
        }
    }
    SysTick->CTRL = 0U;
}

int main(void)
{
    (void)system_init();

    const uint32_t half_period_ms = system_clock_ok() ? BLINK_OK_HALF_PERIOD_MS
                                                      : BLINK_FAIL_HALF_PERIOD_MS;
    for (;;)
    {
        gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
        day1_delay_ms(half_period_ms);
    }
}
