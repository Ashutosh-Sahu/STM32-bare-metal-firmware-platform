/**
 * @file    tim6.c
 * @brief   TIM6 periodic interrupt (see tim6.h).
 */
#include "tim6.h"
#include "stm32f0xx.h"
#include "rcc.h"

static volatile uint32_t s_count = 0U;
static tim6_callback_t   s_callback = 0;

fw_status_t tim6_start_periodic(uint32_t period_ms, tim6_callback_t callback, uint8_t priority)
{
    if ((period_ms == 0U) || (period_ms > 65535U) || (priority > 3U))
    {
        return FW_ERR_PARAM;
    }

    rcc_periph_clock_enable(RCC_BUS_APB1, RCC_APB1ENR_TIM6EN);

    TIM6->CR1 = 0U;                                 /* stopped */
    TIM6->PSC = (SystemCoreClock / 1000U) - 1U;     /* 1 kHz counter clock */
    TIM6->ARR = period_ms - 1U;                     /* overflow every period_ms */
    TIM6->CNT = 0U;

    /* PSC is only copied into the real prescaler at the next update event.
     * EGR.UG forces that update now, so the first period is correct too.
     * URS = 1 stops this forced update from raising an interrupt. */
    TIM6->CR1 = TIM_CR1_URS;
    TIM6->EGR = TIM_EGR_UG;
    TIM6->SR  = 0U;                                 /* clear any old flag */

    s_callback = callback;
    TIM6->DIER = TIM_DIER_UIE;                      /* interrupt on overflow */
    NVIC_SetPriority(TIM6_IRQn, priority);
    NVIC_EnableIRQ(TIM6_IRQn);

    TIM6->CR1 |= TIM_CR1_CEN;                       /* start counting */
    return FW_OK;
}

uint32_t tim6_get_count(void)
{
    return s_count;
}

/* Name from the vector table in the startup file. */
void TIM6_IRQHandler(void);
void TIM6_IRQHandler(void)
{
    if ((TIM6->SR & TIM_SR_UIF) != 0U)
    {
        /* Clear the flag first, or the interrupt fires again at once.
         * Status bits are cleared by writing 0 to them. */
        TIM6->SR = ~TIM_SR_UIF;
        s_count++;
        if (s_callback != 0)
        {
            s_callback();
        }
    }
}
