/**
 * @file    test_debounce.c
 * @brief   Host tests: time-based button debouncer.
 */
#include <stdint.h>
#include "test_framework.h"
#include "debounce.h"

#define STABLE_MS 30U

void run_debounce_tests(void);

static void test_init_state(void)
{
    debounce_t db;
    debounce_init(&db, false, STABLE_MS, 0U);
    TEST_ASSERT(!debounce_is_active(&db));
    TEST_ASSERT(!debounce_is_settling(&db));

    debounce_init(&db, true, STABLE_MS, 0U);
    TEST_ASSERT(debounce_is_active(&db));
}

static void test_clean_press_accepted_after_stable_time(void)
{
    debounce_t db;
    debounce_init(&db, false, STABLE_MS, 1000U);

    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, true, 1000U));
    TEST_ASSERT(debounce_is_settling(&db));
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, true, 1029U));
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_PRESSED, debounce_update(&db, true, 1030U));
    TEST_ASSERT(debounce_is_active(&db));
    TEST_ASSERT(!debounce_is_settling(&db));
}

static void test_event_reported_only_once(void)
{
    debounce_t db;
    debounce_init(&db, false, STABLE_MS, 0U);
    (void)debounce_update(&db, true, 0U);
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_PRESSED, debounce_update(&db, true, 40U));
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, true, 50U));
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, true, 500U));
}

static void test_bounce_restarts_timer(void)
{
    debounce_t db;
    debounce_init(&db, false, STABLE_MS, 0U);

    /* Contact bounce: 1,0,1,0,1 within a few ms, then held. */
    (void)debounce_update(&db, true, 0U);
    (void)debounce_update(&db, false, 2U);
    (void)debounce_update(&db, true, 4U);
    (void)debounce_update(&db, false, 6U);
    (void)debounce_update(&db, true, 8U);          /* last change at t = 8 */

    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, true, 30U));   /* 22 ms */
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, true, 37U));   /* 29 ms */
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_PRESSED, debounce_update(&db, true, 38U));/* 30 ms */
}

static void test_short_glitch_rejected(void)
{
    debounce_t db;
    debounce_init(&db, false, STABLE_MS, 0U);

    (void)debounce_update(&db, true, 100U);        /* 10 ms noise spike */
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, false, 110U));
    TEST_ASSERT(!debounce_is_settling(&db));
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, false, 500U));
    TEST_ASSERT(!debounce_is_active(&db));
}

static void test_release_event(void)
{
    debounce_t db;
    debounce_init(&db, true, STABLE_MS, 0U);
    (void)debounce_update(&db, false, 10U);
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_RELEASED, debounce_update(&db, false, 40U));
    TEST_ASSERT(!debounce_is_active(&db));
}

static void test_press_across_tick_wrap(void)
{
    debounce_t db;
    debounce_init(&db, false, STABLE_MS, 0xFFFFFFF0U);
    (void)debounce_update(&db, true, 0xFFFFFFF0U);
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(&db, true, 0x0000000DU));    /* 29 ms */
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_PRESSED, debounce_update(&db, true, 0x0000000EU)); /* 30 ms */
}

static void test_null_pointer_safe(void)
{
    debounce_init(0, true, STABLE_MS, 0U);
    TEST_ASSERT_EQ_U32(DEBOUNCE_EVT_NONE, debounce_update(0, true, 0U));
    TEST_ASSERT(!debounce_is_settling(0));
    TEST_ASSERT(!debounce_is_active(0));
}

void run_debounce_tests(void)
{
    printf("debounce\n");
    RUN_TEST(test_init_state);
    RUN_TEST(test_clean_press_accepted_after_stable_time);
    RUN_TEST(test_event_reported_only_once);
    RUN_TEST(test_bounce_restarts_timer);
    RUN_TEST(test_short_glitch_rejected);
    RUN_TEST(test_release_event);
    RUN_TEST(test_press_across_tick_wrap);
    RUN_TEST(test_null_pointer_safe);
}
