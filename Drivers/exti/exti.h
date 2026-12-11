/**
 * @file    exti.h
 * @brief   Register-level EXTI (external interrupt) driver for GPIO lines 0..15.
 *
 * Signal path (RM0360): GPIO pin -> SYSCFG_EXTICRx port select -> EXTI line
 * edge detector (RTSR/FTSR) -> mask (IMR) -> pending (PR) -> NVIC.
 * On STM32F030 the 16 GPIO lines share three NVIC vectors:
 *   EXTI0_1_IRQn (lines 0-1), EXTI2_3_IRQn (2-3), EXTI4_15_IRQn (4-15).
 *
 * Callbacks run in interrupt context: keep them to setting flags/counters.
 */
#ifndef EXTI_H
#define EXTI_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32f0xx.h"
#include "fw_status.h"

#define EXTI_GPIO_LINES         16U
#define EXTI_NVIC_PRIO_MAX      3U      /* __NVIC_PRIO_BITS = 2 on STM32F0 */

typedef enum
{
    EXTI_TRIGGER_RISING  = 1U,
    EXTI_TRIGGER_FALLING = 2U,
    EXTI_TRIGGER_BOTH    = 3U
} exti_trigger_t;

/** Called from the ISR with the EXTI line number that fired. */
typedef void (*exti_callback_t)(uint8_t line);

/**
 * @brief  Route a GPIO pin to its EXTI line, select edges, register a
 *         callback, clear stale pending state, unmask and enable the NVIC IRQ.
 *
 * The pin itself must already be configured as an input (gpio_init).
 * @param  nvic_priority  0 (most urgent) .. 3.
 */
fw_status_t exti_gpio_config(const GPIO_TypeDef *port, uint8_t pin, exti_trigger_t trigger,
                             exti_callback_t callback, uint8_t nvic_priority);

/** @brief  Unmask a line (IMR bit = 1): its edges raise interrupts. */
void exti_enable(uint8_t line);

/** @brief  Mask a line (IMR bit = 0): edges are still latched in PR. */
void exti_disable(uint8_t line);

/** @brief  Clear a line's pending flag (PR is write-1-to-clear). */
void exti_clear_pending(uint8_t line);

/** @brief  True if the line has a latched edge. */
bool exti_is_pending(uint8_t line);

#endif /* EXTI_H */
