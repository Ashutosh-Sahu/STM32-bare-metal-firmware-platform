/**
 * @file    uart_baud.c
 * @brief   USART BRR calculation (see uart_baud.h).
 */
#include "uart_baud.h"

fw_status_t uart_baud_calc(uint32_t usart_clk_hz, uint32_t baud, uart_baud_result_t *out)
{
    if ((out == 0) || (baud == 0U) || (usart_clk_hz == 0U))
    {
        return FW_ERR_PARAM;
    }

    /* Round to nearest: (clk + baud/2) / baud. 64-bit avoids overflow. */
    const uint64_t div = ((uint64_t)usart_clk_hz + (baud / 2U)) / baud;
    if ((div < UART_BAUD_BRR_MIN) || (div > UART_BAUD_BRR_MAX))
    {
        return FW_ERR_PARAM;
    }

    const uint32_t actual = (uint32_t)(((uint64_t)usart_clk_hz + (div / 2U)) / div);
    const uint32_t diff   = (actual > baud) ? (actual - baud) : (baud - actual);
    const uint32_t err    = (uint32_t)(((uint64_t)diff * 1000000ULL) / baud);

    if (err > UART_BAUD_MAX_ERR_PPM)
    {
        return FW_ERR_PARAM;
    }

    out->brr         = (uint16_t)div;
    out->actual_baud = actual;
    out->error_ppm   = err;
    return FW_OK;
}
