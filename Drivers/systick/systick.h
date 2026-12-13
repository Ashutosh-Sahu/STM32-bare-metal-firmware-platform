/**
 * @file    systick.h
 * @brief   Cortex-M0 SysTick driver: 1 ms interrupt-driven system timebase.
 *
 * SysTick is a 24-bit down-counter in the Arm core (Armv6-M ARM, B3.3).
 * The handler only increments a counter; all timing decisions are made in
 * the main loop using the wrap-safe helpers in time_utils.h.
 */
#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>
#include "fw_status.h"

#define SYSTICK_RELOAD_MAX      0x00FFFFFFUL    /* 24-bit counter */

/**
 * @brief  Start SysTick from the core clock with a periodic interrupt.
 * @param  core_clock_hz  HCLK in Hz (use SystemCoreClock).
 * @param  tick_hz        Interrupt rate; 1000 gives a 1 ms tick.
 * @return FW_ERR_PARAM if the reload value does not fit in 24 bits or is 0.
 */
fw_status_t systick_init(uint32_t core_clock_hz, uint32_t tick_hz);

/** @brief  Milliseconds since systick_init(). Wraps after ~49.7 days. */
uint32_t systick_get_ms(void);

/**
 * @brief  Microseconds since systick_init() (ms counter + current-ms
 *         progress read from SysTick->VAL). Wraps after ~71.6 minutes,
 *         which is fine for measuring short durations by subtraction.
 *         Thread mode only: inside an ISR that blocks SysTick the ms part
 *         can lag by one tick.
 */
uint32_t systick_get_us(void);

#endif /* SYSTICK_H */
