# LUMI LCD — hardware and initialization reference

Updated 2026-12-06. Applies to the owner-tested LUMI board with 12-contact J8 FPC and the ESP32-S3 diagnostic firmware. This is the canonical LCD reference; earlier experiments are available in Git history, not active wiring instructions.

## Hardware identity and evidence

- **Write-only SPI, 4-wire control** (SCK, MOSI, CS, D/C), separate active-low reset and original Q2/Q4 driver circuits.
- **No MISO/SDO output on the LCD flex**, confirmed by the board owner. Do not connect GPIO7 to the flex. Unknown contacts are not candidate MISO connections.
- **Physical LCD resolution: 320 x 240 pixels (width x height, landscape), confirmed by the board owner.** The working ILI9327 software profile uses RGB565; the existing firmware defaults to an experimental 240 x 400 logical address space, larger than the confirmed physical panel. Owner reported a visible pattern with `profile ili9327` then `r`, and operation at requested 40 MHz. Physical controller marking/ID is not confirmed; ILI9327 is a functional profile, not a proven chip identity.
- Recovered STM32 firmware uses an ILI9341-style command sequence and a 153600-byte clear (320 x 240); this agrees with the newly confirmed physical pixel count, but does not prove the silicon type. Compare the legacy profile separately if needed.
- v0.6.8 firmware defaults: MADCTL C0, 40 MHz requested SPI, DMA, 240 x 400 experimental portrait canvas (larger than the physical panel). These are compiled settings, not measured electrical timing or proof of color/orientation correctness.

## J8 electrical connection

Numbering follows owner continuity measurements and the original STM32F730Z8T6 LQFP144 GPIO mapping. Verify physical pin 1 orientation on your board before wiring; the white PCB dot was an inferred indicator only.

| J8 | STM32 GPIO (package pin) | Signal / evidence | ESP32-S3 connection |
|---:|---|---|---|
| 1 | — | GND, measured | Common GND |
| 2 | PE14 (67), SPI4 AF5 | MOSI / SDI | GPIO11 output |
| 3 | PE11 (64) | D/C | GPIO9 output |
| 4 | PE12 (65), SPI4 AF5 | SCK | GPIO12 output |
| 5 | PE15 (68) | CS, active LOW | GPIO10 output |
| 6 | PE13 (66) | RESET, active LOW; ~10 kΩ to GND | GPIO8 output |
| 7 | — | No connection found; NC candidate only | Leave open |
| 8 | — | Unknown | Leave open |
| 9 | — | Unknown | Leave open |
| 10 | PE10 (63), via Q4 | Switched node; precise role/topology unknown | GPIO14 to **isolated Q4 control input**, NOT J8.10 |
| 11 | PE9 (60), via Q2; TIM1_CH1 AF1 | Switched node, associated with backlight; 3.3 V previously measured | GPIO13 to **isolated Q2 control input**, NOT J8.11 |
| 12 | — | 3.3 V measured, supply role not independently established | Retain original supply; verify before connecting |

GPIO7 is not wired. No separate SDO contact exists according to the owner. The withdrawn J8.7-to-MCU-pin-38 reading must not be used as a ground assignment.

### Electrical precautions

Keep the original Q2/Q4 circuits. Isolate STM32 outputs from ESP32 outputs before applying signals; ensure common ground and compatible logic levels, verify supply voltage/current and avoid back-powering either MCU. Never drive switched J8.10/11 directly with GPIO13/14. A measured 3.3 V node does not establish a fixed power input or current capability. Do not assume Hi-Z means a transistor is off. Exact transistor topology, Q4 electrical function, pins 7–9 and the supply role of J8.12 remain unresolved.

## Power and initialization

The owner-observed working control combination is Q2 active LOW and Q4 HIGH. A higher physical HIGH duty reduces brightness. The historical opposite Q4 polarity and LOW 25% defaults are superseded.

| Setting | Current default |
|---|---|
| Q2 GPIO13 | PWM 1 kHz, logical 75%, approximately 75% LOW / 25% HIGH |
| Q4 GPIO14 | HIGH |
| Profile | ILI9327 (minimal DCS sequence) |
| Physical resolution | 320 x 240 (landscape, owner-confirmed) |
| Existing compiled logical geometry | 240 x 400 (portrait), offsets 0,0 |
| Pixel format | RGB565, COLMOD 55, high byte first |
| MADCTL | C0 (orientation/color correction hypothesis from earlier photo) |
| SPI | Mode 0, requested 40 MHz, CS0, frame1 |
| Persistence | None in application; settings reset at reboot |

