/**
 * @file    usart.c
 * @brief   Register-level USART driver implementation (see usart.h).
 */
#include "usart.h"
#include "rcc.h"
#include "uart_baud.h"

/* At 9600 baud one byte takes ~1 ms; this bound is far longer at 48 MHz,
 * yet guarantees a disabled/misconfigured USART cannot hang the caller. */
#define USART_TIMEOUT_LOOPS     200000UL

#define USART_RX_ERROR_FLAGS    (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE)

typedef struct
{
    usart_errors_t errors;
    uint32_t       actual_baud;
} usart_state_t;

static usart_state_t s_state[2];    /* [0] = USART1, [1] = USART2 */

static usart_state_t *usart_state(const USART_TypeDef *usart)
{
    if (usart == USART1) { return &s_state[0]; }
    if (usart == USART2) { return &s_state[1]; }
    return 0;
}

static fw_status_t usart_wait_flag(const USART_TypeDef *usart, uint32_t flag)
{
    uint32_t loops = USART_TIMEOUT_LOOPS;
    while ((usart->ISR & flag) == 0U)
    {
        if (loops-- == 0U)
        {
            return FW_ERR_TIMEOUT;
        }
    }
    return FW_OK;
}

fw_status_t usart_init(USART_TypeDef *usart, uint32_t baud)
{
    usart_state_t *state = usart_state(usart);
    if (state == 0)
    {
        return FW_ERR_PARAM;
    }

    const fw_status_t clk_st = (usart == USART1)
        ? rcc_periph_clock_enable(RCC_BUS_APB2, RCC_APB2ENR_USART1EN)
        : rcc_periph_clock_enable(RCC_BUS_APB1, RCC_APB1ENR_USART2EN);
    if (clk_st != FW_OK)
    {
        return clk_st;
    }

    uart_baud_result_t br;
    const fw_status_t st = uart_baud_calc(rcc_get_pclk_hz(), baud, &br);
    if (st != FW_OK)
    {
        return st;
    }

    /* Most USART configuration bits are writable only while UE = 0. */
    usart->CR1 = 0U;
    usart->CR2 = 0U;                        /* 1 stop bit, LSB first        */
    usart->CR3 = 0U;                        /* no flow control, no DMA      */
    usart->BRR = br.brr;
    usart->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_PECF;

    /* M = 0 (8 bits), PCE = 0 (no parity), OVER8 = 0 (16x). */
    usart->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;

    state->actual_baud = br.actual_baud;
    state->errors = (usart_errors_t){ 0U, 0U, 0U, 0U };
    return FW_OK;
}

uint32_t usart_get_actual_baud(const USART_TypeDef *usart)
{
    const usart_state_t *state = usart_state(usart);
    return (state != 0) ? state->actual_baud : 0U;
}

fw_status_t usart_write_byte(USART_TypeDef *usart, uint8_t byte)
{
    if (usart_state(usart) == 0)
    {
        return FW_ERR_PARAM;
    }
    const fw_status_t st = usart_wait_flag(usart, USART_ISR_TXE);
    if (st == FW_OK)
    {
        usart->TDR = byte;                  /* Writing TDR clears TXE. */
    }
    return st;
}

fw_status_t usart_write(USART_TypeDef *usart, const uint8_t *data, size_t len)
{
    if ((data == 0) && (len != 0U))
    {
        return FW_ERR_PARAM;
    }
    for (size_t i = 0U; i < len; i++)
    {
        const fw_status_t st = usart_write_byte(usart, data[i]);
        if (st != FW_OK)
        {
            return st;
        }
    }
    return FW_OK;
}

fw_status_t usart_write_str(USART_TypeDef *usart, const char *str)
{
    if (str == 0)
    {
        return FW_ERR_PARAM;
    }
    while (*str != '\0')
    {
        const fw_status_t st = usart_write_byte(usart, (uint8_t)*str);
        if (st != FW_OK)
        {
            return st;
        }
        str++;
    }
    return FW_OK;
}

fw_status_t usart_flush(USART_TypeDef *usart)
{
    if (usart_state(usart) == 0)
    {
        return FW_ERR_PARAM;
    }
    return usart_wait_flag(usart, USART_ISR_TC);
}

bool usart_read_byte(USART_TypeDef *usart, uint8_t *byte)
{
    usart_state_t *state = usart_state(usart);
    if ((state == 0) || (byte == 0))
    {
        return false;
    }

    const uint32_t isr = usart->ISR;

    /* Count and clear errors. While ORE is set the receiver stops
     * accepting new data, so it must be cleared (ICR, write-1-to-clear). */
    if ((isr & USART_RX_ERROR_FLAGS) != 0U)
    {
        if ((isr & USART_ISR_ORE) != 0U) { state->errors.overrun++; }
        if ((isr & USART_ISR_FE) != 0U)  { state->errors.framing++; }
        if ((isr & USART_ISR_NE) != 0U)  { state->errors.noise++; }
        if ((isr & USART_ISR_PE) != 0U)  { state->errors.parity++; }
        usart->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_PECF;
    }

    if ((isr & USART_ISR_RXNE) != 0U)
    {
        *byte = (uint8_t)(usart->RDR & 0xFFU);   /* Reading RDR clears RXNE. */
        return true;
    }
    return false;
}

usart_errors_t usart_get_errors(const USART_TypeDef *usart)
{
    const usart_state_t *state = usart_state(usart);
    if (state == 0)
    {
        return (usart_errors_t){ 0U, 0U, 0U, 0U };
    }
    return state->errors;
}
