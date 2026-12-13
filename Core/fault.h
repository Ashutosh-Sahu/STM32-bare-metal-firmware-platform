/**
 * @file    fault.h
 * @brief   HardFault capture across reset, and stack high-water monitoring.
 *
 * HardFault: Cortex-M0 has no fault-status registers (no CFSR/HFSR), so
 * the most useful evidence is the exception stack frame the core pushed:
 * R0-R3, R12, LR, PC (the faulting instruction) and xPSR. The handler
 * copies that frame into a RAM section that the startup code does NOT
 * clear (.noinit), marks it valid, and resets the MCU. After the reset
 * the firmware reports it once ('fault' command, boot banner).
 *
 * Stack: at boot the unused stack area is filled with a pattern; the
 * deepest overwritten word shows the maximum stack ever used.
 */
#ifndef FAULT_H
#define FAULT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint32_t r0, r1, r2, r3, r12, lr, pc, xpsr;
    uint32_t sp;            /**< stack pointer at the fault          */
    uint32_t uptime_ms;     /**< SysTick time when the fault occurred */
} fault_record_t;

/** @brief  Call early in main(): checks for a saved fault record. */
void fault_init(void);

/** @brief  True if the previous run ended in a HardFault. */
bool fault_has_record(void);

/** @brief  The saved record (valid only if fault_has_record()). */
const fault_record_t *fault_get_record(void);

/** @brief  Forget the saved record. */
void fault_clear_record(void);

/** @brief  Deliberately cause a HardFault (unaligned word read on M0). Test only. */
void fault_trigger_hardfault(void);

/** @brief  Fill the unused stack with a pattern. Call once, early in main(). */
void stack_paint(void);

/** @brief  Deepest stack use observed since boot, in bytes. */
uint32_t stack_max_used(void);

/** @brief  Total stack area (top of RAM down to the end of .noinit). */
uint32_t stack_size(void);

#endif /* FAULT_H */
