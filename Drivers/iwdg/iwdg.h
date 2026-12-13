/**
 * @file    iwdg.h
 * @brief   Independent watchdog (IWDG) driver for STM32F030x8.
 *
 * The IWDG is a 12-bit down-counter clocked by the internal LSI RC
 * oscillator (~40 kHz nominal; the datasheet allows roughly 30..50 kHz, so
 * every timeout below is approximate). If software does not reload it in
 * time, it resets the MCU; RCC_CSR.IWDGRSTF then reports the cause.
 * Once started it cannot be stopped except by a reset (RM0360, "IWDG").
 *
 * Configuration: prescaler /64 -> ~625 Hz, reload 1250 -> ~2.0 s nominal
 * (about 1.6 s .. 2.7 s over the LSI tolerance).
 * During a debugger halt the IWDG is frozen (DBGMCU APB1_FZ) so single-
 * stepping does not trigger resets.
 */
#ifndef IWDG_H
#define IWDG_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define IWDG_TIMEOUT_NOMINAL_MS     2000U

/** @brief  Start the watchdog (~2 s timeout). Irreversible until reset. */
fw_status_t iwdg_start(void);

/** @brief  Reload the counter ("kick" / "feed" the watchdog). */
void iwdg_refresh(void);

/** @brief  True once iwdg_start() succeeded. */
bool iwdg_is_running(void);

#endif /* IWDG_H */
