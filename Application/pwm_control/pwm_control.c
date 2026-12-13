/**
 * @file    pwm_control.c
 * @brief   Board-level PWM on PA6 (see pwm_control.h).
 */
#include "pwm_control.h"
#include "stm32f0xx.h"
#include "board.h"
#include "gpio.h"
#include "pwm.h"
#include "systick.h"
#include "time_utils.h"
#include "led_control.h"

#define PWM_PIN_PORT            GPIOA
#define PWM_PIN                 6U
#define PWM_PIN_AF              1U      /* PA6 AF1 = TIM3_CH1 (datasheet Table 12) */
#define PWM_IRQ_PRIORITY        2U      /* below SysTick/TIM6/UART */

static bool s_mirror = false;

/* ISR context (TIM3): copy the waveform edge to LD2 with one BSRR/BRR
 * store. If the user gave the LED another job ('led on', B1), leave it
 * alone; the interrupt is switched off lazily from thread context. */
static void mirror_edge(bool period_start)
{
    if (led_control_get_mode() != LED_MODE_PWM_MIRROR)
    {
        return;
    }
    const bool lit = period_start && (pwm_get_duty_permille(PWM_CONTROL_CHANNEL) > 0U);
    gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, lit);
}

fw_status_t pwm_control_init(void)
{
    const gpio_config_t cfg = {
        .mode = GPIO_MODE_AF, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_MEDIUM, .pull = GPIO_PULL_NONE, .af = PWM_PIN_AF
    };

    fw_status_t st = pwm_init(PWM_CONTROL_DEFAULT_FREQ_HZ);
    if (st == FW_OK)
    {
        st = pwm_channel_enable(PWM_CONTROL_CHANNEL);   /* forced low while stopped */
    }
    if (st == FW_OK)
    {
        st = gpio_init(PWM_PIN_PORT, PWM_PIN, &cfg);    /* connect pin last */
    }
    return st;
}

fw_status_t pwm_control_set_percent(uint32_t percent)
{
    if (percent > 100U)
    {
        return FW_ERR_PARAM;
    }
    const fw_status_t st = pwm_set_duty_permille(PWM_CONTROL_CHANNEL, percent * 10U);
    if ((st == FW_OK) && !pwm_is_running())
    {
        pwm_start();
    }
    return st;
}

fw_status_t pwm_control_set_frequency(uint32_t freq_hz)
{
    return pwm_set_frequency(freq_hz);
}

void pwm_control_stop(void)
{
    pwm_stop();
    if (s_mirror)
    {
        gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, false);
    }
}

fw_status_t pwm_control_led_mirror(bool enable)
{
    const fw_status_t st = pwm_set_edge_callback(enable ? mirror_edge : 0, PWM_IRQ_PRIORITY);
    if (st != FW_OK)
    {
        return st;
    }
    s_mirror = enable;
    if (enable)
    {
        led_control_set_mode(LED_MODE_PWM_MIRROR, systick_get_ms());
        if (!pwm_is_running())
        {
            gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, false);
        }
    }
    return FW_OK;
}

bool pwm_control_led_mirror_enabled(void)
{
    /* The LED module may have been switched to another mode by 'led ...'. */
    if (s_mirror && (led_control_get_mode() != LED_MODE_PWM_MIRROR))
    {
        (void)pwm_set_edge_callback(0, PWM_IRQ_PRIORITY);
        s_mirror = false;
    }
    return s_mirror;
}

fw_status_t pwm_control_measure(pwm_measurement_t *out)
{
    if (out == 0)
    {
        return FW_ERR_PARAM;
    }

    /* The mirror ISR fires exactly at PWM edges; its time would bias the
     * samples taken around those edges, so pause it during the window. */
    const bool mirror = pwm_control_led_mirror_enabled();
    if (mirror)
    {
        (void)pwm_set_edge_callback(0, PWM_IRQ_PRIORITY);
    }

    uint32_t samples = 0U;
    uint32_t high    = 0U;
    uint32_t rising  = 0U;
    bool     prev    = (PWM_PIN_PORT->IDR & (1UL << PWM_PIN)) != 0U;

    /* Start on a tick boundary so the window is a whole number of ms. */
    const uint32_t t0 = systick_get_ms();
    uint32_t start;
    do { start = systick_get_ms(); } while (start == t0);

    /* Branch-free body: every iteration takes the same number of cycles
     * whatever the pin level. (An if/else version took a different path
     * for HIGH and LOW samples; with the Flash wait state the LOW path was
     * ~3 cycles longer, so LOW was under-sampled and the measured duty
     * read about +1.4 % high on hardware.) */
    uint32_t prev_bit = prev ? 1U : 0U;
    while (!time_has_elapsed(systick_get_ms(), start, PWM_CONTROL_MEASURE_MS))
    {
        const uint32_t bit = (PWM_PIN_PORT->IDR >> PWM_PIN) & 1U;
        samples++;
        high   += bit;
        rising += bit & (prev_bit ^ 1U);    /* 1 only on a LOW -> HIGH step */
        prev_bit = bit;
    }

    if (mirror)
    {
        (void)pwm_set_edge_callback(mirror_edge, PWM_IRQ_PRIORITY);
    }

    out->samples       = samples;
    out->high_samples  = high;
    out->rising_edges  = rising;
    out->window_ms     = PWM_CONTROL_MEASURE_MS;
    out->duty_permille = (samples > 0U)
                       ? (uint32_t)((((uint64_t)high * 1000U) + (samples / 2U)) / samples) : 0U;
    out->freq_mhz      = (uint32_t)(((uint64_t)rising * 1000000ULL) / PWM_CONTROL_MEASURE_MS);
    return FW_OK;
}
