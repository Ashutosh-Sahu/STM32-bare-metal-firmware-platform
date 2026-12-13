/**
 * @file    systick.c
 * @brief   SysTick timebase implementation (see systick.h).
 */
#include "systick.h"
#include "stm32f0xx.h"

/* Highest urgency for the timebase so timestamps stay accurate even while
 * other handlers run. Cortex-M0 on STM32F0 implements 2 priority bits (0..3). */
#define SYSTICK_IRQ_PRIORITY    0U

/* Written only by SysTick_Handler. A 32-bit aligned load is a single LDR on
 * Cortex-M0, so the main loop always reads a consistent value. */
static volatile uint32_t s_tick_ms = 0U;
static uint32_t          s_ticks_per_us = 1U;   /* core clocks per microsecond */

fw_status_t systick_init(uint32_t core_clock_hz, uint32_t tick_hz)
{
    if ((tick_hz == 0U) || (core_clock_hz < tick_hz))
    {
        return FW_ERR_PARAM;
    }

    const uint32_t reload = (core_clock_hz / tick_hz) - 1U;
    if ((reload == 0U) || (reload > SYSTICK_RELOAD_MAX))
    {
        return FW_ERR_PARAM;
    }

    s_ticks_per_us = core_clock_hz / 1000000U;
    if (s_ticks_per_us == 0U)
    {
        s_ticks_per_us = 1U;
    }

    SysTick->CTRL = 0U;                     /* Stop while configuring. */
    SysTick->LOAD = reload;
    SysTick->VAL  = 0U;                     /* Any write clears VAL and COUNTFLAG. */
    NVIC_SetPriority(SysTick_IRQn, SYSTICK_IRQ_PRIORITY);
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk  /* Processor clock (HCLK). */
                  | SysTick_CTRL_TICKINT_Msk    /* Interrupt on reaching 0. */
                  | SysTick_CTRL_ENABLE_Msk;
    return FW_OK;
}

uint32_t systick_get_ms(void)
{
    return s_tick_ms;
}

uint32_t systick_get_us(void)
{
    uint32_t ms;
    uint32_t val;

    /* VAL counts down from LOAD to 0 each ms. If the ms counter changes
     * while we read VAL (the SysTick ISR ran in between), read again so
     * the two values belong to the same millisecond. */
    do
    {
        ms  = s_tick_ms;
        val = SysTick->VAL;
    } while (ms != s_tick_ms);

    const uint32_t into_ms = (SysTick->LOAD - val) / s_ticks_per_us;
    return (ms * 1000U) + into_ms;
}

/* Overrides the weak alias in the startup file. Kept to one increment. */
void SysTick_Handler(void);
void SysTick_Handler(void)
{
    s_tick_ms++;
}
