# LUMI LCD test — ESP32-S3

Standalone SPI test, adapted from the previously prepared LCD test project and the recovered [ILI9341 driver](../lumi_boilerplate/src/ili9341.c). Native 240x320 address space with MADCTL 0x48; RGB565, SPI mode 0, initial 100 kHz.

| J8 | LCD | ESP32-S3 |
|---|---|---|
| 1 | GND | GND |
| 2 | MOSI | GPIO11 |
| 3 | D/C | GPIO9 |
| 4 | SCK | GPIO12 |
| 5 | CS | GPIO10 |
| 6 | RESET | GPIO8 |
| 7–9 | Unknown / NC candidate | Leave disconnected |
| 10 | Q4 switched node; function unknown | GPIO14 to Q4 control input only |
| 11 | Q2 switched node; backlight candidate | GPIO13 to Q2 control input only |
| 12 | Measured 3.3 V | Verify supply role before connecting |

Disconnect original MCU outputs before driving the LCD. Retain original Q2/Q4 driver circuits, isolate STM32 control outputs and verify voltage, polarity and current limits before applying any GPIO signal. Never connect GPIO13/14 directly to J8.11/10. GPIO13/14 default to high impedance; this does not guarantee either transistor is off. See [hardware pinout](../lumi_boilerplate/PINOUT.md).

Build: `pio run -e esp32s3`. Flash: `pio run -e esp32s3 -t upload`. Monitor: `pio device monitor` (115200). Commands (send with newline): t=test, r=reset/init, 1/5/a/b/c=1/5/10/20/40 MHz; q0/q1/qz=Q4 low/high/Hi-Z; w0/w1/wz=Q2 low/high/Hi-Z; p0..p100=Q2 PWM at 1 kHz; i=invert PWM and release Q2; z=release both; ?=help. Raw levels are not confirmed on/off states. Reinitialize with r after establishing panel power. Start PWM at low verified active duty. Serial output confirms transmission, not display response.

[GitHub Actions](../../actions) builds firmware and uploads individual BINs, a merged flash image for address 0x0, and SHA256 checksums. The merged image is for the default 8 MB DevKitC-1 configuration; verify your module before flashing. Physical LCD testing is still required.

## v0.3 diagnostic procedure

At boot Q2/Q4 stay Hi-Z; no LCD commands are sent until requested. Establish verified panel power first. Send commands with LF or CRLF at 115200 baud. Original pinout is unchanged. Raw Q4/Q2 levels are not known on/off states.

| Command | Action |
|---|---|
| r | Reset 150 ms low, 150 ms recovery, initialize and test |
| start0 / start1 | Set Q4 to user-verified raw level, wait 300 ms, initialize |
| slow | 100 kHz SPI and reinitialize/test |
| m0..m3 | SPI mode selection and reinitialize/test |
| u0 / u1 | Recovered LUMI / alternate ILI9341 sequence, reinitialize/test |
| mad 48 / mad 28 | Set MADCTL hex byte; adjust address geometry and test |
| on / off | Display on/off |
| inv0 / inv1 | Display inversion off/on |
| loop / stop | Continuous RGB/white/black cycle / stop |
| g8..g12 | 5 Hz GPIO probe for 3 seconds; then restore SPI, send r |
| status | Current SPI/configuration status |

CS remains asserted across command and parameters, including RAM write payload. Sleep-out wait is 250 ms. GPIO probes hold other lines at known levels and do not toggle Q2/Q4. Only use Q2/Q4 commands with isolated original driver circuits and verified electrical limits. No MISO means no panel acknowledgement. Core-dump flash warnings from old firmware may be removed by erasing flash before programming (destroys existing contents).
