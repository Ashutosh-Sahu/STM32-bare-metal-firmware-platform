/**
 * @file    cli.c
 * @brief   Command table and handlers for the UART CLI (see cli.h).
 */
#include <stdbool.h>
#include <stddef.h>
#include "cli.h"
#include "stm32f0xx.h"
#include "version.h"
#include "system_init.h"
#include "rcc.h"
#include "systick.h"
#include "timer_periodic.h"
#include "usart.h"
#include "console.h"
#include "button.h"
#include "led_control.h"
#include "analog.h"
#include "adc.h"
#include "pwm.h"
#include "pwm_control.h"
#include "app_tasks.h"
#include "scheduler.h"
#include "system_monitor.h"
#include "fault.h"
#include "iwdg.h"
#include "cli_line.h"
#include "cli_parse.h"
#include "cli_dispatch.h"
#include "soft_timer.h"
#include "fmt.h"

#define CLI_PROMPT              "> "
#define CLI_MAX_CHARS_PER_CALL  64U     /* > 23 chars that arrive per 2 ms at 115200 */
#define CLI_RXPAUSE_MS          5000U
#define TASK_MAX_PERIOD_MS      60000U
/* 128-byte RX buffer fills in ~11 ms at 115200 baud: keep a safe margin. */
#define CLI_MAX_PERIOD_MS       5U
#define ADC_WATCH_MIN_MS        100U

static cli_line_t   s_line;
static soft_timer_t s_rxpause;          /* running = not reading RX (test hook) */
static uint32_t     s_now_ms;           /* time of the current cli_service() call */

/* ------------------------------------------------------------------------
 *  Output helpers
 * ---------------------------------------------------------------------- */

static void print_pad(const char *s, uint32_t width)
{
    uint32_t n = 0U;
    console_write(s);
    while (s[n] != '\0') { n++; }
    while (n < width) { console_put_char(' '); n++; }
}

static void print_u32_pad(uint32_t value, uint32_t width)
{
    char buf[FMT_U32_DEC_MAX_LEN + 1U];
    (void)fmt_u32_dec_pad(buf, sizeof(buf), value, width);
    console_write(buf);
}

static void print_uptime(uint32_t ms)
{
    const uint32_t s = ms / 1000U;
    console_write_u32(ms);
    console_write(" ms (");
    console_write_u32(s / 86400U);
    console_write("d ");
    print_u32_pad((s / 3600U) % 24U, 2U);
    console_put_char(':');
    print_u32_pad((s / 60U) % 60U, 2U);
    console_put_char(':');
    print_u32_pad(s % 60U, 2U);
    console_put_char('.');
    print_u32_pad(ms % 1000U, 3U);
    console_writeln(")");
}

static void print_reset_cause(uint32_t flags)
{
    if (flags == 0U)                        { console_write(" none recorded"); }
    if ((flags & RCC_CSR_PORRSTF) != 0U)    { console_write(" POWER-ON"); }
    if ((flags & RCC_CSR_PINRSTF) != 0U)    { console_write(" NRST-PIN"); }
    if ((flags & RCC_CSR_SFTRSTF) != 0U)    { console_write(" SOFTWARE"); }
    if ((flags & RCC_CSR_IWDGRSTF) != 0U)   { console_write(" IWDG"); }
    if ((flags & RCC_CSR_WWDGRSTF) != 0U)   { console_write(" WWDG"); }
    if ((flags & RCC_CSR_LPWRRSTF) != 0U)   { console_write(" LOW-POWER"); }
    if ((flags & RCC_CSR_OBLRSTF) != 0U)    { console_write(" OPTION-BYTE"); }
    console_write(" (");
    console_write_hex(flags);
    console_writeln(")");
}

/* Right-aligned number in a column of @p width characters. */
static void print_u32_right(uint32_t value, uint32_t width)
{
    char buf[FMT_U32_DEC_MAX_LEN + 1U];
    const size_t n = fmt_u32_dec(buf, sizeof(buf), value);
    for (uint32_t i = (uint32_t)n; i < width; i++) { console_put_char(' '); }
    console_write(buf);
}

