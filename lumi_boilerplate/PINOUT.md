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
