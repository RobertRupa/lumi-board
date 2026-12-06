# LUMI LCD test — ESP32-S3

Standalone SPI test, adapted from the previously prepared LCD test project and the recovered [ILI9341 driver](../lumi_boilerplate/src/ili9341.c). Native 240x320 address space with MADCTL 0x48; RGB565, SPI mode 0, initial 5 MHz.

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

Build: `pio run -e n32r16`. Flash: `pio run -e n32r16 -t upload`. Monitor: `pio device monitor` (115200). Commands (send with newline): t=test, r=reset/init, 1/5/a/b/c=1/5/10/20/40 MHz; q0/q1/qz=Q4 low/high/Hi-Z; w0/w1/wz=Q2 low/high/Hi-Z; p0..p100=Q2 PWM at 1 kHz; i=invert PWM and release Q2; z=release both; ?=help. Raw levels are not confirmed on/off states. Reinitialize with r after establishing panel power. Start PWM at low verified active duty. Serial output confirms transmission, not display response.

[GitHub Actions](../../actions) builds firmware and uploads individual BINs, a merged flash image for address 0x0, and SHA256 checksums. Select the merged image matching the exact module; never force DIO/8MB in the flasher. Physical LCD testing is still required.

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

## v0.4 memory targets

| Environment | Flash | PSRAM | SDK memory type | Bootloader |
|---|---|---|---|---|
| n8r8 | 8 MB Quad | 8 MB Octal | qio_opi | QIO 80 MHz |
| n16r8 | 16 MB Quad | 8 MB Octal | qio_opi | QIO 80 MHz |
| n32r16 | 32 MB Octal | 16 MB Octal | opi_opi | OPI 80 MHz |

N32R16 assumes an octal-flash module such as WROOM-2 N32R16V; check module marking and read-only flash_id/eFuse summary. PlatformIO 6.10.0 selects OPI bootloader ELF for opi_opi and encodes DOUT in the ROM-compatible image header. Quad targets use QIO bootloader with DIO header. Merge retains original headers; CI checks bootloader selection, header mode/size and segment equality. Flash the matching merged file at 0x0 without overriding flash parameters. All targets use the same compact OTA partition layout below 8 MB (no filesystem/core dump partition), not the full capacity. Existing flash contents may need erasure; back up first. No eFuse modification. LCD diagnostics and GPIO map remain unchanged. Runtime logs show target and detected memory sizes. Hardware boot is not verified by CI.

## v0.5 cooperative Serial TUI

115200 8N1, LF or CRLF, disable terminal local echo (firmware echoes by default). Enter executes, Backspace edits, ANSI Up/Down recalls eight recent commands, Ctrl-C or stop cancels active job. RX and ACK/ERR distinguish accepted commands from actual panel response. Use ?/menu/help, history, status, echo0/echo1, hb0/hb1 (5-second heartbeat). Default SPI 5 MHz. Frequency commands only set speed; send r afterwards. r/u0/u1/m0..m3/mad XX initialize and run a test; t/test and loop require initialization commands to have been sent. Tests use one horizontal row per tick, releasing CS after each RAM write. At 100 kHz a 320-pixel row takes about 51 ms on wire; cancellation is cooperative, not hard real-time. Reset delays and GPIO probe are state-driven. Any valid mutating command replaces the current job; status/help/history/echo/heartbeat do not. Q2/Q4 remain manually controlled, cancellation does not change them. GPIO status reports sampled logic and commanded Q states, not measured voltage. No MISO acknowledgment. Physical LCD validation required.

Build all: pio run. Web Flasher: select matching merged-flash-v0.5-<target>.bin at 0x0, preserve headers.

## v0.6 LUMI legacy / transport diagnostics

Owner hardware observation: q0 changes panel appearance, w0 activates backlight and produces white screen, PWM works; u0/u1 and off/on/inv1/inv0 show no visible change; about one fifth showed static during earlier pattern test. This does not establish SPI reception or exact Q4 electrical function. Both controls observed active-low; GPIO13/14 remain Hi-Z at boot, PWM is inverted by default. Explicit `power` sets Q2 HIGH, Q4 LOW, waits, resets/initializes/clears GRAM, sends Display ON, then sets Q2 LOW. Verify circuit isolation and voltage first.

Default SPI 1 MHz, mode 0, legacy CS0, rectangle streaming, RGB565, zero offsets. Legacy reproduces recovered driver register order, per-byte register CS, separate RAMWR command and continuous pixel payload, 50 ms reset/recovery/sleep-out and black fill before Display ON (with additional 100 ms post-on guard). Alternate init uses longer waits. This is a reconstruction, not a verified timing capture of factory firmware. Commands:

| Command | Action |
|---|---|
| legacy | Restore default LUMI transfer profile; then r |
| hw / soft | Hardware / GPIO bit-bang SPI; then r |
| cs0 / cs1 / cs2 | Per-byte register CS + separate RAMWR / grouped register CS + separate RAMWR / grouped register CS + RAMWR payload |
| frame0 / frame1 / frame2 | Full-frame raster / rectangle regions / row windows |
| fmt565 / fmt666 | Write COLMOD 55/66, 2/3 bytes per pixel |
| offset X Y | Nonnegative GRAM address offsets, diagnostic range up to 1023; check actual panel bounds |
| raw XX [YY ...] | Raw hex LCD command, optional up to 20 data bytes (no reads) |
| fill RRGGBB | Solid color |
| grid / zones / gradient / checker / bars | Raster test patterns; zones divides height into five colored bands |
| power | Explicit active-low Q4/Q2 sequence |

Software SPI is limited by GPIO/delay overhead (requested frequency is not measured); 16 pixels per tick, hardware 128. Continuous frame/rectangle CS remains low across ticks, released by stop or other mutating commands. GPIO probe and TUI are preserved. No MISO; logs confirm writes, not reception. Test `legacy`, `power`, `stop`, `raw 28`, `raw 29`, `soft`, `slow`, `r` separately. Inspect RESET/DC/CS/SCK/MOSI at LCD J8, not just at ESP32. Use a scope to confirm voltage levels, continuity and isolation. Build outputs merged-flash-v0.6-<target>.bin.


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


## v0.6.8 DMA performance
Default hardware SPI requested 40 MHz (owner reports working at 40 MHz), ILI9327 240x400 RGB565 MADCTL C0, p75/q1, no NVS. IDF SPI2 DMA auto channel owns the bus exclusively; Arduino SPI fallback is selected if allocation/init fails or transfer error occurs. Two 480x480 RGB565 PSRAM buffers (921600 bytes total, maximum diagnostic geometry) alternate per dirty rectangle; two 16 KiB internal DMA staging buffers alternate per chunk. Transfers are synchronous queued-driver transactions, not overlapped producer/consumer or panel page flipping. Header and pattern remain independent dirty rectangles; no pixel-diff optimization. Readback uses separate 2 MHz SPI device handle with manual CS. spi MHz (1..80), readhz Hz (100000..10000000), dma0/dma1 (then r), stats, benchall (3 frames each at 1/5/10/20/40/50/60/80 MHz; restores previous requested clock on finish/stop). Clocks are requested values, not measured SCK; divider rounding and panel integrity require scope/visual validation. 50..80 MHz experimental. FPS includes generation/packing, transfer and scheduling; render/pack and DMA wait times separately shown. No idle delay during active DMA raster; cooperative serial servicing between chunks. Existing fallback delay retained. DMA failure aborts and selects fallback, manual r required. No physical benchmark yet.
