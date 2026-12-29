/**
 * @file    button.h
 * @brief   User button B1 (PC13): interrupt + debounce.
 *
 *  - The EXTI interrupt fires on both edges of PC13. The handler only
 *    counts the edge and sets a flag (no delays inside an interrupt).
 *  - button_process(), called by a scheduler task, reads the pin and
 *    feeds the debouncer. A press is accepted only after the pin has
 *    been stable for 30 ms, so contact bounce is not counted.
 *
 * Comparing presses with raw edges shows how much the button bounced.
 */
#ifndef BUTTON_H
#define BUTTON_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define BUTTON_DEBOUNCE_MS      30U

/** @brief  Configure PC13 as input and enable its EXTI interrupt. */
fw_status_t button_init(uint32_t now_ms);

/** @brief  Run the debouncer. @return true once for every new press. */
bool button_process(uint32_t now_ms);

/** @brief  Debounced presses since start. */
uint32_t button_get_press_count(void);

/** @brief  Raw edges seen by the interrupt (includes bounce). */
uint32_t button_get_edge_count(void);

#endif /* BUTTON_H */
