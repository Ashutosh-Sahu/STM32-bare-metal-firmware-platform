/**
 * @file    uart_baud.h
 * @brief   USART baud-rate register calculation (pure arithmetic).
 *
 * STM32F0 USART with 16x oversampling (OVER8 = 0), RM0360:
 *     baud = f_ck / USARTDIV,   BRR = USARTDIV (must be >= 16)
 * BRR is rounded to the nearest integer; the resulting baud-rate error is
 * reported so the caller can reject settings that would be unreliable.
 */
#ifndef UART_BAUD_H
#define UART_BAUD_H

#include <stdint.h>
#include "fw_status.h"

#define UART_BAUD_BRR_MIN        16U
#define UART_BAUD_BRR_MAX        0xFFFFU
#define UART_BAUD_MAX_ERR_PPM    20000U     /* 2 %: safe margin for 8N1 links */

typedef struct
{
    uint16_t brr;               /**< Value for USARTx_BRR.               */
    uint32_t actual_baud;       /**< Baud rate actually produced.        */
    uint32_t error_ppm;         /**< |actual - wanted| / wanted, in ppm. */
} uart_baud_result_t;

/**
 * @brief  Compute BRR for 16x oversampling.
 * @return FW_ERR_PARAM if the divider is out of range or the error exceeds
 *         UART_BAUD_MAX_ERR_PPM.
 */
fw_status_t uart_baud_calc(uint32_t usart_clk_hz, uint32_t baud, uart_baud_result_t *out);

#endif /* UART_BAUD_H */
