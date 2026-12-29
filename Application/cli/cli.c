/**
 * @file    cli.c
 * @brief   CLI commands (see cli.h).
 *
 * Each command is one row in s_commands[]: its name, usage text, help
 * text and a handler function. A handler gets the words of the line
 * (argc/argv, like main() in a PC program) and returns a cmd_result_t.
 * To add a command: write a handler and add one row to the table.
 */
#include <stdbool.h>
#include <stddef.h>
#include "cli.h"
#include "stm32f0xx.h"
#include "version.h"
#include "system_init.h"
#include "rcc.h"
#include "systick.h"
#include "console.h"
#include "button.h"
#include "led_control.h"
#include "analog.h"
#include "pwm.h"
#include "scheduler.h"
#include "cli_parser.h"

#define CLI_PROMPT      "> "

typedef enum
{
    CMD_OK = 0,
    CMD_USAGE,      /* wrong or missing words: print the usage text */
    CMD_FAILED      /* words were fine, but the action failed       */
} cmd_result_t;

typedef struct
{
    const char *name;
    const char *usage;
    const char *help;
    cmd_result_t (*handler)(int argc, char *argv[]);
} cli_command_t;

static cli_line_t s_line;
static uint32_t   s_now_ms;     /* time of the current cli_service() call */

/* ---- command handlers ------------------------------------------------ */

static cmd_result_t cmd_help(int argc, char *argv[]);

static cmd_result_t cmd_version(int argc, char *argv[])
{
    (void)argc; (void)argv;
    console_write(FW_NAME);
    console_write(" v");
    console_writeln(FW_VERSION_STRING);
    console_writeln(FW_TARGET);
    return CMD_OK;
}

static void print_uptime(uint32_t ms)
{
    const uint32_t s = ms / 1000U;
    console_write_u32(ms);
    console_write(" ms (");
    console_write_u32(s / 3600U);
    console_write(" h ");
    console_write_u32((s / 60U) % 60U);
    console_write(" min ");
    console_write_u32(s % 60U);
    console_writeln(" s)");
}

static cmd_result_t cmd_uptime(int argc, char *argv[])
{
    (void)argc; (void)argv;
    console_write("uptime: ");
    print_uptime(systick_get_ms());
    return CMD_OK;
}

static cmd_result_t cmd_status(int argc, char *argv[])
{
    analog_readings_t a;
    (void)argc; (void)argv;

    console_write("firmware      : v");
    console_writeln(FW_VERSION_STRING);
    console_write("uptime        : ");
    print_uptime(systick_get_ms());
    console_write("clock         : ");
    console_write_u32(rcc_get_sysclk_hz());
    console_writeln(system_clock_ok() ? " Hz (PLL OK)" : " Hz (PLL FAILED, running on HSI)");
    console_write("LED           : ");
    console_writeln(led_control_mode_name());
    console_write("button        : ");
    console_write_u32(button_get_press_count());
    console_write(" presses, ");
    console_write_u32(button_get_edge_count());
    console_writeln(" raw edges");
    console_write("PWM (PA6)     : ");
    console_write(pwm_is_running() ? "running, " : "stopped, ");
    console_write_u32(pwm_get_duty());
    console_write(" %, ");
    console_write_u32(pwm_get_frequency());
    console_writeln(" Hz");
    console_write("VDDA          : ");
    if (analog_read(&a) == FW_OK)
    {
        console_write_u32(a.vdda_mv);
        console_writeln(" mV");
    }
    else
    {
        console_writeln("ADC error");
    }
    console_write("UART RX lost  : ");
    console_write_u32(console_rx_dropped());
    console_writeln(" bytes");
    console_write("tasks         : ");
    console_write_u32(sched_count());
    console_writeln(" (see 'task list')");
    return CMD_OK;
}

static cmd_result_t cmd_led(int argc, char *argv[])
{
    if (argc != 2)                                { return CMD_USAGE; }

    if (cli_streq_nocase(argv[1], "on"))          { led_control_set_mode(LED_MODE_ON); }
    else if (cli_streq_nocase(argv[1], "off"))    { led_control_set_mode(LED_MODE_OFF); }
    else if (cli_streq_nocase(argv[1], "toggle")) { led_control_toggle(); }
    else if (cli_streq_nocase(argv[1], "blink"))  { led_control_set_mode(LED_MODE_BLINK); }
    else                                          { return CMD_USAGE; }

    console_write("LED: ");
    console_writeln(led_control_mode_name());
    return CMD_OK;
}

static cmd_result_t cmd_button(int argc, char *argv[])
{
    if ((argc != 2) || !cli_streq_nocase(argv[1], "count")) { return CMD_USAGE; }

    console_write("presses: ");
    console_write_u32(button_get_press_count());
    console_write(", raw edges: ");
    console_write_u32(button_get_edge_count());
    console_writeln("  (edges > 2 x presses means the contacts bounced)");
    return CMD_OK;
}

