/**
 * @file    timer_periodic.c
 * @brief   TIM6 periodic interrupt driver (see timer_periodic.h).
 */
#include "timer_periodic.h"
#include "stm32f0xx.h"
#include "rcc.h"
#include "timer_calc.h"

#define TIMER_NVIC_PRIO_MAX     3U

static volatile uint32_t         s_count    = 0U;   /* ISR writes, main reads. */
static timer_periodic_callback_t s_callback = 0;
static uint32_t                  s_period_us = 0U;

static fw_status_t timer_apply_period(uint32_t period_us)
{
    timer_calc_result_t r;
    const fw_status_t st = timer_calc_period(rcc_get_timer_clk_hz(), period_us, &r);
    if (st != FW_OK)
    {
        return st;
    }

    /* ARPE = 1: a new ARR takes effect at the next update event, so a
     * running timer never sees a half-written period. PSC is always
     * buffered by hardware. */
    TIM6->PSC = r.psc;
    TIM6->ARR = r.arr;
    s_period_us = r.actual_period_us;
    return FW_OK;
}

fw_status_t timer_periodic_init(uint32_t period_us, timer_periodic_callback_t callback,
                                uint8_t nvic_priority)
{
    if (nvic_priority > TIMER_NVIC_PRIO_MAX)
    {
        return FW_ERR_PARAM;
    }

    fw_status_t st = rcc_periph_clock_enable(RCC_BUS_APB1, RCC_APB1ENR_TIM6EN);
    if (st != FW_OK)
    {
        return st;
    }

    TIM6->CR1  = 0U;                        /* Stopped, known state. */
    TIM6->DIER = 0U;

    st = timer_apply_period(period_us);
    if (st != FW_OK)
    {
        return st;
    }

    /* URS = 1: only a real overflow raises the interrupt, not the UG
     * software event below. UG loads PSC/ARR into the shadow registers
     * now instead of after the first (wrong-length) period. */
    TIM6->CR1 = TIM_CR1_ARPE | TIM_CR1_URS;
    TIM6->EGR = TIM_EGR_UG;
    TIM6->SR  = 0U;                         /* rc_w0: clear any stale UIF. */

    s_callback = callback;
    s_count    = 0U;

    TIM6->DIER = TIM_DIER_UIE;
    NVIC_ClearPendingIRQ(TIM6_IRQn);
    NVIC_SetPriority(TIM6_IRQn, nvic_priority);
    NVIC_EnableIRQ(TIM6_IRQn);
    return FW_OK;
}

fw_status_t timer_periodic_set_period(uint32_t period_us)
{
    return timer_apply_period(period_us);
}

uint32_t timer_periodic_get_period_us(void)
{
    return s_period_us;
}

void timer_periodic_start(void)
{
    TIM6->CNT = 0U;
    TIM6->CR1 |= TIM_CR1_CEN;
}

void timer_periodic_stop(void)
{
    TIM6->CR1 &= ~TIM_CR1_CEN;
}

uint32_t timer_periodic_get_count(void)
{
    return s_count;
}

/* Overrides the weak alias in startup_stm32f030x8.s. */
void TIM6_IRQHandler(void);
void TIM6_IRQHandler(void)
{
    if ((TIM6->SR & TIM_SR_UIF) != 0U)
    {
        /* Clear first. SR bits are rc_w0: writing 0 clears, writing 1 has
         * no effect, so a plain store of ~UIF touches nothing else. */
        TIM6->SR = ~TIM_SR_UIF;
        s_count++;
        if (s_callback != 0)
        {
            s_callback();
        }
    }
}
