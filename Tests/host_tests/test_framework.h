/**
 * @file    test_framework.h
 * @brief   Minimal single-header unit-test framework for host (PC) tests.
 *
 * Deliberately tiny (no external dependency). Each test is a void function;
 * assertions record the file/line of the first failure and return early.
 */
#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>

extern int g_tests_run;
extern int g_tests_failed;
extern int g_current_failed;

#define TEST_FAIL_MSG(msg)                                                    \
    do {                                                                      \
        printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg));            \
        g_current_failed = 1;                                                 \
        return;                                                               \
    } while (0)

#define TEST_ASSERT(cond)                                                     \
    do { if (!(cond)) { TEST_FAIL_MSG("assert(" #cond ")"); } } while (0)

#define TEST_ASSERT_EQ_U32(expected, actual)                                  \
    do {                                                                      \
        unsigned long e_ = (unsigned long)(expected);                         \
        unsigned long a_ = (unsigned long)(actual);                           \
        if (e_ != a_) {                                                       \
            printf("    FAIL %s:%d: %s == %lu, expected %lu\n",               \
                   __FILE__, __LINE__, #actual, a_, e_);                      \
            g_current_failed = 1;                                             \
            return;                                                           \
        }                                                                     \
    } while (0)

#define RUN_TEST(fn)                                                          \
    do {                                                                      \
        g_current_failed = 0;                                                 \
        g_tests_run++;                                                        \
        fn();                                                                 \
        if (g_current_failed) { g_tests_failed++; printf("  [FAIL] %s\n", #fn); } \
        else                  { printf("  [ OK ] %s\n", #fn); }               \
    } while (0)

#endif /* TEST_FRAMEWORK_H */
