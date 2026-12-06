# LUMI LCD test — ESP32-S3

Standalone SPI test, adapted from the previously prepared LCD test project and the recovered [ILI9341 driver](../lumi_boilerplate/src/ili9341.c). Native 240x320 address space with MADCTL 0x48; RGB565, SPI mode 0, initial 1 MHz.

| J8 | LCD | ESP32-S3 |
|---|---|---|
| 1 | GND | GND |
| 2 | MOSI | GPIO11 |
| 3 | D/C | GPIO9 |
| 4 | SCK | GPIO12 |
| 5 | CS | GPIO10 |
| 6 | RESET | GPIO8 |
| 7–10 | Unknown / NC candidate | Leave disconnected |
| 11–12 | Measured 3.3 V | Verify individual supply roles before connecting |

Disconnect original MCU outputs before driving the LCD. Backlight circuit is unknown; no GPIO assigned. See [hardware pinout](../lumi_boilerplate/PINOUT.md).

Build: `pio run -e esp32s3`. Flash: `pio run -e esp32s3 -t upload`. Monitor: `pio device monitor` (115200). Commands: t=test, r=reset/init, 1/5/a/b/c=1/5/10/20/40 MHz. Serial output confirms transmission, not display response.

[GitHub Actions](../../actions) builds firmware and uploads individual BINs, a merged flash image for address 0x0, and SHA256 checksums. The merged image is for the default 8 MB DevKitC-1 configuration; verify your module before flashing. Physical LCD testing is still required.
