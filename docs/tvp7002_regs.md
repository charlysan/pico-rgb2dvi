# TVP7002 register map

Transcribed from the datasheet (`docs/tvp7002.pdf`, SLES206C, pages 25-51).
Source of truth for `src/tvp7002/tvp7002_regs.c`; every row and field there
must match this file. 

Names: registers and fields are the console names (`reg get sync_ctrl1`,
`fld set pll_div 858`). In C they are upper case with a `TVP_` prefix.

## Rules

- **Reserved bits**: write 0 unless stated otherwise below. Reserved
  registers keep their reset value, never change it.
- **Fixed reserved values**: 29h = 08h, 32h = 18h, 33h = 60h, 3Eh = 04h,
  2Ah bit 2 = 1, 2Fh bits 7:6 = 10b (reset value 8Ch). Field writes are
  read-modify-write, so they keep these.
- **Auto-increment**: in a burst read or write, the subaddress pointer
  increments after each byte.
- **Fields over two registers**, marked (2 regs): the parts are written in the
  order listed. The datasheet requires PLL divide [11:4] first; AVID start
  and stop latch when their MSB register is written, so their LSB goes first.
- **Reset**: RESETB low for at least 1 µs, with the supplies stable, and
  5 ms after power-up if asserted later. SCL and SDA must not change during
  reset. After reset all outputs are high impedance (17h bit 0).
- **I2C address**: 0x5C (7-bit; B8h/B9h with I2CA on GND).

## Summary