static void print_permille_pct(uint32_t permille)
{
    console_write_u32(permille / 10U);
    console_put_char('.');
    console_write_u32(permille % 10U);
    console_write(" %");
}

/* ------------------------------------------------------------------------
 *  Command handlers
 * ---------------------------------------------------------------------- */

static cli_result_t cmd_help(int argc, char *argv[]);
static cli_result_t cmd_version(int argc, char *argv[]);
static cli_result_t cmd_uptime(int argc, char *argv[]);
static cli_result_t cmd_status(int argc, char *argv[]);
static cli_result_t cmd_led(int argc, char *argv[]);
static cli_result_t cmd_button(int argc, char *argv[]);
static cli_result_t cmd_rxpause(int argc, char *argv[]);
static cli_result_t cmd_adc(int argc, char *argv[]);
static cli_result_t cmd_pwm(int argc, char *argv[]);
static cli_result_t cmd_task(int argc, char *argv[]);
static cli_result_t cmd_sleep(int argc, char *argv[]);
static cli_result_t cmd_idle(int argc, char *argv[]);
static cli_result_t cmd_fault(int argc, char *argv[]);
static cli_result_t cmd_reboot(int argc, char *argv[]);

static const cli_command_t s_commands[] = {
    { "help",    "help",                         "List commands",                          cmd_help    },
    { "version", "version",                      "Firmware version and build",             cmd_version },
    { "uptime",  "uptime",                       "Time since reset",                       cmd_uptime  },
    { "status",  "status",                       "System diagnostics",                     cmd_status  },
    { "led",     "led on|off|toggle|blink|fast", "Control user LED LD2",                   cmd_led     },
    { "button",  "button count",                 "User button B1 press/edge counters",     cmd_button  },
    { "adc",     "adc read|selftest|watch <ms>|watch off", "Supply, temp, A0; self-test; periodic print", cmd_adc },
    { "pwm",     "pwm set <0-100>|freq <hz>|stop|status|led on|off", "PWM on PA6 (D12)", cmd_pwm },
    { "task",    "task list|reset|enable <name>|disable <name>|period <name> <ms>", "Scheduler tasks", cmd_task },
    { "sleep",   "sleep",                        "Sleep mode until B1 press or a key",     cmd_sleep   },
    { "idle",    "idle on|off",                  "WFI in the main loop when idle",         cmd_idle    },
    { "fault",   "fault [clear|test hardfault|test hang]", "Last HardFault; fault-injection tests", cmd_fault },
    { "rxpause", "rxpause",                      "Test: stop reading UART RX for 5 s",     cmd_rxpause },
    { "reboot",  "reboot",                       "Software reset (NVIC_SystemReset)",      cmd_reboot  },
};
#define CLI_COMMAND_COUNT   (sizeof(s_commands) / sizeof(s_commands[0]))

static cli_result_t cmd_help(int argc, char *argv[])
{
    (void)argv;
    if (argc != 1) { return CLI_ERR_USAGE; }
    console_writeln("Commands (case-insensitive):");
    for (size_t i = 0U; i < CLI_COMMAND_COUNT; i++)
    {
        console_write("  ");
        print_pad(s_commands[i].usage, 32U);
        console_put_char(' ');
        console_writeln(s_commands[i].help);
    }
    return CLI_OK;
}

static cli_result_t cmd_version(int argc, char *argv[])
{
    (void)argv;
    if (argc != 1) { return CLI_ERR_USAGE; }
    console_write(FW_NAME);
    console_write(" v");
    console_writeln(FW_VERSION_STRING);
    console_write("Built  : ");
    console_writeln(fw_build_date);
    console_write("Target : ");
    console_writeln(FW_TARGET);
    return CLI_OK;
}

static cli_result_t cmd_uptime(int argc, char *argv[])
{
    (void)argv;
    if (argc != 1) { return CLI_ERR_USAGE; }
    console_write("uptime: ");
    print_uptime(systick_get_ms());
    return CLI_OK;
}

