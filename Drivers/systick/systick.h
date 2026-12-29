/**
 * @file    systick.h
 * @brief   SysTick driver: a 1 ms "system tick" interrupt.
 *
 * SysTick is a 24-bit down-counter inside the Cortex-M0 core. It counts
 * from LOAD down to 0 at the CPU clock and then raises an interrupt.
 * With LOAD = 48000 - 1 at 48 MHz that happens every 1 ms.
 */
#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>
#include "fw_status.h"

/**
 * @brief  Start SysTick with a 1 ms interrupt.
 * @param  cpu_clock_hz  CPU clock in Hz (SystemCoreClock).
 */
fw_status_t systick_init(uint32_t cpu_clock_hz);

/**
 * @brief  Milliseconds since systick_init(). The 32-bit counter wraps
 *         after about 49.7 days; compare times with (now - start), which
 *         stays correct across the wrap because the maths is unsigned.
 */
uint32_t systick_get_ms(void);

#endif /* SYSTICK_H */
