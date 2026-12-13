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

#define TIM6_PERIOD_US              500000U
#define TIM6_NVIC_PRIORITY          1U
#define CROSSCHECK_WINDOW_MS        10000U
#define CROSSCHECK_EXPECTED         (CROSSCHECK_WINDOW_MS / (TIM6_PERIOD_US / 1000U))
#define CROSSCHECK_TOLERANCE        1U

static sched_t       s_sched;
static volatile bool s_tim6_event = false;      /* TIM6 ISR sets, led task clears */
static uint32_t      s_crosscheck_base;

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
    (void)now_ms;
    const uint32_t count = timer_periodic_get_count();
    const uint32_t delta = count - s_crosscheck_base;
    s_crosscheck_base = count;

    if ((delta + CROSSCHECK_TOLERANCE < CROSSCHECK_EXPECTED) ||
        (delta > CROSSCHECK_EXPECTED + CROSSCHECK_TOLERANCE))
    {
        /* Two timer peripherals disagree: the timebase cannot be trusted.
         * Stop in a visible, safe state (LD2 solid ON). */
        timer_periodic_stop();
        gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, true);
        console_write("\r\n[SELFTEST FAIL] TIM6 events in 10 s: ");
        console_write_u32(delta);
        console_write(" (expected ");
        console_write_u32(CROSSCHECK_EXPECTED);
        console_writeln(")");
        for (;;)
        {
        }
    }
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

    st = sched_init(&s_sched, systick_get_us);

    /* Table order = priority within one pass. */
    if (st == FW_OK) { st = sched_add(&s_sched, "cli",      task_cli,      0U,                   0U, true, now_ms, 0); }
    if (st == FW_OK) { st = sched_add(&s_sched, "button",   task_button,   5U,                   0U, true, now_ms, 0); }
    if (st == FW_OK) { st = sched_add(&s_sched, "led",      task_led,      1U,                   0U, true, now_ms, 0); }
    if (st == FW_OK) { st = sched_add(&s_sched, "selftest", task_selftest, CROSSCHECK_WINDOW_MS, CROSSCHECK_WINDOW_MS,
                                      true, now_ms, 0); }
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
