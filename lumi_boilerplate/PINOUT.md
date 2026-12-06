# Verified hardware pin map

## LCD / ILI9341

| MCU pin | Function | Notes |
|---|---|---|
| PE12 | SPI4_SCK | AF5 |
| PE14 | SPI4_MOSI | AF5 |
| PE11 | LCD D/C | GPIO output |
| PE13 | LCD RESET | Active low pulse; 50 ms low |
| PE15 | LCD CS | Active low |
| PE9 | Backlight PWM | TIM1_CH1, AF1 |

The panel is not LTDC/RGB. It uses a 4-wire-control serial path (SCK, MOSI,
CS, D/C) plus reset and PWM backlight.

## LCD connector J8 (12-contact FPC)

Board measurements reported by the project owner, 2026-12-06, combined with
the recovered firmware GPIO map for STM32F730Z8T6 (LQFP144):

| J8 pin | MCU package pin | GPIO | Function / observation |
|---:|---:|---|---|
| 1 | — | — | GND (measured) |
| 2 | 67 | PE14 | SPI4 MOSI |
| 3 | 64 | PE11 | LCD D/C |
| 4 | 65 | PE12 | SPI4 SCK |
| 5 | 68 | PE15 | LCD CS, active low |
| 6 | 66 | PE13 | LCD RESET, active low; approximately 10 kΩ to GND measured |
| 7 | — | — | No connection found; NC candidate |
| 8 | — | — | Unknown |
| 9 | — | — | Unknown |
| 10 | — | — | Unknown |
| 11 | — | — | 3.3 V measured |
| 12 | — | — | 3.3 V measured |

The package-pin measurements are owner-reported; GPIO/function assignments
are correlated with the recovered firmware. The earlier J8.7-to-MCU-pin-38
measurement was withdrawn and must not be used as a ground assignment.
Pins 7–10 (group A) may be unused, but this is not established.
Pin 1 is at the lower end in the supplied component-side photo, inferred
from the white PCB dot; verify connector orientation before wiring.

PE9 (TIM1_CH1, AF1) controls backlight PWM in firmware, but its physical
connection to J8 and the LED power/driver topology remain unknown.
The two measured 3.3 V contacts are not proof of their individual supply
roles. Do not drive unknown contacts or connect a bare LED directly to a GPIO.
Disconnect the original MCU outputs before driving the LCD externally.

## Storage and mixed-signal

| MCU pins | Peripheral |
|---|---|
| PD6, PD7, PG9, PG10, PG11, PG12 | SDMMC2 CK, CMD, D0-D3, AF11 |
| PA8, PC9 | I2C3 SCL, SDA, AF4 |
| PA4, PA5 | DAC1, DAC2 analog outputs |
| PA3, PF3 | ADC3_IN8, ADC3_IN9 |
| PA0, PA1 | UART4 TX, RX, AF8 |
| PA11, PA12 | USB OTG FS DM, DP, AF10 |

## QSPI boot flash

| MCU pin | QSPI signal | AF |
|---|---|---|
| PB2 | CLK | 9 |
| PB6 | NCS | 10 |
| PF8 | BK1_IO0 | 10 |
| PF9 | BK1_IO1 | 10 |
| PE2 | BK1_IO2 | 9 |
| PF6 | BK1_IO3 | 9 |

The stock bootloader configures a 512 KiB device and enters memory-mapped
quad-read mode at `0x90000000`.

## Confidence caveats

- Controller identity is verified by the exact command sequence.
- The physical module vendor and panel suffix cannot be inferred from a binary.
- The connector FPC photo has no fully legible controller or manufacturer
  marking; the functional identification is ILI9341-compatible 320x240.
- I2C3 device addresses/protocols and button role assignments require
  transaction tracing or live probing. They are not invented in this project.
- USB is implemented by the stock application, but this project only enables
  the confirmed pins and clock; it does not include a USB stack.
