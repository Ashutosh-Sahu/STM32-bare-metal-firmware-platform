/**
 * @file    board.h
 * @brief   NUCLEO-F030R8 (MB1136) board-level pin assignments.
 *
 * Source: ST UM1724 "STM32 Nucleo-64 boards (MB1136)" and the
 * STM32F030x8 CMSIS device header. Only on-board resources are used.
 *
 *  Resource         MCU pin   Notes
 *  ---------------  --------  ------------------------------------------
 *  LD2 user LED     PA5       Active high (Arduino D13)
 *  B1 user button   PC13      Active low: board pull-up R30 4.7k, RC filter
 *                             R29/C15 (MB1136 schematic). No MCU pull needed.
 *  VCP TX           PA2       USART2_TX, AF1, wired to ST-LINK by default
 *  VCP RX           PA3       USART2_RX, AF1, wired to ST-LINK by default
 */
#ifndef BOARD_H
#define BOARD_H

#include "stm32f0xx.h"

/* User LED LD2 */
#define BOARD_LED_PORT          GPIOA
#define BOARD_LED_PIN           5U

/* User push-button B1 */
#define BOARD_BUTTON_PORT       GPIOC
#define BOARD_BUTTON_PIN        13U
#define BOARD_BUTTON_ACTIVE_LOW 1       /* Pin reads 0 while pressed */

/* ST-LINK Virtual COM Port (USART2) */
#define BOARD_VCP_TX_PORT       GPIOA
#define BOARD_VCP_TX_PIN        2U
#define BOARD_VCP_RX_PORT       GPIOA
#define BOARD_VCP_RX_PIN        3U
#define BOARD_VCP_AF            1U

/* Target clock frequencies after system_init() */
#define BOARD_SYSCLK_HZ         48000000UL
#define BOARD_HSI_HZ            8000000UL

#endif /* BOARD_H */
