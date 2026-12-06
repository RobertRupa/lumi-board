# Minimal LUMI LCD example — Arduino / ESP32-S3

Standalone reference test for reuse in other projects. The full DMA diagnostic application remains in [esp32s3_lcd_test](../../esp32s3_lcd_test/README.md).

**Before wiring:** read [canonical hardware reference](../../docs/LCD.md). J8.1 common GND, J8.2 GPIO11 MOSI, J8.3 GPIO9 D/C, J8.4 GPIO12 SCK, J8.5 GPIO10 CS, J8.6 GPIO8 RESET. GPIO13 drives isolated Q2 control, GPIO14 isolated Q4 control; never drive J8.11/10 directly. Retain the verified original supply and driver circuits, isolate STM32 outputs. No MISO; GPIO7 unused.

Physical LCD resolution is **320x240 (landscape, owner-confirmed)**. Existing example source uses an experimental logical canvas larger than the confirmed panel. Compiled settings: ILI9327 functional profile, 240x400 RGB565, MADCTL C0, requested 40 MHz mode 0, per-byte register CS, Q2 active LOW 75% PWM at 1 kHz, Q4 HIGH. Automatic startup follows the canonical initialization sequence. No register reads, NVS, DMA or PSRAM framebuffer. A 480-byte line buffer is used; pixels sent MSB first. FPS is elapsed raster + transfer time, not measured LCD refresh. Controller silicon identity is unknown. The example is not a full vendor-specific driver.

To adapt this example to landscape, change WIDTH/HEIGHT to 320/240, MADCTL to 0x60 (or 0xA0 for opposite orientation), and adjust the fixed pattern band boundaries to the new height. The row buffer then becomes 640 bytes. These changes are not applied by this documentation-only update; verify the orientation on hardware.

## Build and upload

From this directory:

```sh
pio run -e n32r16
pio run -e n32r16 -t upload
pio device monitor -e n32r16 -b 115200
```

Other environments: n8r8 and n16r8. Match actual module. CI compiles all three.

## Serial commands (single character, case sensitive)

| Key | Action |
|---|---|
| t | RGB bars, grayscale, checkerboard, border |
| r | Reset and initialize |
| R/G/B/W/K | Red/green/blue/white/black fill |
| + / - | Adjust active-low PWM in 5% steps |

Use visible pattern inspection for validation. No LCD acknowledgment exists. Scope SCK for actual clock and signal integrity. Build success is not a physical test.