| Sub | Name | Access | Reset | Description |
|---|---|---|---|---|
| 00h | `chip_rev` | R | 02h | Chip revision |
| 01h | `hpll_div_msb` | R/W | 67h | H-PLL feedback divider [11:4] |
| 02h | `hpll_div_lsb` | R/W | 20h | H-PLL feedback divider [3:0] |
| 03h | `hpll_ctrl` | R/W | A8h | VCO range, charge pump current |
| 04h | `hpll_phase` | R/W | 80h | Sampling phase, DATACLK/2 |
| 05h | `clamp_start` | R/W | 32h | Fine clamp start after HSYNC |
| 06h | `clamp_width` | R/W | 20h | Fine clamp width |
| 07h | `hsout_width` | R/W | 20h | HSOUT width |
| 08h | `b_fine_gain` | R/W | 00h | Blue fine gain |
| 09h | `g_fine_gain` | R/W | 00h | Green fine gain |
| 0Ah | `r_fine_gain` | R/W | 00h | Red fine gain |
| 0Bh | `b_fine_offset_msb` | R/W | 80h | Blue fine offset [9:2] |
| 0Ch | `g_fine_offset_msb` | R/W | 80h | Green fine offset [9:2] |
| 0Dh | `r_fine_offset_msb` | R/W | 80h | Red fine offset [9:2] |
| 0Eh | `sync_ctrl1` | R/W | 5Bh | Sync polarities and active sync selection |
| 0Fh | `hpll_clamp_ctrl` | R/W | 2Eh | Clamp/coast source, power management |
| 10h | `sog_thold` | R/W | 5Dh | SOG slicer threshold, clamp level per channel |
| 11h | `sync_sep_thold` | R/W | 20h | Sync separator threshold |
| 12h | `hpll_pre_coast` | R/W | 00h | Coast lines before VSYNC |
| 13h | `hpll_post_coast` | R/W | 00h | Coast lines after VSYNC |
| 14h | `sync_status` | R | - | Sync detect status |
| 15h | `output_fmt` | R/W | 04h | Output formatter |
| 16h | `misc_ctrl1` | R/W | 11h | H-PLL power down, start-up |
| 17h | `misc_ctrl2` | R/W | 03h | Test output, output enables |
| 18h | `misc_ctrl3` | R/W | 00h | CSC enable, output polarities |
| 19h | `input_mux1` | R/W | 00h | R/G/B/SOG input select |
| 1Ah | `input_mux2` | R/W | C2h | LPFs, clock and sync input select |
| 1Bh | `bg_coarse_gain` | R/W | 77h | Blue and green coarse gain |
| 1Ch | `r_coarse_gain` | R/W | 07h | Red coarse gain |
| 1Dh | `fine_offset_lsb` | R/W | 00h | Fine offset [1:0], all channels |
| 1Eh | `b_coarse_offset` | R/W | 10h | Blue coarse offset |
| 1Fh | `g_coarse_offset` | R/W | 10h | Green coarse offset |
| 20h | `r_coarse_offset` | R/W | 10h | Red coarse offset |
| 21h | `hsout_start` | R/W | 0Dh | HSOUT start |
| 22h | `misc_ctrl4` | R/W | 08h | Sync processing reset, Macrovision, VS select |
| 23h | `b_alc_out_lsb` | R | - | Blue ALC output [7:0] |
| 24h | `g_alc_out_lsb` | R | - | Green ALC output [7:0] |
| 25h | `r_alc_out_lsb` | R | - | Red ALC output [7:0] |
| 26h | `alc_en` | R/W | 80h | ALC enable |
| 27h | `alc_out_msb` | R | - | ALC output [9:8], all channels |
| 28h | `alc_filter` | R/W | 53h | ALC filter coefficients |
| 29h | `rsvd_29` | R/W | 08h | Reserved, keep 08h |
| 2Ah | `fine_clamp_ctrl` | R/W | 07h | Fine clamp control |
| 2Bh | `power_ctrl` | R/W | 00h | Block power down |
| 2Ch | `adc_setup` | R/W | 50h | ADC bias, SOG coarse clamp bias |
| 2Dh | `coarse_clamp_ctrl` | R/W | 00h | Coarse clamp control |
| 2Eh | `sog_clamp` | R/W | 80h | SOG clamp |
| 2Fh | `rgb_coarse_clamp` | R/W | 8Ch | RGB coarse clamp leakage |
| 30h | `sog_coarse_clamp` | R/W | 04h | SOG coarse clamp leakage |
| 31h | `alc_placement` | R/W | 5Ah | ALC placement |
| 32h | `rsvd_32` | R/W | 18h | Reserved, keep 18h |
| 33h | `rsvd_33` | R/W | 60h | Reserved, keep 60h |
| 34h | `mv_strip_width` | R/W | 03h | Macrovision stripper width |
| 35h | `vsync_align` | R/W | 10h | VSYNC alignment to HSYNC |
| 36h | `sync_bypass` | R/W | 00h | Raw sync bypass |
| 37h | `lines_frame_lsb` | R | - | Lines per frame [7:0] |
| 38h | `lines_frame_msb` | R | - | Lines per frame [11:8], P/I, Macrovision |
| 39h | `clocks_line_lsb` | R | - | Clocks per line [7:0] |
| 3Ah | `clocks_line_msb` | R | - | Clocks per line [11:8] |
| 3Bh | `hsync_width` | R | - | HSYNC input width |
| 3Ch | `vsync_width` | R | - | VSYNC input width |
| 3Dh | `line_len_tol` | R/W | 03h | Line length tolerance |
| 3Eh | `rsvd_3e` | R/W | 04h | Reserved, keep 04h |
| 3Fh | `video_bw` | R/W | 00h | Analog video bandwidth |
| 40h | `avid_start_lsb` | R/W | 2Ch | AVID start [7:0] |
| 41h | `avid_start_msb` | R/W | 01h | AVID start [12:8], AVID active |
| 42h | `avid_stop_lsb` | R/W | 2Ch | AVID stop [7:0] |
| 43h | `avid_stop_msb` | R/W | 06h | AVID stop [12:8] |
| 44h | `vblk_start0` | R/W | 05h | VBLK field 0 start line offset |
| 45h | `vblk_start1` | R/W | 05h | VBLK field 1 start line offset |
| 46h | `vblk_dur0` | R/W | 1Eh | VBLK field 0 duration |
| 47h | `vblk_dur1` | R/W | 1Eh | VBLK field 1 duration |
| 48h | `fbit_start0` | R/W | 00h | F-bit field 0 start line offset |
| 49h | `fbit_start1` | R/W | 00h | F-bit field 1 start line offset |
| 4Ah | `csc1_lsb` | R/W | E3h | CSC coefficient 1 [7:0] |
| 4Bh | `csc1_msb` | R/W | 16h | CSC coefficient 1 [15:8] |
| 4Ch | `csc2_lsb` | R/W | 4Fh | CSC coefficient 2 [7:0] |
| 4Dh | `csc2_msb` | R/W | 02h | CSC coefficient 2 [15:8] |
| 4Eh | `csc3_lsb` | R/W | CEh | CSC coefficient 3 [7:0] |
| 4Fh | `csc3_msb` | R/W | 06h | CSC coefficient 3 [15:8] |
| 50h | `csc4_lsb` | R/W | ABh | CSC coefficient 4 [7:0] |
| 51h | `csc4_msb` | R/W | F3h | CSC coefficient 4 [15:8] |
| 52h | `csc5_lsb` | R/W | 00h | CSC coefficient 5 [7:0] |
| 53h | `csc5_msb` | R/W | 10h | CSC coefficient 5 [15:8] |
| 54h | `csc6_lsb` | R/W | 55h | CSC coefficient 6 [7:0] |
| 55h | `csc6_msb` | R/W | FCh | CSC coefficient 6 [15:8] |
| 56h | `csc7_lsb` | R/W | 78h | CSC coefficient 7 [7:0] |
| 57h | `csc7_msb` | R/W | F1h | CSC coefficient 7 [15:8] |
| 58h | `csc8_lsb` | R/W | 88h | CSC coefficient 8 [7:0] |
| 59h | `csc8_msb` | R/W | FEh | CSC coefficient 8 [15:8] |
| 5Ah | `csc9_lsb` | R/W | 00h | CSC coefficient 9 [7:0] |
| 5Bh | `csc9_msb` | R/W | 10h | CSC coefficient 9 [15:8] |
| 5Ch | `rsvd_5c` | R/W | 00h | Reserved |
| 5Dh | `rsvd_5d` | R/W | 00h | Reserved |

