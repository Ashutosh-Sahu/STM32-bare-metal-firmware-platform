# Hardware Verification Checklist — NUCLEO-F030R8

Each item is marked **PASS** only after it has been observed on the real board.
"Builds cleanly" is never treated as a hardware pass.

| ID | Milestone | Test | Expected result | Status |
|----|-----------|------|-----------------|--------|
| HW-01 | Day 1 | Flash `firmware.bin`, observe LD2 (green LED) | Steady blink, ~1 s period (on 0.5 s / off 0.5 s) | Pending |
| HW-02 | Day 1 | Count LD2 toggles for 20 s against a phone stopwatch | ~20 on-off cycles (±1). 6 s period would mean SysTick at 8 MHz | Pending |
| HW-03 | Day 1 | Fallback indicator | A fast blink (~5 Hz) means the PLL failed and the MCU fell back to HSI 8 MHz | Pending |
| HW-04 | Day 1 | Press black RESET button B2 | LED restarts blinking at the same 1 s rate | Pending |

## How to flash (no extra tools needed)

1. Connect the NUCLEO board to the PC with the USB cable (CN1, Mini-B).
2. A USB drive named like `NODE_F030R8` appears.
3. Copy `build/firmware.bin` onto that drive. The ST-LINK LED (LD1) flashes
   red/green while programming; the board resets and runs the new firmware.

Alternatives: STM32CubeProgrammer (load `build/firmware.elf` or `.hex`,
address 0x08000000 for `.bin`) or STM32CubeIDE debug launch.

## Notes on what HW-01/02 prove

SysTick is loaded with `SystemCoreClock / 1000 - 1`, where `SystemCoreClock`
is decoded from the live RCC registers. A 1 s blink therefore confirms that
the core is running at the frequency the RCC registers report (48 MHz). An
independent check against the PC's clock comes with the Day 4 UART test:
115200 baud only works if the clock is correct.
