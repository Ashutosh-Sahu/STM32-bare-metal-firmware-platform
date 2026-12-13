/**
 * @file    adc_conv.h
 * @brief   ADC raw-to-physical conversions for STM32F030 (pure arithmetic).
 *
 * Factory calibration (STM32F030x4/6/8/C datasheet, "Temperature sensor" and
 * "Internal voltage reference" sections; values stored in system memory):
 *   VREFINT_CAL  0x1FFF F7BA  ADC raw of VREFINT at VDDA = 3.3 V, 30 C
 *   TS_CAL1      0x1FFF F7B8  ADC raw of the temperature sensor at
 *                             VDDA = 3.3 V (+/-10 mV), 30 C (+/-5 C)
 * The STM32F030 has NO second calibration point (no TS_CAL2), so the
 * temperature uses TS_CAL1 plus the datasheet's TYPICAL slope
 * Avg_Slope = 4.3 mV/C (min 4.0, max 4.6). Result is an approximation:
 * error grows away from 30 C and the die runs warmer than the room.
 *
 * Formula (RM0360 appendix A.7.16 sample code):
 *   VDDA  = 3.3 V * VREFINT_CAL / VREFINT_raw
 *   T     = 30 + (TS_CAL1 - TS_raw * VREFINT_CAL / VREFINT_raw) / 5.336
 *   where 5.336 = 4095 counts * 0.0043 V/C / 3.3 V  (counts per C at 3.3 V)
 */
#ifndef ADC_CONV_H
#define ADC_CONV_H

#include <stdint.h>
#include "fw_status.h"

#define ADC_CONV_FULL_SCALE     4095U       /* 12-bit */
#define ADC_CONV_CAL_VDDA_MV    3300U       /* VDDA during factory calibration */
#define ADC_CONV_CAL_TEMP_C     30          /* temperature of TS_CAL1 */
#define ADC_CONV_SLOPE_X1000    5336        /* counts/C at 3.3 V, x1000 */

/**
 * @brief  Actual analog supply from a VREFINT reading.
 * @return FW_ERR_PARAM if a value is zero or the result is not plausible
 *         (outside 2000..3900 mV; the device runs on 2.4..3.6 V).
 */
fw_status_t adc_conv_vdda_mv(uint16_t vrefint_cal, uint16_t vrefint_raw, uint32_t *vdda_mv);

/** @brief  Convert a raw sample to millivolts for a given VDDA. */
uint32_t adc_conv_raw_to_mv(uint16_t raw, uint32_t vdda_mv);

/**
 * @brief  Approximate die temperature in hundredths of a degree C.
 * @return FW_ERR_PARAM for zero inputs.
 */
fw_status_t adc_conv_temp_centi_c(uint16_t ts_cal1, uint16_t ts_raw,
                                  uint16_t vrefint_cal, uint16_t vrefint_raw,
                                  int32_t *temp_centi_c);

#endif /* ADC_CONV_H */
