/**
 * @file    analog.h
 * @brief   Analog measurements: supply voltage VDDA, chip temperature, A0.
 *
 * VDDA (supply voltage): the chip has a fixed internal reference VREFINT
 * (about 1.2 V). ST measured it at the factory with VDDA = 3.3 V and stored
 * the result (VREFINT_CAL). If VDDA is different, the reading changes in
 * the opposite direction, so:
 *        VDDA = 3300 mV * VREFINT_CAL / vrefint_raw
 *
 * A0 voltage:  mV = raw * VDDA / 4095    (12-bit ADC, full scale = VDDA)
 *
 * Temperature (approximate, about +/- 5 C): ST stored the sensor reading
 * at 30 C (TS_CAL1). The sensor changes by about 4.3 mV per degree C,
 * which is 5.336 ADC counts per degree at 3.3 V:
 *        T = 30 + (TS_CAL1 - reading_scaled_to_3V3) / 5.336
 * (the sensor voltage goes DOWN when the chip gets warmer).
 */
#ifndef ANALOG_H
#define ANALOG_H

#include <stdint.h>
#include "fw_status.h"

typedef struct
{
    uint32_t vdda_mv;       /* supply voltage            */
    int32_t  temp_c;        /* chip temperature, approx. */
    uint16_t a0_raw;        /* A0 (PA0), 0..4095         */
    uint32_t a0_mv;         /* A0 in millivolts          */
} analog_readings_t;

/** @brief  Put PA0 in analog mode and start the ADC. */
fw_status_t analog_init(void);

/** @brief  Measure everything (blocking, about 1 ms). */
fw_status_t analog_read(analog_readings_t *out);

#endif /* ANALOG_H */
