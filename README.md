# LUMI board

- [LCD hardware, wiring, initialization and bench results](docs/LCD.md) — canonical display reference.
- [ESP32-S3 LCD diagnostic firmware](esp32s3_lcd_test/README.md) — build, flash, serial commands.
- [Minimal ESP32-S3 LCD example](examples/lcd_minimal/README.md) — reusable write-only Arduino test.
- [STM32F730 hardware reconstruction](lumi_boilerplate/README.md) — original firmware evidence and boilerplate.
- [GitHub Actions builds](https://github.com/RobertRupa/lumi-board/actions).

LCD flex is write-only SPI with no MISO/SDO output. The physical LCD resolution is 320x240 (landscape, owner-confirmed); ILI9327 is the working software profile; exact controller identity is unconfirmed.
