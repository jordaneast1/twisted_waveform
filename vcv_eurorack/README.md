# Twist Eurorack for VCV Rack

The eurorack hardware's front panel, for prototyping what its OLED shows. It has the controls of `daisy/panel_eurorack.cpp`: 14 knobs, 5 buttons, 11 jacks, 3 LEDs and a 128x64 OLED. The sound comes from `../shared`, the same as the Buchla-style module in `../vcv` and the firmware.

## Build

From the MinGW 64-bit shell, with `RACK_DIR` set to the Rack SDK:

```sh
cd vcv_eurorack
make
make install    # then restart Rack
```

This is a plugin of its own (`TwistedWaveformEurorack`), so it doesn't touch the one in `../vcv`. An edit in `../shared` reaches each module when you next build that module.

## OLED

`DrawScreen()` in `../eurorack_ui/OledScreen.cpp` draws a whole frame with libDaisy's own display calls and fonts. The OLED stands upright, so it is 64 wide and 128 tall. From the top:

- **Oscilloscope** of the principal output, about two cycles. Each sweep is scaled to fill the height, because the timbres' levels differ so much.
- **Green and red wavetables**, 1-5 and a-c, each with its mem skew knob's position, or OFF when a memory bank isn't selected. A CV patched into the fm jack adds to the skew but isn't shown.
- **Mod shape, range and type**, left to right. Active mod types are outlined. The selected range and shape are filled in.

Things to know:

- The Adafruit 326 only has white pixels, so green and red are words.
- The screen is life size, so zoom Rack in to read it.
- It redraws 15 times a second, an estimate of the most the hardware's I2C link can manage.
- The firmware doesn't call `DrawScreen()` or feed a `Scope` yet. It still draws a splash, once, in `InitOled()`. A full refresh blocks its main loop for tens of milliseconds, so live screens need a plan for that first.

## Panel

`tools/gen_panel_eurorack.py` generates `res/Panel.svg` and `src/PanelLayout.hpp` together. The outputs and oscillators sit as on the Buchla-style panel. Between them are the OLED, over the timbre and mod type buttons, and a row of three columns for mod index, morph and warp. The generator checks that nothing is within 0.5 mm of the OLED window's left side or 10 mm of its right.
