# TM4C123 Four-Channel Rotating PWM Driver

Bare-metal C for the TI Tiva C LaunchPad (TM4C123GH6PM, ARM Cortex-M4) that drives four PWM outputs in a
rotating sequence. Two slide potentiometers set how fast the pattern rotates and how strong each output is.
It was built to drive four coils through MOSFETs; LEDs on the outputs work for testing.

All peripherals are configured directly through registers (no TivaWare driver library).

## How it works

| Piece | Details |
|---|---|
| **PWM** | Module 0, generators 0 and 2, down-count mode. 16 MHz system clock / 16 = 1 MHz PWM clock, LOAD = 999, so **1 kHz** PWM. Outputs on PB6, PB7, PE4, PE5. |
| **ADC** | ADC0 sample sequencer 2, software triggered, reads two channels per conversion: AIN0 (PE3) = speed, AIN1 (PE2) = strength. 12-bit (0-4095). |
| **Timing** | SysTick interrupt every 1 ms increments a millisecond counter; the main loop advances the pattern without blocking. |
| **Pattern** | An 8-step table. Adjacent channels overlap at 70 % between the 100 % steps so the rotation is smooth instead of jumping from output to output. |

Each pass through the main loop:

1. Reads both sliders.
2. Maps **strength** to a 0-1000 (per-mille) duty scale.
3. Maps **speed** to a step interval from 125 ms (slow) down to 5 ms (fast).
4. Advances to the next step when that interval has passed.
5. Scales the current step's percentages by the strength and writes the four compare registers.

`duty_to_compare()` converts a per-mille duty cycle into a compare value, and handles 0 % and 100 % as special
cases so the output is fully off or fully on.

```
step:   0     1     2     3     4     5     6     7
ch1:  100    70     0     0     0     0     0    70
ch2:    0    70   100    70     0     0     0     0
ch3:    0     0     0    70   100    70     0     0
ch4:    0     0     0     0     0    70   100    70
```

## Wiring

| Signal | Pin |
|---|---|
| PWM channel 1 / 2 | PB6 (M0PWM0) / PB7 (M0PWM1) |
| PWM channel 3 / 4 | PE4 (M0PWM4) / PE5 (M0PWM5) |
| Speed slider | PE3 (AIN0) |
| Strength slider | PE2 (AIN1) |

> When driving coils for the first time, use the commented-out line in `main()` that caps the duty cycle at
> 25 %, and use flyback diodes across inductive loads.

## Building

Written for Keil µVision with the `Keil.TM4C_DFP` device pack (`TM4C123GH6PM.h`) and the default 16 MHz clock.
Create a TM4C123GH6PM project, add `src/main.c` and the pack's startup file, and build.
