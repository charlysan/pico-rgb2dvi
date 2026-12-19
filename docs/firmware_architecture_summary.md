# Firmware architecture summary

A brief summary of pico-rgb2dvi architecture

```
RGB in -> TVP7002 -> capture (PIO, core0) -> tables -> framebuffer -> DVI (PIO, core1) -> HDMI
```

## Layout

| Path | Contents |
|---|---|
| `src/` | shared modules, one folder per area (`tvp7002`, `capture`, `video`, `view`, `quantization`, `profile`, `osd`, `buttons`, `ir`, `remote`, `console`, `storage`, `sd`, `crt`, `system`, `cmds`, `config`) |
| `apps/rgb2dvi` | main app: init and loop, detection, menu, remote map |
| `apps/test` | test app: bring-up and stage 0 experiments |
| `data/` | built-in `profiles.ini` and `tables.ini`, embedded by CMake |
| `extern/` | PicoDVI `libdvi`, FatFs |
| `tools/` | host scripts: dumps, noise, levels, gains, console |

- `src/` is built as a static library once per app, because the DVI mode
  and framebuffer format are compile-time.
- Generic code lives in `src/`; app data and policy (key maps, shortcuts,
  profiles) live in the app.
- `tools/check_ram.sh` runs after linking: per-line functions must be in
  RAM and the heap at least 16 KB, or the build fails.

## Clocks and cores

- sysclk 252 MHz (10 x the 25.2 MHz DVI pixel clock), 1.20 V.
- Capture runs on the TVP's DATACLK, not on sysclk (main difference from pico-rgb2hdmi).
- **core0:** main loop (console, buttons, IR, menu, detection, I2C) and
  the capture interrupt.
- **core1:** DVI scanout only (TMDS encode, OSD box copy).
- Small stacks (core0 about 4 KB, core1 2 KB), painted at boot so
  `status` shows how much was never used.

## PIO allocation

| PIO | Use |
|---|---|
| pio0 | capture: `linecap` (one line) and `livecap` (every line), data GP0-17, HSOUT, VSOUT, DATACLK |
| pio1 | DVI serializer, GP32-39 (GPIO base 16, so it needs a PIO of its own) |
| pio2 | IR decoder, GP25 |

## Video

- Output 640x480 at about 60 Hz (main app: totals 804 x 523, 59.93 Hz;
  720x576 at 50 Hz as a build option).
- 240 framebuffer rows, each shown on two display lines (scanlines can
  dim the second).
- Formats at runtime: `rgb332-640` (byte), `rgb565-320`, `rgb565-640`
  (16 bits); RGB222 in the test app.
- A 384 KB pool holds the framebuffers: two of 150 KB (double buffer) or
  one of 300 KB (`rgb565-640`).
- core1 must deliver every one of the 480 lines on time; nothing resyncs
  it.
- DVI runs free from the input, so a glitch on the source never resyncs
  the monitor.

## TVP7002

Three layers; only the first touches I2C:

1. **`tvp7002_i2c`:** I2C1 at 5Ch, burst access, STOP before a read
   (repeated start is unreliable on this chip), timeouts, no bus traffic
   while RESETB is low.
2. **`tvp7002_regs`:** register and field tables from
   `docs/tvp7002_regs.md`.
3. **`tvp7002`:** the API: fields read-modify-write, reset, PLL (divider,
   VCO range, charge pump), sync source (HV, csync, SOG per connector),
   input channel (SCART, IDC, DE-15), RGB or YPbPr (clamps and colour
   converter), status, presets (`init`, `240p`, `md320`).

## Line capture

- `linecap`: one line, for bring-up and debugging (`cap <line>`).
- The PIO frames the line itself: waits for VSOUT, counts HSOUT, then
  samples `n` pixels, so pixel 0 is always at the same place.
- Samples on the DATACLK **falling** edge (the TVP changes data on the
  rising edge).
- One word per pixel: `R << 12 | G << 6 | B`, the top 6 bits of each
  channel (codes 0-63), plus HSOUT and VSOUT in bits 18 and 19.

