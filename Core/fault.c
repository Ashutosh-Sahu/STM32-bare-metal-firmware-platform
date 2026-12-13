/**
 * @file    fault.c
 * @brief   HardFault capture and stack high-water monitoring (see fault.h).
 */
#include "fault.h"
#include "stm32f0xx.h"
#include "systick.h"

#define FAULT_MAGIC         0xFA017EC0UL
#define STACK_PATTERN       0xA5A5A5A5UL
#define STACK_PAINT_MARGIN  64U         /* leave the live frame of main() alone */

/* Linker-script symbols (Core/linker/STM32F030R8_FLASH.ld). */
extern uint32_t _estack;        /* top of RAM = initial SP          */
extern uint32_t _enoinit;       /* end of .noinit = bottom of stack */

/* Survives a software/watchdog reset: the startup code only clears .bss.
 * At power-on its content is random, hence the magic + inverted copy. */
typedef struct
{
    uint32_t       magic;
    fault_record_t rec;
    uint32_t       magic_inv;
} fault_store_t;

static volatile fault_store_t s_store __attribute__((section(".noinit")));

static fault_record_t s_last;               /* copy taken at boot */
static bool           s_has_record = false;

void fault_init(void)
{
    if ((s_store.magic == FAULT_MAGIC) && (s_store.magic_inv == ~FAULT_MAGIC))
    {
        s_last.r0 = s_store.rec.r0;   s_last.r1 = s_store.rec.r1;
        s_last.r2 = s_store.rec.r2;   s_last.r3 = s_store.rec.r3;
        s_last.r12 = s_store.rec.r12; s_last.lr = s_store.rec.lr;
        s_last.pc = s_store.rec.pc;   s_last.xpsr = s_store.rec.xpsr;
        s_last.sp = s_store.rec.sp;   s_last.uptime_ms = s_store.rec.uptime_ms;
        s_has_record = true;
    }
    s_store.magic = 0U;                     /* report each fault once */
    s_store.magic_inv = 0U;
}

bool fault_has_record(void)
{
    return s_has_record;
}

const fault_record_t *fault_get_record(void)
{
    return &s_last;
}

void fault_clear_record(void)
{
    s_has_record = false;
}

/* Called from the HardFault_Handler stub with a pointer to the stacked
 * frame {R0, R1, R2, R3, R12, LR, PC, xPSR}. Never returns. */
void fault_capture(const uint32_t *frame);
void fault_capture(const uint32_t *frame)
{
    s_store.rec.r0   = frame[0];
    s_store.rec.r1   = frame[1];
    s_store.rec.r2   = frame[2];
    s_store.rec.r3   = frame[3];
    s_store.rec.r12  = frame[4];
    s_store.rec.lr   = frame[5];
    s_store.rec.pc   = frame[6];
    s_store.rec.xpsr = frame[7];
    s_store.rec.sp   = (uint32_t)frame + 32U;   /* SP before the 8-word frame */
    s_store.rec.uptime_ms = systick_get_ms();
    s_store.magic_inv = ~FAULT_MAGIC;
    s_store.magic     = FAULT_MAGIC;

    NVIC_SystemReset();                     /* clean restart; does not return */
}

/* Overrides the weak alias in the startup file. Naked: no compiler
 * prologue may touch the stack before we locate the exception frame.
 * EXC_RETURN bit 2 tells which stack the frame was pushed to (MSP/PSP;
 * this firmware only uses MSP, but the check costs nothing). Thumb-1
 * only (Cortex-M0): no IT blocks, low registers for TST. */
void HardFault_Handler(void) __attribute__((naked));
void HardFault_Handler(void)
{
    __asm volatile (
        "movs r0, #4            \n"
        "mov  r1, lr            \n"
        "tst  r0, r1            \n"
        "beq  1f                \n"
        "mrs  r0, psp           \n"
        "b    2f                \n"
        "1:                     \n"
        "mrs  r0, msp           \n"
        "2:                     \n"
        "ldr  r1, =fault_capture\n"
        "bx   r1                \n"
        ".ltorg                 \n"
    );
}

void fault_trigger_hardfault(void)
{
    /* Cortex-M0 (ARMv6-M) does not support unaligned word access: an LDR
     * from an odd address always raises a HardFault.
     * Written in assembly on purpose: in plain C the compiler sees the
     * constant odd address and legally splits the access into four LDRB
     * byte loads, which never fault (found during hardware testing). */
    const uint32_t odd_address = 0x20000001UL;
    uint32_t value;
    __asm volatile ("ldr %0, [%1]" : "=l" (value) : "l" (odd_address) : "memory");
    (void)value;
}

/* Linker symbols are separate objects to C, so pointer comparisons
 * between them are undefined: work with integer addresses instead. */
static uintptr_t stack_bottom(void) { return (uintptr_t)&_enoinit; }
static uintptr_t stack_top(void)    { return (uintptr_t)&_estack; }

void stack_paint(void)
{
    const uintptr_t end = (uintptr_t)__get_MSP() - STACK_PAINT_MARGIN;

    for (uintptr_t a = stack_bottom(); a < end; a += sizeof(uint32_t))
    {
        *(volatile uint32_t *)a = STACK_PATTERN;
    }
}

uint32_t stack_max_used(void)
{
    uintptr_t a = stack_bottom();

    while ((a < stack_top()) && (*(volatile const uint32_t *)a == STACK_PATTERN))
    {
        a += sizeof(uint32_t);
    }
    return (uint32_t)(stack_top() - a);
}

uint32_t stack_size(void)
{
    return (uint32_t)(stack_top() - stack_bottom());
}
