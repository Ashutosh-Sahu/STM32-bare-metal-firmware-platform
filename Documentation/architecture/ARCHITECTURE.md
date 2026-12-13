# Firmware Architecture

This document explains how the firmware is structured, how interrupts and tasks
cooperate, how memory is laid out, and why the main design decisions were made.

## 1. Layers and dependencies

```mermaid
flowchart TB
    subgraph L4["Application (thread context)"]
        main["main.c"] --> app["app_tasks"]
        app --> sched["scheduler"]
        app --> cli["cli"]
        app --> led["led_control"]
        app --> btn["button"]
        app --> ana["analog"]
        cli --> con["console"]
        cli --> pwmc["pwm_control"]
        cli --> mon["system_monitor"]
        cli --> ana
    end
    subgraph L3["Utils (pure C, no registers)"]
        rb["ring_buffer"]; cl["cli_core"]; db["debounce"]; st["soft_timer"]
        tu["time_utils"]; tc["timer_calc"]; ub["uart_baud"]; ac["adc_conv"]; fm["fmt"]
    end
    subgraph L2["Drivers (only layer that touches registers)"]
        rcc; gpio; exti; systick; timer["timer (TIM6)"]; pwm["pwm (TIM3)"]; usart; adc; iwdg; power
    end
    subgraph L1["CMSIS (vendor)"]
        cmsis["stm32f030x8.h · core_cm0.h · startup"]
    end
    L4 --> L2
    L4 --> L3
    L2 --> L3
    L2 --> L1
```

Rules:
- **Only `Drivers/` accesses peripheral registers.** Two documented exceptions:
  `led_control` reads `GPIOA->ODR` to report the LED level, and `pwm_control`
  samples `GPIOA->IDR` for the self-measurement, where a function call per
  sample would cut the sample rate.
- **`Utils/` has no hardware dependency.** It compiles unchanged with the host
  `gcc` and is unit-tested there. Time is passed in as a parameter, never read
  from a timer.
- **The scheduler has no hardware dependency either.** Its microsecond clock is
  injected at init, which makes timing, lateness and CPU-load logic host-testable.
- One status type, `fw_status_t`, is used across all layers (FW_OK = 0).

## 2. Interrupts versus tasks

Interrupt handlers are kept to a few instructions. They never call application
code, never print, and never wait.

```mermaid
sequenceDiagram
    participant PC as PC terminal
    participant U as USART2 (HW)
    participant ISR as USART2_IRQHandler
    participant RB as ring_buffer (128 B)
    participant T as cli task (every 2 ms)
    PC->>U: byte (every ~87 us at 115200)
    U->>ISR: RXNE interrupt
    ISR->>U: read RDR (clears RXNE), count and clear ORE/FE/NE
    ISR->>RB: rb_push(byte)  [full: dropped and counted]
    Note over ISR,RB: producer writes only head, overflow, peak
    T->>RB: rb_pop() up to 64 bytes
    Note over T,RB: consumer writes only tail
    T->>T: line editor, then tokenizer, then command table
    T->>U: polled TX of the reply
```

The ring buffer is lock-free single-producer/single-consumer:
- `head` and `tail` are free-running 32-bit counters, so `count = head - tail` is correct across wraparound and all 128 slots are usable.
- Each index is written by exactly one context, with an aligned 32-bit store (atomic on Cortex-M0).
- A compiler barrier makes the data store happen before the index update. The disassembly confirms `strb data` comes before `str head`.

NVIC priorities (2 priority bits on the STM32F0, 0 = most urgent):

| Source | Priority | Reason |
|--------|:---:|--------|
| SysTick | 0 | The timebase must not be delayed by other handlers |
| TIM6, USART2 | 1 | Short handlers; a USART byte must be read within about 2 character times |
| EXTI (B1), TIM3 | 2 | Not time-critical (debounced; cosmetic LED mirror) |

## 3. Cooperative scheduler

- A static table of up to 8 tasks, with no heap. Table order is priority within one pass.
- A task is due when `(now - release) >= period`. Unsigned subtraction keeps this correct across the 2^32 ms wrap (about 49.7 days); a unit test runs a task through the wrap.
- On time: `release += period`, which is drift-free. More than one period late: `late_count++` and `release = now`, which re-synchronises without a burst of catch-up runs.
- Statistics: runs, late starts, worst lateness, last and worst execution time (µs, from SysTick), and CPU load in 1 s windows.
- Tasks are registered **after** the boot banner. A 35 ms blocking print before the first pass made every short-period task "late" on its first run; this was found on hardware.

