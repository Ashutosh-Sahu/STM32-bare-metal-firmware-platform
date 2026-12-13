/**
 * @file    adc.c
 * @brief   Register-level ADC driver implementation (see adc.h).
 */
#include <stdbool.h>
#include "adc.h"
#include "stm32f0xx.h"
#include "rcc.h"

/* Calibration and conversions take microseconds; this bound (several ms
 * at 48 MHz) only protects against a dead or unclocked ADC. */
#define ADC_TIMEOUT_LOOPS       100000UL

/* Temperature sensor / VREFINT start-up after enabling TSEN/VREFEN is
 * ~10 us (datasheet tSTART). This loop takes >50 us at 48 MHz. */
#define ADC_TSTART_DELAY_LOOPS  1000UL

/* SMP = 111b: 239.5 ADC clock cycles. */
#define ADC_SMP_239_5_CYCLES    (ADC_SMPR_SMP_2 | ADC_SMPR_SMP_1 | ADC_SMPR_SMP_0)

static uint8_t  s_cal_factor    = 0U;
static uint32_t s_timeout_count = 0U;
static bool     s_ready         = false;

static fw_status_t adc_wait(volatile const uint32_t *reg, uint32_t mask, uint32_t expected)
{
    uint32_t loops = ADC_TIMEOUT_LOOPS;
    while (((*reg) & mask) != expected)
    {
        if (loops-- == 0U)
        {
            return FW_ERR_TIMEOUT;
        }
    }
    return FW_OK;
}

static void adc_short_delay(void)
{
    for (volatile uint32_t i = 0U; i < ADC_TSTART_DELAY_LOOPS; i++)
    {
    }
}

fw_status_t adc_init(void)
{
    s_ready = false;

    fw_status_t st = rcc_periph_clock_enable(RCC_BUS_APB2, RCC_APB2ENR_ADCEN);
    if (st != FW_OK)
    {
        return st;
    }

    /* Clock mode and most configuration bits can only change while ADEN = 0. */
    if ((ADC1->CR & ADC_CR_ADEN) != 0U)
    {
        ADC1->CR |= ADC_CR_ADDIS;
        if (adc_wait(&ADC1->CR, ADC_CR_ADEN, 0U) != FW_OK)
        {
            return FW_ERR_TIMEOUT;
        }
    }

    ADC1->CFGR2 = ADC_CFGR2_CKMODE_1;           /* PCLK/4 = 12 MHz */

    /* Self-calibration: DMAEN must be 0. ADCAL clears when done and the
     * calibration factor is left in DR[6:0]. */
    ADC1->CFGR1 &= ~ADC_CFGR1_DMAEN;
    ADC1->CR |= ADC_CR_ADCAL;
    if (adc_wait(&ADC1->CR, ADC_CR_ADCAL, 0U) != FW_OK)
    {
        return FW_ERR_TIMEOUT;
    }
    s_cal_factor = (uint8_t)(ADC1->DR & 0x7FU);

    /* 12-bit, right-aligned, single conversion, software trigger,
     * overrun: keep the latest value (OVRMOD = 1). */
    ADC1->CFGR1 = ADC_CFGR1_OVRMOD;
    ADC1->SMPR  = ADC_SMP_239_5_CYCLES;

    /* Enable. Writing ADEN right after calibration can be ignored for a
     * few ADC clock cycles, so ADEN is re-written until ADRDY appears
     * (defensive; bounded by the timeout). */
    ADC1->ISR = ADC_ISR_ADRDY;                  /* write-1-to-clear */
    uint32_t loops = ADC_TIMEOUT_LOOPS;
    while ((ADC1->ISR & ADC_ISR_ADRDY) == 0U)
    {
        if ((ADC1->CR & ADC_CR_ADEN) == 0U)
        {
            ADC1->CR |= ADC_CR_ADEN;
        }
        if (loops-- == 0U)
        {
            return FW_ERR_TIMEOUT;
        }
    }

    /* Internal channels: route temperature sensor and VREFINT to the ADC. */
    ADC->CCR |= ADC_CCR_TSEN | ADC_CCR_VREFEN;
    adc_short_delay();

    s_ready = true;
    return FW_OK;
}

fw_status_t adc_read(uint8_t channel, uint16_t *raw)
{
    if ((raw == 0) || (channel > ADC_CHANNEL_MAX))
    {
        return FW_ERR_PARAM;
    }
    if (!s_ready)
    {
        return FW_ERR_STATE;
    }

    ADC1->CHSELR = 1UL << channel;              /* one channel in the sequence */
    ADC1->ISR    = ADC_ISR_EOC | ADC_ISR_EOSEQ | ADC_ISR_OVR;   /* W1C stale flags */
    ADC1->CR    |= ADC_CR_ADSTART;

    if (adc_wait(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC) != FW_OK)
    {
        s_timeout_count++;
        ADC1->CR |= ADC_CR_ADSTP;               /* abort the conversion */
        return FW_ERR_TIMEOUT;
    }

    *raw = (uint16_t)(ADC1->DR & 0x0FFFU);      /* reading DR clears EOC */
    return FW_OK;
}

fw_status_t adc_read_average(uint8_t channel, uint32_t samples, uint16_t *raw)
{
    uint32_t sum = 0U;

    if ((raw == 0) || (samples == 0U) || (samples > ADC_AVG_MAX_SAMPLES))
    {
        return FW_ERR_PARAM;
    }
    for (uint32_t i = 0U; i < samples; i++)
    {
        uint16_t one;
        const fw_status_t st = adc_read(channel, &one);
        if (st != FW_OK)
        {
            return st;
        }
        sum += one;                             /* max 64 * 4095: fits easily */
    }
    *raw = (uint16_t)((sum + (samples / 2U)) / samples);
    return FW_OK;
}

uint8_t adc_get_calibration_factor(void)
{
    return s_cal_factor;
}

uint32_t adc_get_timeout_count(void)
{
    return s_timeout_count;
}

uint16_t adc_factory_ts_cal1(void)
{
    return *ADC_TS_CAL1_ADDR;
}

uint16_t adc_factory_vrefint_cal(void)
{
    return *ADC_VREFINT_CAL_ADDR;
}