static cli_result_t cmd_status(int argc, char *argv[])
{
    (void)argv;
    if (argc != 1) { return CLI_ERR_USAGE; }

    const usart_errors_t     err = usart_get_errors(USART2);
    const console_rx_stats_t rx  = console_rx_stats();

    console_writeln("-- system --");
    console_write("firmware          : v");
    console_writeln(FW_VERSION_STRING);
    console_write("state             : ");
    console_write(system_monitor_state_name(system_monitor_state()));
    if (system_monitor_failed_modules()[0] != '\0')
    {
        console_write("  (init failed:");
        console_write(system_monitor_failed_modules());
        console_write(")");
    }
    console_writeln("");
    console_write("uptime            : ");
    print_uptime(systick_get_ms());
    console_write("reset cause       :");
    print_reset_cause(system_reset_flags());
    console_write("clock             : ");
    console_writeln(system_clock_ok() ? "OK (PLL 48 MHz)" : "FAULT (HSI fallback)");
    console_write_kv("SYSCLK [Hz]       : ", rcc_get_sysclk_hz());
    console_write_kv("PCLK   [Hz]       : ", rcc_get_pclk_hz());
    console_write_kv("selftest passes   : ", app_tasks_selftest_passes());
    console_write("watchdog (IWDG)   : ");
    console_writeln(iwdg_is_running() ? "running, ~2 s timeout" : "not running");
    console_write("stack             : max ");
    console_write_u32(stack_max_used());
    console_write(" of ");
    console_write_u32(stack_size());
    console_writeln(" bytes used");
    console_write("last HardFault    : ");
    if (fault_has_record())
    {
        console_write("PC=");
        console_write_hex(fault_get_record()->pc);
        console_writeln(" (see 'fault')");
    }
    else
    {
        console_writeln("none");
    }
    console_writeln("-- cpu --");
    {
        const sched_t *sc = app_tasks_scheduler();
        uint32_t enabled = 0U, late = 0U;
        for (uint32_t i = 0U; i < sc->count; i++)
        {
            const sched_task_t *t = sched_get(sc, i);
            if (t->enabled) { enabled++; }
            late += t->late_count;
        }
        console_write("tasks             : ");
        console_write_u32(enabled);
        console_write(" of ");
        console_write_u32(sc->count);
        console_write(" enabled, ");
        console_write_u32(late);
        console_writeln(" late starts total ('task list')");
        console_write("load in tasks     : ");
        print_permille_pct(sched_load_permille(sc));
        console_writeln(" (last 1 s)");
    }
    console_write("idle sleep (WFI)  : ");
    if (system_monitor_idle_enabled())
    {
        print_permille_pct(system_monitor_sleep_permille());
        console_write(" of time asleep, ");
        console_write_u32(system_monitor_wakeups_per_s());
        console_writeln(" wake-ups/s");
    }
    else
    {
        console_writeln("off");
    }
    console_writeln("-- analog --");
    {
        analog_readings_t ar;
        if (analog_measure(&ar) == FW_OK)
        {
            console_write("VDDA / die temp   : ");
            console_write_u32(ar.vdda_mv);
            console_write(" mV / ~");
            console_write_centi(ar.temp_centi_c);
            console_writeln(" C");
        }
        else
        {
            console_writeln("VDDA / die temp   : unavailable");
        }
    }
    console_writeln("-- io --");
    console_write("LED               : ");
    console_write(led_control_is_on() ? "lit, mode " : "dark, mode ");
    console_writeln(led_control_mode_name(led_control_get_mode()));
    console_write_kv("button presses    : ", button_get_press_count());
    console_write_kv("button raw edges  : ", button_get_edge_count());
    console_write_kv("TIM6 interrupts   : ", timer_periodic_get_count());
    console_write_kv("ADC timeouts      : ", adc_get_timeout_count());
    console_write("PWM (PA6)         : ");
    console_write(pwm_is_running() ? "running, duty " : "stopped, duty ");
    console_write_u32(pwm_get_duty_permille(PWM_CONTROL_CHANNEL) / 10U);
    console_writeln(" %");
    console_writeln("-- uart --");
    console_write_kv("overrun errors    : ", err.overrun);
    console_write_kv("framing errors    : ", err.framing);
    console_write_kv("noise errors      : ", err.noise);
    console_write_kv("rx buffer size    : ", CONSOLE_RX_BUFFER_SIZE);
    console_write_kv("rx buffer peak    : ", rx.peak);
    console_write_kv("rx buffer dropped : ", rx.dropped);
    return CLI_OK;
}