5Eh-FFh are reserved and not in the firmware table.

## Fields

`bits` is msb:lsb in the register. Reserved bits are not listed unless
they need a fixed value.

### 00h `chip_rev` (R)
| Field | Bits | Values |
|---|---|---|
| `chip_rev` | 7:0 | chip revision |

### 01h-02h `hpll_div_msb`, `hpll_div_lsb`
| Field | Bits | Values |
|---|---|---|
| `pll_div` (2 regs) | 01h 7:0 = [11:4], then 02h 7:4 = [3:0] | 12-bit H-PLL feedback divider: total pixels per line. Write [11:4] first. 02h bits 3:0 reserved |

### 03h `hpll_ctrl`
| Field | Bits | Values |
|---|---|---|
| `vco_range` | 7:6 | Kvco / PCLK: 0 = 75, < 36 MHz; 1 = 85, 36-70 MHz; 2 = 150, 70-135 MHz (reset); 3 = 200, 135-165 MHz |
| `cp_current` | 5:3 | charge pump, 0-7 (reset 5). Recommended: round(40 * Kvco / pixels per line) |

### 04h `hpll_phase`
| Field | Bits | Values |
|---|---|---|
| `phase` | 7:3 | sampling phase, 11.25° per step; 10h = 180° (reset) |
| `div2` | 0 | 1 = DATACLK/2 (use with a 2* divider for less jitter at low rates; then half the phases work) |

### 05h `clamp_start`, 06h `clamp_width`
| Field | Bits | Values |
|---|---|---|
| `clamp_start` | 05h 7:0 | fine clamp start, clocks after HSYNC (edge per `clamp_ref`). HDTV 32h, SDTV and PC 06h |
| `clamp_width` | 06h 7:0 | fine clamp width, clocks. HDTV 20h, SDTV and PC 10h |

### 07h `hsout_width`
| Field | Bits | Values |
|---|---|---|
| `hsout_width` | 7:0 | HSOUT width, pixels |

### 08h-0Ah fine gain
| Field | Bits | Values |
|---|---|---|
| `b_fine_gain`, `g_fine_gain`, `r_fine_gain` | 7:0 | gain = 1 + n/256 (digital, after the ADC) |

### 0Bh-0Dh, 1Dh fine offset
| Field | Bits | Values |
|---|---|---|
| `b_fine_offset` (2 regs) | 0Bh 7:0 = [9:2], then 1Dh 1:0 = [1:0] | 10-bit offset binary, 200h = 0 (reset). Digital, after the ADC |
| `g_fine_offset` (2 regs) | 0Ch 7:0 = [9:2], then 1Dh 3:2 = [1:0] | same |
| `r_fine_offset` (2 regs) | 0Dh 7:0 = [9:2], then 1Dh 5:4 = [1:0] | same |

