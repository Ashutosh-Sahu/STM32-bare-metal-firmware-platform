/**
 * @file    iwdg.c
 * @brief   Independent watchdog driver (see iwdg.h).
 */
#include "iwdg.h"
#include "stm32f0xx.h"
#include "rcc.h"

#define IWDG_KEY_ENABLE         0xCCCCU     /* start the watchdog (and LSI)   */
#define IWDG_KEY_WRITE_ACCESS   0x5555U     /* unlock PR / RLR / WINR         */
#define IWDG_KEY_RELOAD         0xAAAAU     /* reload counter from RLR        */

#define IWDG_PRESCALER_64       4U          /* PR[2:0] = 100b -> /64          */
#define IWDG_RELOAD_2S          1250U       /* 40 kHz / 64 = 625 Hz * 2 s     */

/* The PR/RLR update crosses into the slow LSI domain (several LSI cycles,
 * ~100s of us). This bound is generous at 48 MHz. */
#define IWDG_TIMEOUT_LOOPS      200000UL

static bool s_running = false;

fw_status_t iwdg_start(void)
{
    /* Freeze the watchdog while a debugger halts the core. */
    (void)rcc_periph_clock_enable(RCC_BUS_APB2, RCC_APB2ENR_DBGMCUEN);
    DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_IWDG_STOP;

    IWDG->KR = IWDG_KEY_ENABLE;             /* also switches the LSI on */
    s_running = true;                       /* from here on it can NOT be stopped */
    IWDG->KR = IWDG_KEY_WRITE_ACCESS;
    IWDG->PR  = IWDG_PRESCALER_64;
    IWDG->RLR = IWDG_RELOAD_2S;

    /* Wait until both values are latched in the LSI domain. */
    uint32_t loops = IWDG_TIMEOUT_LOOPS;
    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U)
    {
        if (loops-- == 0U)
        {
            /* Running with the reset defaults (/4, 0xFFF: ~0.4 s). The
             * caller must keep refreshing; report the problem. */
            IWDG->KR = IWDG_KEY_RELOAD;
            return FW_ERR_TIMEOUT;
        }
    }

    IWDG->KR = IWDG_KEY_RELOAD;
    return FW_OK;
}

void iwdg_refresh(void)
{
    IWDG->KR = IWDG_KEY_RELOAD;             /* harmless if not started */
}

bool iwdg_is_running(void)
{
    return s_running;
}
