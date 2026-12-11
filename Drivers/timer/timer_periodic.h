/**
 * @file    timer_periodic.h
 * @brief   Periodic interrupt driver on basic timer TIM6 (STM32F030x8).
 *
 * TIM6 is a 16-bit up-counter with a 16-bit prescaler and no I/O pins
 * (RM0360, "Basic timer TIM6"). Each counter overflow (update event)
 * raises TIM6_IRQn. The ISR clears the flag, counts the event and calls
 * an optional short callback; real work belongs in the main loop.
 *
 * Period range at 48 MHz: about 1 us up to about 89 s.
 */
#ifndef TIMER_PERIODIC_H
#define TIMER_PERIODIC_H

#include <stdint.h>
#include "fw_status.h"

/** ISR-context callback, invoked once per period. Keep it tiny. */
typedef void (*timer_periodic_callback_t)(void);

/**
 * @brief  Configure TIM6 for an update interrupt every @p period_us.
 *         The timer is left stopped; call timer_periodic_start().
 * @param  callback       May be NULL (events are still counted).
 * @param  nvic_priority  0 (most urgent) .. 3.
 */
fw_status_t timer_periodic_init(uint32_t period_us, timer_periodic_callback_t callback,
                                uint8_t nvic_priority);

/** @brief  Change the period (applied at the next update event). */
fw_status_t timer_periodic_set_period(uint32_t period_us);

/** @brief  Period actually configured (PSC/ARR rounding), in us. */
uint32_t timer_periodic_get_period_us(void);

/** @brief  Reset the counter and start counting. */
void timer_periodic_start(void);

/** @brief  Stop counting (configuration is kept). */
void timer_periodic_stop(void);

/** @brief  Update events since init (written only by the ISR). */
uint32_t timer_periodic_get_count(void);

#endif /* TIMER_PERIODIC_H */
