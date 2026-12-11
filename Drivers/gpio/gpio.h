/**
 * @file    gpio.h
 * @brief   Register-level GPIO driver for STM32F030x8.
 *
 * Ports available on STM32F030R8 (LQFP64): GPIOA, GPIOB, GPIOC, GPIOD, GPIOF.
 * Each pin is configured through MODER, OTYPER, OSPEEDR, PUPDR and AFR[2]
 * (RM0360, "General-purpose I/Os (GPIO)"). Alternate functions are AF0..AF7.
 */
#ifndef GPIO_H
#define GPIO_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32f0xx.h"
#include "fw_status.h"

#define GPIO_PIN_COUNT      16U
#define GPIO_AF_MAX         7U

/** MODER field values. */
typedef enum
{
    GPIO_MODE_INPUT  = 0U,
    GPIO_MODE_OUTPUT = 1U,
    GPIO_MODE_AF     = 2U,
    GPIO_MODE_ANALOG = 3U
} gpio_mode_t;

/** OTYPER bit values. */
typedef enum
{
    GPIO_OTYPE_PUSHPULL  = 0U,
    GPIO_OTYPE_OPENDRAIN = 1U
} gpio_otype_t;

/** OSPEEDR field values (RM0360: x0 = low, 01 = medium, 11 = high). */
typedef enum
{
    GPIO_SPEED_LOW    = 0U,
    GPIO_SPEED_MEDIUM = 1U,
    GPIO_SPEED_HIGH   = 3U
} gpio_speed_t;

/** PUPDR field values. */
typedef enum
{
    GPIO_PULL_NONE = 0U,
    GPIO_PULL_UP   = 1U,
    GPIO_PULL_DOWN = 2U
} gpio_pull_t;

/** Complete configuration for one pin. */
typedef struct
{
    gpio_mode_t  mode;
    gpio_otype_t otype;   /**< Ignored for input/analog.            */
    gpio_speed_t speed;   /**< Ignored for input/analog.            */
    gpio_pull_t  pull;
    uint8_t      af;      /**< 0..7, used only when mode == GPIO_MODE_AF. */
} gpio_config_t;

/**
 * @brief  Enable the port clock and apply a full pin configuration.
 * @return FW_ERR_PARAM for an invalid port, pin, AF number or NULL config.
 */
fw_status_t gpio_init(GPIO_TypeDef *port, uint8_t pin, const gpio_config_t *cfg);

/** @brief  Change only the pull-up / pull-down setting of a pin. */
fw_status_t gpio_set_pull(GPIO_TypeDef *port, uint8_t pin, gpio_pull_t pull);

/** @brief  Change only the output speed of a pin. */
fw_status_t gpio_set_speed(GPIO_TypeDef *port, uint8_t pin, gpio_speed_t speed);

/** @brief  Select alternate function @p af (0..7) and put the pin in AF mode. */
fw_status_t gpio_set_af(GPIO_TypeDef *port, uint8_t pin, uint8_t af);

/** @brief  Drive an output pin high (true) or low (false). Atomic (BSRR/BRR). */
void gpio_write(GPIO_TypeDef *port, uint8_t pin, bool high);

/** @brief  Read the logic level on a pin (IDR). */
bool gpio_read(const GPIO_TypeDef *port, uint8_t pin);

/** @brief  Invert an output pin. Uses BSRR so other pins are never disturbed. */
void gpio_toggle(GPIO_TypeDef *port, uint8_t pin);

#endif /* GPIO_H */
