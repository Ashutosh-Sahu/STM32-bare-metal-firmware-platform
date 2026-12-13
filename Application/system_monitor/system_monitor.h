/**
 * @file    system_monitor.h
 * @brief   System state, init health, idle-sleep accounting and the
 *          on-demand 'sleep' mode.
 *
 * System states
 *   INIT      before the scheduler starts
 *   RUNNING   all modules initialised
 *   DEGRADED  running, but at least one optional module failed to init
 *   SLEEPING  inside the 'sleep' command (tasks paused, CPU in WFI)
 *   FAULT     self-test failure; firmware halted in a safe state
 *
 * Idle sleep: after every scheduler pass the main loop calls
 * system_monitor_idle(), which executes WFI. The core then sleeps until
 * the next interrupt (at the latest the 1 ms SysTick), so no task can be
 * delayed by more than 1 ms. Time spent in WFI is measured, giving the
 * real idle share of the CPU.
 */
#ifndef SYSTEM_MONITOR_H
#define SYSTEM_MONITOR_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

typedef enum
{
    SYS_STATE_INIT = 0,
    SYS_STATE_RUNNING,
    SYS_STATE_DEGRADED,
    SYS_STATE_SLEEPING,
    SYS_STATE_FAULT
} sys_state_t;

typedef enum
{
    WAKE_NONE = 0,
    WAKE_BUTTON,        /**< B1 edge (EXTI)          */
    WAKE_UART           /**< character received (USART2 RX interrupt) */
} wake_reason_t;

typedef struct
{
    wake_reason_t reason;
    uint32_t      duration_ms;
    uint32_t      wakeups;       /**< WFI returns, mostly SysTick */
} sleep_result_t;

void        system_monitor_init(void);

/** @brief  Record an init result; a failure makes the state DEGRADED. */
void        system_monitor_report_init(const char *module, fw_status_t st);

/** @brief  Leave INIT: RUNNING, or DEGRADED if any module failed. */
void        system_monitor_set_running(void);

void        system_monitor_set_fault(void);
sys_state_t system_monitor_state(void);
const char *system_monitor_state_name(sys_state_t st);

/** @brief  Names of modules that failed to init ("" if none). */
const char *system_monitor_failed_modules(void);

/** @brief  Idle hook for the main loop: WFI + accounting (if enabled). */
void        system_monitor_idle(void);

void        system_monitor_idle_enable(bool enable);
bool        system_monitor_idle_enabled(void);

/** @brief  Share of time asleep in WFI during the last 1 s window, x1000. */
uint32_t    system_monitor_sleep_permille(void);

/** @brief  WFI wake-ups per second in the last 1 s window. */
uint32_t    system_monitor_wakeups_per_s(void);

/**
 * @brief  'sleep' command: pause all tasks, LD2 off, and stay in Sleep
 *         mode until B1 is pressed or a character arrives on the UART
 *         (that character is discarded). Timekeeping keeps running.
 *         Called from the CLI task; returns after wake-up.
 */
void        system_monitor_sleep_until_wake(sleep_result_t *out);

#endif /* SYSTEM_MONITOR_H */