static cli_result_t cmd_led(int argc, char *argv[])
{
    if (argc != 2) { return CLI_ERR_USAGE; }

    if (cli_streq_nocase(argv[1], "on"))          { led_control_set_mode(LED_MODE_ON, s_now_ms); }
    else if (cli_streq_nocase(argv[1], "off"))    { led_control_set_mode(LED_MODE_OFF, s_now_ms); }
    else if (cli_streq_nocase(argv[1], "toggle")) { led_control_toggle(s_now_ms); }
    else if (cli_streq_nocase(argv[1], "blink"))  { led_control_set_mode(LED_MODE_BLINK, s_now_ms); }
    else if (cli_streq_nocase(argv[1], "fast"))   { led_control_set_mode(LED_MODE_BLINK_FAST, s_now_ms); }
    else                                          { return CLI_ERR_USAGE; }

    console_write("LED: ");
    console_writeln(led_control_mode_name(led_control_get_mode()));
    return CLI_OK;
}

static cli_result_t cmd_button(int argc, char *argv[])
{
    if ((argc != 2) || !cli_streq_nocase(argv[1], "count")) { return CLI_ERR_USAGE; }
    console_write_kv("presses   : ", button_get_press_count());
    console_write_kv("raw edges : ", button_get_edge_count());
    return CLI_OK;
}

static cli_result_t cmd_adc(int argc, char *argv[])
{
    if ((argc == 3) && cli_streq_nocase(argv[1], "watch"))
    {
        uint32_t period;
        if (cli_streq_nocase(argv[2], "off"))
        {
            (void)app_tasks_adc_watch(0U, s_now_ms);
            console_writeln("adc watch: off");
            return CLI_OK;
        }
        if (!cli_parse_u32(argv[2], ADC_WATCH_MIN_MS, TASK_MAX_PERIOD_MS, &period))
        {
            console_writeln("error: watch period must be 100..60000 ms, or 'off'");
            return CLI_ERR_USAGE;
        }
        (void)app_tasks_adc_watch(period, s_now_ms);
        console_write_kv("adc watch: every ms = ", period);
        return CLI_OK;
    }
    if (argc != 2) { return CLI_ERR_USAGE; }

    if (cli_streq_nocase(argv[1], "read"))
    {
        analog_readings_t r;
        if (analog_measure(&r) != FW_OK)
        {
            console_writeln("ADC measurement failed (see 'status' for timeouts)");
            return CLI_ERR_FAILED;
        }
        console_write("VREFINT  : raw ");
        console_write_u32(r.vrefint_raw);
        console_write("  (factory VREFINT_CAL ");
        console_write_u32(r.vrefint_cal);
        console_writeln(" @ 3.3 V)");
        console_write("VDDA     : ");
        console_write_u32(r.vdda_mv);
        console_writeln(" mV  (measured via VREFINT)");
        console_write("TEMP     : raw ");
        console_write_u32(r.temp_raw);
        console_write("  (factory TS_CAL1 ");
        console_write_u32(r.ts_cal1);
        console_writeln(" @ 30 C)");
        console_write("die temp : ~");
        console_write_centi(r.temp_centi_c);
        console_writeln(" C  (approx.: 1-point cal + typical slope)");
        console_write("A0 (PA0) : raw ");
        console_write_u32(r.pa0_raw);
        console_write(" = ");
        console_write_u32(r.pa0_mv);
        console_writeln(" mV  (floating if nothing connected)");
        console_write_kv("ADC cal  : factor ", adc_get_calibration_factor());
        return CLI_OK;
    }

    if (cli_streq_nocase(argv[1], "selftest"))
    {
        analog_selftest_t t;
        if (analog_pa0_selftest(&t) != FW_OK)
        {
            console_writeln("ADC self-test could not run");
            return CLI_ERR_FAILED;
        }
        console_write_kv("PA0 pull-down : raw ", t.pulldown_raw);
        console_write_kv("PA0 pull-up   : raw ", t.pullup_raw);
        console_writeln(t.passed ? "ADC self-test PASS (expects <=200 and >=3895)"
                                 : "ADC self-test FAIL (expects <=200 and >=3895; is A0 connected?)");
        return t.passed ? CLI_OK : CLI_ERR_FAILED;
    }
    return CLI_ERR_USAGE;
}

