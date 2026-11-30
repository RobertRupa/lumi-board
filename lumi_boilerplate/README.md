# STM32F730Z8T6 / Lunii hardware boilerplate

This project reconstructs the hardware interfaces observed in the attached
board's internal bootloader and QSPI application. It intentionally links at
`0x90000000`, matching the bootloader's QSPI XIP application slot, and therefore
does not by default replace the internal 64 KiB bootloader.

## Display result

The display controller was identified from its complete initialization sequence:

- Controller: **ILI9341**
- Interface: **SPI4, write-only, 8-bit**
- Active geometry: **320 x 240**
- Pixel format: **RGB565 (16 bpp)**
- Orientation: `MADCTL = 0x48`
- SCK: `PE12`, SPI4 AF5
- MOSI: `PE14`, SPI4 AF5
- CS: `PE15`
- D/C: `PE11`
- RESET: `PE13`
- Backlight: `PE9`, TIM1_CH1 PWM, AF1

The recovered reset/init sequence includes `0xCB`, `0xCF`, `0xE8`, `0xEA`,
`0xED`, `0xF7`, `0xC0`, `0xC1`, `0xC5`, `0xC7`, gamma tables, sleep-out and
display-on commands. The demo clears the panel and displays three RGB test
bands.

## Recovered peripheral map

| Peripheral | Pins / settings | Confidence |
|---|---|---|
| UART4 | PA0 / PA1, AF8, 115200 baud | Confirmed |
| I2C3 | PA8 / PC9, AF4, timing `0x30205E3D` | Confirmed |
| ADC3 | PA3 / PF3, analog | Confirmed |
| DAC | PA4 / PA5, channels 1 / 2 | Confirmed |
| SDMMC2 | PD6 CK, PD7 CMD, PG9-PG12 D0-D3, AF11 | Confirmed |
| SPI4 | PE12 SCK, PE14 MOSI, AF5 | Confirmed |
| LCD control | PE11 D/C, PE13 RESET, PE15 CS | Confirmed |
| Backlight | PE9, TIM1_CH1 AF1, PSC 39, ARR 99 | Confirmed |
| TIM6 | Basic timer, configured but interrupts not enabled | Confirmed use |
| DMA1 / DMA2 | Clocks enabled | Confirmed use |
| USB OTG FS | PA11 / PA12, AF10; stock firmware exposes a virtual COM | Confirmed use |
| QSPI boot flash | PE2, PF6, PF8, PF9, PB2, PB6; 512 KiB, XIP at `0x90000000` | Confirmed |
| IWDG | Used by stock firmware, deliberately not enabled here | Confirmed use |
| Button inputs and audio routing | Present, but specific behavior still requires live validation | Partly reconstructed |

The stock startup initializes peripherals in this order: GPIO, DMA, ADC3, DAC,
I2C3, IWDG, SDMMC2, SPI4, TIM1, TIM6.

## Build

```sh
make
```

Expected outputs are under `build/`:

- `firmware.elf`
- `firmware.bin`
- `firmware.hex`
- `firmware.map`

## Safe use

Do not write the produced binary to `0x08000000`: that address contains the
stock bootloader. This project expects the QSPI peripheral already configured in
the stock boot chain. Flashing it into QSPI must be done through the board's
validated updater or a separately tested QSPI programming procedure.

The sample initializes only the reconstructed register-level features. A
production SDMMC2 driver, QSPI update path, USB stack, audio flow, NFC/I2C
protocols, and button debouncing are intentionally not guessed.
