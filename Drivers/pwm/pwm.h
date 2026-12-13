/**
 * @file    pwm.h
 * @brief   Register-level PWM driver on TIM3 (16-bit general-purpose timer).
 *
 * Edge-aligned PWM mode 1, active-high: the channel output is high while
 * CNT < CCRx and low for the rest of the period (RM0360, TIM3 "PWM mode").
 * CCR and ARR are preloaded, so duty/frequency changes take effect at the
 * next period boundary: no glitches or runt pulses.
 *
 * TIM3 channel pins on STM32F030R8 (datasheet AF tables), all AF1:
 *   CH1: PA6, PB4, PC6   CH2: PA7, PB5, PC7   CH3: PB0, PC8   CH4: PB1, PC9
 * Pin muxing is done by the caller.
 *
 * Optional interrupts at the start of each period (update event) and at
 * the compare match let software mirror the waveform on another pin
 * (used to dim LED LD2, whose pin PA5 has no timer function).
 */
#ifndef PWM_H
#define PWM_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define PWM_CHANNEL_COUNT   4U
#define PWM_FREQ_MIN_HZ     1U
#define PWM_FREQ_MAX_HZ     100000U     /* still 480 duty steps at 48 MHz */

/** Called in interrupt context: at period start (update) and at the
 *  channel-1 compare match. Keep it to a pin write. */
typedef void (*pwm_edge_callback_t)(bool period_start);

/** @brief  Enable TIM3, set @p freq_hz, all channels off. Counter stopped. */
fw_status_t pwm_init(uint32_t freq_hz);

/** @brief  Change the frequency; each channel keeps its duty in per-mille. */
fw_status_t pwm_set_frequency(uint32_t freq_hz);

/** @brief  Configure @p channel (1..4) for PWM output at 0 % duty. */
fw_status_t pwm_channel_enable(uint8_t channel);

/** @brief  Duty in per-mille (0..1000) for @p channel (1..4). */
fw_status_t pwm_set_duty_permille(uint8_t channel, uint32_t duty_permille);

/** @brief  Start the counter (outputs follow their duty). */
void pwm_start(void);

/** @brief  Stop the counter and force every enabled output LOW. */
void pwm_stop(void);

bool     pwm_is_running(void);
uint32_t pwm_get_frequency_mhz(void);               /**< actual, milli-hertz */
uint32_t pwm_get_duty_permille(uint8_t channel);
uint16_t pwm_get_arr(void);
uint16_t pwm_get_psc(void);
uint32_t pwm_get_ccr(uint8_t channel);

/**
 * @brief  Enable/disable the period-start and CH1-compare interrupts.
 * @param  callback  NULL disables the interrupts.
 */
fw_status_t pwm_set_edge_callback(pwm_edge_callback_t callback, uint8_t nvic_priority);

#endif /* PWM_H */
