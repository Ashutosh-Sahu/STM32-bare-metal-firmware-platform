/**
 * @file    button.c
 * @brief   User button B1 (see button.h).
 */
#include "button.h"
#include "board.h"
#include "gpio.h"
#include "exti.h"
#include "debounce.h"

#define BUTTON_IRQ_PRIORITY     2U

/* Shared with the interrupt, so volatile. */
static volatile bool     s_activity   = false;  /* interrupt sets, main loop clears */
static volatile uint32_t s_edge_count = 0U;

static debounce_t s_debounce;
static uint32_t   s_press_count = 0U;

/* B1 pulls PC13 to ground, so the pin reads 0 while the button is pressed. */
static bool button_is_down(void)
{
    return !gpio_read(BOARD_BUTTON_PORT, BOARD_BUTTON_PIN);
}

/* Interrupt context: keep it tiny. */
static void on_button_edge(void)
{
    s_edge_count++;
    s_activity = true;
}

fw_status_t button_init(uint32_t now_ms)
{
    /* No internal pull-up needed: the Nucleo board has one on PC13. */
    const gpio_config_t cfg = {
        .mode = GPIO_MODE_INPUT, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_LOW, .pull = GPIO_PULL_NONE, .af = 0U
    };

    const fw_status_t st = gpio_init(BOARD_BUTTON_PORT, BOARD_BUTTON_PIN, &cfg);
    if (st != FW_OK)
    {
        return st;
    }
    debounce_init(&s_debounce, button_is_down(), BUTTON_DEBOUNCE_MS, now_ms);

    return exti_gpio_config(BOARD_BUTTON_PORT, BOARD_BUTTON_PIN, EXTI_TRIGGER_BOTH,
                            on_button_edge, BUTTON_IRQ_PRIORITY);
}

bool button_process(uint32_t now_ms)
{
    /* Nothing happened and nothing is settling: skip. */
    if (!s_activity && !debounce_is_settling(&s_debounce))
    {
        return false;
    }

    /* Clear the flag BEFORE reading the pin. An edge after the read sets
     * it again, so that edge is looked at next time and never missed. */
    s_activity = false;

    if (debounce_update(&s_debounce, button_is_down(), now_ms) == DEBOUNCE_EVT_PRESSED)
    {
        s_press_count++;
        return true;
    }
    return false;
}

uint32_t button_get_press_count(void)
{
    return s_press_count;
}

uint32_t button_get_edge_count(void)
{
    return s_edge_count;
}
