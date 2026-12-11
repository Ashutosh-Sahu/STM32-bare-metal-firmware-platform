/**
 * @file    exti.c
 * @brief   Register-level EXTI driver implementation (see exti.h).
 */
#include "exti.h"
#include "rcc.h"

/* One callback per GPIO line. Written before the line is unmasked, read in
 * the ISR, so no further synchronisation is needed. */
static exti_callback_t s_callbacks[EXTI_GPIO_LINES];

/* SYSCFG_EXTICRx port codes (RM0360; note there is no port E, PF = 5). */
static fw_status_t exti_port_code(const GPIO_TypeDef *port, uint32_t *code)
{
    if (port == GPIOA)      { *code = SYSCFG_EXTICR1_EXTI0_PA; }
    else if (port == GPIOB) { *code = SYSCFG_EXTICR1_EXTI0_PB; }
    else if (port == GPIOC) { *code = SYSCFG_EXTICR1_EXTI0_PC; }
    else if (port == GPIOD) { *code = SYSCFG_EXTICR1_EXTI0_PD; }
    else if (port == GPIOF) { *code = SYSCFG_EXTICR1_EXTI0_PF; }
    else                    { return FW_ERR_PARAM; }
    return FW_OK;
}

static IRQn_Type exti_irq_for_line(uint8_t line)
{
    if (line <= 1U) { return EXTI0_1_IRQn; }
    if (line <= 3U) { return EXTI2_3_IRQn; }
    return EXTI4_15_IRQn;
}

fw_status_t exti_gpio_config(const GPIO_TypeDef *port, uint8_t pin, exti_trigger_t trigger,
                             exti_callback_t callback, uint8_t nvic_priority)
{
    uint32_t code;

    if ((pin >= EXTI_GPIO_LINES) || (callback == 0) || (nvic_priority > EXTI_NVIC_PRIO_MAX) ||
        (trigger < EXTI_TRIGGER_RISING) || (trigger > EXTI_TRIGGER_BOTH) ||
        (exti_port_code(port, &code) != FW_OK))
    {
        return FW_ERR_PARAM;
    }

    const uint32_t bit = 1UL << pin;

    /* SYSCFG owns the EXTICR port multiplexer. */
    fw_status_t st = rcc_periph_clock_enable(RCC_BUS_APB2, RCC_APB2ENR_SYSCFGCOMPEN);
    if (st != FW_OK)
    {
        return st;
    }

    EXTI->IMR &= ~bit;                       /* Mask while reconfiguring. */

    /* EXTICR[pin / 4], 4-bit field at (pin % 4) * 4. */
    const uint32_t idx   = (uint32_t)pin >> 2;
    const uint32_t shift = ((uint32_t)pin & 0x3UL) * 4U;
    SYSCFG->EXTICR[idx] = (SYSCFG->EXTICR[idx] & ~(0xFUL << shift)) | (code << shift);

    if ((trigger & EXTI_TRIGGER_RISING) != 0U)  { EXTI->RTSR |= bit; } else { EXTI->RTSR &= ~bit; }
    if ((trigger & EXTI_TRIGGER_FALLING) != 0U) { EXTI->FTSR |= bit; } else { EXTI->FTSR &= ~bit; }

    s_callbacks[pin] = callback;

    EXTI->PR = bit;                          /* Drop any edge latched during setup. */
    EXTI->IMR |= bit;

    const IRQn_Type irq = exti_irq_for_line(pin);
    NVIC_ClearPendingIRQ(irq);
    NVIC_SetPriority(irq, nvic_priority);
    NVIC_EnableIRQ(irq);
    return FW_OK;
}

void exti_enable(uint8_t line)
{
    if (line < EXTI_GPIO_LINES) { EXTI->IMR |= (1UL << line); }
}

void exti_disable(uint8_t line)
{
    if (line < EXTI_GPIO_LINES) { EXTI->IMR &= ~(1UL << line); }
}

void exti_clear_pending(uint8_t line)
{
    /* Write-1-to-clear: a plain store, never read-modify-write, so other
     * pending lines are not cleared by accident. */
    if (line < EXTI_GPIO_LINES) { EXTI->PR = (1UL << line); }
}

bool exti_is_pending(uint8_t line)
{
    return (line < EXTI_GPIO_LINES) && ((EXTI->PR & (1UL << line)) != 0U);
}

/* Service every unmasked pending line in [first, last]. The flag is cleared
 * BEFORE the callback so an edge arriving during the callback re-pends the
 * line instead of being lost. */
static void exti_dispatch(uint8_t first, uint8_t last)
{
    const uint32_t pending = EXTI->PR & EXTI->IMR;

    for (uint8_t line = first; line <= last; line++)
    {
        const uint32_t bit = 1UL << line;
        if ((pending & bit) != 0U)
        {
            EXTI->PR = bit;
            if (s_callbacks[line] != 0)
            {
                s_callbacks[line](line);
            }
        }
    }
}

/* Vector names from startup_stm32f030x8.s; they override its weak aliases. */
void EXTI0_1_IRQHandler(void);
void EXTI2_3_IRQHandler(void);
void EXTI4_15_IRQHandler(void);

void EXTI0_1_IRQHandler(void)  { exti_dispatch(0U, 1U); }
void EXTI2_3_IRQHandler(void)  { exti_dispatch(2U, 3U); }
void EXTI4_15_IRQHandler(void) { exti_dispatch(4U, 15U); }
