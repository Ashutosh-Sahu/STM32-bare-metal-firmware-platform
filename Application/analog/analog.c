/**
 * @file    analog.c
 * @brief   VDDA, temperature and A0 measurement (see analog.h).
 *          Integer maths only: the Cortex-M0 has no floating-point unit.
 */
#include "analog.h"
#include "board.h"
#include "gpio.h"
#include "adc.h"

#define CAL_VDDA_MV         3300    /* factory values were taken at 3.3 V */
#define CAL_TEMP_C          30      /* TS_CAL1 was taken at 30 C */
#define SLOPE_COUNTS_X1000  5336    /* 5.336 counts per degree C, times 1000 */

fw_status_t analog_init(void)
{
    /* Analog mode switches off the digital input on PA0. */
    const gpio_config_t cfg = {
        .mode = GPIO_MODE_ANALOG, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_LOW, .pull = GPIO_PULL_NONE, .af = 0U
    };
    const fw_status_t st = gpio_init(BOARD_A0_PORT, BOARD_A0_PIN, &cfg);
    if (st != FW_OK)
    {
        return st;
    }
    return adc_init();
}

fw_status_t analog_read(analog_readings_t *out)
{
    uint16_t vref_raw;
    uint16_t temp_raw;

    fw_status_t st = adc_read_avg16(ADC_CHANNEL_VREFINT, &vref_raw);
    if (st == FW_OK) { st = adc_read_avg16(ADC_CHANNEL_TEMPSENSOR, &temp_raw); }
    if (st == FW_OK) { st = adc_read_avg16(BOARD_A0_ADC_CHANNEL, &out->a0_raw); }
    if (st != FW_OK)
    {
        return st;
    }
    if (vref_raw == 0U)
    {
        return FW_ERR_HW;                   /* would divide by zero */
    }

    /* 1. Supply voltage from the internal reference. */
    out->vdda_mv = ((uint32_t)CAL_VDDA_MV * ADC_VREFINT_CAL) / vref_raw;

    /* 2. A0 voltage. */
    out->a0_mv = ((uint32_t)out->a0_raw * out->vdda_mv) / 4095U;

    /* 3. Temperature. First scale the sensor reading to what it would be
     *    at VDDA = 3.3 V, so it can be compared with TS_CAL1. */
    const int32_t temp_at_3v3 = (int32_t)(((uint32_t)temp_raw * out->vdda_mv) / CAL_VDDA_MV);
    const int32_t diff        = (int32_t)ADC_TS_CAL1 - temp_at_3v3;
    out->temp_c = CAL_TEMP_C + ((diff * 1000) / SLOPE_COUNTS_X1000);
    return FW_OK;
}
