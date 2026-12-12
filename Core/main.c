/**
 * @file    main.c
 * @brief   Application entry point.
 *
 * Milestone 5 (Day 5): interrupt-driven UART RX into a 128-byte ring buffer.
 *
 *   - Boot banner at 115200 8N1: firmware version, reset cause and the
 *     clock frequencies decoded from the RCC registers.
 *   - Every received character is echoed back (Enter -> new line,
 *     Backspace erases). '?' prints live statistics instead.
 *   - '#' pauses reading the RX buffer for 5 s (test hook): characters
 *     typed or pasted meanwhile are stored by the ISR; anything beyond
 *     128 bytes is dropped and counted as an RX-buffer overflow.
 *   - Each debounced B1 press prints the press and raw-edge counters and
 *     switches the LD2 timing source (as in Day 3: TIM6 1 Hz / soft 4 Hz).
 *   - TIM6 vs SysTick cross-check every 10 s; on failure a message is
 *     printed and LD2 is held ON.
 *
 * TX is still polled (blocking ~87 us per character at 115200). Because RX
 * is buffered by the ISR, bytes arriving during long prints are no longer
 * lost (up to the buffer size).
 */
#include <stdbool.h>
#include <stdint.h>
#include "stm32f0xx.h"
#include "board.h"
#include "version.h"
#include "system_init.h"
#include "rcc.h"
#include "gpio.h"
#include "systick.h"
#include "timer_periodic.h"
#include "usart.h"
#include "button.h"
#include "console.h"
#include "soft_timer.h"
#include "ring_buffer.h"

#define TICK_HZ                     1000U
#define FAULT_BLINK_HALF_PERIOD_MS  100U
#define TIM6_PERIOD_US              500000U
#define TIM6_NVIC_PRIORITY          1U
#define SOFT_BLINK_HALF_PERIOD_MS   125U
#define CROSSCHECK_WINDOW_MS        10000U
#define CROSSCHECK_EXPECTED         (CROSSCHECK_WINDOW_MS / (TIM6_PERIOD_US / 1000U))
#define CROSSCHECK_TOLERANCE        1U
#define RX_PAUSE_MS                 5000U

typedef enum
{
    LED_SOURCE_TIM6 = 0,
    LED_SOURCE_SOFT_TIMER
} led_source_t;

static volatile bool s_tim6_event = false;      /* ISR sets, main clears. */
static uint32_t      s_reset_flags = 0U;

static void on_tim6_period(void)
{
    s_tim6_event = true;
}

static void fault_blink_forever(void)
{
    soft_timer_t blink;
    soft_timer_start(&blink, systick_get_ms(), FAULT_BLINK_HALF_PERIOD_MS, SOFT_TIMER_PERIODIC);
    for (;;)
    {
        if (soft_timer_expired(&blink, systick_get_ms()))
        {
            gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
        }
    }
}

static void print_reset_cause(uint32_t flags)
{
    console_write("Reset cause      :");
    if (flags == 0U)                        { console_write(" none recorded"); }
    if ((flags & RCC_CSR_PORRSTF) != 0U)    { console_write(" POWER-ON"); }
    if ((flags & RCC_CSR_PINRSTF) != 0U)    { console_write(" NRST-PIN"); }
    if ((flags & RCC_CSR_SFTRSTF) != 0U)    { console_write(" SOFTWARE"); }
    if ((flags & RCC_CSR_IWDGRSTF) != 0U)   { console_write(" IWDG"); }
    if ((flags & RCC_CSR_WWDGRSTF) != 0U)   { console_write(" WWDG"); }
    if ((flags & RCC_CSR_LPWRRSTF) != 0U)   { console_write(" LOW-POWER"); }
    if ((flags & RCC_CSR_OBLRSTF) != 0U)    { console_write(" OPTION-BYTE"); }
    console_write(" (RCC_CSR=");
    console_write_hex(flags);
    console_writeln(")");
}

static void print_banner(void)
{
    console_writeln("");
    console_writeln("==================================================");
    console_writeln(FW_NAME);
    console_write("Version ");
    console_write(FW_VERSION_STRING);
    console_write("  built ");
    console_writeln(FW_BUILD_DATE);
    console_writeln(FW_TARGET);
    console_writeln("==================================================");
    print_reset_cause(s_reset_flags);
    console_write_kv("SYSCLK [Hz]      : ", rcc_get_sysclk_hz());
    console_write_kv("HCLK   [Hz]      : ", rcc_get_hclk_hz());
    console_write_kv("PCLK   [Hz]      : ", rcc_get_pclk_hz());
    console_write_kv("USART2 BRR       : ", USART2->BRR);
    console_write_kv("USART2 baud      : ", usart_get_actual_baud(USART2));
    console_write_kv("TIM6 period [us] : ", timer_periodic_get_period_us());
    console_writeln("Type to echo. '?' = statistics. '#' = pause RX reading 5 s.");
    console_writeln("B1 = switch LED source.");
}

