# Building pico-rgb2dvi

This documentation covers how the project was conceived from the beginning, why it was created, and the rules, tools and techniques I used to build it.

## Table of contents

- [Background](#background)
- [Proof of concept](#proof-of-concept)
- [Planning](#planning)
  - [PCB Design Planning](#pcb-design-planning)
- [KiCad design](#kicad-design)
  - [Schematic](#schematic)
  - [Routing](#routing)
  - [Final checks, BOM and ordering](#final-checks-bom-and-ordering)
- [Build and solder](#build-and-solder)
  - [Soldering tvp7002](#soldering-tvp7002)
  - [Soldering the rest of the components](#soldering-the-rest-of-the-components)
- [First firmware tests](#first-firmware-tests)


## Background

Everything started with [pico-rgb2hdmi](https://github.com/mlorenzati/pico-rgb2hdmi), which used a `WM8213` CCD Digitizer and `rp2040` microcontroller + [picodvi](https://github.com/Wren6991/picodvi) to convert Analog RGB video to HDMI. The project works pretty well, but it's susceptible to noise. I was able to remove the shimmer in 320x240 mode, but it was not possible for 640x240 mode, mostly because of `WM8213` limitations for this use case.

The author of that project proposed using `TVP7002` and Waveshare rp2350-pizero board for a new version of the board, but he didn't have the time to work on that upgrade. So, I decided I would give it a try, and attempt to implement his idea from scratch, using my own ideas and techniques, and especially new LLM tools we didn't have years ago.

## Proof of concept

Before jumping to analog rgb conversion, I decided to start from a simpler, but very useful, use case: TTL video; and I ended up creating [pico-ttl2dvi](https://github.com/charlysan/pico-ttl2dvi). This project allowed me to get my hands on Waveshare rp2350-pizero board, and validate the concept of capturing digital video data and rendering it to DVI using picoDVI. The result was good. The project is still under development, but it can currently capture TTL video from CGA, EGA, MDA, Hercules and C128 without any noticeable shimmer or noise after tuning.

## Planning

Befere writing a single line of code, or trying to sketch a simple diagram, I wrote a very detailed plan with the help of an LLM agent. I started with the basics:
```
## Main idea and goal

- Based on ~/projects/pico-rgb2hdmi and ~/projects/pico-ttl2dvi
- The idea is to make an improved pico-rgb2hdmi, fixing all the issues that project presents (listed in that folder), and used all what we have learned when trying to improve pico-rgb2hdmi (e.g. remove flickering), and when we built pico-ttl2dvi.

## Firmware 
- The project will start from scratch using the skeleton defined in pico-ttl2dvi base branch.
- It will implement a serial console and panel in the same way done with pico-ttl2dvi. Also the same single line OSD created for that project.
- It will also include options to control each color gain, and any other knob that we might need for this analog conversion use case
- It will support capturing screenshots, like the other two projects.


## Hardware
- Use TVP7002 as FE and the Waveshare RP2350-PiZero board (RP2350B). The video output will be the hdmi port of waveshare board as done with pico-ttl2dvi.
  * datasheet for tvp7002 can be found at ./docs/tvp7002.pdf
  * schematic for the Waveshare board can be found at ./docs/RP2350-PiZero_waveshare.pdf
  * the Waveshare board is only reachable through its Pi-style 40-pin header (limits the usable GPIOs). The header 5V pins are the board's USB VBUS.
- Support RGB analog input + HSYNC and VSYNC. It will also support CSYNC and SOG.
- Video inputs: 1 DE-15 connector and 1 Scart connector for RGB input, and 1 idc pin header connector. (and maybe 3 RCA for component)
- Component Video might be supported as well (to be defined)
- User input: 3 push buttons and IR sensor like pico-ttl2dvi
- OSSC project (https://github.com/marqs85/ossc) will be used as inspiration, specially the power stage. This project uses tvp7002. 
  * The KiCad pcb design for this project can be found at ./ossc_pcb (TVP7002 section in tvp_board.kicad_sch).
  * pdf schematic can be found at ./ossc/hardware/ossc_board.pdf (also at ./ossc_pcb/doc/ossc_board.pdf)
- Resolution will be 6bits per color, coming from tvp7002 and going to rp2350b. 
- waveshare board will get pixel clock from tvp7002. This will simplify things a lot compared to pico-rgb2hdmi. Communication between tvp7002 and rp2350b will be through i2c.
- Max PCB size: 10x10
```

And from that point we iterated multiple times, writing the key points in a file called `architecture.md`. Once the general architecture made sense to me, I moved to the PCB design.

### PCB Design Planning

I started the PCB design with another plan from scratch. I instructed my agent to write some files: `power.md` (for power section - critical for success), `pcb_plan.md` and `routing_plan.md`. Then we started with the power section. For that I first asked my agent to ingest the datasheet from tvp7002, and notes and schematics from OSSC. We iterated many times discussing subjects like voltage regulation, noise, etc. I ended up choosing a linear 2.5 V pre-regulator that feeds two low-dropout 1.9V regulators. The pre-regulator takes most of the drop (5v -> 2.5v), and the SOT-223 package can easily spread the heat. The first LDO (Analog 1.9v) feeds AVDD and PLL_AVDD, and the second one (digital 1.9v) is used for DVDD (so the digital current pulses stay off the analog rails). For more details, check `power.md` documentation.

Then we decided to use a 4-layer PCB approach:

- A solid ground plane right under the signals. L2 is an unbroken ground, below the top layer. Every fast or analog signal's return current flows directly underneath it, so the loops are as small as possible

- Separate power islands. L3 holds the rails (+5V, +2V5, A33VDD, AVDD, PLL_AVDD, DVDD, +3V3) as islands, filled with ground in between. No power traces wander between signals.

- The TVP7002 chip's thermal pad goes to the plane through a via array

- Crossings need a second signal layer (L4)

And then placement and routing:

Placement constraints
- Analog on one side, digital on the other. The connectors, terminations and TVP inputs on one side; the TVP outputs and the Waveshare on the other.

- The TVP in the middle, with a 100 nF decoupling cap within 2-3 mm of each power pin.

- PLL filter within 5 mm of pins 87-89, and the 27 MHz oscillator within 10 mm of pin 80. No other traces pass through that corner.

- Input chains in straight lines: ESD protection at the connector, and 75 ohms termination and coupling cap within 10 mm of the TVP pin.

- Resistors close to their drivers: the 33 Ω data resistors within 10 mm of the TVP, and the sync buffer's output resistors within 5 mm of the buffer.

- Regulator caps within 3 mm of the regulator pins (for stability).

- All parts on the top side, for hand assembly.

Routing constraints
- No vias on DATACLK, the 27 MHz clock, the PLL filter or the SCART video.

- At most 2 vias on DE-15 and IDC video, only before the coupling cap. At most 1 on the data bus, after its resistor.

- A ground via within 1-2 mm of every signal via, so the return current can follow the signal between layers.

- Length limits: decoupling cap to pin 2 mm, 27 MHz clock 10 mm, PLL filter 5 mm, DATACLK about 30 mm, data bus about 35-40 mm.

- Order: ground, then the power islands, then the clocks and PLL, then the video inputs, the data bus and the slow signals, and finally ground pours stitched to L2.


After that, I asked my agent to look for component availability in DigiKey. We spent some time with a lot of back and forth trying to find the best fit, taking into account some basic requirements:

- Power stage regulators

- 3 inputs (DE15, IDC, SCART)

- 3 push buttons and IR sensor

- ESD protection

- TVP7002

- RGB Data Bus

- PLL, Oscillator, Data Clock

- Decoupling filters, etc.

And we were able to generate a .csv with all the needed parts.

For more details, check `agent-docs/hardware/pcb_plan.md` and `agent-docs/hardware/routing_plan.md`



## KiCad design

Once I had everything defined and documented, I created a checklist with all the placement and routing constraints, and this main instruction:

```
After every iteration (placement, routing, etc.) check that we are not violating any constraints.

```

For the LLM this is an easy task, and it looks like this:
```
Every rule was turned into a check against the board file, re-run after each change:

1. The board file is plain text. `hardware/rgb2dvi.kicad_pcb` lists every footprint with its position and rotation, every pad with its net, every track (layer, width, endpoints), every via and every zone. KiCad's Python API reads it and the scripts could check rules directly. 

2. Placement: agent-docs/hardware/checklists/check_placement.py. It loads the board and, for every rule in placement.txt, measures the pad-to-pin distance on the shared net. Examples: each decoupling cap to its TVP pin (3 mm or less), PLL filter parts, oscillator, series resistors, ESD arrays. It also checks courtyard overlaps and the outline, and prints only what breaks a limit. This produced the "Now" column in pcb_plan.md.

3. Routing: net classes plus KiCad's DRC. Widths and clearances per net class (video 0.30 mm, power, data bus, clock clearance) went into Board Setup, so kicad-cli pcb drc flags any track that breaks them, along with unconnected nets, isolated copper and schematic mismatches. Rules DRC can't express were checked with small scripts over the track list:
 - no vias on DATACLK, the 27 MHz clock or the PLL filter;
 - at most 2 vias on video lines;
 - a ground via within 1-2 mm of each signal via;
 - net lengths;
 - L4 runs over L3 ground only.

4. Visual check. Render the board layer by layer (2D views) to catch what numbers miss: islands cut by rows of vias, long return detours.

5. Checklists with results. placement.txt, then routing.txt, then a 10-stage final_check.txt before ordering. Each item was ticked with its measured value, and anything that deviated was recorded in final_check.txt rather than changed silently. Final DRC: 0 errors, 0 unconnected, 0 schematic mismatches.
```

### Schematic


The schematic followed the same idea as the layout: decide on paper first, then draw, then check by script and against the datasheets.

1. Decisions first. Before any drawing, architecture.md and power.md fixed the inputs, sync paths, colour depth, GPIO budget and power tree. Each decision is dated. OSSC's schematic was the reference for the TVP7002 parts (decoupling, PLL filter, power stages), but the board was drawn from scratch.

2. Three sheets: Power, TVP + MCU, and Inputs. Everything connects through net labels instead of wires: global labels for rails and signals that cross sheets, local labels inside a sheet.
Net names carry meaning (GP12_R4 is GPIO 12, red bit4), so the netlist reads like the GPIO map.

3. Drawn by hand and by script. Some parts were manually drawn by me, and the KiCad MCP tools placed other parts and connected pins (batch add, connect, no-connect flags) from tables in the docs, so the drawing matched the decisions. The schematic files are plain text too, so they could be read back and compared. 

4. Checked each pass:
 - ERC: 0 violations, with power flags on every rail.
 - Rendered views, to check the drawing by eye.
 - A pin-by-pin review against the datasheets (TVP7002, regulators, ESD parts, sync buffers).
 - The capacitor specs per sheet: value, voltage, dielectric, and derating (for example C3, 47 µF at 3.3 V). The review is in pcb.md, "Schematic review".

5. Changes logged with dates. For example: component inputs replaced by SCART, the attenuator removed in favour of the IDC series resistors, test points and ESD on the buttons added, unneeded caps removed, the TVP symbol redrawn to match the package. kicad.md keeps the status, nets and input-to-TVP mapping.

Once we have doubled check the schematic against the rules, we moved to the most difficult part: routing.

### Routing

Routing was split like this: I routed in KiCad, and the agent checked and drafted pieces.

1. Plan before routing.
 - routing_plan.md set the order (ground, power islands, clocks and PLL, video, data bus, slow signals, pours), the width per net class and an "avoid" list: nothing on L2, no clocks on L4, digital away from video, no vias between a coupling cap and its pin.
 - The L3 power layout ("layout C") defined which island goes where, and how to draw them in KiCad as zones rather than tracks.
 - The net classes were loaded into Board Setup, so DRC enforced widths and clearances while I routed.

2. I manually routed about 90% of the design, especially the power section.
 - The L3 islands (+5V, +3V3, +2V5, AVDD, DVDD) as zones, each filling as one piece.
 - Wide feeds: +2V5 0.5-0.8 mm, AVDD_LDO 0.5 mm.
 - Island via to cap to pin, 0.9-1.7 mm from each cap.
 - U2's ground zone with 19 vias to carry its heat.
 - The rails threaded around the TVP: PLL_AVDD and A33VDD on L4 under the chip.

3. The agent checked after each of my sessions. After ever save, the agent read the board file, ran DRC with kicad-cli and scripts over the track list, and rendered the layers. The scripts checked:
 - vias per net, and a ground via beside each signal via
 - L4 runs over L3 ground
 - DATACLK on L1 only
 - widths for the current
 - each island in one piece
   
   Problems came back to me with net, layer and coordinates, and I fixed them.

4. Drafts by script, only where I asked. For fiddly pieces the agent drafted routes on a copy of the board for me to take or redo. Script rules: 45° bends only, one width per line.

5. Final check. routing.txt was kept as written; the 10-stage final_check.txt measured everything again. Accepted deviations were listed with the reason rather than forced to match. Example: PLL_AVDD passes within 0.7 mm of A33VDD for about 1 mm, acceptable because both are filtered DC rails decoupled at the pins. DRC ended at 0 errors, 0 unconnected, 0 schematic mismatches before the order.

### Final checks, BOM and ordering

**Final check**

The agent ran the check on a copy of the board, using scripts and kicad-cli DRC, in 10 stages. Each stage ended PASS, with the measured values written next to each item:
1. Power: each island fills as one piece, cap distances, track widths, U2's ground vias, test points.
2. Video inputs: ESD at the connectors, terminations, cap-to-pin runs with no vias, a ground via beside every video via.
3. Sync and clocks: DATACLK on L1 only, no vias, video kept away from the oscillator.
4. Data bus.
5. Slow signals.
6. Ground, pours and stitching: no isolated copper.
7. Mechanical and silkscreen: two items left for me to check by hand.
8. JLC manufacturing limits.
9. Docs updated to match the board as built.
10. Fab outputs.

Accepted deviations were written down with the reason rather than forced to match routing.txt.


**BOM**
- Parts from DigiKey, no assembly service:  the board would be soldered by hand by me. 
- The BOM went through versions 01 to 09. The agent checked each one against the schematic: quantities per reference, values, voltage ratings and dielectric. For example, the 47 µF C3 must be rated 10 V or more, because of DC-bias derating at 3.3 V.
- The check caught a missing C60 and the change of R1 to 4.7k. It also tracked parts that must not be swapped, such as AP7361C-25E against -25ER (different pinout).
- The checked list is hardware/bom_digikey.csv.

**Ordering (JLC, 4 layers)**
- Gerbers and drill files from KiCad 10 after the last save. They were uploaded and parsed OK, regenerated after the via change, then uploaded again.
- I used default JLCPCB settings for a 4-layer PCB.

## Build and solder

After getting the PCBs from JLC, I proceeded to solder the components and run some tests.

I soldered each component by hand using mainly 3 tools:
- Monocular microscope with HDMI camera and 0.5x Barlow lens.
- Aifen soldering station with T210 handle and a flat tip
- Atten hot air station (only used to solder TVP7002 thermal pad)


I also split the task into stages:

1. Power Stage
2. Buttons and IR 
3. TVP7002
4. Video Inputs and related components
5. RGB Data Bus


I started with the power section, soldering the voltage regulators and related components:

<p align="center">
  <img width="60%" src="./img/pcb_power.jpg">
  <br>
  <sub>PCB - Power components</sub>
</p>



At this point, I ran a quick continuity check between GND and power pads (5v, 3v3, DVDD, etc.), and then I connected the Waveshare board and powered it on via USB-C cable; and I check each voltage using the test pads:

- 5v
- 2v5
- 3v3
- DVDD
- AVDD
- A33VDD

Everything looked good.

Next, I soldered the push buttons, IR sensor and related components. And I upload a basic test app to Waveshare board to test buttons and IR. Everything went smoothly.

<p align="center">
  <img width="60%" src="./img/pcb_buttons.jpg">
  <br>
  <sub>PCB - Push buttons and IR</sub>
</p>

### Soldering tvp7002

The next step was to solder tvp7002. For that, I decided to follow this approach:

1. I added some solder paste on the central thermal pad
2. I positioned the IC and soldered 4 pins by hand
3. I used the hot air station (350 °C. and 40% air flow) from underneath the PCB. The thermal pad has several vias, so the heat can easily reach the upper layer and melt the solder paste.
4. I soldered each all the remaining pins by hand.

### Soldering the rest of the components

After soldering TVP7002, I continued with the rest of the components. This was a very time consuming task. I'm not sure if I would do this again. I think a better approach could be to order the board with caps and resistors already soldered, and then just solder the TVP7002 and other big components yourself.

**Warning**: soldering TPD6E05U06RVZ (ESD protection) by hand is really complex. If you try to use the hot air station, you will probably blow the component away; and soldering each pin by hand is a real challenge. I finally managed to solder each pin by hand. After soldering this component you must measure each pin against GND using your multimeter in diode mode, and check that you get the expected diode drop reading.

Final result:

<p align="center">
  <img width="60%" src="./img/reva_01.jpg">
  <br>
  <sub>PCB with all components soldered</sub>
</p>



## First firmware tests

Once I had all the components soldered, I moved on and planned some basic tests for the tvp. I will not get into details about the firmware here, but basically I just created (with the help of my agent) a small test app that can talk to the TVP7002 via i2c using a console shell. I reused all the code I already had from pico-ttl2dvi, parsed the i2c registers from the datasheet, and created an abstraction for the TVP that I could use to easily talk to it without worrying about registers and sub-addresses. This is a summary of the tests I ran:

TVP7002 alive

- T4: I2C. Released reset, found the chip at 0x5C, read the chip revision, and wrote and read back a register.
- T5: clocks with no input. The 27 MHz oscilllator on the scope, and DATACLK after the PLL setup.

<p align="center">
  <img width="60%" src="./img/measurements/oscillator.jpg">
  <br>
  <sub>Osscilator</sub>
</p>


<p align="center">
  <img width="60%" src="./img/measurements/dataclk_nosignal.jpg">
  <br>
  <sub>Dataclock with no signal</sub>
</p>


Sync with a real source (MiSTer, Genesis core, 240p Test Suite on the DE-15)

- T6: separate H and V sync. 262 lines, HSOUT 15.70 kHz and VSOUT 59.92 Hz on the scope, matching the register counts to 0.01 %. DATACLK 13.47 MHz, so the PLL was locked.

<p align="center">
  <img width="60%" src="./img/measurements/hs_240p_hsync_vsync.jpg">
  <br>
  <sub>HSYNC - MiSTer FPGA</sub>
</p>

<p align="center">
  <img width="60%" src="./img/measurements/vs_240p_hsync_vsync.jpg">
  <br>
  <sub>VSYNC - MiSTer FPGA</sub>
</p>

- T6b: composite sync, same counts. 
- T6c: PAL, 313 lines at 49.7 Hz.
- T8: sync on green, same counts, and the SOG-detected bit set.

Data bus and picture

- T7: captured single lines with cap: white, colour bars and a grey ramp. No stuck or swapped bits, and each bar in its own channel. It also found three things that were followed up later:
  - white only at 33h of 3Fh, so more gain needed;
  - green about 4 % low;
  - about 380 kHz of interference, a few codes.

  <p align="center">
  <img width="60%" src="./img/measurements/cap_colorbars_raw.png">
  <br>
  <sub>Color Bars Capture</sub>
</p>

- T9: end to end, from capture through the RP2350 to HDMI: a stable live picture. U2 and the TVP were only barely warm.

The other inputs

- T10: component (YPbPr) through the DE-15, using the TVP's colour space converter.
- T11: SCART with a real Amiga 500, composite sync through the SOG input.
- T12: IDC with the Amiga (0.7 V through the 330 Ω resistors), levels brought back up with the TVP's gain.
- T13: Mortal Kombat I arcade board through IDC connector.

Result: every input worked, and no hardware fault was found. Bring-up closed on 2026-11-29.