static cmd_result_t cmd_adc(int argc, char *argv[])
{
    analog_readings_t a;

    if ((argc != 2) || !cli_streq_nocase(argv[1], "read")) { return CMD_USAGE; }
    if (analog_read(&a) != FW_OK)
    {
        return CMD_FAILED;
    }
    console_write("VDDA      : ");
    console_write_u32(a.vdda_mv);
    console_writeln(" mV");
    console_write("chip temp : about ");
    console_write_i32(a.temp_c);
    console_writeln(" C");
    console_write("A0 (PA0)  : ");
    console_write_u32(a.a0_raw);
    console_write(" raw = ");
    console_write_u32(a.a0_mv);
    console_writeln(" mV  (random if nothing is connected)");
    return CMD_OK;
}

static void print_pwm_state(void)
{
    console_write("PWM: ");
    console_write(pwm_is_running() ? "running" : "stopped");
    console_write(", duty ");
    console_write_u32(pwm_get_duty());
    console_write(" %, ");
    console_write_u32(pwm_get_frequency());
    console_writeln(" Hz");
}

static cmd_result_t cmd_pwm(int argc, char *argv[])
{
    uint32_t value;

    if ((argc == 3) && cli_streq_nocase(argv[1], "set"))
    {
        if (!cli_parse_u32(argv[2], 0U, 100U, &value)) { return CMD_USAGE; }
        (void)pwm_set_duty(value);
    }
    else if ((argc == 3) && cli_streq_nocase(argv[1], "freq"))
    {
        if (!cli_parse_u32(argv[2], PWM_FREQ_MIN_HZ, PWM_FREQ_MAX_HZ, &value)) { return CMD_USAGE; }
        (void)pwm_set_frequency(value);
    }
    else if ((argc == 2) && cli_streq_nocase(argv[1], "stop"))
    {
        pwm_stop();
    }
    else if ((argc == 2) && cli_streq_nocase(argv[1], "status"))
    {
        print_pwm_state();
        const uint32_t m = pwm_measure_duty_permille();
        console_write("measured on PA6: duty ");
        console_write_u32(m / 10U);
        console_put_char('.');
        console_write_u32(m % 10U);
        console_writeln(" %");
        return CMD_OK;
    }
    else
    {
        return CMD_USAGE;
    }
    print_pwm_state();
    return CMD_OK;
}

/* Print text, then spaces up to @p width characters (for table columns). */
static void print_padded(const char *text, uint32_t width)
{
    uint32_t n = 0U;
    console_write(text);
    while (text[n] != '\0')
    {
        n++;
    }
    for (; n < width; n++)
    {
        console_put_char(' ');
    }
}

/* Find a task by name, ignoring case. Returns false if there is none. */
static bool find_task(const char *name, uint32_t *index)
{
    for (uint32_t i = 0U; i < sched_count(); i++)
    {
        if (cli_streq_nocase(sched_get(i)->name, name))
        {
            *index = i;
            return true;
        }
    }
    return false;
}

static cmd_result_t cmd_task(int argc, char *argv[])
{
    if ((argc == 2) && cli_streq_nocase(argv[1], "list"))
    {
        console_writeln("NAME      ON   PERIOD  RUNS");
        for (uint32_t i = 0U; i < sched_count(); i++)
        {
            const sched_task_t *t = sched_get(i);
            print_padded(t->name, 10U);
            print_padded(t->enabled ? "yes" : "no", 5U);
            console_write_u32(t->period_ms);
            console_write(" ms   ");
            console_write_u32(t->run_count);
            console_writeln("");
        }
        return CMD_OK;
    }

    if (argc != 3) { return CMD_USAGE; }

    const bool enable = cli_streq_nocase(argv[1], "enable");
    if (!enable && !cli_streq_nocase(argv[1], "disable")) { return CMD_USAGE; }

    uint32_t index;
    if (!find_task(argv[2], &index))
    {
        console_writeln("error: no such task - see 'task list'");
        return CMD_FAILED;
    }
    if (!enable && cli_streq_nocase(argv[2], "cli"))
    {
        /* Without the cli task nobody could type 'task enable cli' again. */
        console_writeln("error: the cli task cannot be disabled");
        return CMD_FAILED;
    }
    (void)sched_set_enabled(index, enable, s_now_ms);
    console_write(sched_get(index)->name);
    console_writeln(enable ? ": enabled" : ": disabled");
    return CMD_OK;
}

