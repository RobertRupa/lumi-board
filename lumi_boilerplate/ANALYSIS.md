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

## Physical LCD connector evidence

Owner-reported continuity measurements associate J8 pins 2–6 with LQFP144
pins 67, 64, 65, 68 and 66 respectively. J8.1 is ground; J8.11 and J8.12
measure 3.3 V. J8.6 measures approximately 10 kΩ to ground.
The earlier reported connection of J8.7 to MCU pin 38 was corrected:
no connection was found. These measurements supplement the firmware
reconstruction. Follow-up owner tracing links J8.11 via Q2 to MCU package pin 60 (PE9, recovered backlight PWM) and J8.10 via Q4 to package pin 63 (PE10). The earlier 3.3 V reading on J8.11 is a node voltage, not proof of a fixed supply. Q4 function, transistor polarity/topology and J8.8–9 remain unverified. See [PINOUT.md](PINOUT.md#lcd-connector-j8-12-contact-fpc)
for the current connector map and confidence notes.

## Limitations

Binary decompilation cannot restore original source names, project structure,
USB descriptors, or complete application-level NFC/audio protocols. The
boilerplate reconstructs the verified hardware map and low-level drivers; it
does not claim to be source-identical to the stock firmware.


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
