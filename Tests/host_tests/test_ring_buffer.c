/**
 * @file    test_ring_buffer.c
 * @brief   Host tests: SPSC byte ring buffer.
 */
#include <stdint.h>
#include "test_framework.h"
#include "ring_buffer.h"

void run_ring_buffer_tests(void);

static void test_init_rejects_bad_args(void)
{
    ring_buffer_t rb;
    uint8_t mem[16];
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, rb_init(0, mem, 16U));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, rb_init(&rb, 0, 16U));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, rb_init(&rb, mem, 0U));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, rb_init(&rb, mem, 1U));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, rb_init(&rb, mem, 12U));   /* not power of 2 */
    TEST_ASSERT_EQ_U32(FW_OK, rb_init(&rb, mem, 16U));
}

static void test_empty_after_init(void)
{
    ring_buffer_t rb;
    uint8_t mem[8];
    uint8_t b = 0xAAU;
    (void)rb_init(&rb, mem, 8U);
    TEST_ASSERT(rb_is_empty(&rb));
    TEST_ASSERT(!rb_is_full(&rb));
    TEST_ASSERT_EQ_U32(0U, rb_count(&rb));
    TEST_ASSERT_EQ_U32(8U, rb_free(&rb));
    TEST_ASSERT(!rb_pop(&rb, &b));
    TEST_ASSERT_EQ_U32(0xAAU, b);                               /* untouched */
}

static void test_fifo_order(void)
{
    ring_buffer_t rb;
    uint8_t mem[8];
    uint8_t b;
    (void)rb_init(&rb, mem, 8U);
    for (uint8_t i = 1U; i <= 5U; i++) { TEST_ASSERT(rb_push(&rb, i)); }
    TEST_ASSERT_EQ_U32(5U, rb_count(&rb));
    for (uint8_t i = 1U; i <= 5U; i++)
    {
        TEST_ASSERT(rb_pop(&rb, &b));
        TEST_ASSERT_EQ_U32(i, b);
    }
    TEST_ASSERT(rb_is_empty(&rb));
}

static void test_full_uses_every_slot(void)
{
    ring_buffer_t rb;
    uint8_t mem[4];
    (void)rb_init(&rb, mem, 4U);
    for (uint8_t i = 0U; i < 4U; i++) { TEST_ASSERT(rb_push(&rb, i)); }
    TEST_ASSERT(rb_is_full(&rb));
    TEST_ASSERT_EQ_U32(4U, rb_count(&rb));
    TEST_ASSERT_EQ_U32(0U, rb_free(&rb));
}

static void test_overflow_drops_new_data_and_counts(void)
{
    ring_buffer_t rb;
    uint8_t mem[4];
    uint8_t b;
    (void)rb_init(&rb, mem, 4U);
    for (uint8_t i = 0U; i < 4U; i++) { (void)rb_push(&rb, (uint8_t)(10U + i)); }

    TEST_ASSERT(!rb_push(&rb, 99U));
    TEST_ASSERT(!rb_push(&rb, 98U));
    TEST_ASSERT_EQ_U32(2U, rb_overflow_count(&rb));

    /* Old data is intact; dropped bytes never appear. */
    for (uint8_t i = 0U; i < 4U; i++)
    {
        TEST_ASSERT(rb_pop(&rb, &b));
        TEST_ASSERT_EQ_U32(10U + i, b);
    }
    TEST_ASSERT(!rb_pop(&rb, &b));
}

static void test_index_wraps_around_storage(void)
{
    ring_buffer_t rb;
    uint8_t mem[4];
    uint8_t b;
    (void)rb_init(&rb, mem, 4U);
    /* Push/pop 3 at a time for many rounds: data crosses the array end. */
    for (uint32_t round = 0U; round < 50U; round++)
    {
        for (uint8_t i = 0U; i < 3U; i++) { TEST_ASSERT(rb_push(&rb, (uint8_t)(round * 3U + i))); }
        for (uint8_t i = 0U; i < 3U; i++)
        {
            TEST_ASSERT(rb_pop(&rb, &b));
            TEST_ASSERT_EQ_U32((uint8_t)(round * 3U + i), b);
        }
    }
    TEST_ASSERT_EQ_U32(0U, rb_overflow_count(&rb));
}

