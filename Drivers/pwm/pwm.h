/**
 * @file    pwm.h
 * @brief   PWM output on PA6 (Arduino D12) using TIM3 channel 1.
 *
 * How it works (RM0360, TIM3 "PWM mode 1"):
 *   - PSC = 47: the counter ticks at 48 MHz / 48 = 1 MHz (every 1 us).
 *   - The counter runs 0 .. ARR and starts again, so
 *         frequency = 1 MHz / (ARR + 1)       e.g. ARR = 999 -> 1 kHz
 *   - The pin is HIGH while the counter is below CCR1, LOW after it, so
 *         duty = CCR1 / (ARR + 1)             e.g. CCR1 = 250 -> 25 %
 *
 * Range: 20 Hz .. 20 kHz (ARR must fit in 16 bits, and at 20 kHz there
 * are still 50 steps, so whole-percent duty values stay accurate).
 * PA5 (the LED) has no timer output on this chip, so PA6 is used.
 */
#ifndef PWM_H
#define PWM_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define PWM_FREQ_MIN_HZ         20U
#define PWM_FREQ_MAX_HZ         20000U
#define PWM_DEFAULT_FREQ_HZ     1000U

/** @brief  Set up PA6 and TIM3 at the default frequency. Output stays LOW. */
fw_status_t pwm_init(void);

/** @brief  Set the duty cycle (0..100 %) and start the output. */
fw_status_t pwm_set_duty(uint32_t percent);

/** @brief  Change the frequency (20..20000 Hz). The duty in % is kept. */
fw_status_t pwm_set_frequency(uint32_t freq_hz);

/** @brief  Stop the output; PA6 goes LOW. */
void pwm_stop(void);

bool     pwm_is_running(void);
uint32_t pwm_get_duty(void);            /**< in % */
uint32_t pwm_get_frequency(void);       /**< in Hz */

/**
 * @brief  Check the real output without an oscilloscope: read the PA6
 *         input register many times for 100 ms and count how often it is
 *         HIGH. Returns the measured duty in tenths of a percent (250 = 25.0 %).
 */
uint32_t pwm_measure_duty_permille(void);

#endif /* PWM_H */