### 0Eh `sync_ctrl1`
| Field | Bits | Values |
|---|---|---|
| `hspo` | 7 | HSYNC polarity override: 0 = detected by chip (reset), 1 = from `hsip` |
| `hsip` | 6 | HSYNC input polarity when overridden: 0 = active low, 1 = active high (reset) |
| `hsop` | 5 | HSOUT polarity: 0 = active low (reset), 1 = active high. No effect in raw bypass |
| `ahso` | 4 | active HSYNC override: 0 = automatic (HSYNC preferred over SOG), 1 = manual by `ahss` (reset) |
| `ahss` | 3 | active HSYNC select: 0 = HSYNC input, 1 = SOG input (reset) |
| `vsop` | 2 | VSOUT polarity: 0 = active low (reset), 1 = active high |
| `avso` | 1 | active VSYNC override: 0 = automatic, 1 = manual by `avss` (reset) |
| `avss` | 0 | active VSYNC select: 0 = VSYNC input, 1 = sync separator (reset) |

Automatic selection (`ahso`/`avso` = 0) only for 5-wire PC graphics.

### 0Fh `hpll_clamp_ctrl`
| Field | Bits | Values |
|---|---|---|
| `cf` | 7 | clamp/ALC timing: 0 = internal (reset), 1 = external (pin 76) |
| `cp` | 6 | external clamp polarity: 0 = active high (reset), 1 = active low |
| `cs` | 5 | coast: 0 = external (pin 77), 1 = internal (reset) |
| `cpo` | 4 | coast polarity override: 0 = by chip (reset), 1 = from `cpc` |
| `cpc` | 3 | external coast polarity: 0 = active low, 1 = active high (reset) |
| `smo` | 2 | seek mode override: 0 = auto low power without sync, 1 = disabled (reset) |
| `fcpd` | 1 | full chip power down, active low: 0 = power down, 1 = normal (reset) |
| `adc_test` | 0 | ADC test mode (external clock on pin 80) |

### 10h `sog_thold`
| Field | Bits | Values |
|---|---|---|
| `sog_thold` | 7:3 | SOG slicer level = 350 mV * n/31; 0Bh = 124 mV (reset) |
| `b_clamp_sel` | 2 | 0 = bottom-level, 1 = mid-level (reset) |
| `g_clamp_sel` | 1 | 0 = bottom-level (reset), 1 = mid-level |
| `r_clamp_sel` | 0 | 0 = bottom-level, 1 = mid-level (reset) |

Bottom level for RGB and Y, mid level for Pb/Pr.

### 11h `sync_sep_thold`
| Field | Bits | Values |
|---|---|---|
| `sync_sep_thold` | 7:0 | sync separator count, internal ref clock periods (~6.5 MHz, assume 133 ns). n * 133 ns must exceed the sync pulse width. 40h recommended for most formats (480i: 1Fh-ABh, mid 75h) |

### 12h `hpll_pre_coast`, 13h `hpll_post_coast`
| Field | Bits | Values |
|---|---|---|
| `pre_coast` | 12h 7:0 | coast lines before the VSYNC leading edge; ≥ 1 for an internal coast |
| `post_coast` | 13h 7:0 | coast lines after the VSYNC trailing edge |

Recommended: 480i/p and 576i/p 3/3; 720p, 1080i/p and PC SOG 1/0.

### 14h `sync_status` (R)
| Field | Bits | Values |
|---|---|---|
| `hsd` | 7 | activity on the selected HSYNC input |
| `ahs` | 6 | active HSYNC: 0 = HSYNC input, 1 = SOG input |
| `ihspd` | 5 | HSYNC input polarity: 0 = active low, 1 = active high |
| `vsd` | 4 | activity on the selected VSYNC input |
| `avs` | 3 | active VSYNC: 0 = VSYNC input, 1 = sync separator (composite sync) |
| `vspd` | 2 | VSYNC input polarity: 0 = active low, 1 = active high |
| `sogd` | 1 | activity on the selected SOG input |
| `icpd` | 0 | coast polarity: 0 = active low, 1 = active high |

