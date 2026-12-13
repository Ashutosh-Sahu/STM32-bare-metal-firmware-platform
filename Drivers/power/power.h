/**
 * @file    power.h
 * @brief   Cortex-M0 Sleep mode (core clock stopped, peripherals running).
 *
 * Sleep mode only: SLEEPDEEP = 0, so WFI stops the CPU clock while every
 * peripheral, the PLL and all clocks keep running. Any enabled interrupt
 * wakes the core within a few cycles and execution continues after WFI;
 * no clock re-configuration is needed (Armv6-M ARM B1.5.17; RM0360
 * "Low-power modes"). STOP and STANDBY are deliberately not used: they
 * stop the PLL / lose RAM and would need clock restoration that this
 * project cannot verify without measurement equipment.
 */
#ifndef POWER_H
#define POWER_H

/**
 * @brief  Enter Sleep mode until the next interrupt (WFI).
 *
 * If an interrupt became pending after the caller last checked for work,
 * WFI returns immediately (the pending interrupt is a wake-up event), so
 * a wake-up can be delayed by at most the next SysTick (1 ms), never lost.
 */
void power_sleep_wfi(void);

#endif /* POWER_H */
