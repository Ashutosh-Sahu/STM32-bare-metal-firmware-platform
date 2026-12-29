/**
 * @file    console.c
 * @brief   VCP text console (see console.h).
 */
#include "console.h"
#include "board.h"
#include "gpio.h"
#include "usart.h"
#include "ring_buffer.h"

#define RX_IRQ_PRIORITY     1U      /* below SysTick (0), above the button (2) */

static uint8_t       s_rx_storage[CONSOLE_RX_BUFFER_SIZE];
static ring_buffer_t s_rx_buffer;

fw_status_t console_init(void)
{
    /* TX and RX pins in alternate-function mode AF1 = USART2. The pull-up on
     * RX keeps the line at its idle level (high) if nothing drives it. */
    const gpio_config_t tx_cfg = {
        .mode = GPIO_MODE_AF, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_MEDIUM, .pull = GPIO_PULL_NONE, .af = BOARD_VCP_AF
    };
    const gpio_config_t rx_cfg = {
        .mode = GPIO_MODE_AF, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_MEDIUM, .pull = GPIO_PULL_UP, .af = BOARD_VCP_AF
    };

    fw_status_t st = gpio_init(BOARD_VCP_PORT, BOARD_VCP_TX_PIN, &tx_cfg);
    if (st == FW_OK)
    {
        st = gpio_init(BOARD_VCP_PORT, BOARD_VCP_RX_PIN, &rx_cfg);
    }
    if (st == FW_OK)
    {
        st = rb_init(&s_rx_buffer, s_rx_storage, CONSOLE_RX_BUFFER_SIZE);
    }
    if (st == FW_OK)
    {
        st = usart2_init(CONSOLE_BAUD, &s_rx_buffer, RX_IRQ_PRIORITY);
    }
    return st;
}

void console_write(const char *str)
{
    usart2_write_str(str);
}

void console_writeln(const char *str)
{
    usart2_write_str(str);
    usart2_write_str("\r\n");
}

void console_write_u32(uint32_t value)
{
    char digits[10];                /* 4294967295 has 10 digits */
    uint32_t n = 0U;

    /* Take digits from the right (value % 10), then print them in reverse. */
    do
    {
        digits[n] = (char)('0' + (value % 10U));
        n++;
        value /= 10U;
    } while (value != 0U);

    while (n > 0U)
    {
        n--;
        usart2_write_byte((uint8_t)digits[n]);
    }
}

void console_write_i32(int32_t value)
{
    if (value < 0)
    {
        usart2_write_byte('-');
        /* Negate in unsigned maths so that INT32_MIN also works. */
        console_write_u32(0U - (uint32_t)value);
    }
    else
    {
        console_write_u32((uint32_t)value);
    }
}

void console_put_char(char c)
{
    usart2_write_byte((uint8_t)c);
}

bool console_read_char(char *c)
{
    uint8_t byte;
    if (!usart2_read_byte(&byte))
    {
        return false;
    }
    *c = (char)byte;
    return true;
}

void console_flush(void)
{
    usart2_flush();
}

uint32_t console_rx_dropped(void)
{
    return rb_overflow_count(&s_rx_buffer);
}
