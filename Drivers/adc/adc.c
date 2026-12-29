/**
 * @file    adc.c
 * @brief   ADC driver (see adc.h).
 */
#include "adc.h"
#include "stm32f0xx.h"
#include "rcc.h"

#define TIMEOUT_LOOPS   100000UL    /* a conversion takes ~21 us; this is a few ms */

static fw_status_t wait_for(volatile const uint32_t *reg, uint32_t mask, uint32_t expected)
{
    for (uint32_t i = 0U; i < TIMEOUT_LOOPS; i++)
    {
        if (((*reg) & mask) == expected)
        {
            return FW_OK;
        }
    }
    return FW_ERR_TIMEOUT;
}

fw_status_t adc_init(void)
{
    rcc_periph_clock_enable(RCC_BUS_APB2, RCC_APB2ENR_ADCEN);

    /* ADC clock = PCLK / 4. Allowed only while the ADC is disabled. */
    ADC1->CFGR2 = ADC_CFGR2_CKMODE_1;

    /* 1. Calibrate. ADCAL goes back to 0 when calibration is finished. */
    ADC1->CR |= ADC_CR_ADCAL;
    if (wait_for(&ADC1->CR, ADC_CR_ADCAL, 0U) != FW_OK)
    {
        return FW_ERR_TIMEOUT;
    }

    /* 2. 12-bit, right-aligned, single conversion, software start (all
     *    reset values). Sampling time 239.5 cycles for every channel. */
    ADC1->CFGR1 = 0U;
    ADC1->SMPR  = ADC_SMPR_SMP_2 | ADC_SMPR_SMP_1 | ADC_SMPR_SMP_0;

    /* 3. Enable and wait for ADRDY. Right after calibration the ADEN write
     *    can be ignored for a few cycles, so it is written again while it
     *    still reads 0 (ADEN may only be set while it is 0). */
    ADC1->ISR = ADC_ISR_ADRDY;                  /* write 1 to clear */
    for (uint32_t i = 0U; (ADC1->ISR & ADC_ISR_ADRDY) == 0U; i++)
    {
        if (i >= TIMEOUT_LOOPS)
        {
            return FW_ERR_TIMEOUT;
        }
        if ((ADC1->CR & ADC_CR_ADEN) == 0U)
        {
            ADC1->CR |= ADC_CR_ADEN;
        }
    }

    /* 4. Connect the temperature sensor and VREFINT to the ADC. They need
     *    about 10 us to start up; this loop waits longer than that. */
    ADC->CCR |= ADC_CCR_TSEN | ADC_CCR_VREFEN;
    for (volatile uint32_t i = 0U; i < 1000U; i++)
    {
    }
    return FW_OK;
}

fw_status_t adc_read(uint8_t channel, uint16_t *raw)
{
    if ((raw == 0) || (channel > ADC_CHANNEL_VREFINT))
    {
        return FW_ERR_PARAM;
    }

    ADC1->CHSELR = 1UL << channel;              /* convert only this channel */
    ADC1->CR |= ADC_CR_ADSTART;                 /* start */

    if (wait_for(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC) != FW_OK)   /* end of conversion */
    {
        return FW_ERR_TIMEOUT;
    }
    *raw = (uint16_t)(ADC1->DR & 0x0FFFU);      /* reading DR clears EOC */
    return FW_OK;
}

fw_status_t adc_read_avg16(uint8_t channel, uint16_t *raw)
{
    uint32_t sum = 0U;

    if (raw == 0)
    {
        return FW_ERR_PARAM;
    }
    for (uint32_t i = 0U; i < 16U; i++)
    {
        uint16_t one;
        const fw_status_t st = adc_read(channel, &one);
        if (st != FW_OK)
        {
            return st;
        }
        sum += one;
    }
    *raw = (uint16_t)((sum + 8U) / 16U);        /* +8 rounds to nearest */
    return FW_OK;
}