## Live capture

- `livecap`: every line of every frame, in the background; the engine
  behind the live picture, `dump` and reports.
- Per line the PIO waits for HSOUT and samples `n` words. A line that
  starts with VSOUT low is a vsync line and resets the line count.
- Two chained DMA channels, one line buffer each: while one fills, the
  interrupt handles the other, so the handler has a whole line (63.7 us
  at 15.7 kHz).
- The handler calls a per-line callback from RAM. In the main app the
  view's callback runs each sample through the lookups into the
  framebuffer (two lookups per pixel).
- Lost samples are detected (`overrun`) and never shift lines.

## Frame capture

- For analysis, not for display: it may pause DVI and is not limited by
  the framebuffer format or size.
- `framecap_grab()`: pauses scanout (black screen), lends the 384 KB pool
  to capture, takes exactly one frame at full depth (18 bits per pixel,
  packed), then scanout resumes.
- Used by `dump` (over USB, with a CRC; `tools/dump2png.py`) and by the
  report (`frame0..3.bin`, `sweep.bin` on the SD card).
- These raw frames are the input to `noise.py` and `levels.py`.

## Quantization tables

- A table maps each 6-bit code (64 entries per channel) to an output
  value of the framebuffer format (RGB332: 0-7, 0-3; RGB565: 0-31, 0-63).
- **Truncation** (the default) splits at fixed points; a source level on
  a split flips between two outputs with noise (shimmer).
- **A source table** puts the splits halfway between the source's real
  levels, so noise of up to half the distance between levels doesn't
  change the output (A500 RGB565: 3.90 % of pixels changing down to
  0.14 %).
- Built on the PC from raw frames:

  1. show a still pattern with every level, write a report;

  2. `noise.py`: how many samples change between frames;

  3. `levels.py`: histogram per channel, clusters = levels, brightness =
     centre / brightest, output = brightness x format maximum, every code
     to its nearest level; prints the `r`, `g`, `b` lines and the flicker
     with truncation and with the table;

  4. Tables can be stored in `tables.ini` and name the set in the profile.

- On the board, the tables become the lookups `rg[4096]` (R and G
  together) and `b[64]`, so a table costs nothing per pixel.
- Works when levels are further apart than the noise (Genesis 8, Amiga
  16 levels); SNES (32) keeps truncation.

A complete documentation and example on this subject will be added soon.

## OSD

- One line of 8x8 text in a black box near the bottom of the screen.
- Added at scanout on core1; the framebuffer is never touched, so
  screenshots and reports don't contain it.
- core0 builds the box already TMDS-encoded (`osd_rows`) when the text
  changes; core1 encodes only the picture left and right of it and
  copies the box words.

## Buttons

- UP, DOWN, ENTER on GP22-24, to GND, internal pull-ups.

| Event | When |
|---|---|
| UP, DOWN | on press, repeat after 400 ms |
| ENTER | short press, on release |
| BACK | ENTER held 600 ms |
| reset | ENTER + UP held 2 s |
| BOOTSEL | ENTER + DOWN held 2 s |
| screenshot | UP + DOWN together |

- 50 ms debounce lockout; combinations show a countdown on the OSD.
- screenshots are stored in SD card.

## IR

- VS1838B on GP25; NEC decoded by a PIO program on pio2.
- Bits are timed from one burst start to the next (the receiver distorts
  burst widths). One 32-bit word per frame; repeats as `0xFFFFFFFF`.
- The main app maps codes to keys (`src/remote`, learned from Remote >
  Learn).

## Console

- USB CDC only (the SDK's default UART pins are data pins here).
- A command table per app; shared commands in `src/cmds` (`tvp`, `i2c`,
  `reg`, `fld`, `cap`, `dump`).
- Main app: `info`, `profile`, `slot`, `input`, `capture`, `table`,
  `crt`, `shot`, `report`, `sd`, `store`, `ir`, `osd`, `help`.
- `tools/con.py` sends commands from a script (over ssh on the MiSTer).
