/**
 * @file    led_control.h
 * @brief   User LED LD2 behaviour: manual on/off or blinking.
 *
 * Modes
 *   LED_MODE_OFF / LED_MODE_ON : static level (CLI 'led on|off|toggle', B1)
 *   LED_MODE_BLINK             : 1 Hz, timed by the TIM6 periodic interrupt
 *   LED_MODE_BLINK_FAST        : 4 Hz, timed by a SysTick soft timer
 *   LED_MODE_PWM_MIRROR        : brightness follows the PWM duty (the pin
 *                                is written by pwm_control's ISR callback)
 */
#ifndef LED_CONTROL_H
#define LED_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    LED_MODE_OFF = 0,
    LED_MODE_ON,
    LED_MODE_BLINK,
    LED_MODE_BLINK_FAST,
    LED_MODE_PWM_MIRROR         /**< pin driven by the TIM3 PWM interrupts */
} led_mode_t;

/** @brief  Configure nothing in hardware (system_init owns the pin); start OFF. */
void led_control_init(void);

/** @brief  Select a mode; static modes set the pin immediately. */
void led_control_set_mode(led_mode_t mode, uint32_t now_ms);

/** @brief  Invert the LED and switch to the matching static mode. */
void led_control_toggle(uint32_t now_ms);

/** @brief  Current mode. */
led_mode_t led_control_get_mode(void);

/** @brief  Current pin level (true = lit). */
bool led_control_is_on(void);

/** @brief  Human-readable mode name. */
const char *led_control_mode_name(led_mode_t mode);

/**
 * @brief  Run from the main loop.
 * @param  tim6_event  true if the TIM6 period elapsed since the last call.
 */
void led_control_service(uint32_t now_ms, bool tim6_event);

#endif /* LED_CONTROL_H */
