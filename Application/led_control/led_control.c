/**
 * @file    led_control.c
 * @brief   User LED LD2 (see led_control.h).
 */
#include "led_control.h"
#include "board.h"
#include "gpio.h"

static led_mode_t s_mode = LED_MODE_OFF;

void led_control_set_mode(led_mode_t mode)
{
    s_mode = mode;
    if (mode == LED_MODE_OFF)
    {
        gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, false);
    }
    else if (mode == LED_MODE_ON)
    {
        gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, true);
    }
    else
    {
        /* LED_MODE_BLINK: led_control_blink_tick() toggles it. */
    }
}

void led_control_toggle(void)
{
    led_control_set_mode(led_control_is_on() ? LED_MODE_OFF : LED_MODE_ON);
}

led_mode_t led_control_get_mode(void)
{
    return s_mode;
}

const char *led_control_mode_name(void)
{
    if (s_mode == LED_MODE_OFF) { return "off"; }
    if (s_mode == LED_MODE_ON)  { return "on"; }
    return "blink 1 Hz (TIM6)";
}

bool led_control_is_on(void)
{
    /* ODR holds the level we are driving. */
    return (BOARD_LED_PORT->ODR & (1UL << BOARD_LED_PIN)) != 0U;
}

void led_control_blink_tick(void)
{
    if (s_mode == LED_MODE_BLINK)
    {
        gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
    }
}
