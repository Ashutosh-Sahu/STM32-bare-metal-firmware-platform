/**
 * @file    gpio.c
 * @brief   Register-level GPIO driver implementation (see gpio.h).
 */
#include "gpio.h"
#include "rcc.h"

static bool gpio_port_is_valid(const GPIO_TypeDef *port)
{
    return (port == GPIOA) || (port == GPIOB) || (port == GPIOC) ||
           (port == GPIOD) || (port == GPIOF);
}

static bool gpio_args_valid(const GPIO_TypeDef *port, uint8_t pin)
{
    return gpio_port_is_valid(port) && (pin < GPIO_PIN_COUNT);
}

/* Write a 2-bit field for @p pin into a 2-bits-per-pin register. */
static void gpio_write_field2(volatile uint32_t *reg, uint8_t pin, uint32_t value)
{
    const uint32_t shift = (uint32_t)pin * 2U;
    *reg = (*reg & ~(0x3UL << shift)) | ((value & 0x3UL) << shift);
}

fw_status_t gpio_set_pull(GPIO_TypeDef *port, uint8_t pin, gpio_pull_t pull)
{
    if (!gpio_args_valid(port, pin) || (pull > GPIO_PULL_DOWN))
    {
        return FW_ERR_PARAM;
    }
    gpio_write_field2(&port->PUPDR, pin, (uint32_t)pull);
    return FW_OK;
}

fw_status_t gpio_set_speed(GPIO_TypeDef *port, uint8_t pin, gpio_speed_t speed)
{
    if (!gpio_args_valid(port, pin) ||
        ((speed != GPIO_SPEED_LOW) && (speed != GPIO_SPEED_MEDIUM) && (speed != GPIO_SPEED_HIGH)))
    {
        return FW_ERR_PARAM;
    }
    gpio_write_field2(&port->OSPEEDR, pin, (uint32_t)speed);
    return FW_OK;
}

fw_status_t gpio_set_af(GPIO_TypeDef *port, uint8_t pin, uint8_t af)
{
    if (!gpio_args_valid(port, pin) || (af > GPIO_AF_MAX))
    {
        return FW_ERR_PARAM;
    }

    /* AFR[0] holds pins 0..7, AFR[1] holds pins 8..15; 4 bits per pin.
     * Select the AF before switching MODER so the pin never briefly
     * drives the wrong peripheral signal. */
    const uint32_t idx   = (uint32_t)pin >> 3;
    const uint32_t shift = ((uint32_t)pin & 0x7UL) * 4U;
    port->AFR[idx] = (port->AFR[idx] & ~(0xFUL << shift)) | ((uint32_t)af << shift);

    gpio_write_field2(&port->MODER, pin, (uint32_t)GPIO_MODE_AF);
    return FW_OK;
}

fw_status_t gpio_init(GPIO_TypeDef *port, uint8_t pin, const gpio_config_t *cfg)
{
    if ((cfg == 0) || !gpio_args_valid(port, pin) || (cfg->mode > GPIO_MODE_ANALOG) ||
        (cfg->otype > GPIO_OTYPE_OPENDRAIN) || (cfg->pull > GPIO_PULL_DOWN) ||
        ((cfg->mode == GPIO_MODE_AF) && (cfg->af > GPIO_AF_MAX)))
    {
        return FW_ERR_PARAM;
    }

    fw_status_t st = rcc_gpio_clock_enable(port);
    if (st != FW_OK)
    {
        return st;
    }

    if ((cfg->mode == GPIO_MODE_OUTPUT) || (cfg->mode == GPIO_MODE_AF))
    {
        const uint32_t bit = 1UL << pin;
        if (cfg->otype == GPIO_OTYPE_OPENDRAIN) { port->OTYPER |= bit; }
        else                                    { port->OTYPER &= ~bit; }

        st = gpio_set_speed(port, pin, cfg->speed);
        if (st != FW_OK)
        {
            return st;
        }
    }

    st = gpio_set_pull(port, pin, cfg->pull);
    if (st != FW_OK)
    {
        return st;
    }

    if (cfg->mode == GPIO_MODE_AF)
    {
        return gpio_set_af(port, pin, cfg->af);
    }

    gpio_write_field2(&port->MODER, pin, (uint32_t)cfg->mode);
    return FW_OK;
}

void gpio_write(GPIO_TypeDef *port, uint8_t pin, bool high)
{
    if (high)
    {
        port->BSRR = 1UL << pin;    /* Set bit: single atomic store. */
    }
    else
    {
        port->BRR = 1UL << pin;     /* Reset bit: single atomic store. */
    }
}

bool gpio_read(const GPIO_TypeDef *port, uint8_t pin)
{
    return (port->IDR & (1UL << pin)) != 0U;
}

void gpio_toggle(GPIO_TypeDef *port, uint8_t pin)
{
    const uint32_t bit = 1UL << pin;
    /* BSRR upper half resets, lower half sets. Only this pin is touched. */
    port->BSRR = ((port->ODR & bit) != 0U) ? (bit << 16) : bit;
}