### 15h `output_fmt`
| Field | Bits | Values |
|---|---|---|
| `code_range` | 6:5 | 0 = RGB 0-1023 (reset), 1 = extended 4-1019, 2 = BT.601 |
| `clamp_ref` | 3 | clamp and ALC placement from HSYNC: 0 = trailing edge (reset), 1 = leading edge |
| `cbcr_order` | 2 | 4:2:2 only: 0 = CbCr, 1 = CrCb (reset) |
| `out_422` | 1 | 0 = 30-bit 4:4:4 (reset), 1 = 20-bit 4:2:2 |
| `sync_en` | 0 | embedded sync (not with RGB range or 4:4:4) |

Bits 7 and 4 reserved, 0.

### 16h `misc_ctrl1`
| Field | Bits | Values |
|---|---|---|
| `cbcr_align` | 4 | 0 = alternative, 1 = normal (reset) |
| `pll_pd` | 1 | 1 = H-PLL powered down |
| `strtb` | 0 | 1 = H-PLL start-up circuit enabled (reset) |

### 17h `misc_ctrl2`
| Field | Bits | Values |
|---|---|---|
| `test_out` | 6:4 | pin 22: 0 = field ID (reset), 1 = data enable, 4 = internal ref clock, 5 = coast, 6 = clamp pulse, 7 = high-Z |
| `sog_en` | 1 | **active low**: 0 = SOGOUT enabled, 1 = high-Z (reset) |
| `output_en` | 0 | **active low**: 0 = RGB, DATACLK, HSOUT, VSOUT, FIDOUT enabled, 1 = high-Z (reset) |

### 18h `misc_ctrl3`
| Field | Bits | Values |
|---|---|---|
| `blank_en` | 5 | force standard blank levels (embedded sync) |
| `csc_en` | 4 | 1 = colour space converter enabled |
| `fid_pol` | 2 | invert FID (and data enable) output |
| `sog_pol` | 1 | invert SOGOUT |
| `clk_pol` | 0 | data clocked out on: 0 = DATACLK rising (reset), 1 = falling |

### 19h `input_mux1`
| Field | Bits | Values |
|---|---|---|
| `sog_sel` | 7:6 | 0 = SOGIN_1, 1 = SOGIN_2, 2 = SOGIN_3 |
| `r_sel` | 5:4 | 0-2 = RIN_1-3 |
| `g_sel` | 3:2 | 0-3 = GIN_1-4 |
| `b_sel` | 1:0 | 0-2 = BIN_1-3 |

### 1Ah `input_mux2`
| Field | Bits | Values |
|---|---|---|
| `sog_lpf` | 7:6 | 0 = 2.5 MHz, 1 = 10 MHz, 2 = 33 MHz, 3 = bypass (reset) |
| `clp_lpf` | 5:4 | coarse clamp LPF: 0 = 4.8 MHz (reset, HDTV and graphics), 1 = 0.5 MHz (SDTV), 2 = 1.7 MHz |
| `clk_sel` | 3 | sync processing reference: 0 = internal ~6.5 MHz (reset), 1 = EXT_CLK (27 MHz, accurate mode detection) |
| `vs_sel` | 2 | 0 = VSYNC_A (reset), 1 = VSYNC_B |
| `pclk_sel` | 1 | ADC clock: 0 = external (pin 80), 1 = H-PLL (reset) |
| `hs_sel` | 0 | 0 = HSYNC_A (reset), 1 = HSYNC_B |

I2C, sync separator and activity detection always use the internal clock.

### 1Bh-1Ch coarse gain
| Field | Bits | Values |
|---|---|---|
| `g_coarse_gain` | 1Bh 7:4 | analog gain = 0.5 + 0.1 * n; 7 = 1.2 (reset), 8 = 1.3 is the maximum for 0.7 Vpp |
| `b_coarse_gain` | 1Bh 3:0 | same |
| `r_coarse_gain` | 1Ch 3:0 | same |

### 1Eh-20h coarse offset
| Field | Bits | Values |
|---|---|---|
| `b_coarse_offset`, `g_coarse_offset`, `r_coarse_offset` | 5:0 | sign-magnitude, 4 ADC counts per step: 10h = +64 (reset), 00h = +0, 20h = -0, 3Fh = -124. Below 10h may clip the bottom |