static void print_stats(led_source_t source)
{
    const usart_errors_t     err = usart_get_errors(USART2);
    const console_rx_stats_t rx  = console_rx_stats();
    console_writeln("");
    console_write_kv("uptime [ms]      : ", systick_get_ms());
    print_reset_cause(s_reset_flags);
    console_write_kv("button presses   : ", button_get_press_count());
    console_write_kv("button raw edges : ", button_get_edge_count());
    console_write_kv("TIM6 interrupts  : ", timer_periodic_get_count());
    console_writeln(source == LED_SOURCE_TIM6 ? "LED source       : TIM6 (1 Hz)"
                                              : "LED source       : soft timer (4 Hz)");
    console_write_kv("UART overrun     : ", err.overrun);
    console_write_kv("UART framing     : ", err.framing);
    console_write_kv("UART noise       : ", err.noise);
    console_write_kv("RX buffer size   : ", CONSOLE_RX_BUFFER_SIZE);
    console_write_kv("RX buffered now  : ", rx.buffered);
    console_write_kv("RX buffer peak   : ", rx.peak);
    console_write_kv("RX buffer dropped: ", rx.dropped);
}

/* Returns true if the character requests the RX pause test. */
static bool handle_rx_char(char c, led_source_t source)
{
    switch (c)
    {
        case '?':
            print_stats(source);
            break;
        case '#':
            console_writeln("\r\n[RX pause] not reading for 5 s - type or paste now...");
            return true;
        case '\r':                          /* Enter (terminal sends CR) */
            console_write("\r\n");
            break;
        case '\n':                          /* ignore LF of a CR LF pair */
            break;
        case '\b':
        case 0x7F:                          /* Backspace / DEL */
            console_write("\b \b");
            break;
        default:
            console_put_char(c);
            break;
    }
    return false;
}

static void crosscheck_failed_forever(uint32_t delta)
{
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

int main(void)
{
    s_reset_flags = rcc_take_reset_flags();

    (void)system_init();
    (void)systick_init(SystemCoreClock, TICK_HZ);

    if (!system_clock_ok())
    {
        fault_blink_forever();          /* UART baud would be wrong too. */
    }

    if (console_init() != FW_OK)
    {
        fault_blink_forever();
    }

    (void)button_init(systick_get_ms());

    if (timer_periodic_init(TIM6_PERIOD_US, on_tim6_period, TIM6_NVIC_PRIORITY) != FW_OK)
    {
        console_writeln("[ERROR] TIM6 init failed");
        fault_blink_forever();
    }
    timer_periodic_start();

    print_banner();

    led_source_t source = LED_SOURCE_TIM6;
    soft_timer_t soft_blink = { 0 };            /* not running until mode B */
    soft_timer_t crosscheck;
    soft_timer_t rx_pause = { 0 };              /* running = RX reading paused */
    uint32_t     crosscheck_base = timer_periodic_get_count();
    soft_timer_start(&crosscheck, systick_get_ms(), CROSSCHECK_WINDOW_MS, SOFT_TIMER_PERIODIC);

    for (;;)
    {
        const uint32_t now = systick_get_ms();
        char c;

        /* 1. UART: echo / statistics (skipped while the pause test runs). */
        if (soft_timer_is_running(&rx_pause))
        {
            if (soft_timer_expired(&rx_pause, now))
            {
                const console_rx_stats_t rx = console_rx_stats();
                console_write("[RX pause] done. buffered=");
                console_write_u32(rx.buffered);
                console_write(" dropped(total)=");
                console_write_u32(rx.dropped);
                console_writeln(" - echoing buffered data:");
            }
        }
        else if (console_read_char(&c))
        {
            if (handle_rx_char(c, source))
            {
                soft_timer_start(&rx_pause, now, RX_PAUSE_MS, SOFT_TIMER_ONE_SHOT);
            }
        }

        /* 2. Button: switch LED timing source and report counters. */
        if (button_process(now) == BUTTON_EVENT_PRESSED)
        {
            if (source == LED_SOURCE_TIM6)
            {
                source = LED_SOURCE_SOFT_TIMER;
                soft_timer_start(&soft_blink, now, SOFT_BLINK_HALF_PERIOD_MS, SOFT_TIMER_PERIODIC);
            }
            else
            {
                source = LED_SOURCE_TIM6;
                soft_timer_stop(&soft_blink);
            }
            console_write("\r\n[B1] presses=");
            console_write_u32(button_get_press_count());
            console_write(" raw_edges=");
            console_write_u32(button_get_edge_count());
            console_writeln(source == LED_SOURCE_TIM6 ? " LED=TIM6 1 Hz" : " LED=soft 4 Hz");
        }

        /* 3. TIM6 event. */
        if (s_tim6_event)
        {
            s_tim6_event = false;
            if (source == LED_SOURCE_TIM6)
            {
                gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
            }
        }

        /* 4. Soft-timer blink. */
        if (soft_timer_expired(&soft_blink, now))
        {
            gpio_toggle(BOARD_LED_PORT, BOARD_LED_PIN);
        }

        /* 5. TIM6 vs SysTick cross-check. */
        if (soft_timer_expired(&crosscheck, now))
        {
            const uint32_t count = timer_periodic_get_count();
            const uint32_t delta = count - crosscheck_base;
            crosscheck_base = count;

            if ((delta + CROSSCHECK_TOLERANCE < CROSSCHECK_EXPECTED) ||
                (delta > CROSSCHECK_EXPECTED + CROSSCHECK_TOLERANCE))
            {
                crosscheck_failed_forever(delta);
            }
        }
    }
}
