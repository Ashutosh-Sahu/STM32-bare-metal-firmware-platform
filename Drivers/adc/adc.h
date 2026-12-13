/**
 * @file    adc.h
 * @brief   Register-level ADC driver for STM32F030x8 (single 12-bit ADC).
 *
 * Configuration (RM0360, "Analog-to-digital converter (ADC)"):
 *   - Clock: PCLK/4 = 12 MHz (synchronous mode, CKMODE = 10; max 14 MHz).
 *   - Self-calibration (ADCAL) before enabling.
 *   - 12-bit, right-aligned, single conversion, software start.
 *   - Sampling time 239.5 ADC cycles (~20 us) for every channel: the
 *     temperature sensor and VREFINT need a long sampling time, and a
 *     slow sample also suits high-impedance external sources.
 *     One conversion = (239.5 + 12.5) / 12 MHz = 21 us.
 *
 * Channels on STM32F030R8: 0..15 external (PA0..PA7, PB0..PB1, PC0..PC5),
 * 16 = temperature sensor, 17 = VREFINT. (No VBAT channel on this device.)
 */
#ifndef ADC_H
#define ADC_H

#include <stdint.h>
#include "fw_status.h"

#define ADC_CHANNEL_TEMPSENSOR  16U
#define ADC_CHANNEL_VREFINT     17U
#define ADC_CHANNEL_MAX         17U
#define ADC_AVG_MAX_SAMPLES     64U

/* Factory calibration values in system memory (STM32F030 datasheet). The
 * CMSIS device header does not define them, so they are defined here. */
#define ADC_TS_CAL1_ADDR        ((const volatile uint16_t *)0x1FFFF7B8UL)
#define ADC_VREFINT_CAL_ADDR    ((const volatile uint16_t *)0x1FFFF7BAUL)

/**
 * @brief  Clock, calibrate and enable the ADC; enable the internal
 *         temperature-sensor and VREFINT paths.
 * @return FW_ERR_TIMEOUT if calibration or enable does not complete.
 */
fw_status_t adc_init(void);

/** @brief  One blocking conversion (~21 us) of @p channel. */
fw_status_t adc_read(uint8_t channel, uint16_t *raw);

/** @brief  Average of @p samples conversions (1..ADC_AVG_MAX_SAMPLES), rounded. */
fw_status_t adc_read_average(uint8_t channel, uint32_t samples, uint16_t *raw);

/** @brief  Calibration factor the ADC produced during adc_init(). */
uint8_t adc_get_calibration_factor(void);

/** @brief  Conversions that timed out since init (basic health counter). */
uint32_t adc_get_timeout_count(void);

/** @brief  Factory TS_CAL1 (raw counts at 30 C, VDDA 3.3 V). */
uint16_t adc_factory_ts_cal1(void);

/** @brief  Factory VREFINT_CAL (raw counts at VDDA 3.3 V). */
uint16_t adc_factory_vrefint_cal(void);

#endif /* ADC_H */
