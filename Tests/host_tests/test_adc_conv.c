/**
 * @file    test_adc_conv.c
 * @brief   Host tests: VDDA, millivolt and temperature conversions.
 *
 * Reference values: VREFINT typ 1.23 V -> 1.23/3.3*4095 = 1526 counts at
 * 3.3 V; temperature sensor V30 typ 1.43 V -> 1775 counts at 3.3 V.
 */
#include <stdint.h>
#include "test_framework.h"
#include "adc_conv.h"

#define VREF_CAL 1526U
#define TS_CAL1  1775U

void run_adc_conv_tests(void);

static void test_vdda_at_calibration_point(void)
{
    uint32_t mv = 0U;
    TEST_ASSERT_EQ_U32(FW_OK, adc_conv_vdda_mv(VREF_CAL, VREF_CAL, &mv));
    TEST_ASSERT_EQ_U32(3300U, mv);
}

static void test_vdda_tracks_supply(void)
{
    uint32_t mv = 0U;
    /* At VDDA = 3.0 V the same 1.23 V reads 1526 * 3.3 / 3.0 = 1679 counts. */
    TEST_ASSERT_EQ_U32(FW_OK, adc_conv_vdda_mv(VREF_CAL, 1679U, &mv));
    TEST_ASSERT(mv >= 2998U && mv <= 3001U);
    /* At 3.6 V: 1526 * 3.3 / 3.6 = 1399 counts. */
    TEST_ASSERT_EQ_U32(FW_OK, adc_conv_vdda_mv(VREF_CAL, 1399U, &mv));
    TEST_ASSERT(mv >= 3598U && mv <= 3602U);
}

static void test_vdda_rejects_broken_readings(void)
{
    uint32_t mv = 1234U;
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, adc_conv_vdda_mv(VREF_CAL, 0U, &mv));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, adc_conv_vdda_mv(0U, 1500U, &mv));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, adc_conv_vdda_mv(VREF_CAL, 4095U, &mv));   /* 1.23 V */
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, adc_conv_vdda_mv(VREF_CAL, 500U, &mv));    /* 10 V */
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, adc_conv_vdda_mv(VREF_CAL, 1500U, 0));
    TEST_ASSERT_EQ_U32(1234U, mv);
}

static void test_raw_to_mv(void)
{
    TEST_ASSERT_EQ_U32(0U, adc_conv_raw_to_mv(0U, 3300U));
    TEST_ASSERT_EQ_U32(3300U, adc_conv_raw_to_mv(4095U, 3300U));
    TEST_ASSERT_EQ_U32(1650U, adc_conv_raw_to_mv(2048U, 3300U));   /* 1650.4 */
}

static void test_temp_at_calibration_point(void)
{
    int32_t t = 0;
    TEST_ASSERT_EQ_U32(FW_OK, adc_conv_temp_centi_c(TS_CAL1, TS_CAL1, VREF_CAL, VREF_CAL, &t));
    TEST_ASSERT_EQ_U32(3000U, (uint32_t)t);
}

static void test_temp_slope(void)
{
    int32_t t = 0;
    /* +10 C -> sensor voltage 43 mV lower -> 53.36 counts lower at 3.3 V. */
    TEST_ASSERT_EQ_U32(FW_OK, adc_conv_temp_centi_c(TS_CAL1, (uint16_t)(TS_CAL1 - 53U), VREF_CAL, VREF_CAL, &t));
    TEST_ASSERT(t >= 3990 && t <= 4000);                     /* 39.93 C */
    /* -10 C -> counts higher. */
    TEST_ASSERT_EQ_U32(FW_OK, adc_conv_temp_centi_c(TS_CAL1, (uint16_t)(TS_CAL1 + 53U), VREF_CAL, VREF_CAL, &t));
    TEST_ASSERT(t >= 2000 && t <= 2010);                     /* 20.07 C */
}

static void test_temp_independent_of_supply(void)
{
    int32_t t = 0;
    /* Same 30 C die at VDDA = 3.0 V: every channel reads 3.3/3.0 higher. */
    const uint16_t ts   = (uint16_t)((TS_CAL1 * 33U + 15U) / 30U);     /* 1953 */
    const uint16_t vref = (uint16_t)((VREF_CAL * 33U + 15U) / 30U);    /* 1679 */
    TEST_ASSERT_EQ_U32(FW_OK, adc_conv_temp_centi_c(TS_CAL1, ts, VREF_CAL, vref, &t));
    TEST_ASSERT(t >= 2990 && t <= 3010);                     /* within 0.1 C of 30 C */
}

static void test_temp_below_zero_rounds_correctly(void)
{
    int32_t t = 0;
    /* -10 C: 40 C below cal -> +213.44 counts. */
    TEST_ASSERT_EQ_U32(FW_OK, adc_conv_temp_centi_c(TS_CAL1, (uint16_t)(TS_CAL1 + 213U), VREF_CAL, VREF_CAL, &t));
    TEST_ASSERT(t <= -990 && t >= -1000);                    /* -9.92 C */
}

static void test_temp_rejects_zero_inputs(void)
{
    int32_t t = 77;
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, adc_conv_temp_centi_c(0U, 1700U, VREF_CAL, VREF_CAL, &t));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, adc_conv_temp_centi_c(TS_CAL1, 1700U, VREF_CAL, 0U, &t));
    TEST_ASSERT_EQ_U32(FW_ERR_PARAM, adc_conv_temp_centi_c(TS_CAL1, 1700U, VREF_CAL, VREF_CAL, 0));
    TEST_ASSERT_EQ_U32(77U, (uint32_t)t);
}

void run_adc_conv_tests(void)
{
    printf("adc_conv\n");
    RUN_TEST(test_vdda_at_calibration_point);
    RUN_TEST(test_vdda_tracks_supply);
    RUN_TEST(test_vdda_rejects_broken_readings);
    RUN_TEST(test_raw_to_mv);
    RUN_TEST(test_temp_at_calibration_point);
    RUN_TEST(test_temp_slope);
    RUN_TEST(test_temp_independent_of_supply);
    RUN_TEST(test_temp_below_zero_rounds_correctly);
    RUN_TEST(test_temp_rejects_zero_inputs);
}
