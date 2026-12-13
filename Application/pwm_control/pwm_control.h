/**
 * @file    pwm_control.h
 * @brief   Board-level PWM: TIM3_CH1 on PA6 (Arduino D12), self-measurement,
 *          and optional brightness mirror on LED LD2.
 *
 * No instrument is needed to check the output: pwm_control_measure() samples
 * PA6's own input register (the input buffer stays active in AF mode) for a
 * SysTick-timed window, counting HIGH samples (duty) and rising edges
 * (frequency). This is independent of TIM3's own configuration.
 */
#ifndef PWM_CONTROL_H
#define PWM_CONTROL_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define PWM_CONTROL_DEFAULT_FREQ_HZ  1000U
#define PWM_CONTROL_MEASURE_MS       200U
#define PWM_CONTROL_CHANNEL          1U     /* TIM3_CH1 */

typedef struct
{
    uint32_t samples;           /**< pin reads in the window          */
    uint32_t high_samples;      /**< reads that were HIGH             */
    uint32_t rising_edges;      /**< LOW->HIGH transitions seen       */
    uint32_t duty_permille;     /**< high_samples / samples           */
    uint32_t freq_mhz;          /**< rising edges per second, x1000   */
    uint32_t window_ms;
} pwm_measurement_t;

/** @brief  PA6 as TIM3_CH1 (AF1), TIM3 at the default frequency, output stopped (low). */
fw_status_t pwm_control_init(void);

/** @brief  Set duty (0..100 %) and make sure the output is running. */
fw_status_t pwm_control_set_percent(uint32_t percent);

/** @brief  Set frequency (PWM_FREQ_MIN_HZ..PWM_FREQ_MAX_HZ); duty is kept. */
fw_status_t pwm_control_set_frequency(uint32_t freq_hz);

/** @brief  Stop the output (PA6 driven low) and turn the LED mirror dark. */
void pwm_control_stop(void);

/** @brief  Mirror the PWM on LD2 (true) or release the LED (false). */
fw_status_t pwm_control_led_mirror(bool enable);

bool pwm_control_led_mirror_enabled(void);

/**
 * @brief  Measure PA6 for PWM_CONTROL_MEASURE_MS (blocking; interrupts
 *         stay enabled, the LED mirror pauses during the window).
 *         Accurate for periods much longer than the ~0.3 us sample step:
 *         about +/-1 % duty and +/-0.5 % frequency at 1 kHz.
 */
fw_status_t pwm_control_measure(pwm_measurement_t *out);

#endif /* PWM_CONTROL_H */