### 21h `hsout_start`
| Field | Bits | Values |
|---|---|---|
| `hsout_start` | 7:0 | HSOUT leading edge after the HSYNC input leading edge, clocks |

### 22h `misc_ctrl4`
| Field | Bits | Values |
|---|---|---|
| `sp_reset` | 7 | 1 = reset sync processing (separator, accumulator, detectors, counters) |
| `yadj_delay` | 6:4 | luma delay for 4:2:2 |
| `mac_en` | 3 | Macrovision stripper, 1 = enabled (reset). 0 recommended for HD and PC |
| `coast_dis` | 2 | 1 = internal coast disabled (5-wire PC) |
| `vs_select` | 1 | VSOUT from: 0 = sync separator, half-line accumulator without activity (reset); 1 = half-line accumulator |
| `vs_bypass` | 0 | 1 = VSOUT straight from the sync separator (35h has no effect) |

### 23h-25h, 27h ALC output (R)
| Field | Bits | Values |
|---|---|---|
| `b_alc_out` (2 regs) | 27h 1:0 = [9:8], 23h 7:0 = [7:0] | two's complement, ADC output - 512 |
| `g_alc_out` (2 regs) | 27h 3:2 = [9:8], 24h 7:0 = [7:0] | same |
| `r_alc_out` (2 regs) | 27h 5:4 = [9:8], 25h 7:0 = [7:0] | same |

For bottom-level clamped inputs, target blank level 32: lower the coarse
offset until ALC out ≤ 220h. Allow ~30 ms per step to converge.

### 26h `alc_en`
| Field | Bits | Values |
|---|---|---|
| `alc_en` | 7 | 1 = ALC enabled (reset) |

### 28h `alc_filter`
| Field | Bits | Values |
|---|---|---|
| `nsv` | 6:3 | vertical filter 1/2^n, n = 0-10 (≥ 10 = 1/1024, reset 10) |
| `nsh` | 2:0 | horizontal running average 1/2^(n+1), reset 3 = 1/16 |

### 2Ah `fine_clamp_ctrl`
| Field | Bits | Values |
|---|---|---|
| `cm_offset` | 7 | ~300 mV common-mode offset for bottom-level fine clamp (large sync tips) |
| `fine_swsel` | 4:3 | clamp time constant: 0 = longest (reset), 3 = shortest |
| `fine_gb` | 1 | fine clamp green and blue, keep 1 |
| `fine_r` | 0 | fine clamp red, keep 1 |

Bits 6:5 reserved 0, **bit 2 reserved 1**.

### 2Bh `power_ctrl`
| Field | Bits | Values |
|---|---|---|
| `pd_sog` | 6 | 1 = SOG power down |
| `pd_slicer` | 5 | 1 = slicer power down |
| `pd_ref` | 4 | 1 = reference power down |
| `pd_current` | 3 | 1 = current control power down |
| `pd_adc_b`, `pd_adc_g`, `pd_adc_r` | 2, 1, 0 | 1 = ADC channel power down |

### 2Ch `adc_setup`
| Field | Bits | Values |
|---|---|---|
| `adc_bias` | 7:4 | 5 = ≤ 110 MSPS (reset), 8 = > 110 MSPS |
| `trim_clamp` | 3:0 | SOG coarse clamp bias, IBIAS = 2 + 2 * n µA |

### 2Dh `coarse_clamp_ctrl`
| Field | Bits | Values |
|---|---|---|
| `ccclp_cur_ch1` | 7:6 | coarse clamp charge current: 0 = highest (reset), 3 = lowest |
| `coarse_b`, `coarse_g`, `coarse_r` | 2, 1, 0 | 1 = coarse clamp (overrides the fine clamp) |

### 2Eh `sog_clamp`
| Field | Bits | Values |
|---|---|---|
| `sog_ce` | 7 | 1 = SOG clamp enabled (reset) |
| `ccclp_cur_sog` | 6:5 | SOG coarse clamp charge current: 0 = lowest (reset), 3 = highest |

Bits 4:0 reserved 0.

### 2Fh `rgb_coarse_clamp`
| Field | Bits | Values |
|---|---|---|
| `rgb_leakage` | 5:0 | droop current 0.5 + IBIAS/4 * n µA; reset 0Ch. More leakage: more droop, better hum rejection |

