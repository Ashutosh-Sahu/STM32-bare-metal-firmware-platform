/**
 * @file    board.h
 * @brief   NUCLEO-F030R8 (MB1136) pin assignments used by this firmware.
 *
 * Source: ST UM1724 (Nucleo-64 user manual) and the STM32F030R8 datasheet.
 * Only on-board resources are used, plus PA6 / PA0 on the Arduino header.
 *
 *  Resource         MCU pin   Notes
 *  ---------------  --------  ------------------------------------------
 *  LD2 user LED     PA5       Active high (Arduino D13)
 *  B1 user button   PC13      Active low, external pull-up on the board
 *  VCP TX / RX      PA2 / PA3 USART2, AF1, wired to the ST-LINK USB port
 *  PWM output       PA6       TIM3_CH1, AF1 (Arduino D12)
 *  Analog input     PA0       ADC channel 0 (Arduino A0)
 */
#ifndef BOARD_H
#define BOARD_H

#include "stm32f0xx.h"

/* User LED LD2 */
#define BOARD_LED_PORT          GPIOA
#define BOARD_LED_PIN           5U

/* User push-button B1 (reads 0 while pressed) */
#define BOARD_BUTTON_PORT       GPIOC
#define BOARD_BUTTON_PIN        13U

/* ST-LINK Virtual COM Port (USART2) */
#define BOARD_VCP_PORT          GPIOA
#define BOARD_VCP_TX_PIN        2U
#define BOARD_VCP_RX_PIN        3U
#define BOARD_VCP_AF            1U

/* PWM output: TIM3 channel 1 */
#define BOARD_PWM_PORT          GPIOA
#define BOARD_PWM_PIN           6U
#define BOARD_PWM_AF            1U

/* Analog input A0 */
#define BOARD_A0_PORT           GPIOA
#define BOARD_A0_PIN            0U
#define BOARD_A0_ADC_CHANNEL    0U

/* Clock after system_init() */
#define BOARD_SYSCLK_HZ         48000000UL
#define BOARD_HSI_HZ            8000000UL

#endif /* BOARD_H */
