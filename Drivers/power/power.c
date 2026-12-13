/**
 * @file    power.c
 * @brief   Cortex-M0 Sleep mode (see power.h).
 */
#include "power.h"
#include "stm32f0xx.h"

void power_sleep_wfi(void)
{
    /* Plain Sleep: no deep sleep, and do not go back to sleep
     * automatically after each ISR (the scheduler must run). */
    SCB->SCR &= ~(SCB_SCR_SLEEPDEEP_Msk | SCB_SCR_SLEEPONEXIT_Msk);
    __DSB();                                /* complete pending writes first */
    __WFI();
}
