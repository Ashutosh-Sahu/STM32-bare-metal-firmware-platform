/**
 * @file    rcc.c
 * @brief   Register-level RCC driver implementation (see rcc.h).
 */
#include "rcc.h"

/* HSI RC oscillator frequency (RM0360: 8 MHz factory-trimmed). */
#define RCC_HSI_HZ              8000000UL

/* Generous poll limits: PLL lock and clock switch take microseconds;
 * these allow several milliseconds even when running from HSI. */
#define RCC_TIMEOUT_LOOPS       100000UL

/* PLL multiplication factor x12, PLLMUL field = 12 - 2 = 10 (0xA). */
#define RCC_PLL_MUL_48MHZ       RCC_CFGR_PLLMUL12

/* AHB prescaler divide shift, indexed by HPRE[3:0] (RM0360 RCC_CFGR). */
static const uint8_t s_ahb_shift[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9 };
/* APB prescaler divide shift, indexed by PPRE[2:0]. */
static const uint8_t s_apb_shift[8]  = { 0, 0, 0, 0, 1, 2, 3, 4 };

/* Poll until (reg & mask) == expected, or the loop budget expires. */
static fw_status_t rcc_wait(volatile const uint32_t *reg, uint32_t mask, uint32_t expected)
{
    uint32_t loops = RCC_TIMEOUT_LOOPS;

    while (((*reg) & mask) != expected)
    {
        if (loops == 0U)
        {
            return FW_ERR_TIMEOUT;
        }
        loops--;
    }
    return FW_OK;
}

/* Fall back to the reset-default clock: HSI as SYSCLK, PLL off, 0 wait states. */
static void rcc_fallback_to_hsi(void)
{
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
    (void)rcc_wait(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_HSI);

    RCC->CR &= ~RCC_CR_PLLON;

    /* Latency may only be lowered after the clock has been lowered. */
    FLASH->ACR &= ~FLASH_ACR_LATENCY;

    SystemCoreClock = rcc_get_hclk_hz();
}

fw_status_t rcc_clock_init_48mhz(void)
{
    /* 1. Make sure HSI is running (it is after reset, but be explicit). */
    RCC->CR |= RCC_CR_HSION;
    if (rcc_wait(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY) != FW_OK)
    {
        return FW_ERR_TIMEOUT;
    }

    /* 2. PLL must not be the SYSCLK source while we reprogram it. */
    if ((RCC->CFGR & RCC_CFGR_SWS) == RCC_CFGR_SWS_PLL)
    {
        RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
        if (rcc_wait(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_HSI) != FW_OK)
        {
            return FW_ERR_TIMEOUT;
        }
    }

    /* 3. Stop the PLL and wait until it reports unlocked. */
    RCC->CR &= ~RCC_CR_PLLON;
    if (rcc_wait(&RCC->CR, RCC_CR_PLLRDY, 0U) != FW_OK)
    {
        return FW_ERR_TIMEOUT;
    }

    /* 4. 24 MHz < SYSCLK <= 48 MHz needs 1 wait state (RM0360 FLASH_ACR).
     *    Raise latency BEFORE raising the clock, and read it back. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY | FLASH_ACR_PRFTBE;
    if ((FLASH->ACR & FLASH_ACR_LATENCY) == 0U)
    {
        return FW_ERR_HW;
    }

    /* 5. PLL source = HSI/2 (4 MHz), x12 = 48 MHz. AHB and APB undivided. */
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLMUL | RCC_CFGR_HPRE | RCC_CFGR_PPRE))
              | RCC_CFGR_PLLSRC_HSI_DIV2
              | RCC_PLL_MUL_48MHZ;

    /* 6. Start the PLL and wait for lock. */
    RCC->CR |= RCC_CR_PLLON;
    if (rcc_wait(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY) != FW_OK)
    {
        rcc_fallback_to_hsi();
        return FW_ERR_TIMEOUT;
    }

    /* 7. Select PLL as SYSCLK and confirm with the switch-status bits. */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    if (rcc_wait(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL) != FW_OK)
    {
        rcc_fallback_to_hsi();
        return FW_ERR_TIMEOUT;
    }

    SystemCoreClock = rcc_get_hclk_hz();
    return FW_OK;
}

uint32_t rcc_get_sysclk_hz(void)
{
    const uint32_t cfgr = RCC->CFGR;

    switch (cfgr & RCC_CFGR_SWS)
    {
        case RCC_CFGR_SWS_HSI:
            return RCC_HSI_HZ;

        case RCC_CFGR_SWS_PLL:
        {
            /* PLLMUL field value n means multiply by (n + 2), capped at 16. */
            uint32_t mul = ((cfgr & RCC_CFGR_PLLMUL) >> RCC_CFGR_PLLMUL_Pos) + 2U;
            if (mul > 16U)
            {
                mul = 16U;
            }
            if ((cfgr & RCC_CFGR_PLLSRC) == RCC_CFGR_PLLSRC_HSI_DIV2)
            {
                return (RCC_HSI_HZ / 2U) * mul;
            }
            return 0U;  /* HSE is never enabled by this firmware. */
        }

        default:
            return 0U;  /* HSE selected: not used on this board setup. */
    }
}

uint32_t rcc_get_hclk_hz(void)
{
    const uint32_t hpre = (RCC->CFGR & RCC_CFGR_HPRE) >> RCC_CFGR_HPRE_Pos;
    return rcc_get_sysclk_hz() >> s_ahb_shift[hpre];
}

uint32_t rcc_get_pclk_hz(void)
{
    const uint32_t ppre = (RCC->CFGR & RCC_CFGR_PPRE) >> RCC_CFGR_PPRE_Pos;
    return rcc_get_hclk_hz() >> s_apb_shift[ppre];
}

uint32_t rcc_get_timer_clk_hz(void)
{
    const uint32_t ppre = (RCC->CFGR & RCC_CFGR_PPRE) >> RCC_CFGR_PPRE_Pos;
    const uint32_t pclk = rcc_get_pclk_hz();
    return (s_apb_shift[ppre] == 0U) ? pclk : (2U * pclk);
}

uint32_t rcc_take_reset_flags(void)
{
    const uint32_t flags = RCC->CSR & RCC_RESET_FLAGS_MASK;
    RCC->CSR |= RCC_CSR_RMVF;
    return flags;
}

/* Return a pointer to the enable register for a bus, or NULL. */
static volatile uint32_t *rcc_enable_reg(rcc_bus_t bus)
{
    switch (bus)
    {
        case RCC_BUS_AHB:  return &RCC->AHBENR;
        case RCC_BUS_APB1: return &RCC->APB1ENR;
        case RCC_BUS_APB2: return &RCC->APB2ENR;
        default:           return 0;
    }
}

fw_status_t rcc_periph_clock_enable(rcc_bus_t bus, uint32_t mask)
{
    volatile uint32_t *reg = rcc_enable_reg(bus);

    if ((reg == 0) || (mask == 0U))
    {
        return FW_ERR_PARAM;
    }
    *reg |= mask;
    /* Read back: guarantees the clock is running before the first access
     * to the peripheral (a few AHB cycles are needed after enabling). */
    (void)*reg;
    return FW_OK;
}

fw_status_t rcc_periph_clock_disable(rcc_bus_t bus, uint32_t mask)
{
    volatile uint32_t *reg = rcc_enable_reg(bus);

    if ((reg == 0) || (mask == 0U))
    {
        return FW_ERR_PARAM;
    }
    *reg &= ~mask;
    return FW_OK;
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

    return rcc_periph_clock_enable(RCC_BUS_AHB, mask);
}
