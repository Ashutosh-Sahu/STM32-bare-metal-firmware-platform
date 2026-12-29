/**
 * @file    led_control.h
 * @brief   User LED LD2 (PA5): off, on, or blinking at 1 Hz.
 *
 * Blinking is timed by the TIM6 interrupt every 500 ms. The interrupt only
 * sets a flag; the led task sees it and calls led_control_blink_tick().
 */
#ifndef LED_CONTROL_H
#define LED_CONTROL_H

#include <stdbool.h>

typedef enum
{
    LED_MODE_OFF = 0,
    LED_MODE_ON,
    LED_MODE_BLINK
} led_mode_t;

/** @brief  Select a mode. OFF and ON change the pin at once. */
void led_control_set_mode(led_mode_t mode);

/** @brief  Invert the LED and stay in that state (stops blinking). */
void led_control_toggle(void);

led_mode_t  led_control_get_mode(void);
const char *led_control_mode_name(void);
bool        led_control_is_on(void);

/** @brief  Called every 500 ms (from the led task): toggles LD2 in blink mode. */
void led_control_blink_tick(void);

#endif /* LED_CONTROL_H */
