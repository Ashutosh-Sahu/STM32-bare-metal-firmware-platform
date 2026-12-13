/**
 * @file    adc_conv.c
 * @brief   ADC conversions (see adc_conv.h). Integer-only (no FPU on M0).
 */
#include "adc_conv.h"

#define VDDA_PLAUSIBLE_MIN_MV   2000U   /* datasheet VDDA range is 2.4..3.6 V; */
#define VDDA_PLAUSIBLE_MAX_MV   3900U   /* outside this the reading is broken  */

fw_status_t adc_conv_vdda_mv(uint16_t vrefint_cal, uint16_t vrefint_raw, uint32_t *vdda_mv)
{
    if ((vdda_mv == 0) || (vrefint_cal == 0U) || (vrefint_raw == 0U))
    {
        return FW_ERR_PARAM;
    }
    /* Rounded: (3300 * cal + raw/2) / raw. */
    const uint32_t mv = ((ADC_CONV_CAL_VDDA_MV * (uint32_t)vrefint_cal) + (vrefint_raw / 2U))
                        / vrefint_raw;
    if ((mv < VDDA_PLAUSIBLE_MIN_MV) || (mv > VDDA_PLAUSIBLE_MAX_MV))
    {
        return FW_ERR_PARAM;
    }
    *vdda_mv = mv;
    return FW_OK;
}

uint32_t adc_conv_raw_to_mv(uint16_t raw, uint32_t vdda_mv)
{
    return (((uint32_t)raw * vdda_mv) + (ADC_CONV_FULL_SCALE / 2U)) / ADC_CONV_FULL_SCALE;
}

fw_status_t adc_conv_temp_centi_c(uint16_t ts_cal1, uint16_t ts_raw,
                                  uint16_t vrefint_cal, uint16_t vrefint_raw,
                                  int32_t *temp_centi_c)
{
    if ((temp_centi_c == 0) || (ts_cal1 == 0U) || (vrefint_cal == 0U) || (vrefint_raw == 0U))
    {
        return FW_ERR_PARAM;
    }

    /* Scale the sensor reading to what it would be at VDDA = 3.3 V:
     *   ts_at_3v3 = ts_raw * cal / raw
     * then T*100 = 3000 + (ts_cal1 - ts_at_3v3) * 100 * 1000 / 5336.
     * Kept as one fraction over vrefint_raw to avoid early rounding;
     * 64-bit because the numerator reaches ~1e12. */
    const int64_t num = ((int64_t)ts_cal1 * vrefint_raw) - ((int64_t)ts_raw * vrefint_cal);
    const int64_t den = (int64_t)ADC_CONV_SLOPE_X1000 * vrefint_raw;
    int64_t       q   = (num * 100000LL);

    /* Round half away from zero (C division truncates toward zero). */
    q = (q >= 0) ? ((q + (den / 2)) / den) : ((q - (den / 2)) / den);

    *temp_centi_c = (int32_t)((ADC_CONV_CAL_TEMP_C * 100) + q);
    return FW_OK;
}