Why cooperative and not preemptive? All shared driver state (console, USART TX,
ADC) can be used from tasks without locks, because a task never preempts
another. The cost is that one long task delays the others. Here that is the
polled UART TX, and the scheduler measures it.

## 4. Low power

The main loop is: one scheduler pass, then `iwdg_refresh()`, then `WFI`. The
core sleeps until the next interrupt, which is at the latest the 1 ms SysTick,
so no task is delayed by more than 1 ms. A flag set by an ISR just before the
WFI is therefore picked up within 1 ms, never lost. Only Sleep mode is used
(SLEEPDEEP = 0): the clocks, the PLL and the peripherals keep running and no
clock restoration is needed. Time spent inside WFI is measured; on hardware the
core is asleep about 94-97 % of the time at about 1000 wake-ups per second.

## 5. Fault handling

```mermaid
flowchart LR
    A["Fault: bad access,<br/>invalid instruction"] --> B["HardFault_Handler (naked)<br/>pick MSP/PSP via EXC_RETURN bit 2"]
    B --> C["fault_capture():<br/>R0-R3, R12, LR, PC, xPSR, SP, uptime<br/>stored in .noinit with magic + ~magic"]
    C --> D["NVIC_SystemReset()"]
    D --> E["Boot: fault_init() validates<br/>and copies the record, clears magic"]
    E --> F["Banner '[!] HARDFAULT at PC=...'<br/>'fault' prints the frame"]
    G["Main loop stalls"] --> H["IWDG not refreshed for ~2 s"]
    H --> I["Hardware reset;<br/>RCC_CSR.IWDGRSTF set"]
    I --> J["Banner '[!] reset by the WATCHDOG'"]
```

The Cortex-M0 has no fault status registers, so the stacked PC is the key
evidence. On hardware the recorded PC (0x08000C2A) was exactly the deliberate
faulting `LDR`, with the odd address in R3.

## 6. Memory map

| Region | Address | Size | Content |
|--------|---------|------|---------|
| Flash | 0x0800 0000 | 64 KB | Vector table, code, constants (about 23.1 KB used) |
| SRAM `.data` + `.bss` | 0x2000 0000 | about 0.95 KB | Static variables (RX buffer 128 B, scheduler table, line buffer, etc.) |
| SRAM `.noinit` | after `.bss` | 48 B | HardFault record; survives a software or watchdog reset |
| SRAM stack | top of `.noinit` up to 0x2000 2000 | about 7.2 KB | Main stack; 1 KB minimum checked at link time; **432 B worst case measured** |
| System memory | 0x1FFF F7B8 / F7BA | 2 + 2 B | Factory TS_CAL1 and VREFINT_CAL |

There is no heap (`_Min_Heap_Size = 0`, no `malloc`), and no `printf`
(own `fmt` module), which keeps newlib's large formatting code out of Flash.

## 7. Key design decisions and trade-offs

| Decision | Alternative | Reason |
|----------|-------------|--------|
| HSI/2 × 12 PLL | HSE bypass from the ST-LINK MCO | The MCO connection depends on solder bridges and board revision; HSI works on every board. UART at 115200 confirms the clock against the PC. |
| Cooperative scheduler | Preemptive RTOS | No locks needed around shared drivers; deterministic; fits 8 KB of RAM. A preemptive kernel is listed as a future demo. |
| Lock-free SPSC ring buffer | Disabling interrupts around the buffer | No interrupt latency is added; correctness comes from single-writer indices. |
| Debounce in the task, not the ISR | Timing in the ISR | The ISR stays a few instructions long; the logic is pure and unit-tested. |
| Exact-divider PSC/ARR search | Smallest prescaler | 500 ms becomes exactly 375 × 64000 ticks, so TIM6 does not drift against SysTick. |
| Self-measurement on the pin | External instruments | The project needs only the board; the measurement uses SysTick, not TIM3. |
| Polled UART TX | Interrupt or DMA TX | Simpler; its cost is measured and documented. It is the first item for improvement. |
| Sleep mode only | STOP / STANDBY | Clock restoration after STOP cannot be verified without measurement equipment. |
