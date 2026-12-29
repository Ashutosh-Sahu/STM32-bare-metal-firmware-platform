/**
 * @file    adc.h
 * @brief   ADC driver for STM32F030x8 (one 12-bit ADC, values 0..4095).
 *
 * Setup (RM0360, chapter "Analog-to-digital converter"):
 *   - ADC clock = PCLK / 4 = 12 MHz (maximum is 14 MHz)
 *   - self-calibration once, before enabling
 *   - single conversion started by software, result right-aligned
 *   - long sampling time (239.5 cycles, about 20 us): the internal
 *     temperature sensor and reference need it
 *
 * Channels used: 0 = PA0 (Arduino A0), 16 = temperature sensor,
 * 17 = internal reference voltage VREFINT.
 */
#ifndef ADC_H
#define ADC_H

#include <stdint.h>
#include "fw_status.h"

#define ADC_CHANNEL_TEMPSENSOR  16U
#define ADC_CHANNEL_VREFINT     17U

/* Factory calibration values stored by ST in system memory
 * (STM32F030x8 datasheet, "Temperature sensor" / "Internal reference"). */
#define ADC_TS_CAL1     (*(const volatile uint16_t *)0x1FFFF7B8UL)  /* temp sensor at 30 C, 3.3 V */
#define ADC_VREFINT_CAL (*(const volatile uint16_t *)0x1FFFF7BAUL)  /* VREFINT at 3.3 V */

/** @brief  Calibrate and enable the ADC, and turn on the internal channels. */
fw_status_t adc_init(void);

/** @brief  Convert @p channel (0..17) once. @p raw gets 0..4095. */
fw_status_t adc_read(uint8_t channel, uint16_t *raw);

/** @brief  Average of 16 conversions, to reduce noise. */
fw_status_t adc_read_avg16(uint8_t channel, uint16_t *raw);

#endif /* ADC_H */
