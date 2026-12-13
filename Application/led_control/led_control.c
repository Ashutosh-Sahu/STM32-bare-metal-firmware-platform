/**
 * @file    led_control.c
 * @brief   User LED behaviour (see led_control.h).
 */
#include "led_control.h"
#include "board.h"
#include "gpio.h"
#include "soft_timer.h"

#define LED_FAST_HALF_PERIOD_MS     125U

/* volatile: read by the TIM3 PWM-mirror ISR (pwm_control.c). */
static volatile led_mode_t s_mode = LED_MODE_OFF;
static soft_timer_t s_fast_timer;

void led_control_init(void)
{
    soft_timer_stop(&s_fast_timer);
    s_mode = LED_MODE_OFF;
    gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, false);
}

void led_control_set_mode(led_mode_t mode, uint32_t now_ms)
{
    s_mode = mode;
    soft_timer_stop(&s_fast_timer);

    switch (mode)
    {
        case LED_MODE_OFF:
            gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, false);
            break;
        case LED_MODE_ON:
            gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, true);
            break;
        case LED_MODE_BLINK_FAST:
            soft_timer_start(&s_fast_timer, now_ms, LED_FAST_HALF_PERIOD_MS, SOFT_TIMER_PERIODIC);
            break;
        case LED_MODE_PWM_MIRROR:               /* pwm_control's ISR drives it */
        case LED_MODE_BLINK:                    /* TIM6 events drive it */
        default:
            break;
    }
}

void led_control_toggle(uint32_t now_ms)
{
    led_control_set_mode(led_control_is_on() ? LED_MODE_OFF : LED_MODE_ON, now_ms);
}

led_mode_t led_control_get_mode(void)
{
    return s_mode;
}

bool led_control_is_on(void)
{
    /* ODR is what we drive; IDR would also work for a push-pull output. */
    return (BOARD_LED_PORT->ODR & (1UL << BOARD_LED_PIN)) != 0U;
}

const char *led_control_mode_name(led_mode_t mode)
{
    switch (mode)
    {
        case LED_MODE_OFF:        return "off";
        case LED_MODE_ON:         return "on";
        case LED_MODE_BLINK:      return "blink 1 Hz (TIM6)";
        case LED_MODE_BLINK_FAST: return "blink 4 Hz (soft timer)";
        case LED_MODE_PWM_MIRROR: return "PWM mirror (brightness = PWM duty)";
        default:                  return "?";
    }
}

void led_control_service(uint32_t now_ms, bool tim6_event)
{
    if ((s_mode == LED_MODE_BLINK) && tim6_event)
    {
        gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
    }
    if ((s_mode == LED_MODE_BLINK_FAST) && soft_timer_expired(&s_fast_timer, now_ms))
    {
        gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
    }
}
