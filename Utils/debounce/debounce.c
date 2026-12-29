/**
 * @file    debounce.c
 * @brief   Time-based switch debouncer implementation (see debounce.h).
 */
#include "debounce.h"

void debounce_init(debounce_t *db, bool initial_active, uint32_t stable_ms, uint32_t now_ms)
{
    if (db == 0)
    {
        return;
    }
    db->stable_ms          = stable_ms;
    db->candidate_since_ms = now_ms;
    db->stable_active      = initial_active;
    db->candidate_active   = initial_active;
}

debounce_event_t debounce_update(debounce_t *db, bool raw_active, uint32_t now_ms)
{
    if (db == 0)
    {
        return DEBOUNCE_EVT_NONE;
    }

    if (raw_active != db->candidate_active)
    {
        /* Level changed (or bounced): restart the stability timer. */
        db->candidate_active   = raw_active;
        db->candidate_since_ms = now_ms;
        return DEBOUNCE_EVT_NONE;
    }

    /* (now - since) is unsigned, so it stays correct when the ms counter wraps. */
    if ((db->candidate_active != db->stable_active) &&
        ((now_ms - db->candidate_since_ms) >= db->stable_ms))
    {
        db->stable_active = db->candidate_active;
        return db->stable_active ? DEBOUNCE_EVT_PRESSED : DEBOUNCE_EVT_RELEASED;
    }

    return DEBOUNCE_EVT_NONE;
}

bool debounce_is_settling(const debounce_t *db)
{
    return (db != 0) && (db->candidate_active != db->stable_active);
}

bool debounce_is_active(const debounce_t *db)
{
    return (db != 0) && db->stable_active;
}
