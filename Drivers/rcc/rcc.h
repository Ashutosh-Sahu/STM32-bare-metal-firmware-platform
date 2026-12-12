/**
 * @file    rcc.h
 * @brief   Register-level RCC (Reset and Clock Control) driver for STM32F030x8.
 *
 * Clock tree configured by rcc_clock_init_48mhz():
 *
 *   HSI 8 MHz --> /2 --> PLL x12 --> SYSCLK 48 MHz --> AHB /1 --> HCLK 48 MHz
 *                                                   --> APB /1 --> PCLK 48 MHz
 *
 * Reference: RM0360 (STM32F030x4/x6/x8/xC reference manual), section "Reset
 * and clock control (RCC)" and "Flash memory" (read latency).
 */
#ifndef RCC_H
#define RCC_H

#include <stdint.h>
#include "stm32f0xx.h"
#include "fw_status.h"

/** Bus a peripheral clock-enable bit lives on. */
typedef enum
{
    RCC_BUS_AHB = 0,    /**< RCC->AHBENR  (GPIO, DMA, CRC, ...)          */
    RCC_BUS_APB1,       /**< RCC->APB1ENR (TIM3/6/14, USART2, PWR, ...)  */
    RCC_BUS_APB2        /**< RCC->APB2ENR (SYSCFG, ADC, TIM1/15/16/17...) */
} rcc_bus_t;

/**
 * @brief  Switch SYSCLK to 48 MHz from HSI/2 x 12 via the PLL.
 *
 * Sequence: ensure HSI on -> move SYSCLK to HSI if needed -> stop PLL ->
 * set 1 flash wait state + prefetch -> program PLL -> start PLL -> switch.
 * On any timeout the clock is restored to HSI 8 MHz, flash latency to 0,
 * and FW_ERR_TIMEOUT is returned. SystemCoreClock is updated either way.
 *
 * @return FW_OK when SYSCLK is confirmed (SWS bits) to come from the PLL.
 */
fw_status_t rcc_clock_init_48mhz(void);

/** @brief  SYSCLK frequency in Hz, decoded from the live RCC registers. */
uint32_t rcc_get_sysclk_hz(void);

/** @brief  HCLK (AHB / core) frequency in Hz, decoded from RCC registers. */
uint32_t rcc_get_hclk_hz(void);

/** @brief  PCLK (APB) frequency in Hz, decoded from RCC registers. */
uint32_t rcc_get_pclk_hz(void);

/**
 * @brief  Clock fed to the APB timers (TIM1/3/6/14/15/16/17).
 *         RM0360: equals PCLK when the APB prescaler is 1, else 2 x PCLK.
 */
uint32_t rcc_get_timer_clk_hz(void);

/** Reset-cause flags from RCC_CSR (several may be set at once). */
#define RCC_RESET_FLAGS_MASK    (RCC_CSR_OBLRSTF | RCC_CSR_PINRSTF | RCC_CSR_PORRSTF | \
                                 RCC_CSR_SFTRSTF | RCC_CSR_IWDGRSTF | RCC_CSR_WWDGRSTF | \
                                 RCC_CSR_LPWRRSTF)

/**
 * @brief  Read the reset-cause flags, then clear them (RMVF) so the next
 *         reset reports only its own cause. Call once, early at boot.
 * @return RCC_CSR masked with RCC_RESET_FLAGS_MASK.
 */
uint32_t rcc_take_reset_flags(void);

/**
 * @brief  Enable a peripheral clock.
 * @param  bus   Bus register holding the enable bit.
 * @param  mask  CMSIS enable mask, e.g. RCC_APB1ENR_USART2EN.
 */
fw_status_t rcc_periph_clock_enable(rcc_bus_t bus, uint32_t mask);

/** @brief  Disable a peripheral clock (same arguments as enable). */
fw_status_t rcc_periph_clock_disable(rcc_bus_t bus, uint32_t mask);

/**
 * @brief  Enable the AHB clock of a GPIO port.
 * @return FW_ERR_PARAM if @p port is not GPIOA/B/C/D/F.
 */
fw_status_t rcc_gpio_clock_enable(const GPIO_TypeDef *port);

#endif /* RCC_H */
