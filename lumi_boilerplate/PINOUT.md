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


## v0.6.5 LCD link diagnostic screen
GPIO7 is the ESP32-S3 MISO input, enabled by default in hardware SPI; LCD connector SDO pin is NOT identified. Connect only a confirmed compatible SDO signal, never an unknown power pin. Startup retains compiled p75 -> q1 -> reset/init, no NVS. After init, firmware reads D3 ID and twice reads 0B MADCTL and 0C COLMOD, then renders text on LCD and prints raw results on serial. MATCH means repeated register bytes matched configured values; UNVERIFIED means no reliable match (could be floating pin, unsupported read protocol, wiring or controller mismatch). MOSI TX ONLY means no verified readback, not a failed MOSI line. A visible text screen is itself evidence of pixel writes. diag repeats the check and redraws screen. t/loop run color tests manually. miso0 disables readback, miso1 enables it; r reinitializes. All settings volatile. No physical validation yet.


## v0.6.6 default ILI9327 and composite FPS benchmark
Owner reports profile ili9327 followed by r produces test pattern. Compiled default and factory RAM reset now select ILI9327 experimental DCS profile, 240x400 RGB565, MADCTL 48, 1 MHz hardware SPI, p75/q1 automatic start. This is the owner-observed working profile, not a confirmed controller ID. No NVS. legacy still selects ILI9341 240x320 for comparison. After init, composite raster includes a text header above RGB bars, grayscale gradient and checkerboard. Header shows MISO/MOSI status, raw ID, configured geometry, PWM/Q4, SPI frequency, TX FPS and benchmark average. No measured panel refresh rate: FPS measures full raster generation and transfer wall time, including cooperative loop delays, excluding final header-only update. bench [N] sends N full composite frames (default 5, 1..100) at current SPI frequency, reports average FPS, min/max/avg frame ms and pixel payload KiB/s; animate continuously sends frames with changing checkerboard, stop cancels, fps reports last frame, diag redraws composite, overlay0/overlay1 hide/show text. Final header refreshed separately with measured value. Existing standalone patterns remain available without overlay for raw geometry tests. MISO GPIO7 only if verified LCD SDO. Physical validation pending. Build outputs merged-flash-v0.6.6-<target>.bin.


## v0.6.7 orientation and protected overlay
Owner photo shows readable transmitted pixels but vertical mirror of the entire image (not just glyphs), red/blue swap, and apparent temporary overlap of test bars with text. Default ILI9327 MADCTL changes 48 -> C0 (MY toggle, BGR toggle); orientation/color remain hardware hypotheses until retested. For comparison use mad 48, mad C8 (vertical correction only), mad C0 (vertical + RGB correction), or mad 40 (color correction only). ILI9327 rotation presets relative to C0: C0/60/00/A0. No NVS. Header and pattern now sent as two distinct CASET/PASET windows; header only update never writes pattern; pattern only update never writes header. Color loop, fill, columns, bounds, grid, zones, gradient, checker, bars respect reserved header when overlay enabled. rect rejects overlap unless overlay0. Initial GRAM clear remains full-screen before Display ON. Benchmark counts both windows, separately logs pattern time, and reports TX FPS (not panel refresh). No physical verification. If windows still wrap into other regions, inspect controller addressing, frame2 and CS modes; do not assume software clipping guarantees correct hardware address decode.