/* Frequency in milli-hertz -> "1000.000 Hz". */
static void print_mhz(uint32_t mhz)
{
    console_write_u32(mhz / 1000U);
    console_put_char('.');
    print_u32_pad(mhz % 1000U, 3U);
    console_write(" Hz");
}

static void print_pwm_config(void)
{
    console_write("PWM      : ");
    console_write(pwm_is_running() ? "running" : "stopped (PA6 low)");
    console_write(", duty ");
    console_write_u32(pwm_get_duty_permille(PWM_CONTROL_CHANNEL) / 10U);
    console_write(" %, freq ");
    print_mhz(pwm_get_frequency_mhz());
    console_writeln("");
    console_write("TIM3     : PSC ");
    console_write_u32(pwm_get_psc());
    console_write(", ARR ");
    console_write_u32(pwm_get_arr());
    console_write(", CCR1 ");
    console_write_u32(pwm_get_ccr(PWM_CONTROL_CHANNEL));
    console_write(" (");
    console_write_u32((uint32_t)pwm_get_arr() + 1U);
    console_writeln(" duty steps)");
    console_write("LD2      : ");
    console_writeln(pwm_control_led_mirror_enabled() ? "mirrors PWM" : "not mirroring");
}

static cli_result_t cmd_pwm(int argc, char *argv[])
{
    uint32_t value;

    if ((argc == 3) && cli_streq_nocase(argv[1], "set"))
    {
        if (!cli_parse_u32(argv[2], 0U, 100U, &value))
        {
            console_writeln("error: duty must be a whole number 0..100");
            return CLI_ERR_USAGE;
        }
        if (pwm_control_set_percent(value) != FW_OK) { return CLI_ERR_FAILED; }
        print_pwm_config();
        return CLI_OK;
    }
    if ((argc == 3) && cli_streq_nocase(argv[1], "freq"))
    {
        if (!cli_parse_u32(argv[2], PWM_FREQ_MIN_HZ, PWM_FREQ_MAX_HZ, &value))
        {
            console_writeln("error: frequency must be 1..100000 Hz");
            return CLI_ERR_USAGE;
        }
        if (pwm_control_set_frequency(value) != FW_OK) { return CLI_ERR_FAILED; }
        print_pwm_config();
        return CLI_OK;
    }
    if ((argc == 2) && cli_streq_nocase(argv[1], "stop"))
    {
        pwm_control_stop();
        print_pwm_config();
        return CLI_OK;
    }
    if ((argc == 2) && cli_streq_nocase(argv[1], "status"))
    {
        pwm_measurement_t m;
        print_pwm_config();
        if (pwm_control_measure(&m) != FW_OK) { return CLI_ERR_FAILED; }
        console_write("measured : duty ");
        console_write_centi((int32_t)(m.duty_permille * 10U));
        console_write(" %, freq ");
        print_mhz(m.freq_mhz);
        console_write("  (PA6 sampled ");
        console_write_u32(m.samples);
        console_write(" times in ");
        console_write_u32(m.window_ms);
        console_writeln(" ms)");
        return CLI_OK;
    }
    if ((argc == 3) && cli_streq_nocase(argv[1], "led"))
    {
        bool on;
        if (cli_streq_nocase(argv[2], "on"))       { on = true; }
        else if (cli_streq_nocase(argv[2], "off")) { on = false; }
        else                                       { return CLI_ERR_USAGE; }
        if (pwm_control_led_mirror(on) != FW_OK)   { return CLI_ERR_FAILED; }
        if (!on)
        {
            led_control_set_mode(LED_MODE_OFF, s_now_ms);
        }
        print_pwm_config();
        return CLI_OK;
    }
    return CLI_ERR_USAGE;
}

