/**
 * @file    analog.h
 * @brief   Board-level analog measurements: VDDA, die temperature, PA0 (A0).
 */
#ifndef ANALOG_H
#define ANALOG_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define ANALOG_AVG_SAMPLES      16U     /* ~16 x 21 us per channel */
#define ANALOG_PA0_CHANNEL      0U      /* PA0 = ADC_IN0 = Arduino A0 */

typedef struct
{
    uint16_t vrefint_raw;
    uint16_t vrefint_cal;       /* factory */
    uint32_t vdda_mv;
    uint16_t temp_raw;
    uint16_t ts_cal1;           /* factory */
    int32_t  temp_centi_c;      /* approximate, see adc_conv.h */
    uint16_t pa0_raw;
    uint32_t pa0_mv;
} analog_readings_t;

typedef struct
{
    uint16_t pulldown_raw;      /* PA0 with internal pull-down */
    uint16_t pullup_raw;        /* PA0 with internal pull-up   */
    bool     passed;
} analog_selftest_t;

/** @brief  Put PA0 in analog mode and initialise the ADC. */
fw_status_t analog_init(void);

/** @brief  Measure all channels (blocking, roughly 1 ms in total). */
fw_status_t analog_measure(analog_readings_t *out);

/**
 * @brief  Wire-free ADC self-test on PA0: read the pin while the internal
 *         pull-down and then the pull-up drive it (GPIO input mode), then
 *         restore analog mode. Expects near 0 and near full scale.
 *         Only meaningful with nothing connected to A0.
 */
fw_status_t analog_pa0_selftest(analog_selftest_t *out);

#endif /* ANALOG_H */
