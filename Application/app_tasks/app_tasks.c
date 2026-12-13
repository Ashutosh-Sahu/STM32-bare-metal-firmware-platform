/**
 * @file    app_tasks.c
 * @brief   Application tasks on the cooperative scheduler (see app_tasks.h).
 */
#include <stdbool.h>
#include "app_tasks.h"
#include "board.h"
#include "gpio.h"
#include "systick.h"
#include "timer_periodic.h"
#include "button.h"
#include "console.h"
#include "led_control.h"
#include "cli.h"
#include "analog.h"
#include "time_utils.h"
#include "system_monitor.h"

#define TIM6_PERIOD_US              500000U
#define TIM6_NVIC_PRIORITY          1U
#define CROSSCHECK_WINDOW_MS        10000U
#define CROSSCHECK_TOLERANCE        1U
#define CLI_PERIOD_MS               2U
#define ADCWATCH_DEFAULT_MS         1000U

static sched_t       s_sched;
static volatile bool s_tim6_event = false;      /* TIM6 ISR sets, led task clears */
static uint32_t      s_crosscheck_base;
static uint32_t      s_crosscheck_ms;
static uint32_t      s_selftest_passes = 0U;

/* TIM6 ISR context: just raise a flag. */
static void on_tim6_period(void)
{
    s_tim6_event = true;
}

/* ---- tasks: each runs to completion, never blocks ------------------ */

static void task_cli(uint32_t now_ms)
{
    cli_service(now_ms);
}

static void task_button(uint32_t now_ms)
{
    if (button_process(now_ms) == BUTTON_EVENT_PRESSED)
    {
        led_control_toggle(now_ms);
        cli_print_async_u32("[B1] press #", button_get_press_count());
    }
}

static void task_led(uint32_t now_ms)
{
    const bool tim6_event = s_tim6_event;
    if (tim6_event)
    {
        s_tim6_event = false;
    }
    led_control_service(now_ms, tim6_event);
}

static void task_selftest(uint32_t now_ms)
{
    const uint32_t count   = timer_periodic_get_count();
    const uint32_t events  = count - s_crosscheck_base;
    const uint32_t elapsed = time_elapsed_ms(now_ms, s_crosscheck_ms);
    s_crosscheck_base = count;
    s_crosscheck_ms   = now_ms;

    /* Expected count comes from the time that ACTUALLY passed, so a check
     * that runs late (e.g. tasks paused by 'sleep') is not a false alarm. */
    if (!time_rate_ok(events, elapsed, TIM6_PERIOD_US / 1000U, CROSSCHECK_TOLERANCE))
    {
        /* Two timer peripherals disagree: the timebase cannot be trusted.
         * Stop in a visible, safe state (LD2 solid ON). */
        system_monitor_set_fault();
        timer_periodic_stop();
        gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, true);
        console_write("\r\n[SELFTEST FAIL] TIM6 events: ");
        console_write_u32(events);
        console_write(" in ");
        console_write_u32(elapsed);
        console_writeln(" ms (period 500 ms)");
        console_writeln("[SELFTEST FAIL] halted; the watchdog resets the MCU in ~2 s");
        for (;;)
        {
        }
    }
    s_selftest_passes++;
}

uint32_t app_tasks_selftest_passes(void)
{
    return s_selftest_passes;
}

static void task_adcwatch(uint32_t now_ms)
{
    analog_readings_t r;
    cli_async_begin();
    console_write("[adc] t=");
    console_write_u32(now_ms);
    if (analog_measure(&r) == FW_OK)
    {
        console_write(" ms  VDDA ");
        console_write_u32(r.vdda_mv);
        console_write(" mV  die ~");
        console_write_centi(r.temp_centi_c);
        console_write(" C  A0 ");
        console_write_u32(r.pa0_mv);
        console_write(" mV");
    }
    else
    {
        console_write(" ms  measurement failed");
    }
    cli_async_end();
}

/* ---- setup ----------------------------------------------------------- */

fw_status_t app_tasks_init(uint32_t now_ms)
{
    fw_status_t st = timer_periodic_init(TIM6_PERIOD_US, on_tim6_period, TIM6_NVIC_PRIORITY);
    if (st != FW_OK)
    {
        return st;
    }
    timer_periodic_start();
    s_crosscheck_base = timer_periodic_get_count();
    s_crosscheck_ms   = now_ms;

    st = sched_init(&s_sched, systick_get_us);

    /* Table order = priority within one pass. */
    if (st == FW_OK) { st = sched_add(&s_sched, "cli",      task_cli,      CLI_PERIOD_MS,        0U, true, now_ms, 0); }
    if (st == FW_OK) { st = sched_add(&s_sched, "button",   task_button,   5U,                   0U, true, now_ms, 0); }
    if (st == FW_OK) { st = sched_add(&s_sched, "led",      task_led,      1U,                   0U, true, now_ms, 0); }
    if (st == FW_OK) { st = sched_add(&s_sched, "selftest", task_selftest, CROSSCHECK_WINDOW_MS, CROSSCHECK_WINDOW_MS,
                                      true, now_ms, 0); }
    if (st == FW_OK) { st = sched_add(&s_sched, "adcwatch", task_adcwatch, ADCWATCH_DEFAULT_MS,  0U, false, now_ms, 0); }
    if ((st == FW_OK) && (s_sched.count != (uint32_t)APP_TASK_COUNT))
    {
        st = FW_ERR_STATE;                  /* IDs in app_tasks.h out of sync */
    }
    return st;
}

fw_status_t app_tasks_adc_watch(uint32_t period_ms, uint32_t now_ms)
{
    if (period_ms == 0U)
    {
        return sched_set_enabled(&s_sched, APP_TASK_ADCWATCH, false, now_ms);
    }
    fw_status_t st = sched_set_period(&s_sched, APP_TASK_ADCWATCH, period_ms, now_ms);
    if (st == FW_OK)
    {
        st = sched_set_enabled(&s_sched, APP_TASK_ADCWATCH, true, now_ms);
    }
    return st;
}

void app_tasks_run(uint32_t now_ms)
{
    (void)sched_run(&s_sched, now_ms);
}

sched_t *app_tasks_scheduler(void)
{
    return &s_sched;
}