static cmd_result_t cmd_sleep(int argc, char *argv[])
{
    char c;
    (void)argc; (void)argv;

    console_writeln("Sleeping. Press B1 or any key to wake up.");
    console_flush();                        /* let the text go out first */

    const uint32_t edges = button_get_edge_count();
    const uint32_t start = systick_get_ms();

    /* WFI stops the CPU until an interrupt. SysTick wakes it every 1 ms,
     * so check why we woke up and go back to sleep if it was only that.
     * No tasks run in this loop, so the LED and CLI pause too. */
    bool by_key = false;
    while (button_get_edge_count() == edges)
    {
        if (console_read_char(&c))
        {
            by_key = true;
            break;
        }
        __WFI();
    }

    console_write("Woke up by ");
    console_write(by_key ? "a key" : "B1");
    console_write(" after ");
    console_write_u32(systick_get_ms() - start);
    console_writeln(" ms.");
    return CMD_OK;
}

static cmd_result_t cmd_reboot(int argc, char *argv[])
{
    (void)argc; (void)argv;
    console_writeln("rebooting...");
    console_flush();
    NVIC_SystemReset();                     /* CMSIS: software reset, never returns */
    return CMD_OK;
}

static const cli_command_t s_commands[] = {
    { "help",    "help",                         "list the commands",            cmd_help    },
    { "version", "version",                      "firmware version",             cmd_version },
    { "uptime",  "uptime",                       "time since reset",             cmd_uptime  },
    { "status",  "status",                       "short system overview",        cmd_status  },
    { "led",     "led on|off|toggle|blink",      "control LED LD2",              cmd_led     },
    { "button",  "button count",                 "B1 press counter",             cmd_button  },
    { "adc",     "adc read",                     "VDDA, chip temperature, A0",   cmd_adc     },
    { "pwm",     "pwm set <0-100>|freq <20-20000>|stop|status", "PWM on PA6 (D12)", cmd_pwm },
    { "task",    "task list|enable <name>|disable <name>",      "scheduler tasks", cmd_task },
    { "sleep",   "sleep",                        "sleep until B1 or a key",      cmd_sleep   },
    { "reboot",  "reboot",                       "software reset",               cmd_reboot  },
};
#define COMMAND_COUNT   (sizeof(s_commands) / sizeof(s_commands[0]))

static cmd_result_t cmd_help(int argc, char *argv[])
{
    (void)argc; (void)argv;
    console_writeln("Commands:");
    for (size_t i = 0U; i < COMMAND_COUNT; i++)
    {
        console_write("  ");
        console_write(s_commands[i].usage);
        console_write("  -  ");
        console_writeln(s_commands[i].help);
    }
    return CMD_OK;
}

/* ---- running a line ---------------------------------------------------- */

static void run_line(char *line)
{
    char *argv[CLI_MAX_ARGS];
    const int argc = cli_split_words(line, argv, CLI_MAX_ARGS);

    if (argc == 0)
    {
        return;                             /* empty line */
    }
    if (argc < 0)
    {
        console_writeln("error: too many words");
        return;
    }

    for (size_t i = 0U; i < COMMAND_COUNT; i++)
    {
        if (cli_streq_nocase(argv[0], s_commands[i].name))
        {
            const cmd_result_t r = s_commands[i].handler(argc, argv);
            if (r == CMD_USAGE)
            {
                console_write("usage: ");
                console_writeln(s_commands[i].usage);
            }
            else if (r == CMD_FAILED)
            {
                console_writeln("error: command failed");
            }
            return;
        }
    }
    console_write("unknown command '");
    console_write(argv[0]);
    console_writeln("' - type 'help'");
}

void cli_init(void)
{
    cli_line_init(&s_line);
    console_writeln("Type 'help' for commands.");
    console_write(CLI_PROMPT);
}

void cli_print_event(const char *msg, uint32_t value)
{
    console_write("\r\n");
    console_write(msg);
    console_write_u32(value);
    console_write("\r\n" CLI_PROMPT);
    console_write(s_line.buf);              /* show what was being typed again */
}

void cli_service(uint32_t now_ms)
{
    char c;
    s_now_ms = now_ms;

    while (console_read_char(&c))
    {
        switch (cli_line_feed(&s_line, c))
        {
            case CLI_LINE_ECHO:
                console_put_char(c);
                break;
            case CLI_LINE_ERASE:
                console_write("\b \b");     /* back, overwrite with space, back */
                break;
            case CLI_LINE_READY:
                console_write("\r\n");
                run_line(s_line.buf);
                cli_line_clear(&s_line);
                console_write(CLI_PROMPT);
                break;
            case CLI_LINE_TOO_LONG:
                console_writeln("\r\nerror: line too long - ignored");
                cli_line_clear(&s_line);
                console_write(CLI_PROMPT);
                break;
            default:
                break;
        }
    }
}
