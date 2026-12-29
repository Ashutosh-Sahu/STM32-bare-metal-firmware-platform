/**
 * @file    usart.h
 * @brief   USART2 driver: 8N1, polled transmit, interrupt-driven receive.
 *
 * USART2 is connected to the ST-LINK, which shows it on the PC as a
 * virtual COM port. Pins PA2 (TX) and PA3 (RX) are set up by the caller.
 *
 * Receive: every byte raises the USART2 interrupt. The handler moves the
 * byte from RDR into a ring buffer, and the main loop reads it from there
 * later. So no byte is lost while the main loop is busy for a moment.
 *
 * Baud rate: BRR = clock / baud, rounded. 48 MHz / 115200 = 416.67 -> 417,
 * giving 115108 baud (0.08 % error; UART tolerates about 2 %).
 */
#ifndef USART_H
#define USART_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"
#include "ring_buffer.h"

/**
 * @brief  Set up USART2 at @p baud, 8N1, with RX interrupt into @p rx_buffer.
 * @param  rx_buffer  An initialised ring buffer that lives forever.
 * @param  priority   NVIC priority 0 (most urgent) .. 3.
 */
fw_status_t usart2_init(uint32_t baud, ring_buffer_t *rx_buffer, uint8_t priority);

/** @brief  Send one byte (waits until the transmit register is free). */
void usart2_write_byte(uint8_t byte);

/** @brief  Send a text string. */
void usart2_write_str(const char *str);

/** @brief  Wait until the last byte has completely left the pin. */
void usart2_flush(void);

/** @brief  Get one received byte from the buffer. False if none is waiting. */
bool usart2_read_byte(uint8_t *byte);

#endif /* USART_H */
