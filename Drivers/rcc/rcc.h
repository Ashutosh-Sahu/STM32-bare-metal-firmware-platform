/**
 * @file    rcc.h
 * @brief   RCC (Reset and Clock Control) driver for STM32F030x8.
 *
 * Clock tree set up by rcc_clock_init_48mhz():
 *
 *   HSI 8 MHz --> /2 --> PLL x12 --> SYSCLK 48 MHz --> AHB /1 --> HCLK 48 MHz
 *                                                   --> APB /1 --> PCLK 48 MHz
 *
 * Reference: RM0360, chapters "Reset and clock control" and "Flash memory".
 */
#ifndef RCC_H
#define RCC_H

#include <stdint.h>
#include "stm32f0xx.h"
#include "fw_status.h"

/** Which RCC enable register a peripheral clock bit is in. */
typedef enum
{
    RCC_BUS_AHB = 0,    /**< RCC->AHBENR  (GPIO ports)               */
    RCC_BUS_APB1,       /**< RCC->APB1ENR (TIM3, TIM6, USART2)       */
    RCC_BUS_APB2        /**< RCC->APB2ENR (SYSCFG, ADC)              */
} rcc_bus_t;

/**
 * @brief  Switch SYSCLK to 48 MHz (HSI/2 x 12 through the PLL).
 * @return FW_OK, or FW_ERR_TIMEOUT if the PLL or clock switch did not
 *         respond (the MCU then stays on HSI 8 MHz).
 */
fw_status_t rcc_clock_init_48mhz(void);

/** @brief  SYSCLK in Hz, worked out from the RCC registers. */
uint32_t rcc_get_sysclk_hz(void);

/** @brief  Turn on a peripheral clock, e.g. (RCC_BUS_APB1, RCC_APB1ENR_TIM3EN). */
void rcc_periph_clock_enable(rcc_bus_t bus, uint32_t mask);

/** @brief  Turn on the clock of GPIO port A, B, C, D or F. */
fw_status_t rcc_gpio_clock_enable(const GPIO_TypeDef *port);

#endif /* RCC_H */
