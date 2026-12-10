# Twisted Waveform for Daisy Seed

## Author

Jordan

## Audio

| | Left | Right |
|---|---|---|
| In | principal FM | modulation FM |
| Out | principal oscillator | modulation oscillator |

## Breadboard panel

`make`

One knob and one button, wired the same as the template.

<img src="resources/Osc_bb.png" alt="Breadboard layout" style="width: 100%;"/>

- Knob: pin 21
- Button: pin 28, to ground

Press the button to move to the next page. The LED blinks the page number, and the knob sets that page's parameter. Hold the button to step the page's mode, and keep holding to keep stepping.

| Page | Knob | Hold |
|---|---|---|
| 1 | Principal pitch | |
| 2 | Morph | Next red table |
| 3 | Warp | Next green table |
| 4 | Modulation pitch | Next range: track, high, low |
| 5 | Modulation index | Next destination: morph, warp, pitch, in any mix |
| 6 | Modulation FM, or green memory scan | Next modulation shape: saw, rect, triangle |
| 7 | Principal FM, or red memory scan | |

After changing page the knob does nothing until it passes that parameter's current value. Parameters that aren't on a page stay at their defaults.

## Full panel

`make PANEL=full`

All 14 knobs, 7 CV jacks, 5 buttons and 31 LEDs. All pins are set at the top of `panel_full.cpp`.

> This wiring compiles but has not been tried on hardware yet. The Seed's pins are only safe from 0 to 3.3 V, so check the CV input stages with a meter before connecting them.

### Jacks

Each needs an input stage that scales -5..+5 V to 0..3.3 V. Set the range in `kCvVoltsAtZero` and `kCvVoltsAtFull`.

| Pin | Jack |
|---|---|
| D15 | Principal 1 V/oct |
| D16 | Principal FM. Also feed audio in left |
| D17 | Morph CV |
| D18 | Warp CV |
| D19 | Modulation 1 V/oct |
| D20 | Modulation FM. Also feed audio in right |
| D21 | Modulation index CV |
| D23 | Modulation CV out, 0..3.3 V. Amplify by 2.6 for the original's 8.6 V |

### Knobs

Two CD4051 multiplexers, sharing select lines A, B and C on D6, D7 and D8. Power them from 3.3 V.

| Input | Mux 1 (D24) | Mux 2 (D25) |
|---|---|---|
| 0 | Principal frequency | Modulation frequency |
| 1 | Principal fine | Modulation fine |
| 2 | Principal FM | Modulation FM |
| 3 | Principal CV amount | Modulation CV amount |
| 4 | Morph | Modulation index |
| 5 | Morph CV amount | Modulation index CV amount |
| 6 | Warp | spare, tie to ground |
| 7 | Warp CV amount | spare, tie to ground |

### Buttons

Each to ground.

| Pin | Button |
|---|---|
| D1 | Green table |
| D2 | Red table |
| D3 | Range |
| D4 | Shape |
| D5 | Modulation type |

### LEDs

Four chained 74HC595 shift registers: latch D9, clock D10, data D11.

| Register | Outputs A to H |
|---|---|
| 1 | Green table lamps 1, 2, 3, 4, 5, a, b, c |
| 2 | Red table lamps 1, 2, 3, 4, 5, a, b, c |
| 3 | Morph green, morph red, mod morph, mod warp, mod pitch, mem skew green, mem skew red, range track |
| 4 | Range high, range low, shape saw, shape rect, shape triangle, mod osc green, mod osc red, unused |

## Flash

The Seed has 128 KB and this firmware uses nearly all of it: about 80 KB is libDaisy and 30 KB is the memory banks. If it outgrows the chip, libDaisy's bootloader (`APP_TYPE=BOOT_SRAM`) raises the limit.
