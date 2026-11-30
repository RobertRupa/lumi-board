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

## Display reconstruction

The active application contains a dedicated ILI9341-style driver with:

- 320 x 240 framebuffer geometry.
- `0x2A` column address and `0x2B` row address commands.
- `0x2C` write-RAM data stream.
- RGB565 payload length of 153600 bytes for a full-screen clear.
- `MADCTL 0x48`, `COLMOD 0x55`.
- Exact power, gamma, display-timing, reset, sleep-out and display-on sequence.

The LCD command sequence and active bitmap path establish the controller
family independently of the partially obscured physical panel marking.

## Limitations

Binary decompilation cannot restore original source names, project structure,
USB descriptors, or complete application-level NFC/audio protocols. The
boilerplate reconstructs the verified hardware map and low-level drivers; it
does not claim to be source-identical to the stock firmware.
