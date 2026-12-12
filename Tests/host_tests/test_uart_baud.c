/**
 * @file    test_uart_baud.c
 * @brief   Host tests: USART BRR calculation (16x oversampling).
 */
#include <stdint.h>
#include "test_framework.h"
#include "uart_baud.h"

#define F_48MHZ 48000000UL

void run_uart_baud_tests(void);

static void test_115200_at_48mhz(void)
{
    uart_baud_result_t r;
    TEST_ASSERT_EQ_U32(FW_OK, uart_baud_calc(F_48MHZ, 115200U, &r));
    TEST_ASSERT_EQ_U32(417U, r.brr);                 /* 416.67 rounded */
    TEST_ASSERT_EQ_U32(115108U, r.actual_baud);
    TEST_ASSERT(r.error_ppm < 1000U);                /* < 0.1 % */
}

static void test_exact_rates(void)
{
    uart_baud_result_t r;
    TEST_ASSERT_EQ_U32(FW_OK, uart_baud_calc(F_48MHZ, 9600U, &r));
    TEST_ASSERT_EQ_U32(5000U, r.brr);
    TEST_ASSERT_EQ_U32(0U, r.error_ppm);
    TEST_ASSERT_EQ_U32(FW_OK, uart_baud_calc(F_48MHZ, 3000000U, &r));   /* BRR = 16 limit */
    TEST_ASSERT_EQ_U32(16U, r.brr);
}

static void test_rounds_to_nearest(void)
{
    uart_baud_result_t r;
    /* 48 MHz / 57600 = 833.33 -> 833 (truncation and rounding agree);
     * 48 MHz / 38400 = 1250 exactly; 8 MHz / 115200 = 69.44 -> 69. */
    TEST_ASSERT_EQ_U32(FW_OK, uart_baud_calc(F_48MHZ, 57600U, &r));
    TEST_ASSERT_EQ_U32(833U, r.brr);
    TEST_ASSERT_EQ_U32(FW_OK, uart_baud_calc(8000000UL, 115200U, &r));
    TEST_ASSERT_EQ_U32(69U, r.brr);
    /* 8 MHz / 230400 = 34.72 -> must round UP to 35 (truncation gives 34). */
    TEST_ASSERT_EQ_U32(FW_OK, uart_baud_calc(8000000UL, 230400U, &r));
    TEST_ASSERT_EQ_U32(35U, r.brr);
}

static void test_rejects_bad_settings(void)
{
    uart_baud_result_t r;
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, uart_baud_calc(F_48MHZ, 4000000U, &r)); /* BRR 12 < 16 */
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, uart_baud_calc(F_48MHZ, 300U, &r));     /* BRR > 65535 */
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, uart_baud_calc(8000000UL, 460800U, &r));/* 2.1 % error */
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, uart_baud_calc(F_48MHZ, 0U, &r));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, uart_baud_calc(0U, 9600U, &r));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, uart_baud_calc(F_48MHZ, 9600U, 0));
}

void run_uart_baud_tests(void)
{
    printf("uart_baud\n");
    RUN_TEST(test_115200_at_48mhz);
    RUN_TEST(test_exact_rates);
    RUN_TEST(test_rounds_to_nearest);
    RUN_TEST(test_rejects_bad_settings);
}
