/**
 * @file    app_tasks.h
 * @brief   Application task table: every periodic activity of the firmware
 *          is a cooperative scheduler task registered here.
 *
 *   ID  name      period   job
 *   0   cli       2 ms     drain UART RX buffer (<= 64 chars), run commands
 *   1   button    5 ms     debounce B1, toggle LD2, print notice
 *   2   led       1 ms     LED modes (TIM6 1 Hz blink, 4 Hz soft blink)
 *   3   selftest  10 s     TIM6 vs SysTick cross-check
 *   4   adcwatch  1 s      print VDDA / temperature / A0 (disabled by default)
 *
 * The CLI used to run on every main-loop pass, which made the CPU-load
 * figure count empty polling as work. At 115200 baud ~23 characters arrive
 * per 2 ms, well within the 128-byte RX buffer and the 64-character drain.
 */
#ifndef APP_TASKS_H
#define APP_TASKS_H

#include <stdint.h>
#include "fw_status.h"
#include "scheduler.h"

/** Task IDs = position in the table (= priority within a pass). */
typedef enum
{
    APP_TASK_CLI = 0,
    APP_TASK_BUTTON,
    APP_TASK_LED,
    APP_TASK_SELFTEST,
    APP_TASK_ADCWATCH,
    APP_TASK_COUNT
} app_task_id_t;

/** @brief  Start TIM6 and register all tasks. Call once after driver init. */
fw_status_t app_tasks_init(uint32_t now_ms);

/** @brief  One scheduler pass. Call forever from main(). */
void app_tasks_run(uint32_t now_ms);

/**
 * @brief  Start (period_ms > 0) or stop (0) the periodic ADC print task.
 */
fw_status_t app_tasks_adc_watch(uint32_t period_ms, uint32_t now_ms);

/** @brief  Number of successful TIM6-vs-SysTick self-test checks. */
uint32_t app_tasks_selftest_passes(void);

/** @brief  Scheduler instance (for 'task' CLI commands and diagnostics). */
sched_t *app_tasks_scheduler(void);

#endif /* APP_TASKS_H */
