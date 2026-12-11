/**
 * @file    debounce.h
 * @brief   Time-based switch debouncer (pure logic, no hardware access).
 *
 * A new level is accepted only after the raw input has held that level
 * continuously for `stable_ms`. Any bounce restarts the timer. The caller
 * provides the raw level and the current time, so the module can be unit
 * tested on a PC with simulated timestamps.
 */
#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    DEBOUNCE_EVT_NONE = 0,
    DEBOUNCE_EVT_PRESSED,       /**< Debounced level changed to active.   */
    DEBOUNCE_EVT_RELEASED       /**< Debounced level changed to inactive. */
} debounce_event_t;

typedef struct
{
    uint32_t stable_ms;           /**< Required stable time.                  */
    uint32_t candidate_since_ms;  /**< When the raw level last changed.       */
    bool     stable_active;       /**< Debounced (accepted) level.            */
    bool     candidate_active;    /**< Most recent raw level seen.            */
} debounce_t;

/**
 * @brief  Start the debouncer in a known level.
 * @param  initial_active  Current raw level (true = pressed).
 */
void debounce_init(debounce_t *db, bool initial_active, uint32_t stable_ms, uint32_t now_ms);

/**
 * @brief  Feed one raw sample.
 * @return PRESSED / RELEASED exactly once per accepted change, else NONE.
 */
debounce_event_t debounce_update(debounce_t *db, bool raw_active, uint32_t now_ms);

/** @brief  True while a raw change is waiting to be accepted or rejected. */
bool debounce_is_settling(const debounce_t *db);

/** @brief  Current debounced level (true = pressed). */
bool debounce_is_active(const debounce_t *db);

#endif /* DEBOUNCE_H */
