# LUMI LCD diagnostics — ESP32-S3 v0.6.8

Read the [canonical LCD hardware and initialization reference](../docs/LCD.md) before wiring. It contains the only current J8 map, Q2/Q4 electrical precautions, initialization sequence and measured software benchmarks.

Physical LCD resolution is **320x240 (landscape, owner-confirmed)**. Existing firmware compiles with ILI9327 experimental 240x400 logical canvas (larger than the confirmed physical panel), RGB565, MADCTL C0, requested 40 MHz SPI mode 0, Q2 active LOW PWM 75% at 1 kHz, Q4 HIGH. Controller ID is not confirmed. **The LCD flex has no MISO/SDO output. Leave GPIO7 disconnected.** Existing v0.6.8 still enables optional readback at boot; use `miso0` then `power` to avoid it during the session. A failed read is expected and does not indicate MOSI failure. No application NVS settings; all changes are volatile.

For landscape addressing, send `rot 90`, `res 320 240`, then `r` (MADCTL 60); use `rot 270` instead of `rot 90` for the opposite orientation (MADCTL A0). Verify visual orientation on the panel. This documentation update does not alter compiled defaults.

## Build and flash

| Environment | Flash | PSRAM | SDK memory type | Bootloader |
|---|---|---|---|---|
| n8r8 | 8 MB Quad | 8 MB Octal | qio_opi | QIO 80 MHz |
| n16r8 | 16 MB Quad | 8 MB Octal | qio_opi | QIO 80 MHz |
| n32r16 | 32 MB Octal | 16 MB Octal | opi_opi | OPI 80 MHz |

```sh
pio run -e n32r16
pio run -e n32r16 -t upload
pio device monitor -b 115200
```

[GitHub Actions](https://github.com/RobertRupa/lumi-board/actions) provides target-specific merged-flash-v0.6.8-<target>.bin plus SHA256SUMS. Use [ESP Web Flasher](https://espressif.github.io/esptool-js/) at offset 0x0000; keep original flash mode/size/frequency. Match the exact module. OPI bootloader uses ROM-compatible DOUT header; quad targets use QIO bootloader with DIO header. Common compact OTA partition layout below 8 MB; no filesystem/core-dump partition. Back up existing contents before erasing. No eFuse modification.

## Serial console

115200 8N1, LF or CRLF; terminal local echo off. Enter executes, Backspace edits, Up/Down recalls commands, Ctrl-C or stop cancels jobs. ACK indicates command acceptance only.

| Commands | Action |
|---|---|
| help / status / stats / fps | Help and configuration/performance reports |
| power / poweroff / r / stop | Apply configured controls and initialize / inactive levels / reset and init / cancel |
| miso0 | Disable unused readback; then power or r |
| profile ili9327 / legacy | Working profile / historical ILI9341 240x320 comparison; then r |
| spi MHz / slow / 1 / 5 / a / b / c | Requested 1–80 MHz / 100 kHz / 1,5,10,20,40 MHz |
| dma0 / dma1 / hw / soft | Arduino SPI fallback / IDF DMA / hardware / bit-bang; then r |
| bench N / benchall / animate | 1–100 full frames (default 5), eight-clock sweep (3 each), continuous composite |
| diag / overlay0 / overlay1 | Redraw composite / hide or show header |
| grid / zones / columns / checker / gradient / bars / bounds / fill RRGGBB | Pattern tests; preserve header when overlay on |
| rect X Y W H | White rectangle; header overlap rejected when overlay on |
| t / loop | Color test sequence / repeat |
| mad XX / rot 0,90,180,270 / res W H | Orientation / geometry diagnostics; rot/res require r |
| cs0 / cs1 / cs2 / frame0 / frame1 / frame2 | Framing and address-window experiments |
| fmt565 / fmt666 / offset X Y / raw XX [YY ...] | Low-level experiments, verify panel bounds |
| p0..p100 / brightness N / high N / low N | PWM controls; brightness also updates RAM startup duty |
| q0/q1/qz / w0/w1/wz / z | Raw Q4/Q2 controls; retain isolated circuits |
| bootlow N / pwmhz N / before / after | Startup PWM physical LOW duty / frequency / timing |
| q2low/q2high / q4low/q4high | Logical polarity; releases associated control |
| auto0/auto1 / factory | RAM autostart control / restore compiled defaults and release Q2/Q4 |
| hb0/hb1 / echo0/echo1 / history | Serial settings |

Optional id/read/readhz/miso1 commands are present for experiments with other verified SDO-equipped displays only; not applicable to this flex. `save` does not persist settings.

## DMA and performance

ESP-IDF SPI2/GDMA owns the bus exclusively in DMA mode. Two 480x480 RGB565 PSRAM buffers (900 KiB total) and two internal DMA-capable 16 KiB staging buffers alternate. Transfers are synchronous; there is no concurrent producer/consumer pipeline or panel page flipping. Header and pattern use separate address windows, not automatic pixel-difference tracking. Active DMA raster avoids unconditional delay(1); fallback retains cooperative delays. DMA allocation/init failure selects Arduino fallback; transfer failure aborts and requires r. Bench FPS includes raster/packing, transfer and scheduling; it is not panel refresh. See [measured results](../docs/LCD.md#performance-evidence-owner-serial-log-2026-12-06).

40 MHz is owner-observed working. Higher requested rates are experiments, not certified electrical operating limits. Use visual pattern validation and external scope/logic analyzer for actual SCK/CS/DC/MOSI. No register acknowledgment is available.