Current sequence in v0.6.8 [main.cpp](../esp32s3_lcd_test/src/main.cpp):

1. Boot with Q2/Q4 Hi-Z; configure bus and wait 300 ms (stop or auto0 cancels pending start).
2. Apply Q2 PWM first, then Q4 HIGH; wait 300 ms.
3. RESET LOW 50 ms, HIGH 50 ms.
4. Send software reset 01; wait 50 ms.
5. Send 36 C0 (MADCTL), 3A 55 (COLMOD), 11 (Sleep Out); wait 250 ms.
6. Clear full GRAM to black (existing portrait addressing): CASET 2A: 00 00 00 EF; PASET 2B: 00 00 01 8F; RAMWR 2C then 192000 zero pixel bytes.
7. Send 29 (Display ON); wait 100 ms.
8. Render diagnostic header and pattern as separate address windows. Existing v0.6.8 attempts optional register reads before drawing unless disabled with miso0; this is unnecessary on this panel. The firmware does not require successful readback to render.

Default CS0 sends command and each register parameter with its own CS pulse; RAMWR is separate from the continuous pixel payload. D/C LOW for commands, HIGH for data. CS LOW during transfer, HIGH between transactions. The sequence is a minimal DCS-compatible working profile, not a complete vendor-specific power/gamma recipe or a measured factory waveform.

Manual equivalent in existing v0.6.8, one command at a time:
```text
stop
miso0
profile ili9327
power
```
Wait for initialization and pattern. `miso0` reconfigures the bus; `power` reinitializes. All settings are volatile. At reboot v0.6.8 enables optional MISO again; documentation cleanup does not change compiled firmware. Leave GPIO7 disconnected and interpret UNVERIFIED / all-00 or all-FF reads as expected absence of readback, not panel failure. Do not use id/read/miso1 on this flex. Visual pattern inspection and external probing are the validation methods.

## Landscape addressing (320 x 240)

For the current diagnostic firmware, select `rot 90`, then `res 320 240`, then `r` to request a 320 x 240 logical canvas (MADCTL 60), or use `rot 270` instead for the opposite orientation (MADCTL A0). Correct visual orientation and controller address limits still require testing. A landscape full-screen window is CASET `2A 00 00 01 3F`, PASET `2B 00 00 00 EF`, RAMWR `2C`, followed by 153600 RGB565 pixel bytes (76800 pixels). One row is 640 bytes; two exact-size RGB565 framebuffers require 307200 bytes. Existing compiled defaults and minimal example remain experimental 240 x 400 canvases; this documentation-only correction does not change firmware. Historical benchmarks below used 192000 bytes and must not be presented as measurements at the corrected resolution.

## Performance evidence (owner serial log, 2026-12-06)

v0.6.8, DMA=1, PSRAM buffers=1, historical 240x400 experimental canvas, RGB565, 192000 pixel bytes per full composite. Last complete benchall sweep, three frames per requested clock:

| Requested MHz | Mean TX FPS | Mean frame ms | Payload KiB/s |
|---:|---:|---:|---:|
| 1 | 0.616 | 1623.91 | 115.46 |
| 5 | 2.532 | 394.92 | 474.77 |
| 10 | 4.143 | 241.39 | 776.75 |
| 20 | 6.081 | 164.46 | 1140.10 |
| 40 | 7.934 | 126.04 | 1487.57 |
| 50 | 7.933 | 126.06 | 1487.37 |
| 60 | 7.932 | 126.07 | 1487.26 |
| 80 | 9.363 | 106.81 | 1755.47 |

A separate 80 MHz bench 10 reports 9.341 FPS, 107.06 ms mean and 1751.38 KiB/s. Earlier stats at requested 80 MHz reported render/pack 86.19 ms and DMA wait 19.59 ms (single frame). CPU-side generation/packing dominates that sample. Near-identical 40/50/60 results suggest clock-divider quantization; SCK is not measured. These are software timing results, not measured panel refresh or proof of error-free output at 80 MHz. Owner confirmed visible pattern at 40 MHz; retain that default, treat higher rates as experimental.

## Remaining unknowns

Physical controller part number, exact Q4 role and circuit topology, unknown connector contacts, supply ratings, measured SCK and signal integrity at high speeds. No readback through the LCD flex. Do not infer these from transmitted command logs. See [ESP32-S3 commands and build](../esp32s3_lcd_test/README.md) and [reverse-engineering evidence](../lumi_boilerplate/ANALYSIS.md).
