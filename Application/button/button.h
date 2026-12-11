/**
 * @file    button.h
 * @brief   User button B1: interrupt-flagged, debounced in the main loop.
 *
 * Design:
 *  - EXTI fires on both edges of PC13. The ISR only counts the raw edge and
 *    sets an "activity" flag (a few instructions, no timing logic).
 *  - button_process(), called from the main loop, samples the pin and feeds
 *    the time-based debouncer whenever there is activity or a change is
 *    still settling. Press counting happens here, in thread context.
 *
 * Comparing button_get_press_count() with button_get_edge_count() shows how
 * much contact bounce the EXTI line saw.
 */
#ifndef BUTTON_H
#define BUTTON_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define BUTTON_DEBOUNCE_MS      30U

typedef enum
{
    BUTTON_EVENT_NONE = 0,
    BUTTON_EVENT_PRESSED,
    BUTTON_EVENT_RELEASED
} button_event_t;

/** @brief  Configure PC13 as input, arm EXTI on both edges. */
fw_status_t button_init(uint32_t now_ms);

/** @brief  Run the debouncer. Call often from the main loop (non-blocking). */
button_event_t button_process(uint32_t now_ms);

/** @brief  Debounced presses since init. */
uint32_t button_get_press_count(void);

/** @brief  Raw EXTI edges since init (includes bounce). */
uint32_t button_get_edge_count(void);

/** @brief  Current debounced state. */
bool button_is_pressed(void);

#endif /* BUTTON_H */