static void test_counter_wrap_at_2_pow_32(void)
{
    ring_buffer_t rb;
    uint8_t mem[8];
    uint8_t b;
    (void)rb_init(&rb, mem, 8U);
    /* Start just below the 32-bit counter wrap (as after ~4 GB of traffic). */
    rb.head = 0xFFFFFFFEU;
    rb.tail = 0xFFFFFFFEU;
    TEST_ASSERT(rb_is_empty(&rb));
    for (uint8_t i = 0U; i < 8U; i++) { TEST_ASSERT(rb_push(&rb, i)); }   /* head wraps */
    TEST_ASSERT(rb_is_full(&rb));
    TEST_ASSERT_EQ_U32(8U, rb_count(&rb));
    TEST_ASSERT(!rb_push(&rb, 0xFFU));
    for (uint8_t i = 0U; i < 8U; i++)
    {
        TEST_ASSERT(rb_pop(&rb, &b));
        TEST_ASSERT_EQ_U32(i, b);
    }
    TEST_ASSERT(rb_is_empty(&rb));
}

static void test_peak_and_reset(void)
{
    ring_buffer_t rb;
    uint8_t mem[8];
    uint8_t b;
    (void)rb_init(&rb, mem, 8U);
    for (uint8_t i = 0U; i < 6U; i++) { (void)rb_push(&rb, i); }
    for (uint8_t i = 0U; i < 6U; i++) { (void)rb_pop(&rb, &b); }
    (void)rb_push(&rb, 1U);
    TEST_ASSERT_EQ_U32(6U, rb_peak(&rb));

    rb_reset(&rb);
    TEST_ASSERT(rb_is_empty(&rb));
    TEST_ASSERT_EQ_U32(0U, rb_peak(&rb));
    TEST_ASSERT_EQ_U32(0U, rb_overflow_count(&rb));
}

/* Randomised interleaving against a trivially-correct model (array + count).
 * Deterministic PRNG so failures are reproducible. */
static void test_random_against_model(void)
{
    ring_buffer_t rb;
    uint8_t mem[16];
    uint8_t model[16];
    uint32_t m_head = 0U, m_count = 0U, m_overflow = 0U;
    uint32_t seed = 12345U;
    uint8_t next = 0U;
    uint8_t b;

    (void)rb_init(&rb, mem, 16U);
    for (uint32_t step = 0U; step < 100000U; step++)
    {
        seed = seed * 1103515245U + 12345U;             /* LCG */
        const uint32_t r = (seed >> 16) & 0x7FFFU;
        if ((r % 100U) < 55U)                           /* slightly push-biased */
        {
            const bool ok = rb_push(&rb, next);
            if (m_count < 16U)
            {
                TEST_ASSERT(ok);
                model[(m_head + m_count) % 16U] = next;
                m_count++;
            }
            else
            {
                TEST_ASSERT(!ok);
                m_overflow++;
            }
            next++;
        }
        else
        {
            const bool ok = rb_pop(&rb, &b);
            if (m_count > 0U)
            {
                TEST_ASSERT(ok);
                TEST_ASSERT_EQ_U32(model[m_head], b);
                m_head = (m_head + 1U) % 16U;
                m_count--;
            }
            else
            {
                TEST_ASSERT(!ok);
            }
        }
        TEST_ASSERT_EQ_U32(m_count, rb_count(&rb));
    }
    TEST_ASSERT_EQ_U32(m_overflow, rb_overflow_count(&rb));
    TEST_ASSERT(m_overflow > 0U);                       /* full case was exercised */
}

void run_ring_buffer_tests(void)
{
    printf("ring_buffer\n");
    RUN_TEST(test_init_rejects_bad_args);
    RUN_TEST(test_empty_after_init);
    RUN_TEST(test_fifo_order);
    RUN_TEST(test_full_uses_every_slot);
    RUN_TEST(test_overflow_drops_new_data_and_counts);
    RUN_TEST(test_index_wraps_around_storage);
    RUN_TEST(test_counter_wrap_at_2_pow_32);
    RUN_TEST(test_peak_and_reset);
    RUN_TEST(test_random_against_model);
}
