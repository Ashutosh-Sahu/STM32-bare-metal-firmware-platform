/**
 * @file    test_fmt.c
 * @brief   Host tests: integer-to-text formatting.
 */
#include <stdint.h>
#include <string.h>
#include "test_framework.h"
#include "fmt.h"

void run_fmt_tests(void);

static void test_dec_values(void)
{
    char b[16];
    TEST_ASSERT_EQ_U32(1U, fmt_u32_dec(b, sizeof(b), 0U));
    TEST_ASSERT(strcmp(b, "0") == 0);
    TEST_ASSERT_EQ_U32(2U, fmt_u32_dec(b, sizeof(b), 10U));
    TEST_ASSERT(strcmp(b, "10") == 0);
    TEST_ASSERT_EQ_U32(8U, fmt_u32_dec(b, sizeof(b), 48000000U));
    TEST_ASSERT(strcmp(b, "48000000") == 0);
    TEST_ASSERT_EQ_U32(10U, fmt_u32_dec(b, sizeof(b), 4294967295U));
    TEST_ASSERT(strcmp(b, "4294967295") == 0);
}

static void test_dec_buffer_limits(void)
{
    char b[4];
    TEST_ASSERT_EQ_U32(3U, fmt_u32_dec(b, 4U, 999U));     /* exactly fits */
    TEST_ASSERT(strcmp(b, "999") == 0);
    TEST_ASSERT_EQ_U32(0U, fmt_u32_dec(b, 4U, 1000U));    /* needs 5 bytes */
    TEST_ASSERT_EQ_U32(0U, (uint32_t)b[0]);               /* left empty */
    TEST_ASSERT_EQ_U32(0U, fmt_u32_dec(b, 0U, 1U));
    TEST_ASSERT_EQ_U32(0U, fmt_u32_dec(0, 4U, 1U));
}

static void test_hex(void)
{
    char b[11];
    TEST_ASSERT_EQ_U32(10U, fmt_u32_hex(b, sizeof(b), 0x2AU));
    TEST_ASSERT(strcmp(b, "0x0000002A") == 0);
    TEST_ASSERT_EQ_U32(10U, fmt_u32_hex(b, sizeof(b), 0xDEADBEEFU));
    TEST_ASSERT(strcmp(b, "0xDEADBEEF") == 0);
    TEST_ASSERT_EQ_U32(0U, fmt_u32_hex(b, 10U, 1U));      /* no room for NUL */
    TEST_ASSERT_EQ_U32(0U, (uint32_t)b[0]);
}

static void test_dec_pad(void)
{
    char b[8];
    TEST_ASSERT_EQ_U32(2U, fmt_u32_dec_pad(b, sizeof(b), 7U, 2U));
    TEST_ASSERT(strcmp(b, "07") == 0);
    TEST_ASSERT_EQ_U32(3U, fmt_u32_dec_pad(b, sizeof(b), 5U, 3U));
    TEST_ASSERT(strcmp(b, "005") == 0);
    TEST_ASSERT_EQ_U32(3U, fmt_u32_dec_pad(b, sizeof(b), 123U, 2U));   /* wider than width */
    TEST_ASSERT(strcmp(b, "123") == 0);
    TEST_ASSERT_EQ_U32(1U, fmt_u32_dec_pad(b, sizeof(b), 0U, 0U));
    TEST_ASSERT(strcmp(b, "0") == 0);
    TEST_ASSERT_EQ_U32(0U, fmt_u32_dec_pad(b, 3U, 1U, 3U));            /* needs 4 bytes */
    TEST_ASSERT_EQ_U32(0U, (uint32_t)b[0]);
}

void run_fmt_tests(void)
{
    printf("fmt\n");
    RUN_TEST(test_dec_values);
    RUN_TEST(test_dec_buffer_limits);
    RUN_TEST(test_hex);
    RUN_TEST(test_dec_pad);
}
