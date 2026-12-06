# Hardware pin map

## LCD connector J8 (12-contact FPC)

See the [canonical LCD hardware and initialization reference](../docs/LCD.md#j8-electrical-connection) for the complete current wiring, Q2/Q4 precautions and write-only interface. Physical resolution is 320x240 (landscape, owner-confirmed). The flex has no MISO/SDO output (owner confirmation). ILI9327 is the working profile, not a confirmed silicon ID.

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

I2C3 device addresses/protocols and button roles require live tracing. Stock USB is observed, but this boilerplate does not contain a USB stack. LCD observations and unresolved electrical details are maintained in the canonical reference above.
