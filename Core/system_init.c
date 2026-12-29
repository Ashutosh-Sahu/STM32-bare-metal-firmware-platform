/**
 * @file    system_init.c
 * @brief   CMSIS hooks and board bring-up (see system_init.h).
 *
 * The startup file calls SystemInit() before .data/.bss are set up, so it
 * must not use global variables. The real setup is done in system_init(),
 * which main() calls.
 */
#include "system_init.h"
#include "board.h"
#include "rcc.h"
#include "gpio.h"

/* Required by CMSIS: core clock in Hz. After reset the MCU runs on HSI. */
uint32_t SystemCoreClock = BOARD_HSI_HZ;

static bool s_clock_ok = false;

/* Called by the startup code before main(). Nothing to do here. */
void SystemInit(void)
{
}

/* Called by newlib during startup. We build with -nostartfiles, so the
 * toolchain's version is not linked in and an empty one is needed. */
void _init(void);
void _init(void)
{
}

fw_status_t system_init(void)
{
    /* 1. Clock: 48 MHz from the PLL. Check the real register value too. */
    const fw_status_t clk = rcc_clock_init_48mhz();
    s_clock_ok = (clk == FW_OK) && (rcc_get_sysclk_hz() == BOARD_SYSCLK_HZ);
    SystemCoreClock = rcc_get_sysclk_hz();      /* AHB prescaler is 1 */

    /* 2. LED LD2 on PA5: push-pull output, starts off. */
    const gpio_config_t led_cfg = {
        .mode  = GPIO_MODE_OUTPUT,
        .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_LOW,
        .pull  = GPIO_PULL_NONE,
        .af    = 0U
    };
    const fw_status_t led = gpio_init(BOARD_LED_PORT, BOARD_LED_PIN, &led_cfg);
    gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, false);

    if (!s_clock_ok)
    {
        return (clk != FW_OK) ? clk : FW_ERR_HW;
    }
    return led;
}

bool system_clock_ok(void)
{
    return s_clock_ok;
}
