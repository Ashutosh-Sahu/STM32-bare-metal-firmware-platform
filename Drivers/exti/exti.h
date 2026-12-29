/**
 * @file    exti.h
 * @brief   EXTI (external interrupt) driver for GPIO pins.
 *
 * Path of a button edge (RM0360):
 *   GPIO pin -> SYSCFG_EXTICRx (which port) -> EXTI line n edge detector
 *   (RTSR/FTSR) -> mask (IMR) -> pending flag (PR) -> NVIC -> handler.
 *
 * On the STM32F030 the 16 lines share three interrupt vectors:
 *   EXTI0_1_IRQn (lines 0-1), EXTI2_3_IRQn (2-3), EXTI4_15_IRQn (4-15).
 */
#ifndef EXTI_H
#define EXTI_H

#include <stdint.h>
#include "stm32f0xx.h"
#include "fw_status.h"

typedef enum
{
    EXTI_TRIGGER_RISING  = 1U,
    EXTI_TRIGGER_FALLING = 2U,
    EXTI_TRIGGER_BOTH    = 3U
} exti_trigger_t;

/** Called from the interrupt handler. Keep it short (set a flag). */
typedef void (*exti_callback_t)(void);

/**
 * @brief  Connect a GPIO pin to its EXTI line and enable the interrupt.
 *         The pin must already be configured as an input.
 * @param  priority  NVIC priority 0 (most urgent) .. 3.
 */
fw_status_t exti_gpio_config(const GPIO_TypeDef *port, uint8_t pin, exti_trigger_t trigger,
                             exti_callback_t callback, uint8_t priority);

#endif /* EXTI_H */
