/**
 * @file    system_init.c
 * @brief   CMSIS system hooks and the board bring-up sequence.
 *
 * The ST startup file calls SystemInit() before .data/.bss are initialised,
 * so SystemInit() must not touch global variables. All real configuration
 * happens later in system_init(), called from main().
 */
#include "system_init.h"
#include "board.h"
#include "rcc.h"
#include "gpio.h"

/* CMSIS-required global: core clock in Hz. Reset value = HSI. */
uint32_t SystemCoreClock = BOARD_HSI_HZ;

static bool     s_clock_ok    = false;
static uint32_t s_reset_flags = 0U;

/* CMSIS hook called from Reset_Handler. Runs from HSI after reset;
 * nothing to do here on purpose (see file comment). */
void SystemInit(void)
{
}

/* Called by newlib's __libc_init_array() (from the startup file). The
 * build uses -nostartfiles, so the toolchain's crti.o version is absent;
 * this firmware has no extra init code, so the hook is intentionally empty. */
void _init(void);
void _init(void)
{
}

/* CMSIS hook: recompute SystemCoreClock from the RCC registers. */
void SystemCoreClockUpdate(void)
{
    SystemCoreClock = rcc_get_hclk_hz();
}

fw_status_t system_init(void)
{
    fw_status_t result = FW_OK;

    /* 0. Why did we reset? Read and clear the flags before anything else. */
    s_reset_flags = rcc_take_reset_flags();

    /* 1. Clock tree. Verify with the live registers, not just the return code. */
    const fw_status_t clk = rcc_clock_init_48mhz();
    s_clock_ok = (clk == FW_OK) && (rcc_get_sysclk_hz() == BOARD_SYSCLK_HZ);
    if (!s_clock_ok)
    {
        result = (clk != FW_OK) ? clk : FW_ERR_HW;
    }
    SystemCoreClockUpdate();

    /* 2. User LED LD2: push-pull output, low speed is plenty for an LED. */
    const gpio_config_t led_cfg = {
        .mode  = GPIO_MODE_OUTPUT,
        .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_LOW,
        .pull  = GPIO_PULL_NONE,
        .af    = 0U
    };
    /* Port clock first: register writes to an unclocked GPIO are ignored.
     * Then define the output level before MODER turns the driver on. */
    (void)rcc_gpio_clock_enable(BOARD_LED_PORT);
    gpio_write(BOARD_LED_PORT, BOARD_LED_PIN, false);
    const fw_status_t led = gpio_init(BOARD_LED_PORT, BOARD_LED_PIN, &led_cfg);
    if ((led != FW_OK) && (result == FW_OK))
    {
        result = led;
    }

    return result;
}

bool system_clock_ok(void)
{
    return s_clock_ok;
}

uint32_t system_reset_flags(void)
{
    return s_reset_flags;
}