**Bits 7:6 reserved, reset 10b**: keep.

### 30h `sog_coarse_clamp`
| Field | Bits | Values |
|---|---|---|
| `sog_leakage` | 5:0 | 0.01 + IBIAS/40 * n µA; reset 04h |

### 31h `alc_placement`
| Field | Bits | Values |
|---|---|---|
| `alc_placement` | 7:0 | clocks after HSYNC (edge per `clamp_ref`), after the fine clamp. PC and SDTV 18h, HDTV 5Ah (reset) |

### 34h `mv_strip_width`
| Field | Bits | Values |
|---|---|---|
| `mv_strip_width` | 7:0 | window around HSYNC ≈ 2 * n ref clocks, when `mac_en` = 1. Ext 27 MHz ref: 480i/576i 83h, 480p/576p 43h |

### 35h `vsync_align`
| Field | Bits | Values |
|---|---|---|
| `vsync_align` | 7:0 | VSOUT leading edge vs HSOUT, pixels, two's complement (+ = delayed). No effect in bypass |

### 36h `sync_bypass`
| Field | Bits | Values |
|---|---|---|
| `vs_inv` | 3 | invert VSOUT in bypass |
| `hs_inv` | 2 | invert HSOUT in bypass |
| `vs_bp` | 1 | 1 = raw VSYNC out (PC discrete syncs) |
| `hs_bp` | 0 | 1 = raw HSYNC out (not for normal use) |

### 37h-38h lines per frame (R)
| Field | Bits | Values |
|---|---|---|
| `lines_per_frame` (2 regs) | 38h 3:0 = [11:8], 37h 7:0 = [7:0] | lines per frame, independent of the H-PLL |
| `mac_detect` | 38h 6 | Macrovision detected |
| `pi_detect` | 38h 5 | 0 = interlaced, 1 = progressive |

### 39h-3Ah clocks per line (R)
| Field | Bits | Values |
|---|---|---|
| `clocks_per_line` (2 regs) | 3Ah 3:0 = [11:8], 39h 7:0 = [7:0] | reference clocks in the longest line (reference per `clk_sel`). fH = ref / n |

With the 27 MHz reference: 480p60 858, 480i60 1716, 576p50 864. fV = ref /
clocks per line / lines per frame.

### 3Bh `hsync_width`, 3Ch `vsync_width` (R)
| Field | Bits | Values |
|---|---|---|
| `hsync_width` | 3Bh 7:0 | HSYNC input width, reference clocks |
| `vsync_width` | 3Ch 4:0 | VSYNC input width, lines |

### 3Dh `line_len_tol`
| Field | Bits | Values |
|---|---|---|
| `line_len_tol` | 6:0 | HSYNC stability tolerance: 3 (reset), 6 recommended |

### 3Fh `video_bw`
| Field | Bits | Values |
|---|---|---|
| `bw_select` | 3:0 | analog bandwidth: 0 = highest (reset), Fh = lowest (≥ 50 MHz) |

### 40h-43h AVID
| Field | Bits | Values |
|---|---|---|
| `avid_start` (2 regs) | 40h 7:0 = [7:0], then 41h 4:0 = [12:8] | active video start pixel from the HSYNC leading edge. Latched on the 41h write |
| `avid_active` | 41h 5 | 0 = AVID active during VBLK (reset), 1 = inactive |
| `avid_stop` (2 regs) | 42h 7:0 = [7:0], then 43h 4:0 = [12:8] | active video stop pixel (even pixel count). Latched on the 43h write |

### 44h-49h VBLK and F-bit
| Field | Bits | Values |
|---|---|---|
| `vblk_start0`, `vblk_start1` | 44h, 45h 7:0 | VBLK start line offset from VSYNC, fields 0/1 |
| `vblk_dur0`, `vblk_dur1` | 46h, 47h 7:0 | VBLK duration, lines |
| `fbit_start0`, `fbit_start1` | 48h, 49h 7:0 | F-bit start line offset (signed), interlaced only |

### 4Ah-5Bh CSC
| Field | Bits | Values |
|---|---|---|
| `csc1` to `csc9` (2 regs) | LSB register 7:0 = [7:0], then MSB register 7:0 = [15:8] | 16-bit coefficients: 1-3 G', B', R' for Y; 4-6 for U; 7-9 for V |
