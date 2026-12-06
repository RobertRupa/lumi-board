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
| 10 | 63 (via Q4) | PE10 | Q4 switched node; role/polarity unknown |
| 11 | 60 (via Q2) | PE9 | Q2 switched node; 3.3 V previously measured; backlight candidate |
| 12 | — | — | 3.3 V measured |

The package-pin measurements are owner-reported; GPIO/function assignments
are correlated with the recovered firmware. The earlier J8.7-to-MCU-pin-38
measurement was withdrawn and must not be used as a ground assignment.
Pins 7–9 may be unused, but this is not established; pin 10 is connected via Q4.
Pin 1 is at the lower end in the supplied component-side photo, inferred
from the white PCB dot; verify connector orientation before wiring.

Owner-reported follow-up tracing links J8.11 via Q2 to MCU pin 60 and J8.10 via Q4 to MCU pin 63. PE9 (TIM1_CH1, AF1) is the recovered backlight PWM signal; PE10/Q4 function is not confirmed. The transistor topology, active polarity and supply roles remain unknown. For ESP32-S3 testing use GPIO13 at the isolated Q2 control input and GPIO14 at the isolated Q4 control input, not directly at J8.11/10. Retain the original driver circuits and verify voltage/current limits. Disconnect original MCU outputs before driving externally. See [ESP32-S3 test](../esp32s3_lcd_test/README.md).

See [PINOUT.md](PINOUT.md) for the full hardware map.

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

## ESP32-S3 LCD diagnostic firmware

See [ESP32-S3 LCD test v0.3](../esp32s3_lcd_test/README.md) for the diagnostic command reference, Q2/Q4 control precautions and Web Flasher build. Owner observed backlight but no image with v0.2; serial logs showed completion of SPI writes, not panel acknowledgement. v0.3 adds slower SPI, alternate init, manual power sequencing, GPIO probing and display tests.


