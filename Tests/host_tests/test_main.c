/**
 * @file    test_main.c
 * @brief   Host test runner. Exit code 0 = all tests passed.
 */
#include <stdio.h>
#include "test_framework.h"

int g_tests_run      = 0;
int g_tests_failed   = 0;
int g_current_failed = 0;

void run_time_utils_tests(void);
void run_debounce_tests(void);
void run_soft_timer_tests(void);
void run_timer_calc_tests(void);
void run_uart_baud_tests(void);
void run_fmt_tests(void);
void run_ring_buffer_tests(void);
void run_cli_tests(void);
void run_adc_conv_tests(void);
void run_scheduler_tests(void);

int main(void)
{
    run_time_utils_tests();
    run_debounce_tests();
    run_soft_timer_tests();
    run_timer_calc_tests();
    run_uart_baud_tests();
    run_fmt_tests();
    run_ring_buffer_tests();
    run_cli_tests();
    run_adc_conv_tests();
    run_scheduler_tests();

    printf("\n%d tests, %d passed, %d failed\n",
           g_tests_run, g_tests_run - g_tests_failed, g_tests_failed);
    return (g_tests_failed == 0) ? 0 : 1;
}
