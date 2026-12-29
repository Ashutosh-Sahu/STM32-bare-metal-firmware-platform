/**
 * @file    rcc.c
 * @brief   RCC driver (see rcc.h).
 */
#include "rcc.h"

#define HSI_HZ          8000000UL
#define TIMEOUT_LOOPS   100000UL    /* a few ms: PLL lock takes microseconds */

/* Wait until (*reg & mask) == expected. Gives up after TIMEOUT_LOOPS. */
static fw_status_t wait_for(volatile const uint32_t *reg, uint32_t mask, uint32_t expected)
{
    for (uint32_t i = 0U; i < TIMEOUT_LOOPS; i++)
    {
        if (((*reg) & mask) == expected)
        {
            return FW_OK;
        }
    }
    return FW_ERR_TIMEOUT;
}

fw_status_t rcc_clock_init_48mhz(void)
{
    /* 1. HSI is on after reset, but make sure. */
    RCC->CR |= RCC_CR_HSION;
    if (wait_for(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY) != FW_OK)
    {
        return FW_ERR_TIMEOUT;
    }

    /* 2. Flash needs 1 wait state above 24 MHz. Set it BEFORE speeding up,
     *    otherwise the CPU would read Flash too fast. Also enable prefetch. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY | FLASH_ACR_PRFTBE;

    /* 3. PLL: source HSI/2 = 4 MHz, multiply by 12 = 48 MHz.
     *    The PLL must be off while it is configured. */
    RCC->CR &= ~RCC_CR_PLLON;
    if (wait_for(&RCC->CR, RCC_CR_PLLRDY, 0U) != FW_OK)
    {
        return FW_ERR_TIMEOUT;
    }
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLMUL | RCC_CFGR_HPRE | RCC_CFGR_PPRE))
              | RCC_CFGR_PLLSRC_HSI_DIV2 | RCC_CFGR_PLLMUL12;

    /* 4. Start the PLL and wait until it is locked. */
    RCC->CR |= RCC_CR_PLLON;
    if (wait_for(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY) != FW_OK)
    {
        return FW_ERR_TIMEOUT;
    }

    /* 5. Use the PLL as system clock and check that the switch happened. */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    return wait_for(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL);
}

uint32_t rcc_get_sysclk_hz(void)
{
    const uint32_t cfgr = RCC->CFGR;

    if ((cfgr & RCC_CFGR_SWS) == RCC_CFGR_SWS_HSI)
    {
        return HSI_HZ;
    }
    if (((cfgr & RCC_CFGR_SWS) == RCC_CFGR_SWS_PLL) &&
        ((cfgr & RCC_CFGR_PLLSRC) == RCC_CFGR_PLLSRC_HSI_DIV2))
    {
        /* PLLMUL field value n means "multiply by n + 2" (max 16). */
        uint32_t mul = ((cfgr & RCC_CFGR_PLLMUL) >> RCC_CFGR_PLLMUL_Pos) + 2U;
        if (mul > 16U)
        {
            mul = 16U;
        }
        return (HSI_HZ / 2U) * mul;
    }
    return 0U;      /* HSE is not used by this firmware */
}

void rcc_periph_clock_enable(rcc_bus_t bus, uint32_t mask)
{
    if (bus == RCC_BUS_AHB)       { RCC->AHBENR  |= mask; (void)RCC->AHBENR; }
    else if (bus == RCC_BUS_APB1) { RCC->APB1ENR |= mask; (void)RCC->APB1ENR; }
    else                          { RCC->APB2ENR |= mask; (void)RCC->APB2ENR; }
    /* The read-back makes sure the clock is running before the caller
     * touches the peripheral's registers. */
}

fw_status_t rcc_gpio_clock_enable(const GPIO_TypeDef *port)
{
    uint32_t mask;

    if (port == GPIOA)      { mask = RCC_AHBENR_GPIOAEN; }
    else if (port == GPIOB) { mask = RCC_AHBENR_GPIOBEN; }
    else if (port == GPIOC) { mask = RCC_AHBENR_GPIOCEN; }
    else if (port == GPIOD) { mask = RCC_AHBENR_GPIODEN; }
    else if (port == GPIOF) { mask = RCC_AHBENR_GPIOFEN; }
    else                    { return FW_ERR_PARAM; }

    rcc_periph_clock_enable(RCC_BUS_AHB, mask);
    return FW_OK;
}
