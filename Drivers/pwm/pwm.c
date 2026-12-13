/**
 * @file    pwm.c
 * @brief   TIM3 PWM driver implementation (see pwm.h).
 */
#include "pwm.h"
#include "stm32f0xx.h"
#include "rcc.h"
#include "timer_calc.h"

#define PWM_TIM                 TIM3
#define PWM_NVIC_PRIO_MAX       3U

/* OCxM field values (3 bits) in TIMx_CCMRy. */
#define OCM_FORCE_INACTIVE      0x4UL   /* 100: output forced low           */
#define OCM_PWM1                0x6UL   /* 110: high while CNT < CCR        */

static uint32_t            s_duty[PWM_CHANNEL_COUNT];   /* per-mille           */
static uint8_t             s_enabled_mask = 0U;         /* bit n-1 = channel n */
static bool                s_running      = false;
static pwm_edge_callback_t s_callback     = 0;

static bool channel_valid(uint8_t ch)
{
    return (ch >= 1U) && (ch <= PWM_CHANNEL_COUNT);
}

/* CCR1..CCR4 are consecutive 32-bit registers. */
static volatile uint32_t *ccr_reg(uint8_t ch)
{
    return &PWM_TIM->CCR1 + (ch - 1U);
}

/* Write the 3-bit OCxM field of channel @p ch. CCMR1 holds CH1/CH2,
 * CCMR2 holds CH3/CH4; each channel uses 8 bits: CCxS[1:0], OCxFE,
 * OCxPE, OCxM[2:0], OCxCE. */
static void set_ocm(uint8_t ch, uint32_t ocm)
{
    volatile uint32_t *ccmr = (ch <= 2U) ? &PWM_TIM->CCMR1 : &PWM_TIM->CCMR2;
    const uint32_t base = ((uint32_t)(ch - 1U) & 1U) * 8U;
    *ccmr = (*ccmr & ~(0x7UL << (base + 4U))) | (ocm << (base + 4U));
}

static void apply_ccr(uint8_t ch)
{
    *ccr_reg(ch) = timer_calc_pwm_ccr((uint16_t)PWM_TIM->ARR, s_duty[ch - 1U]);
}

static fw_status_t apply_frequency(uint32_t freq_hz)
{
    timer_calc_result_t r;

    if ((freq_hz < PWM_FREQ_MIN_HZ) || (freq_hz > PWM_FREQ_MAX_HZ))
    {
        return FW_ERR_PARAM;
    }
    const fw_status_t st = timer_calc_frequency(rcc_get_timer_clk_hz(), freq_hz, &r);
    if (st != FW_OK)
    {
        return st;
    }

    PWM_TIM->PSC = r.psc;                   /* buffered: applied at next update */
    PWM_TIM->ARR = r.arr;                   /* ARPE = 1: buffered as well */
    for (uint8_t ch = 1U; ch <= PWM_CHANNEL_COUNT; ch++)
    {
        if ((s_enabled_mask & (1U << (ch - 1U))) != 0U)
        {
            apply_ccr(ch);                  /* keep duty in % at the new ARR */
        }
    }
    if (!s_running)
    {
        PWM_TIM->EGR = TIM_EGR_UG;          /* load now; URS=1: no interrupt */
    }
    return FW_OK;
}

fw_status_t pwm_init(uint32_t freq_hz)
{
    fw_status_t st = rcc_periph_clock_enable(RCC_BUS_APB1, RCC_APB1ENR_TIM3EN);
    if (st != FW_OK)
    {
        return st;
    }

    PWM_TIM->CR1   = 0U;                    /* stopped, up-counting, edge-aligned */
    PWM_TIM->DIER  = 0U;
    PWM_TIM->CCER  = 0U;                    /* all outputs disabled */
    PWM_TIM->CCMR1 = 0U;
    PWM_TIM->CCMR2 = 0U;
    s_enabled_mask = 0U;
    s_running      = false;

    PWM_TIM->CR1 = TIM_CR1_ARPE | TIM_CR1_URS;
    st = apply_frequency(freq_hz);
    PWM_TIM->SR = 0U;
    return st;
}

fw_status_t pwm_set_frequency(uint32_t freq_hz)
{
    return apply_frequency(freq_hz);
}

