/**
 * @file    gpio.c
 * @brief   GPIO driver (see gpio.h).
 */
#include "gpio.h"
#include "rcc.h"

/* Write a 2-bit field for one pin (MODER, OSPEEDR and PUPDR use 2 bits per pin). */
static void write_2bit_field(volatile uint32_t *reg, uint8_t pin, uint32_t value)
{
    const uint32_t shift = (uint32_t)pin * 2U;
    *reg = (*reg & ~(0x3UL << shift)) | ((value & 0x3UL) << shift);
}

fw_status_t gpio_init(GPIO_TypeDef *port, uint8_t pin, const gpio_config_t *cfg)
{
    if ((cfg == 0) || (pin > 15U) || (cfg->af > 7U))
    {
        return FW_ERR_PARAM;
    }

    /* The port clock must be on, otherwise register writes are ignored.
     * This also rejects an invalid port pointer. */
    if (rcc_gpio_clock_enable(port) != FW_OK)
    {
        return FW_ERR_PARAM;
    }

    /* Output type: 1 bit per pin. */
    if (cfg->otype == GPIO_OTYPE_OPENDRAIN) { port->OTYPER |= (1UL << pin); }
    else                                    { port->OTYPER &= ~(1UL << pin); }

    write_2bit_field(&port->OSPEEDR, pin, (uint32_t)cfg->speed);
    write_2bit_field(&port->PUPDR, pin, (uint32_t)cfg->pull);

    /* Alternate function: AFR[0] has pins 0..7, AFR[1] pins 8..15, 4 bits
     * per pin. Select the AF before switching the mode to AF. */
    if (cfg->mode == GPIO_MODE_AF)
    {
        const uint32_t idx   = (uint32_t)pin / 8U;
        const uint32_t shift = ((uint32_t)pin % 8U) * 4U;
        port->AFR[idx] = (port->AFR[idx] & ~(0xFUL << shift)) | ((uint32_t)cfg->af << shift);
    }

    write_2bit_field(&port->MODER, pin, (uint32_t)cfg->mode);
    return FW_OK;
}

void gpio_write(GPIO_TypeDef *port, uint8_t pin, bool high)
{
    /* BSRR sets a pin, BRR resets it. One store, no read-modify-write,
     * so an interrupt can never undo a change to another pin. */
    if (high)
    {
        port->BSRR = 1UL << pin;
    }
    else
    {
        port->BRR = 1UL << pin;
    }
}

bool gpio_read(const GPIO_TypeDef *port, uint8_t pin)
{
    return (port->IDR & (1UL << pin)) != 0U;
}

void gpio_toggle(GPIO_TypeDef *port, uint8_t pin)
{
    const bool is_high = (port->ODR & (1UL << pin)) != 0U;
    gpio_write(port, pin, !is_high);
}
