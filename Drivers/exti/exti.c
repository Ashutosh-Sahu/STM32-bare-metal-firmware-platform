/**
 * @file    exti.c
 * @brief   EXTI driver (see exti.h).
 */
#include "exti.h"
#include "rcc.h"

static exti_callback_t s_callbacks[16];     /* one per EXTI line */

fw_status_t exti_gpio_config(const GPIO_TypeDef *port, uint8_t pin, exti_trigger_t trigger,
                             exti_callback_t callback, uint8_t priority)
{
    uint32_t port_code;

    /* SYSCFG_EXTICRx port codes: A=0, B=1, C=2, D=3, F=5 (there is no port E). */
    if (port == GPIOA)      { port_code = 0U; }
    else if (port == GPIOB) { port_code = 1U; }
    else if (port == GPIOC) { port_code = 2U; }
    else if (port == GPIOD) { port_code = 3U; }
    else if (port == GPIOF) { port_code = 5U; }
    else                    { return FW_ERR_PARAM; }

    if ((pin > 15U) || (callback == 0) || (priority > 3U))
    {
        return FW_ERR_PARAM;
    }

    const uint32_t bit = 1UL << pin;

    /* SYSCFG holds the port selection, so its clock must be on. */
    rcc_periph_clock_enable(RCC_BUS_APB2, RCC_APB2ENR_SYSCFGCOMPEN);

    EXTI->IMR &= ~bit;                      /* mask the line while changing it */

    /* EXTICR[pin / 4] has 4 bits per line. */
    const uint32_t idx   = (uint32_t)pin / 4U;
    const uint32_t shift = ((uint32_t)pin % 4U) * 4U;
    SYSCFG->EXTICR[idx] = (SYSCFG->EXTICR[idx] & ~(0xFUL << shift)) | (port_code << shift);

    if ((trigger & EXTI_TRIGGER_RISING) != 0U)  { EXTI->RTSR |= bit; } else { EXTI->RTSR &= ~bit; }
    if ((trigger & EXTI_TRIGGER_FALLING) != 0U) { EXTI->FTSR |= bit; } else { EXTI->FTSR &= ~bit; }

    s_callbacks[pin] = callback;

    EXTI->PR   = bit;                       /* clear an old edge (write 1 to clear) */
    EXTI->IMR |= bit;                       /* unmask */

    IRQn_Type irq;
    if (pin <= 1U)      { irq = EXTI0_1_IRQn; }
    else if (pin <= 3U) { irq = EXTI2_3_IRQn; }
    else                { irq = EXTI4_15_IRQn; }

    NVIC_SetPriority(irq, priority);
    NVIC_EnableIRQ(irq);
    return FW_OK;
}

/* Handle every pending line between first and last. The pending flag is
 * cleared BEFORE the callback, so a new edge during the callback is not lost.
 * PR is write-1-to-clear: writing only this line's bit leaves others alone. */
static void exti_handle_lines(uint8_t first, uint8_t last)
{
    const uint32_t pending = EXTI->PR & EXTI->IMR;

    for (uint8_t line = first; line <= last; line++)
    {
        if ((pending & (1UL << line)) != 0U)
        {
            EXTI->PR = 1UL << line;
            if (s_callbacks[line] != 0)
            {
                s_callbacks[line]();
            }
        }
    }
}

/* These names come from the vector table in the startup file. */
void EXTI0_1_IRQHandler(void);
void EXTI2_3_IRQHandler(void);
void EXTI4_15_IRQHandler(void);

void EXTI0_1_IRQHandler(void)  { exti_handle_lines(0U, 1U); }
void EXTI2_3_IRQHandler(void)  { exti_handle_lines(2U, 3U); }
void EXTI4_15_IRQHandler(void) { exti_handle_lines(4U, 15U); }