fw_status_t pwm_channel_enable(uint8_t ch)
{
    if (!channel_valid(ch))
    {
        return FW_ERR_PARAM;
    }

    volatile uint32_t *ccmr = (ch <= 2U) ? &PWM_TIM->CCMR1 : &PWM_TIM->CCMR2;
    const uint32_t base = ((uint32_t)(ch - 1U) & 1U) * 8U;

    s_duty[ch - 1U] = 0U;
    apply_ccr(ch);

    /* CCxS = 00 (output), OCxPE = 1 (CCR preload), mode depends on state. */
    *ccmr = (*ccmr & ~(0xFFUL << base)) | (TIM_CCMR1_OC1PE << base);
    set_ocm(ch, s_running ? OCM_PWM1 : OCM_FORCE_INACTIVE);

    /* CCxE = 1 (drive the pin), CCxP = 0 (active high). */
    const uint32_t ccer_shift = (uint32_t)(ch - 1U) * 4U;
    PWM_TIM->CCER = (PWM_TIM->CCER & ~(0xFUL << ccer_shift)) | (TIM_CCER_CC1E << ccer_shift);

    s_enabled_mask |= (uint8_t)(1U << (ch - 1U));
    return FW_OK;
}

fw_status_t pwm_set_duty_permille(uint8_t ch, uint32_t duty_permille)
{
    if (!channel_valid(ch) || (duty_permille > 1000U) ||
        ((s_enabled_mask & (1U << (ch - 1U))) == 0U))
    {
        return FW_ERR_PARAM;
    }
    s_duty[ch - 1U] = duty_permille;
    apply_ccr(ch);                          /* preloaded: applied at next period */
    return FW_OK;
}

void pwm_start(void)
{
    for (uint8_t ch = 1U; ch <= PWM_CHANNEL_COUNT; ch++)
    {
        if ((s_enabled_mask & (1U << (ch - 1U))) != 0U)
        {
            set_ocm(ch, OCM_PWM1);
        }
    }
    PWM_TIM->CNT = 0U;
    PWM_TIM->EGR = TIM_EGR_UG;              /* load PSC/ARR/CCR shadows */
    PWM_TIM->CR1 |= TIM_CR1_CEN;
    s_running = true;
}

void pwm_stop(void)
{
    /* Force the outputs low first, so stopping mid-pulse never leaves a
     * pin stuck high. Force modes act immediately (not preloaded). */
    for (uint8_t ch = 1U; ch <= PWM_CHANNEL_COUNT; ch++)
    {
        if ((s_enabled_mask & (1U << (ch - 1U))) != 0U)
        {
            set_ocm(ch, OCM_FORCE_INACTIVE);
        }
    }
    PWM_TIM->CR1 &= ~TIM_CR1_CEN;
    s_running = false;
}

bool pwm_is_running(void)
{
    return s_running;
}

uint32_t pwm_get_frequency_mhz(void)
{
    return timer_calc_actual_freq_mhz(rcc_get_timer_clk_hz(), (uint16_t)PWM_TIM->PSC,
                                      (uint16_t)PWM_TIM->ARR);
}

uint32_t pwm_get_duty_permille(uint8_t ch)
{
    return channel_valid(ch) ? s_duty[ch - 1U] : 0U;
}

uint16_t pwm_get_arr(void)
{
    return (uint16_t)PWM_TIM->ARR;
}

uint16_t pwm_get_psc(void)
{
    return (uint16_t)PWM_TIM->PSC;
}

uint32_t pwm_get_ccr(uint8_t ch)
{
    return channel_valid(ch) ? *ccr_reg(ch) : 0U;
}

fw_status_t pwm_set_edge_callback(pwm_edge_callback_t callback, uint8_t nvic_priority)
{
    if (nvic_priority > PWM_NVIC_PRIO_MAX)
    {
        return FW_ERR_PARAM;
    }

    if (callback == 0)
    {
        PWM_TIM->DIER &= ~(TIM_DIER_UIE | TIM_DIER_CC1IE);
        NVIC_DisableIRQ(TIM3_IRQn);
        s_callback = 0;
        return FW_OK;
    }

    s_callback = callback;                  /* publish before enabling */
    PWM_TIM->SR = ~(TIM_SR_UIF | TIM_SR_CC1IF);
    NVIC_ClearPendingIRQ(TIM3_IRQn);
    NVIC_SetPriority(TIM3_IRQn, nvic_priority);
    NVIC_EnableIRQ(TIM3_IRQn);
    PWM_TIM->DIER |= TIM_DIER_UIE | TIM_DIER_CC1IE;
    return FW_OK;
}

/* Overrides the weak alias in startup_stm32f030x8.s. Period start is
 * handled before the compare match so that at 0 % duty (both flags set
 * together) the mirrored pin ends LOW. */
void TIM3_IRQHandler(void);
void TIM3_IRQHandler(void)
{
    const uint32_t sr = PWM_TIM->SR;

    if ((sr & TIM_SR_UIF) != 0U)
    {
        PWM_TIM->SR = ~TIM_SR_UIF;          /* rc_w0: clears only UIF */
        if (s_callback != 0) { s_callback(true); }
    }
    if ((sr & TIM_SR_CC1IF) != 0U)
    {
        PWM_TIM->SR = ~TIM_SR_CC1IF;
        if (s_callback != 0) { s_callback(false); }
    }
}
