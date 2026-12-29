/**
 * @file    systick.c
 * @brief   SysTick 1 ms tick (see systick.h).
 */
#include "systick.h"
#include "stm32f0xx.h"

/* volatile: changed by the interrupt, read by the main loop. A 32-bit
 * read is a single instruction on Cortex-M0, so it is never half-updated. */
static volatile uint32_t s_ms = 0U;

fw_status_t systick_init(uint32_t cpu_clock_hz)
{
    const uint32_t reload = (cpu_clock_hz / 1000U) - 1U;     /* 1 ms */

    if ((cpu_clock_hz < 1000U) || (reload > 0x00FFFFFFUL))  /* LOAD is 24 bits */
    {
        return FW_ERR_PARAM;
    }

    SysTick->CTRL = 0U;                         /* stop while configuring */
    SysTick->LOAD = reload;
    SysTick->VAL  = 0U;                         /* any write clears the counter */
    NVIC_SetPriority(SysTick_IRQn, 0U);         /* most urgent: keeps time exact */
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk  /* count at the CPU clock */
                  | SysTick_CTRL_TICKINT_Msk    /* interrupt when it reaches 0 */
                  | SysTick_CTRL_ENABLE_Msk;
    return FW_OK;
}

uint32_t systick_get_ms(void)
{
    return s_ms;
}

/* Replaces the weak default handler from the startup file. */
void SysTick_Handler(void);
void SysTick_Handler(void)
{
    s_ms++;
}
