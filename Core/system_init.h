/**
 * @file    system_init.h
 * @brief   Board bring-up run once at the start of main().
 */
#ifndef SYSTEM_INIT_H
#define SYSTEM_INIT_H

#include <stdbool.h>
#include "fw_status.h"

/**
 * @brief  Switch the clock to 48 MHz and configure the LED pin (PA5).
 * @return FW_OK on success. If the clock setup fails the MCU keeps
 *         running from the 8 MHz HSI and an error code is returned.
 */
fw_status_t system_init(void);

/** @brief  True when the system clock was confirmed to be 48 MHz. */
bool system_clock_ok(void);

#endif /* SYSTEM_INIT_H */
