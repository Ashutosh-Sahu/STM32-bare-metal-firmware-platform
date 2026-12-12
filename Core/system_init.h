/**
 * @file    system_init.h
 * @brief   Board bring-up sequence run once at the start of main().
 */
#ifndef SYSTEM_INIT_H
#define SYSTEM_INIT_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

/**
 * @brief  Configure clocks (48 MHz) and on-board GPIO.
 * @return FW_OK if every step succeeded. If the clock setup fails the
 *         system keeps running from HSI 8 MHz; see system_clock_ok().
 */
fw_status_t system_init(void);

/** @brief  True when SYSCLK was confirmed to be 48 MHz from the PLL. */
bool system_clock_ok(void);

/** @brief  Reset-cause flags (RCC_CSR bits) captured at the start of system_init(). */
uint32_t system_reset_flags(void);

#endif /* SYSTEM_INIT_H */
