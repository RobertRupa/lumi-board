# Reverse-engineering evidence

The firmware extraction was performed without changing option bytes or erasing
memory. The ST-LINK reported read protection level 0 (`RDP=0xAA`).

## Dumps

| File | Size | SHA-256 |
|---|---:|---|
| `../artifacts/dump/firmware.bin` | 65536 | `6f8cc455d0a3c41200927b8a3208ea862efbceed633484166c8224adb66fdf51` |
| `../artifacts/dump/application.bin` | 262144 | `aec263fac9aa27e519a990e1257bf11defed723767c979e5a49da903f8b9b6b6` |
| `../artifacts/dump/qspi-full.bin` | 524288 | `47fa703a702ebb00456f53be5aa444b383735d4cb1919661bc216f0f38428e6b` |

The 64 KiB internal image is a bootloader/updater. Its reset path initializes
QSPI, validates an application vector table at `0x90000000`, and jumps to the
application reset handler. The external 512 KiB dump contains the active and
alternate 256 KiB slots.

## Display reconstruction (historical STM32 evidence)

The active application contains an ILI9341-style command sequence: 2A/2B address windows, 2C RAM write, a 153600-byte RGB565 clear, MADCTL 48 and COLMOD 55, power/gamma tables, reset, sleep-out and display-on. The reconstructed driver is [src/ili9341.c](src/ili9341.c). These facts establish the software command path, not physical silicon identity or native panel geometry. Later ESP32 bench observations favor the ILI9327 profile. The owner confirms physical resolution 320x240 (landscape); prior tests used an experimental 240x400 logical canvas larger than the physical panel. The owner confirmed no MISO on the flex. See [canonical LCD reference](../docs/LCD.md) for all wiring, initialization and current measurements.

## Limitations

Binary decompilation cannot restore original source names, project structure, USB descriptors or complete NFC/audio protocols. The boilerplate reconstructs low-level drivers and does not claim source identity. Historical iterations are retained in Git history.