/* Case-insensitive task lookup (the scheduler compares exactly). */
static bool find_task(const sched_t *s, const char *name, uint32_t *id)
{
    for (uint32_t i = 0U; i < s->count; i++)
    {
        if (cli_streq_nocase(sched_get(s, i)->name, name))
        {
            *id = i;
            return true;
        }
    }
    return false;
}

static cli_result_t cmd_task(int argc, char *argv[])
{
    sched_t *s = app_tasks_scheduler();

    if ((argc == 2) && cli_streq_nocase(argv[1], "list"))
    {
        console_writeln("ID NAME      EN PERIOD     RUNS  LATE MAXLATE  LASTus   MAXus");
        for (uint32_t i = 0U; i < s->count; i++)
        {
            const sched_task_t *t = sched_get(s, i);
            print_u32_right(i, 2U);
            console_put_char(' ');
            print_pad(t->name, 9U);
            console_write(t->enabled ? " y " : " n ");
            if (t->period_ms == 0U) { console_write("  every"); }
            else                    { print_u32_right(t->period_ms, 5U); console_write("ms"); }
            print_u32_right(t->run_count, 9U);
            print_u32_right(t->late_count, 6U);
            print_u32_right(t->max_lateness_ms, 6U);
            console_write("ms");
            print_u32_right(t->last_exec_us, 8U);
            print_u32_right(t->max_exec_us, 8U);
            console_writeln("");
        }
        console_write("CPU load in tasks: ");
        print_permille_pct(sched_load_permille(s));
        console_write(" (last 1 s), peak ");
        print_permille_pct(sched_peak_load_permille(s));
        console_write(", scheduler passes ");
        console_write_u32(s->passes);
        console_writeln("");
        console_writeln("LATE = whole periods missed; MAXLATE = worst start delay.");
        return CLI_OK;
    }
    if ((argc == 2) && cli_streq_nocase(argv[1], "reset"))
    {
        sched_reset_stats(s);
        console_writeln("task statistics cleared");
        return CLI_OK;
    }

    if ((argc < 3) || (argc > 4))
    {
        return CLI_ERR_USAGE;
    }
    uint32_t id;
    if (!find_task(s, argv[2], &id))
    {
        console_write("error: no task named '");
        console_write(argv[2]);
        console_writeln("' - see 'task list'");
        return CLI_ERR_FAILED;
    }
    const bool is_cli = (id == APP_TASK_CLI);

    if ((argc == 3) && (cli_streq_nocase(argv[1], "enable") || cli_streq_nocase(argv[1], "disable")))
    {
        const bool enable = cli_streq_nocase(argv[1], "enable");
        if (is_cli && !enable)
        {
            console_writeln("error: refusing to disable 'cli' - it is the only way to re-enable it");
            return CLI_ERR_FAILED;
        }
        (void)sched_set_enabled(s, id, enable, s_now_ms);
        console_write(sched_get(s, id)->name);
        console_writeln(enable ? ": enabled" : ": disabled");
        return CLI_OK;
    }

    if ((argc == 4) && cli_streq_nocase(argv[1], "period"))
    {
        uint32_t period;
        const uint32_t max = is_cli ? CLI_MAX_PERIOD_MS : TASK_MAX_PERIOD_MS;
        if (!cli_parse_u32(argv[3], 1U, max, &period))
        {
            console_write("error: period must be 1..");
            console_write_u32(max);
            console_writeln(is_cli ? " ms for 'cli' (UART RX buffer)" : " ms");
            return CLI_ERR_USAGE;
        }
        (void)sched_set_period(s, id, period, s_now_ms);
        console_write(sched_get(s, id)->name);
        console_write_kv(": period ms = ", period);
        return CLI_OK;
    }
    return CLI_ERR_USAGE;
}

