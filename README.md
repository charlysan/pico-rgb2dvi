# pico-rgb2dvi
[![Build](https://github.com/charlysan/pico-rgb2dvi/actions/workflows/build_and_publish.yml/badge.svg)](https://github.com/charlysan/pico-rgb2dvi/actions/workflows/build_and_publish.yml)

Firmware and hardware for the RP2350 that converts **analog RGB video** from
retro computers, consoles and arcade boards to **DVI/HDMI**, live.


The video is digitised by a TVP7002, and the samples are captured by an RP2350B microcontroller, which re-emits the picture as DVI using PicoDVI

<p align="center">
  <img width="60%" src="./docs/img/pcb_3d.jpg">
</p>


Using `TVP7002` and Waveshare RP2350-PiZero was [mlorenzati](https://github.com/mlorenzati/)'s idea, so full credits goes to him. This project wouldn't exists without his initial work on [pico-rgb2hdmi](https://github.com/mlorenzati/pico-rgb2hdmi)

> **Disclaimer.** This is an experimental hobby project. The firmware and
> hardware designs are shared as they are, with no warranty of any kind. A
> wiring or level mistake can damage your source, monitor, RP2350 board or
> anything else attached. Build and use it at your own risk. The author
> accepts no responsibility for any damage or loss that results.

## Table of contents

- [Building pico-rgb2dvi](#building-pico-rgb2dvi)
- [Supported sources](#supported-sources)
- [Inputs](#inputs)
- [How it works](#how-it-works)
  - [Firmware Architecture](#firmware-architecture)
- [Using it](#using-it)
- [Setting up a new source](#setting-up-a-new-source)
- [SD card](#sd-card)
- [Console](#console)
- [Build](#build)
- [Hardware](#hardware)
- [Gallery](#gallery)
- [Acknowledgements](#acknowledgements)
- [Discussion](#discussion)
- [Licence](#licence)

## Building pico-rgb2dvi

[Building pico-rgb2dvi](docs/building-pico-rgb2dvi.md) tells the story of the project from idea to working board: where it came from, how it was planned with the help of an LLM agent, power and 4-layer PCB design, KiCad schematic and routing, hand soldering, and the first bring-up tests on real hardware.

## Supported sources

Analog RGB with these characteristics:

- 0.7 Vpp RGB into 75 ohm (DE-15, SCART); 3 to 5 V arcade RGB on the IDC
  connector;
- sync as separate H and V (TTL), composite sync, or sync on green;
- 15 kHz progressive modes (240p, 288p), pixel clocks of about 7 to 16 MHz.

Tested with MiSTer FPGA cores, a real Amiga 500 and real arcade boards
(CPS2, Midway and Konami):

| Source | Mode | Input | Profile |
|---|---|---|---|
| MiSTer Genesis core, H40 / H32 | 240p | DE-15, HV | `mister-genesis-h40`, `mister-genesis-h32` |
| MiSTer SNES core | 240p | DE-15, HV | `mister-snes` |
| MiSTer CPS2 core | 240p | DE-15, HV | `mister-cps2` |
| MiSTer Minimig (Amiga) core | 288p | DE-15, HV | `mister-amiga-pal` |
| Amiga 500 (PAL) | 288p | SCART, csync on SOG | `a500-pal-real` (INI on the SD card) |
| CPS2 board | 240p (384 x 224) | IDC, csync on HSYNC | `cps2` (saved on the board) |
| Mortal Kombat II board (Midway) | 288 lines at 55 Hz (400 x 254) | IDC, csync on HSYNC | `mk2` (INI on the SD card) |
| Ultimate Mortal Kombat 3 board (Midway) | 288 lines at 55 Hz (400 x 254) | IDC, csync on HSYNC | `mk3u` (saved on the board) |
| Sunset Riders board (Konami) | 264 lines at 59 Hz (288 x 224) | IDC, csync on HSYNC | `ssriders` (saved on the board) |
| The Simpsons board (Konami) | 264 lines at 59 Hz (288 x 224) | IDC, csync on HSYNC | `simpsons` (INI, not stored yet; same timing as Sunset Riders, chosen by hand) |



The source is detected from its timing and the matching profile applied.
Anything else runs on `generic` and can be set up with a report (see
[Setting up a new source](#setting-up-a-new-source)). Not yet supported:
interlaced modes, 31 kHz sources.

Output: DVI 640x480 at 60 Hz (720x576 at 50 Hz as a build option).

## Inputs

| Connector | Signals | Sync |
|---|---|---|
| DE-15 (VGA style) | RGB 0.7 Vpp | H and V, or composite on H |
| SCART | RGB 0.7 Vpp | composite (pin 20) through the sync-on-green slicer |
| IDC (arcade) | RGB 3 to 5 V (330 ohm series) | H and V, or composite |

The connector and sync are chosen from the menu or the console; sync can be
automatic.

## How it works

```
 RGB in -> TVP7002 -> capture (PIO, core0) -> tables -> framebuffer -> DVI (PIO, core1) -> HDMI
           ADCs, PLL    18-bit samples        6-bit to    RGB565/332     TMDS encode,
           sync          per line            RGB565/332                  scanlines
              |                                                             ^
              |                                                             | OSD box, TMDS
              |                                               OSD text -> osd_rows (core0)
              |
              +-> timing (lines, clocks per line, sync widths) -> detection -> profile
```

- The TVP7002's PLL locks to HSYNC and samples each line at the pixel
  clock; the RP2350 captures 6 bits per channel.
- Quantization tables map the samples to the framebuffer format, built from
  the source's real levels (`tools/levels.py`), so flat colours don't flicker.
- A **profile** holds a source mode's settings: PLL, phase, gains, window,
  format, tables. Profiles come built in, from the SD card, or saved on the
  board; **slots** keep variations of one profile.
- DVI runs free on core1, so a glitch on the input never resyncs the monitor.
- The OSD is added at scanout (not at framebuffer): core0 builds the
  text box already TMDS-encoded when the text changes, and core1 copies it
  into the lines it covers. Screenshots and reports don't contain it.

### Firmware architecture

A summary of the firmware's architecture can be found [here](./docs/firmware_architecture_summary.md). I will soon add a more detaild document covering each part of the architecture in depth.

## Using it

- **Buttons:** UP, DOWN, ENTER. ENTER opens the OSD menu; holding ENTER
  goes back. UP + DOWN takes a screenshot; ENTER + DOWN held 2 s enters
  BOOTSEL.
- **IR remote:** any NEC remote, learned from Remote > Learn.
- **Menu:** Input, Picture (position, width, format, tables), Sampling
  (phase, PLL, gains, offsets), Profile, Slots, OSD, SD card, Remote, Info.
- **CRT filters:** scanlines, brightness boost, dither blend (`crt`).

## Setting up a new source

If you are having trouble setting up a new source (no sync, shimmer, noise, etc.), you can follow these steps:

1. Show a test screen (240p Test Suite, Amiga Test Kit colour test) and
   choose Menu > SD card > Write report.
2. Open an issue with the report folder, or find phase and tables on a PC
   with the tools in `tools/`.
3. Add the resulting profile and table sections to the INI files on the SD
   card and choose Menu > SD card > Import configs from card.


## SD card

FAT or exFAT, in the board's microSD slot:

| Path | Content |
|---|---|
| `rgb2dvi/profiles.ini` | profiles, `[name]` sections (format of [data/profiles.ini](./data/profiles.ini)) |
| `rgb2dvi/tables.ini` | table sets, `[name.rgb332]` / `[name.rgb565]` sections (format of [data/tables.ini](./data/tables.ini)) |
| `rgb2dvi/reports/` | reports written from the menu |
| `shots/` | screenshots (BMP) |

Import copies the INI files into flash, so the board keeps them without the
card.

## Console

Connect to the USB serial port (any terminal) and type `help`. The main
commands:

```
info                     source, mode, line and frame rate
profile [list|<name>]    active profile, all profiles, use one
slot [save|load|default] settings slots of the active profile
input [scart|idc|de15]   connector and sync
capture                  window, format, counters
table                    quantization tables
crt                      CRT filters
report / shot            report or screenshot to the SD card
sd [load|clear]          import the card's INI files, or clear the copy
```

## Build

Requires the Pico SDK (2.x) and CMake, or Docker:

```sh
docker run -d -it --name pico-sdk-rgb2dvi \
  --mount type=bind,source=${PWD},target=/home/dev \
  lukstep/raspberry-pi-pico-sdk:latest

docker exec -it pico-sdk-rgb2dvi sh -c \
  "mkdir -p /home/dev/build-docker && cd /home/dev/build-docker && cmake .. && make -j\$(nproc)"
```

Output: `build-docker/apps/rgb2dvi/rgb2dvi.uf2`. Copy it to the board in
BOOTSEL mode.

```
~/.pico-sdk/picotool/2.3.0/picotool/picotool reboot -f -u
cp build/apps/test/rgb2dvi_test.uf2 /Volumes/RP2350
```

You can also grab the latest build from [releases](https://github.com/charlysan/pico-rgb2dvi/releases).
Just decompress the file and upload the .u2f file to the board.

## Hardware

The hardware can be built for under $70 (including rp2350-pizero, 4-layer PCB, and electronic components). I will soon include detailed documentation on the PCB design (power stage, component layout, routing constraints, etc.). I've included a [DigiKey BOM](https://github.com/charlysan/pico-rgb2dvi/blob/main/hardware/revA/bom_digikey.csv) in .csv format, that can be imported as a list.
Main parts:

- [Waveshare RP2350-PiZero](https://www.waveshare.com/wiki/RP2350-PiZero)
  (RP2350B, 520 KB SRAM), HDMI from its own port and microSD slot.
- 4-layer PCB adapter board with the TVP7002, video inputs, buttons and IR receiver.
  KiCad project in [hardware/](./hardware/).
- [TVP7002 datasheet](https://www.ti.com/product/TVP7002) (TI).


## Gallery 

Check the [gallery](https://github.com/charlysan/pico-rgb2dvi/blob/main/docs/gallery.md) for some screenshots and videos.



## Acknowledgements

Inspired by [mlorenzati/pico-rgb2hdmi](https://github.com/mlorenzati/pico-rgb2hdmi),
which converts analog RGB to HDMI on an RP2040.

[OSSC](https://github.com/marqs85/ossc) uses the same TVP7002: its issue
tracker and driver notes shaped this design.

DVI output is [PicoDVI](https://github.com/Wren6991/PicoDVI) by Luke Wren.
SD card access is [FatFs](http://elm-chan.org/fsw/ff/) by ChaN.

Test screens: [240p Test Suite](https://github.com/ArtemioUrbina/240pTestSuite)
by Artemio Urbina, [Amiga Test Kit](https://github.com/keirf/amiga-stuff)
by Keir Fraser.

## Discussion

[VCFed](https://forum.vcfed.org/index.php?threads/pico-rgb2dvi-convert-analog-rgb-video-to-hdmi-using-rp2350-microcontroller-and-tvp7002.1260197/)

## Licence

MIT, see [LICENSE](./LICENSE).

`extern/dvi` (PicoDVI, BSD 3-clause) and `extern/fatfs` (FatFs) keep their
own licences.
