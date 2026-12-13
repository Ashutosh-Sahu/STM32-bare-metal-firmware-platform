/**
 * @file    analog.c
 * @brief   Board-level analog measurements (see analog.h).
 */
#include "analog.h"
#include "stm32f0xx.h"
#include "gpio.h"
#include "adc.h"
#include "adc_conv.h"

#define PA0_PORT                GPIOA
#define PA0_PIN                 0U
#define SELFTEST_LOW_MAX_RAW    200U    /* ~160 mV: clearly "pulled low"  */
#define SELFTEST_HIGH_MIN_RAW   3895U   /* ~160 mV below VDDA: "pulled high" */
#define SELFTEST_SETTLE_LOOPS   2000UL  /* >100 us for the pull to charge the pin */

static fw_status_t pa0_configure(gpio_mode_t mode, gpio_pull_t pull)
{
    const gpio_config_t cfg = {
        .mode = mode, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_LOW, .pull = pull, .af = 0U
    };
    return gpio_init(PA0_PORT, PA0_PIN, &cfg);
}

fw_status_t analog_init(void)
{
    /* Analog mode disconnects the digital input buffer (no leakage or
     * extra current for mid-level voltages). Pulls must be off. */
    const fw_status_t st = pa0_configure(GPIO_MODE_ANALOG, GPIO_PULL_NONE);
    if (st != FW_OK)
    {
        return st;
    }
    return adc_init();
}

fw_status_t analog_measure(analog_readings_t *out)
{
    if (out == 0)
    {
        return FW_ERR_PARAM;
    }

    out->vrefint_cal = adc_factory_vrefint_cal();
    out->ts_cal1     = adc_factory_ts_cal1();

    fw_status_t st = adc_read_average(ADC_CHANNEL_VREFINT, ANALOG_AVG_SAMPLES, &out->vrefint_raw);
    if (st == FW_OK)
    {
        st = adc_read_average(ADC_CHANNEL_TEMPSENSOR, ANALOG_AVG_SAMPLES, &out->temp_raw);
    }
    if (st == FW_OK)
    {
        st = adc_read_average(ANALOG_PA0_CHANNEL, ANALOG_AVG_SAMPLES, &out->pa0_raw);
    }
    if (st == FW_OK)
    {
        st = adc_conv_vdda_mv(out->vrefint_cal, out->vrefint_raw, &out->vdda_mv);
    }
    if (st == FW_OK)
    {
        st = adc_conv_temp_centi_c(out->ts_cal1, out->temp_raw, out->vrefint_cal,
                                   out->vrefint_raw, &out->temp_centi_c);
    }
    if (st == FW_OK)
    {
        out->pa0_mv = adc_conv_raw_to_mv(out->pa0_raw, out->vdda_mv);
    }
    return st;
}

static void settle(void)
{
    for (volatile uint32_t i = 0U; i < SELFTEST_SETTLE_LOOPS; i++)
    {
    }
}

fw_status_t analog_pa0_selftest(analog_selftest_t *out)
{
    if (out == 0)
    {
        return FW_ERR_PARAM;
    }
    out->passed = false;

    /* The ADC input switch is wired to the pad in every GPIO mode; input
     * mode is used here only so the internal pull resistors work. */
    fw_status_t st = pa0_configure(GPIO_MODE_INPUT, GPIO_PULL_DOWN);
    if (st == FW_OK)
    {
        settle();
        st = adc_read_average(ANALOG_PA0_CHANNEL, ANALOG_AVG_SAMPLES, &out->pulldown_raw);
    }
    if (st == FW_OK)
    {
        st = pa0_configure(GPIO_MODE_INPUT, GPIO_PULL_UP);
    }
    if (st == FW_OK)
    {
        settle();
        st = adc_read_average(ANALOG_PA0_CHANNEL, ANALOG_AVG_SAMPLES, &out->pullup_raw);
    }

    /* Always restore analog mode, even after an error. */
    const fw_status_t restore = pa0_configure(GPIO_MODE_ANALOG, GPIO_PULL_NONE);
    if (st == FW_OK)
    {
        st = restore;
    }

    if (st == FW_OK)
    {
        out->passed = (out->pulldown_raw <= SELFTEST_LOW_MAX_RAW) &&
                      (out->pullup_raw >= SELFTEST_HIGH_MIN_RAW);
    }
    return st;
}