static cli_result_t cmd_sleep(int argc, char *argv[])
{
    sleep_result_t r;
    (void)argv;
    if (argc != 1) { return CLI_ERR_USAGE; }

    console_writeln("Entering Sleep mode (core stopped, peripherals running).");
    console_writeln("Press B1 or any key to wake up...");
    (void)usart_flush(USART2);                  /* let the text leave first */

    system_monitor_sleep_until_wake(&r);

    console_write("Woke up by ");
    console_write((r.reason == WAKE_BUTTON) ? "B1 (EXTI interrupt)" : "UART RX interrupt");
    console_write(" after ");
    console_write_u32(r.duration_ms);
    console_write(" ms; WFI returned ");
    console_write_u32(r.wakeups);
    console_writeln(" times (mostly the 1 ms SysTick).");
    return CLI_OK;
}

static cli_result_t cmd_idle(int argc, char *argv[])
{
    if (argc != 2) { return CLI_ERR_USAGE; }
    if (cli_streq_nocase(argv[1], "on"))       { system_monitor_idle_enable(true); }
    else if (cli_streq_nocase(argv[1], "off")) { system_monitor_idle_enable(false); }
    else                                       { return CLI_ERR_USAGE; }
    console_writeln(system_monitor_idle_enabled() ? "idle sleep: on (WFI after each scheduler pass)"
                                                  : "idle sleep: off (busy main loop)");
    return CLI_OK;
}

static cli_result_t cmd_fault(int argc, char *argv[])
{
    if (argc == 1)
    {
        if (!fault_has_record())
        {
            console_writeln("no HardFault recorded since the last power-up");
            return CLI_OK;
        }
        const fault_record_t *f = fault_get_record();
        console_writeln("Previous run ended in a HardFault (stacked exception frame):");
        console_write("  PC   = "); console_write_hex(f->pc);   console_writeln("  <- faulting instruction");
        console_write("  LR   = "); console_write_hex(f->lr);   console_writeln("  <- caller");
        console_write("  xPSR = "); console_write_hex(f->xpsr); console_writeln("");
        console_write("  SP   = "); console_write_hex(f->sp);   console_writeln("");
        console_write("  R0-R3, R12 = ");
        console_write_hex(f->r0);  console_put_char(' ');
        console_write_hex(f->r1);  console_put_char(' ');
        console_write_hex(f->r2);  console_put_char(' ');
        console_write_hex(f->r3);  console_put_char(' ');
        console_write_hex(f->r12); console_writeln("");
        console_write_kv("  at uptime [ms] = ", f->uptime_ms);
        console_writeln("  Look up PC in build/firmware.map or: arm-none-eabi-addr2line -e build/firmware.elf <PC>");
        return CLI_OK;
    }
    if ((argc == 2) && cli_streq_nocase(argv[1], "clear"))
    {
        fault_clear_record();
        console_writeln("fault record cleared");
        return CLI_OK;
    }
    if ((argc == 3) && cli_streq_nocase(argv[1], "test") && cli_streq_nocase(argv[2], "hardfault"))
    {
        console_writeln("Triggering a HardFault (unaligned word read)... the board will reset.");
        (void)usart_flush(USART2);
        fault_trigger_hardfault();
        return CLI_ERR_FAILED;                  /* not reached */
    }
    if ((argc == 3) && cli_streq_nocase(argv[1], "test") && cli_streq_nocase(argv[2], "hang"))
    {
        if (!iwdg_is_running())
        {
            console_writeln("error: watchdog not running - refusing to hang forever");
            return CLI_ERR_FAILED;
        }
        console_writeln("Hanging the main loop... the watchdog should reset the board in ~2 s.");
        (void)usart_flush(USART2);
        for (;;)
        {
        }
    }
    return CLI_ERR_USAGE;
}

static cli_result_t cmd_rxpause(int argc, char *argv[])
{
    (void)argv;
    if (argc != 1) { return CLI_ERR_USAGE; }
    console_writeln("[rxpause] not reading RX for 5 s - type or paste now...");
    soft_timer_start(&s_rxpause, s_now_ms, CLI_RXPAUSE_MS, SOFT_TIMER_ONE_SHOT);
    return CLI_OK;
}

