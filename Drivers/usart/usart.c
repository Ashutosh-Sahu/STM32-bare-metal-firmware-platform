/**
 * @file    usart.c
 * @brief   USART2 driver (see usart.h).
 */
#include "usart.h"
#include "stm32f0xx.h"
#include "rcc.h"

/* Upper bound for waiting on a flag, so a broken UART cannot hang the
 * program forever. Far longer than one byte takes at 9600 baud. */
#define TIMEOUT_LOOPS   200000UL

static ring_buffer_t *s_rx_buffer = 0;

static void wait_flag(uint32_t flag)
{
    for (uint32_t i = 0U; i < TIMEOUT_LOOPS; i++)
    {
        if ((USART2->ISR & flag) != 0U)
        {
            return;
        }
    }
}

fw_status_t usart2_init(uint32_t baud, ring_buffer_t *rx_buffer, uint8_t priority)
{
    if ((baud == 0U) || (rx_buffer == 0) || (priority > 3U))
    {
        return FW_ERR_PARAM;
    }

    rcc_periph_clock_enable(RCC_BUS_APB1, RCC_APB1ENR_USART2EN);

    /* Most settings can only change while the USART is disabled (UE = 0). */
    USART2->CR1 = 0U;
    USART2->CR2 = 0U;                       /* 1 stop bit */
    USART2->CR3 = 0U;                       /* no flow control */
    USART2->BRR = (SystemCoreClock + (baud / 2U)) / baud;   /* rounded */

    s_rx_buffer = rx_buffer;

    /* 8 data bits, no parity (reset values), TX + RX on, RX interrupt on. */
    USART2->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;

    NVIC_SetPriority(USART2_IRQn, priority);
    NVIC_EnableIRQ(USART2_IRQn);
    return FW_OK;
}

void usart2_write_byte(uint8_t byte)
{
    wait_flag(USART_ISR_TXE);               /* transmit register empty? */
    USART2->TDR = byte;
}

void usart2_write_str(const char *str)
{
    while ((str != 0) && (*str != '\0'))
    {
        usart2_write_byte((uint8_t)*str);
        str++;
    }
}

void usart2_flush(void)
{
    wait_flag(USART_ISR_TC);                /* transmission complete */
}

bool usart2_read_byte(uint8_t *byte)
{
    return rb_pop(s_rx_buffer, byte);
}

/* Name from the vector table in the startup file. Kept very short: at
 * 115200 baud a new byte can arrive every 87 microseconds. */
void USART2_IRQHandler(void);
void USART2_IRQHandler(void)
{
    const uint32_t isr = USART2->ISR;

    /* Overrun: a byte came before the last one was read. The receiver
     * stops until ORE is cleared, and the interrupt would repeat forever. */
    if ((isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)) != 0U)
    {
        USART2->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF;
    }

    if ((isr & USART_ISR_RXNE) != 0U)
    {
        const uint8_t byte = (uint8_t)USART2->RDR;   /* reading RDR clears RXNE */
        (void)rb_push(s_rx_buffer, byte);           /* if full, byte is dropped and counted */
    }
}
