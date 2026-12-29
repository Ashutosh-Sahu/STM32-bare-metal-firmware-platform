/**
 * @file    tim6.h
 * @brief   TIM6 basic timer: a periodic interrupt every N milliseconds.
 *
 * TIM6 is a 16-bit up-counter with a 16-bit prescaler (RM0360, "Basic
 * timer TIM6"). Timer clock = 48 MHz.
 *
 *   PSC = 47999  ->  counter ticks at 48 MHz / (47999 + 1) = 1 kHz (1 ms)
 *   ARR = N - 1  ->  counter overflows every N ticks = every N ms
 *
 * Each overflow (update event) raises TIM6_IRQn. The handler clears the
 * flag and calls a short callback. Used here to blink LED LD2.
 */
#ifndef TIM6_H
#define TIM6_H

#include <stdint.h>
#include "fw_status.h"

typedef void (*tim6_callback_t)(void);

/**
 * @brief  Start TIM6 with an interrupt every @p period_ms (1..65535 ms).
 * @param  callback  Called from the interrupt; keep it short.
 * @param  priority  NVIC priority 0 (most urgent) .. 3.
 */
fw_status_t tim6_start_periodic(uint32_t period_ms, tim6_callback_t callback, uint8_t priority);

/** @brief  Number of TIM6 interrupts since start. */
uint32_t tim6_get_count(void);

#endif /* TIM6_H */
