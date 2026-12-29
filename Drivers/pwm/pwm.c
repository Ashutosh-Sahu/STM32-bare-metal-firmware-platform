/**
 * @file    pwm.c
 * @brief   PWM on PA6 / TIM3 channel 1 (see pwm.h).
 */
#include "pwm.h"
#include "stm32f0xx.h"
#include "board.h"
#include "rcc.h"
#include "gpio.h"
#include "systick.h"

#define COUNTER_HZ          1000000UL   /* after the prescaler */
#define MEASURE_MS          100U

/* OC1M field values in TIM3_CCMR1 (bits 6:4). */
#define OC1M_FORCE_LOW      (4UL << TIM_CCMR1_OC1M_Pos)
#define OC1M_PWM_MODE1      (6UL << TIM_CCMR1_OC1M_Pos)

static uint32_t s_duty_percent = 0U;
static uint32_t s_freq_hz      = PWM_DEFAULT_FREQ_HZ;
static bool     s_running      = false;

/* Set CCR1 from the duty in %: CCR1 = (ARR + 1) * duty / 100. */
static void update_ccr(void)
{
    TIM3->CCR1 = ((TIM3->ARR + 1U) * s_duty_percent) / 100U;
}

static void set_output_mode(uint32_t oc1m)
{
    TIM3->CCMR1 = (TIM3->CCMR1 & ~TIM_CCMR1_OC1M) | oc1m;
}

fw_status_t pwm_init(void)
{
    rcc_periph_clock_enable(RCC_BUS_APB1, RCC_APB1ENR_TIM3EN);

    TIM3->CR1  = TIM_CR1_ARPE;                      /* ARR changes wait for the next period */
    TIM3->PSC  = (SystemCoreClock / COUNTER_HZ) - 1U;   /* 47 at 48 MHz */
    TIM3->ARR  = (COUNTER_HZ / s_freq_hz) - 1U;     /* 999 for 1 kHz */
    TIM3->CCR1 = 0U;

    /* Channel 1 as output, CCR1 preload on (changes wait for the next
     * period, so there are no glitches), forced LOW until started. */
    TIM3->CCMR1 = TIM_CCMR1_OC1PE | OC1M_FORCE_LOW;
    TIM3->CCER  = TIM_CCER_CC1E;                    /* connect to the pin, active high */
    TIM3->EGR   = TIM_EGR_UG;                       /* load PSC/ARR/CCR now */

    /* Hand PA6 to TIM3 (alternate function 1) last. */
    const gpio_config_t cfg = {
        .mode = GPIO_MODE_AF, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_MEDIUM, .pull = GPIO_PULL_NONE, .af = BOARD_PWM_AF
    };
    return gpio_init(BOARD_PWM_PORT, BOARD_PWM_PIN, &cfg);
}

fw_status_t pwm_set_duty(uint32_t percent)
{
    if (percent > 100U)
    {
        return FW_ERR_PARAM;
    }
    s_duty_percent = percent;
    update_ccr();

    if (!s_running)
    {
        set_output_mode(OC1M_PWM_MODE1);
        TIM3->CNT = 0U;
        TIM3->EGR = TIM_EGR_UG;
        TIM3->CR1 |= TIM_CR1_CEN;                   /* start the counter */
        s_running = true;
    }
    return FW_OK;
}

fw_status_t pwm_set_frequency(uint32_t freq_hz)
{
    if ((freq_hz < PWM_FREQ_MIN_HZ) || (freq_hz > PWM_FREQ_MAX_HZ))
    {
        return FW_ERR_PARAM;
    }
    s_freq_hz = freq_hz;
    TIM3->ARR = (COUNTER_HZ / freq_hz) - 1U;
    update_ccr();                                   /* keep the same duty in % */
    if (!s_running)
    {
        TIM3->EGR = TIM_EGR_UG;                     /* load now while stopped */
    }
    return FW_OK;
}

void pwm_stop(void)
{
    set_output_mode(OC1M_FORCE_LOW);                /* pin LOW at once */
    TIM3->CR1 &= ~TIM_CR1_CEN;
    s_running = false;
}

bool pwm_is_running(void)
{
    return s_running;
}

uint32_t pwm_get_duty(void)
{
    return s_duty_percent;
}

uint32_t pwm_get_frequency(void)
{
    return s_freq_hz;
}

uint32_t pwm_measure_duty_permille(void)
{
    uint32_t samples = 0U;
    uint32_t high    = 0U;

    /* Wait for the start of a new millisecond, then sample for 100 ms. */
    const uint32_t t0 = systick_get_ms();
    while (systick_get_ms() == t0)
    {
    }
    const uint32_t start = systick_get_ms();

    while ((systick_get_ms() - start) < MEASURE_MS)
    {
        /* Add the pin bit (0 or 1) without an if: then every loop takes the
         * same time whether the pin is HIGH or LOW, which keeps it fair. */
        high += (BOARD_PWM_PORT->IDR >> BOARD_PWM_PIN) & 1U;
        samples++;
    }

    /* samples is a few hundred thousand, so high * 1000 fits in 32 bits. */
    return ((high * 1000U) + (samples / 2U)) / samples;
}
