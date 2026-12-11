/**
 * @file    button.c
 * @brief   User button B1 implementation (see button.h).
 */
#include "button.h"
#include "board.h"
#include "gpio.h"
#include "exti.h"
#include "debounce.h"

/* EXTI below the SysTick timebase (0): timestamps stay accurate. */
#define BUTTON_EXTI_PRIORITY    2U

/* Shared with the ISR. Each is a single 32-bit (or byte) access on
 * Cortex-M0, written by one context only (see comments). */
static volatile bool     s_activity   = false;  /* ISR sets, main clears. */
static volatile uint32_t s_edge_count = 0U;     /* ISR writes, main reads. */

/* Main-loop only. */
static debounce_t s_debounce;
static uint32_t   s_press_count = 0U;

static bool button_raw_pressed(void)
{
    const bool level = gpio_read(BOARD_BUTTON_PORT, BOARD_BUTTON_PIN);
#if BOARD_BUTTON_ACTIVE_LOW
    return !level;
#else
    return level;
#endif
}

/* Interrupt context: keep it minimal. */
static void button_exti_callback(uint8_t line)
{
    (void)line;
    s_edge_count++;
    s_activity = true;
}

fw_status_t button_init(uint32_t now_ms)
{
    const gpio_config_t cfg = {
        .mode  = GPIO_MODE_INPUT,
        .otype = GPIO_OTYPE_PUSHPULL,   /* unused for inputs */
        .speed = GPIO_SPEED_LOW,        /* unused for inputs */
        .pull  = GPIO_PULL_NONE,        /* board has an external pull-up */
        .af    = 0U
    };

    fw_status_t st = gpio_init(BOARD_BUTTON_PORT, BOARD_BUTTON_PIN, &cfg);
    if (st != FW_OK)
    {
        return st;
    }

    debounce_init(&s_debounce, button_raw_pressed(), BUTTON_DEBOUNCE_MS, now_ms);

    return exti_gpio_config(BOARD_BUTTON_PORT, BOARD_BUTTON_PIN, EXTI_TRIGGER_BOTH,
                            button_exti_callback, BUTTON_EXTI_PRIORITY);
}

button_event_t button_process(uint32_t now_ms)
{
    if (!s_activity && !debounce_is_settling(&s_debounce))
    {
        return BUTTON_EVENT_NONE;           /* Idle: nothing to do. */
    }

    /* Clear the flag BEFORE sampling: an edge after the sample sets it
     * again, so the next call looks at the pin once more. */
    s_activity = false;

    switch (debounce_update(&s_debounce, button_raw_pressed(), now_ms))
    {
        case DEBOUNCE_EVT_PRESSED:
            s_press_count++;
            return BUTTON_EVENT_PRESSED;
        case DEBOUNCE_EVT_RELEASED:
            return BUTTON_EVENT_RELEASED;
        default:
            return BUTTON_EVENT_NONE;
    }
}

uint32_t button_get_press_count(void)
{
    return s_press_count;
}

uint32_t button_get_edge_count(void)
{
    return s_edge_count;
}

bool button_is_pressed(void)
{
    return debounce_is_active(&s_debounce);
}