ESP32-S3 diagnostic v0.4 adds N8R8, N16R8 and N32R16 memory-specific builds; see [target and flash instructions](../esp32s3_lcd_test/README.md#v04-memory-targets). No STM32 firmware changes.


v0.5 adds cooperative LCD jobs and interactive Serial TUI; see [diagnostics](../esp32s3_lcd_test/README.md#v05-cooperative-serial-tui).


## v0.6 bench observations (owner report)
Q2 GPIO13 control LOW (w0) activates backlight, PWM works. Q4 GPIO14 control LOW (q0) changes panel appearance; precise switched circuit function remains unverified. With q0/w0, screen white; u0/u1 and LCD off/on/inversion commands produce no visible change. Earlier pattern showed static on about one fifth. These are observations, not proof of SPI communication. v0.6 adds active-low defaults, manual power sequence, legacy SPI framing and GRAM diagnostics. Retain original transistor circuits; never drive J8.10/11 directly.


## v0.6.1 PWM-dependent white screen (owner report)
Owner reports that without changing PWM to e.g. p75, the screen stays white. The exact duty/polarity in the observation is not measured. In v0.5 the default p75 produced approximately 75% HIGH / 25% LOW at GPIO13; v0.6 inverted the logical duty convention. To reproduce the earlier waveform, v0.6.1 explicit power defaults to 25% LOW / 75% HIGH, 1 kHz, before LCD reset. Boot remains Hi-Z. Use high 75 or low 25 for polarity-independent reproduction, low 75 for the opposite comparison, bootlow 75 to change the next power sequence, before/after to choose PWM timing, pwmhz 1000 to configure frequency (100..20000 Hz). pN retains active-low logical duty by default; logs report physical HIGH/LOW counts. PWM and raw Q2 commands no longer cancel ongoing LCD jobs. Changes are volatile. White screen dependency is an observation, not proof of correct GRAM/SPI or Q2 circuit function. Verify driver isolation, voltage, and current; measure LCD supply and RESET under constant LOW versus PWM. No automatic power-up at boot.


## v0.6.2 verified control combination and NVS
Owner reports hb0, legacy, p75, q1 makes image appear; v0.6.1 power makes it disappear. Default Q2 active LOW (logical p75 = approximately 75% LOW / 25% HIGH at 1 kHz), Q4 active HIGH. Exact electrical function and actual valid pixel output remain unverified. Default power sequence applies PWM first, then Q4 HIGH, waits 300 ms, resets and initializes LCD. The prior 25% LOW default is superseded. No automatic power-up without explicit persisted opt-in.

| Command | Function |
|---|---|
| power | Apply configured PWM then active Q4, reset/init/test |
| poweroff | Stop job and drive configured inactive Q2/Q4 levels |
| q2low / q2high | Logical Q2 polarity, release Q2 first |
| q4low / q4high | Logical Q4 polarity, release Q4 first |
| bootlow 75 | Physical startup LOW duty (independent of polarity) |
| auto1 / auto0 | Enable/disable next boot autostart; save required |
| save | Persist startup duty, frequency, polarity, timing, autostart and SPI/GRAM settings |
| factory | Clear only this firmware NVS configuration, restore RAM defaults and release Q2/Q4 |

NVS uses one versioned, validated record in namespace lumi-lcd. Missing/invalid record falls back to defaults. Saved autostart starts after a 5-second cancel window; stop or auto0 cancels pending start. No automatic save. pN changes live PWM only; set bootlow N before save to change startup physical duty. Raw q0/q1 and w0/w1 unchanged. Polarity changes release associated pin and require explicit power command. The optional after mode deliberately delays PWM until init, for comparison only. Retain isolated original transistor circuits. No MISO; visible image alone is not proof of correct pixels. Test fill FF0000/00FF00/0000FF.


## v0.6.3 geometry diagnostics
Owner reports higher physical HIGH duty reduces brightness, consistent with Q2 active LOW; about one fifth of image remains absent. 240x400 is a hypothesis, not a measured resolution. ILI9341 nominal geometry is 240x320. Do not infer the controller from the missing area alone.

Commands (stop active test before changing geometry):
- res W H: logical canvas 16..480 per axis; preserves current MADCTL orientation. res 240 400 and res 400 240 are independent diagnostic windows, not panel detection.
- rot 0/90/180/270: swaps logical dimensions on MV change, preserves native geometry.
- profile ili9341/ili9327/st7789/ili9488: nominal geometry 240x320/240x400/240x320/320x480, RGB565 except ILI9488 RGB666. Non-LUMI profiles are conservative DCS-only experiments (MADCTL, COLMOD, Sleep Out, GRAM clear, Display ON); NOT full vendor-specific initialization or verified compatibility. No guessed analog power register values.
- zones: five horizontal colored bands; columns: five vertical bands; bounds: outer border and 16-pixel grid; rect X Y W H: white rectangle in explicit window. Existing offset X Y applies to all writes. Limits of 1024 addresses are software diagnostic bounds, not guaranteed panel GRAM capacity.
- brightness N: logical active duty 0..100, updates startup physical LOW duty and live PWM without cancelling active test. save persists settings.
- NVS schema changed: prior v0.6.2 record is rejected, factory defaults used, autostart off until explicitly saved. New geometry, controller and orientation saved alongside previous settings.

Suggested controlled test: hb0, legacy, power; wait for completion; stop; bounds; zones; columns. Then res 240 400, r, bounds; compare rot 90, r, bounds (400x240); compare profile ili9327, r. Use one command at a time; stop cancels previous job. Restore legacy if image worsens. Compare frame0/frame1/frame2 and cs0/cs1/cs2 without changing several variables together. Check the physical location of missing strip under rotation, and measure supply/RESET/SPI if it remains fixed. No MISO readback or physical verification. Build outputs merged-flash-v0.6.3-<target>.bin.


## v0.6.4 compiled defaults, automatic start, optional readback
Owner reports manual p75, q1, r still required after reset. Remove firmware Preferences/NVS entirely; ignore existing NVS records, no reads/writes/erase. Compiled defaults: PWM Q2 active LOW 75% at 1 kHz, Q4 HIGH, LUMI legacy 240x320 RGB565, SPI mode 0 at 1 MHz, heartbeat off. After 300 ms boot grace, automatically apply PWM then Q4 then wait 300 ms and reset/init/test. stop or auto0 cancels pending startup; auto settings are RAM only and reset on reboot. factory restores RAM defaults and releases Q2/Q4; power restarts explicitly. No save command needed. All geometry experiments remain volatile. Retain isolated transistor control inputs. Q4 role and complete pixel output not confirmed.

MISO: J8.7/8/9 unknown, no verified LCD SDO route. GPIO7 is an optional ESP32-S3 input, only if free and electrically verified. Never connect unknown power/output pins without tracing and voltage checks. miso1 enables hardware SPI readback using GPIO7; miso0 disables it. id reads D3 with four raw bytes; read XX N reads 1..16 raw bytes, including any dummy bytes; no automatic identification and no proof of valid response from all-zero/all-FF values. No SDO connection required for normal writes. Physical display/SDO tests pending.


## v0.6.6 default ILI9327 and composite FPS benchmark
Owner reports profile ili9327 followed by r produces test pattern. Compiled default and factory RAM reset now select ILI9327 experimental DCS profile, 240x400 RGB565, MADCTL 48, 1 MHz hardware SPI, p75/q1 automatic start. This is the owner-observed working profile, not a confirmed controller ID. No NVS. legacy still selects ILI9341 240x320 for comparison. After init, composite raster includes a text header above RGB bars, grayscale gradient and checkerboard. Header shows MISO/MOSI status, raw ID, configured geometry, PWM/Q4, SPI frequency, TX FPS and benchmark average. No measured panel refresh rate: FPS measures full raster generation and transfer wall time, including cooperative loop delays, excluding final header-only update. bench [N] sends N full composite frames (default 5, 1..100) at current SPI frequency, reports average FPS, min/max/avg frame ms and pixel payload KiB/s; animate continuously sends frames with changing checkerboard, stop cancels, fps reports last frame, diag redraws composite, overlay0/overlay1 hide/show text. Final header refreshed separately with measured value. Existing standalone patterns remain available without overlay for raw geometry tests. MISO GPIO7 only if verified LCD SDO. Physical validation pending. Build outputs merged-flash-v0.6.6-<target>.bin.


## v0.6.7 orientation and protected overlay
Owner photo shows readable transmitted pixels but vertical mirror of the entire image (not just glyphs), red/blue swap, and apparent temporary overlap of test bars with text. Default ILI9327 MADCTL changes 48 -> C0 (MY toggle, BGR toggle); orientation/color remain hardware hypotheses until retested. For comparison use mad 48, mad C8 (vertical correction only), mad C0 (vertical + RGB correction), or mad 40 (color correction only). ILI9327 rotation presets relative to C0: C0/60/00/A0. No NVS. Header and pattern now sent as two distinct CASET/PASET windows; header only update never writes pattern; pattern only update never writes header. Color loop, fill, columns, bounds, grid, zones, gradient, checker, bars respect reserved header when overlay enabled. rect rejects overlap unless overlay0. Initial GRAM clear remains full-screen before Display ON. Benchmark counts both windows, separately logs pattern time, and reports TX FPS (not panel refresh). No physical verification. If windows still wrap into other regions, inspect controller addressing, frame2 and CS modes; do not assume software clipping guarantees correct hardware address decode.


## v0.6.8 DMA performance
Default hardware SPI requested 40 MHz (owner reports working at 40 MHz), ILI9327 240x400 RGB565 MADCTL C0, p75/q1, no NVS. IDF SPI2 DMA auto channel owns the bus exclusively; Arduino SPI fallback is selected if allocation/init fails or transfer error occurs. Two 480x480 RGB565 PSRAM buffers (921600 bytes total, maximum diagnostic geometry) alternate per dirty rectangle; two 16 KiB internal DMA staging buffers alternate per chunk. Transfers are synchronous queued-driver transactions, not overlapped producer/consumer or panel page flipping. Header and pattern remain independent dirty rectangles; no pixel-diff optimization. Readback uses separate 2 MHz SPI device handle with manual CS. spi MHz (1..80), readhz Hz (100000..10000000), dma0/dma1 (then r), stats, benchall (3 frames each at 1/5/10/20/40/50/60/80 MHz; restores previous requested clock on finish/stop). Clocks are requested values, not measured SCK; divider rounding and panel integrity require scope/visual validation. 50..80 MHz experimental. FPS includes generation/packing, transfer and scheduling; render/pack and DMA wait times separately shown. No idle delay during active DMA raster; cooperative serial servicing between chunks. Existing fallback delay retained. DMA failure aborts and selects fallback, manual r required. No physical benchmark yet.