static cli_result_t cmd_reboot(int argc, char *argv[])
{
    (void)argv;
    if (argc != 1) { return CLI_ERR_USAGE; }
    console_writeln("rebooting...");
    (void)usart_flush(USART2);              /* let the message leave first */
    NVIC_SystemReset();                     /* does not return */
    return CLI_ERR_FAILED;
}

/* ------------------------------------------------------------------------
 *  Line handling
 * ---------------------------------------------------------------------- */

static void cli_run_line(char *line)
{
    const cli_command_t *cmd = 0;
    char first[16] = { 0 };

    /* Keep the first word for the error message (tokenizing edits line). */
    for (uint32_t i = 0U, j = 0U; (line[i] != '\0') && (j < sizeof(first) - 1U); i++)
    {
        if ((line[i] == ' ') || (line[i] == '\t')) { if (j > 0U) { break; } continue; }
        first[j++] = line[i];
    }

    switch (cli_execute(s_commands, CLI_COMMAND_COUNT, line, &cmd))
    {
        case CLI_OK:
        case CLI_EMPTY:
            break;
        case CLI_ERR_UNKNOWN:
            console_write("error: unknown command '");
            console_write(first);
            console_writeln("' - type 'help'");
            break;
        case CLI_ERR_USAGE:
            console_write("usage: ");
            console_writeln((cmd != 0) ? cmd->usage : "?");
            break;
        case CLI_ERR_TOO_MANY_ARGS:
            console_writeln("error: too many words (max 8)");
            break;
        case CLI_ERR_FAILED:
        default:
            console_writeln("error: command failed");
            break;
    }
}

static void cli_prompt(void)
{
    console_write(CLI_PROMPT);
}

void cli_init(void)
{
    cli_line_init(&s_line);
    soft_timer_stop(&s_rxpause);
    console_writeln("Type 'help' for commands.");
    cli_prompt();
}

void cli_async_begin(void)
{
    console_write("\r\n");
}

void cli_async_end(void)
{
    console_write("\r\n");
    cli_prompt();
    console_write(cli_line_get(&s_line));   /* restore what was being typed */
}

void cli_print_async(const char *msg)
{
    cli_async_begin();
    console_write(msg);
    cli_async_end();
}

void cli_print_async_u32(const char *msg, uint32_t value)
{
    cli_async_begin();
    console_write(msg);
    console_write_u32(value);
    cli_async_end();
}

void cli_service(uint32_t now_ms)
{
    s_now_ms = now_ms;

    if (soft_timer_is_running(&s_rxpause))
    {
        if (!soft_timer_expired(&s_rxpause, now_ms))
        {
            return;                         /* test: leave bytes in the buffer */
        }
        const console_rx_stats_t rx = console_rx_stats();
        console_write("[rxpause] done. buffered=");
        console_write_u32(rx.buffered);
        console_write(" dropped(total)=");
        console_write_u32(rx.dropped);
        console_writeln(" - feeding buffered input to the CLI:");
        cli_prompt();
    }

    char c;
    for (uint32_t n = 0U; (n < CLI_MAX_CHARS_PER_CALL) && console_read_char(&c); n++)
    {
        switch (cli_line_feed(&s_line, c))
        {
            case CLI_LINE_ECHO:
                console_put_char(c);
                break;
            case CLI_LINE_ERASE:
                console_write("\b \b");
                break;
            case CLI_LINE_READY:
                console_write("\r\n");
                cli_run_line(cli_line_get(&s_line));
                cli_line_clear(&s_line);
                if (!soft_timer_is_running(&s_rxpause))
                {
                    cli_prompt();
                }
                break;
            case CLI_LINE_TOO_LONG:
                console_write("\r\nerror: line too long (max ");
                console_write_u32(CLI_LINE_MAX - 1U);
                console_writeln(" characters) - ignored");
                cli_line_clear(&s_line);
                cli_prompt();
                break;
            case CLI_LINE_NONE:
            default:
                break;
        }
        if (soft_timer_is_running(&s_rxpause))
        {
            break;                          /* rxpause just started */
        }
    }
}
