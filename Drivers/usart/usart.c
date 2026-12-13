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

#define USART_NVIC_PRIO_MAX     3U

/* Error counters are written by exactly one context at a time: the main
 * loop in polled mode, the ISR in interrupt mode. volatile makes every
 * access a real load/store so the main loop sees ISR updates. */
typedef struct
{
    volatile uint32_t overrun;
    volatile uint32_t framing;
    volatile uint32_t noise;
    volatile uint32_t parity;
} usart_err_counters_t;

typedef struct
{
    usart_err_counters_t errors;
    uint32_t             actual_baud;
    ring_buffer_t       *rx_buffer;     /* non-NULL while RX interrupt mode is on */
} usart_state_t;

static usart_state_t s_state[2];    /* [0] = USART1, [1] = USART2 */

static usart_state_t *usart_state(const USART_TypeDef *usart)
{
    if (usart == USART1) { return &s_state[0]; }
    if (usart == USART2) { return &s_state[1]; }
    return 0;
}

static IRQn_Type usart_irq(const USART_TypeDef *usart)
{
    return (usart == USART1) ? USART1_IRQn : USART2_IRQn;
}

/* Count and clear any RX error flags present in @p isr. While ORE is set
 * the receiver accepts no new data, and with RXNEIE set ORE also raises
 * the interrupt, so it MUST be cleared or the ISR would re-enter forever.
 * ICR is write-1-to-clear: only the listed flags are affected. */
static void usart_handle_rx_errors(USART_TypeDef *usart, usart_state_t *state, uint32_t isr)
{
    if ((isr & USART_RX_ERROR_FLAGS) != 0U)
    {
        if ((isr & USART_ISR_ORE) != 0U) { state->errors.overrun++; }
        if ((isr & USART_ISR_FE) != 0U)  { state->errors.framing++; }
        if ((isr & USART_ISR_NE) != 0U)  { state->errors.noise++; }
        if ((isr & USART_ISR_PE) != 0U)  { state->errors.parity++; }
        usart->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_PECF;
    }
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

    state->actual_baud    = br.actual_baud;
    state->rx_buffer      = 0;
    state->errors.overrun = 0U;
    state->errors.framing = 0U;
    state->errors.noise   = 0U;
    state->errors.parity  = 0U;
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

fw_status_t usart_flush(const USART_TypeDef *usart)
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

    /* Interrupt mode: the ISR owns RDR; read from the buffer instead. */
    if (state->rx_buffer != 0)
    {
        return rb_pop(state->rx_buffer, byte);
    }

    const uint32_t isr = usart->ISR;
    usart_handle_rx_errors(usart, state, isr);

    if ((isr & USART_ISR_RXNE) != 0U)
    {
        *byte = (uint8_t)(usart->RDR & 0xFFU);   /* Reading RDR clears RXNE. */
        return true;
    }
    return false;
}

fw_status_t usart_rx_irq_enable(USART_TypeDef *usart, ring_buffer_t *rx_buffer,
                                uint8_t nvic_priority)
{
    usart_state_t *state = usart_state(usart);
    if ((state == 0) || (rx_buffer == 0) || (nvic_priority > USART_NVIC_PRIO_MAX))
    {
        return FW_ERR_PARAM;
    }

    const IRQn_Type irq = usart_irq(usart);
    NVIC_DisableIRQ(irq);

    /* Discard whatever arrived while polling nobody: stale byte and flags. */
    usart->RQR = USART_RQR_RXFRQ;
    usart->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_PECF;

    state->rx_buffer = rx_buffer;           /* publish before enabling the ISR */
    usart->CR1 |= USART_CR1_RXNEIE;         /* RXNE and ORE raise the IRQ */

    NVIC_ClearPendingIRQ(irq);
    NVIC_SetPriority(irq, nvic_priority);
    NVIC_EnableIRQ(irq);
    return FW_OK;
}

void usart_rx_irq_disable(USART_TypeDef *usart)
{
    usart_state_t *state = usart_state(usart);
    if (state == 0)
    {
        return;
    }
    usart->CR1 &= ~USART_CR1_RXNEIE;
    NVIC_DisableIRQ(usart_irq(usart));
    state->rx_buffer = 0;
}

/* Shared ISR body: keep it short (~ a few hundred ns at 48 MHz). At
 * 115200 baud a new byte can arrive every 87 us. */
static void usart_irq_handler(USART_TypeDef *usart, usart_state_t *state)
{
    const uint32_t isr = usart->ISR;

    usart_handle_rx_errors(usart, state, isr);

    if ((isr & USART_ISR_RXNE) != 0U)
    {
        const uint8_t byte = (uint8_t)(usart->RDR & 0xFFU);   /* clears RXNE */
        if (state->rx_buffer != 0)
        {
            (void)rb_push(state->rx_buffer, byte);   /* full: dropped + counted */
        }
    }
}

/* Vector names from startup_stm32f030x8.s; override the weak aliases. */
void USART1_IRQHandler(void);
void USART2_IRQHandler(void);

void USART1_IRQHandler(void) { usart_irq_handler(USART1, &s_state[0]); }
void USART2_IRQHandler(void) { usart_irq_handler(USART2, &s_state[1]); }

usart_errors_t usart_get_errors(const USART_TypeDef *usart)
{
    const usart_state_t *state = usart_state(usart);
    usart_errors_t out = { 0U, 0U, 0U, 0U };
    if (state != 0)
    {
        out.overrun = state->errors.overrun;
        out.framing = state->errors.framing;
        out.noise   = state->errors.noise;
        out.parity  = state->errors.parity;
    }
    return out;
}
