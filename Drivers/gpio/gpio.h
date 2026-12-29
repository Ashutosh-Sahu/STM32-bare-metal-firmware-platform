/**
 * @file    gpio.h
 * @brief   GPIO driver for STM32F030x8.
 *
 * Each pin is set up through MODER, OTYPER, OSPEEDR, PUPDR and AFR[2]
 * (RM0360, chapter "General-purpose I/Os"). Ports on the STM32F030R8:
 * GPIOA, GPIOB, GPIOC, GPIOD and GPIOF.
 */
#ifndef GPIO_H
#define GPIO_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32f0xx.h"
#include "fw_status.h"

/** MODER values (2 bits per pin). */
typedef enum
{
    GPIO_MODE_INPUT  = 0U,
    GPIO_MODE_OUTPUT = 1U,
    GPIO_MODE_AF     = 2U,      /**< pin is driven by a peripheral (UART, timer) */
    GPIO_MODE_ANALOG = 3U       /**< for ADC inputs */
} gpio_mode_t;

/** OTYPER values (1 bit per pin). */
typedef enum
{
    GPIO_OTYPE_PUSHPULL  = 0U,
    GPIO_OTYPE_OPENDRAIN = 1U
} gpio_otype_t;

/** OSPEEDR values (2 bits per pin). */
typedef enum
{
    GPIO_SPEED_LOW    = 0U,
    GPIO_SPEED_MEDIUM = 1U,
    GPIO_SPEED_HIGH   = 3U
} gpio_speed_t;

/** PUPDR values (2 bits per pin). */
typedef enum
{
    GPIO_PULL_NONE = 0U,
    GPIO_PULL_UP   = 1U,
    GPIO_PULL_DOWN = 2U
} gpio_pull_t;

/** Everything needed to set up one pin. */
typedef struct
{
    gpio_mode_t  mode;
    gpio_otype_t otype;
    gpio_speed_t speed;
    gpio_pull_t  pull;
    uint8_t      af;    /**< alternate function 0..7, used in GPIO_MODE_AF only */
} gpio_config_t;

/**
 * @brief  Turn on the port clock and configure one pin.
 * @return FW_ERR_PARAM for a bad port, pin (0..15), AF (0..7) or NULL config.
 */
fw_status_t gpio_init(GPIO_TypeDef *port, uint8_t pin, const gpio_config_t *cfg);

/** @brief  Set an output pin high (true) or low (false). */
void gpio_write(GPIO_TypeDef *port, uint8_t pin, bool high);

/** @brief  Read the level of a pin. */
bool gpio_read(const GPIO_TypeDef *port, uint8_t pin);

/** @brief  Invert an output pin. */
void gpio_toggle(GPIO_TypeDef *port, uint8_t pin);

#endif /* GPIO_H */
