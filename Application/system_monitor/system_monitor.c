/**
 * @file    system_monitor.c
 * @brief   System state, idle sleep and 'sleep' mode (see system_monitor.h).
 */
#include "system_monitor.h"
#include "power.h"
#include "systick.h"
#include "time_utils.h"
#include "button.h"
#include "console.h"
#include "led_control.h"
#include "iwdg.h"

#define IDLE_WINDOW_US      1000000UL
#define FAILED_LIST_MAX     48U

static volatile sys_state_t s_state = SYS_STATE_INIT;
static bool     s_degraded = false;
static char     s_failed[FAILED_LIST_MAX] = "";

static bool     s_idle_enabled = true;
static uint32_t s_win_start_us;
static uint32_t s_win_sleep_us;
static uint32_t s_win_wakeups;
static uint32_t s_sleep_permille;
static uint32_t s_wakeups_per_s;

void system_monitor_init(void)
{
    s_state      = SYS_STATE_INIT;
    s_degraded   = false;
    s_failed[0]  = '\0';
    s_win_start_us = systick_get_us();
    s_win_sleep_us = 0U;
    s_win_wakeups  = 0U;
}

/* Append " name" to the failed-module list (truncated safely if long). */
static void append_failed(const char *name)
{
    uint32_t len = 0U;
    while (s_failed[len] != '\0') { len++; }
    if (len < (FAILED_LIST_MAX - 1U))
    {
        s_failed[len++] = ' ';
    }
    while ((*name != '\0') && (len < (FAILED_LIST_MAX - 1U)))
    {
        s_failed[len++] = *name++;
    }
    s_failed[len] = '\0';
}

void system_monitor_report_init(const char *module, fw_status_t st)
{
    if ((st != FW_OK) && (module != 0))
    {
        s_degraded = true;
        append_failed(module);
    }
}

void system_monitor_set_running(void)
{
    if (s_state != SYS_STATE_FAULT)
    {
        s_state = s_degraded ? SYS_STATE_DEGRADED : SYS_STATE_RUNNING;
    }
}

void system_monitor_set_fault(void)
{
    s_state = SYS_STATE_FAULT;
}

sys_state_t system_monitor_state(void)
{
    return s_state;
}

const char *system_monitor_state_name(sys_state_t st)
{
    switch (st)
    {
        case SYS_STATE_INIT:     return "INIT";
        case SYS_STATE_RUNNING:  return "RUNNING";
        case SYS_STATE_DEGRADED: return "DEGRADED";
        case SYS_STATE_SLEEPING: return "SLEEPING";
        case SYS_STATE_FAULT:    return "FAULT";
        default:                 return "?";
    }
}

const char *system_monitor_failed_modules(void)
{
    return s_failed;
}

void system_monitor_idle(void)
{
    if (s_idle_enabled)
    {
        const uint32_t t0 = systick_get_us();
        power_sleep_wfi();
        s_win_sleep_us += systick_get_us() - t0;
        s_win_wakeups++;
    }

    /* Close the 1 s measurement window. */
    const uint32_t now  = systick_get_us();
    const uint32_t wall = now - s_win_start_us;
    if (wall >= IDLE_WINDOW_US)
    {
        const uint64_t p = ((uint64_t)s_win_sleep_us * 1000U) / wall;
        s_sleep_permille = (p > 1000U) ? 1000U : (uint32_t)p;
        s_wakeups_per_s  = (uint32_t)(((uint64_t)s_win_wakeups * 1000000U) / wall);
        s_win_start_us   = now;
        s_win_sleep_us   = 0U;
        s_win_wakeups    = 0U;
    }
}

void system_monitor_idle_enable(bool enable)
{
    s_idle_enabled = enable;
}

bool system_monitor_idle_enabled(void)
{
    return s_idle_enabled;
}

uint32_t system_monitor_sleep_permille(void)
{
    return s_sleep_permille;
}

uint32_t system_monitor_wakeups_per_s(void)
{
    return s_wakeups_per_s;
}

void system_monitor_sleep_until_wake(sleep_result_t *out)
{
    const led_mode_t prev_led   = led_control_get_mode();
    const uint32_t   start_ms   = systick_get_ms();
    const uint32_t   start_edge = button_get_edge_count();
    const sys_state_t prev_state = s_state;
    sleep_result_t   r          = { WAKE_NONE, 0U, 0U };

    led_control_set_mode(LED_MODE_OFF, start_ms);
    s_state = SYS_STATE_SLEEPING;

    while (r.reason == WAKE_NONE)
    {
        power_sleep_wfi();                  /* any interrupt resumes here */
        r.wakeups++;
        iwdg_refresh();                     /* SysTick wakes us every 1 ms */

        if (button_get_edge_count() != start_edge)
        {
            r.reason = WAKE_BUTTON;         /* the press is still debounced/counted */
        }
        else if (console_rx_stats().buffered > 0U)
        {
            char c;
            while (console_read_char(&c)) { }   /* discard the wake-up key(s) */
            r.reason = WAKE_UART;
        }
    }

    r.duration_ms = time_elapsed_ms(systick_get_ms(), start_ms);
    s_state = prev_state;
    led_control_set_mode(prev_led, systick_get_ms());

    if (out != 0)
    {
        *out = r;
    }
}
