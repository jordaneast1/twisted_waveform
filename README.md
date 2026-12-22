# Twisted Waveform

A dual waveform generator in the spirit of the Buchla 259e, as a VCV Rack module and as Daisy Seed firmware. Both are built from the same DSP, so the sound can be worked on in Rack and then flashed to hardware.

Built on [daisy_vcv_template](https://github.com/jordaneast1/daisy_vcv_template).

## Project layout

```
shared/     SharedDSP.{h,cpp}     -- the instrument: knob and CV laws, buttons, lamps
            dsp/                  -- the voice underneath it
daisy/      twisted_waveform.cpp  -- firmware: audio callback, saved settings
            panel_*.cpp           -- front panels, one is picked at build time
vcv/        src/Twist.cpp         -- VCV plugin with the original Buchla-style panel
vcv_eurorack/ src/TwistEurorack.cpp -- VCV plugin with the eurorack panel: 3 LEDs, OLED
eurorack_ui/  OledScreen.cpp      -- what the eurorack panel's OLED shows
tools/                            -- generators for the VCV panels and the memory banks
```

`shared/` is compiled into both builds, so a change to the DSP lands on the
hardware and in Rack at once. Prototype in VCV, then flash. Anything that reads
a knob or drives an LED belongs in the host file, not in `shared/`.

Both hosts use it the same way:

```cpp
dsp.Init(sample_rate);                       // and again if the rate changes
SharedDSP::Outputs out = dsp.Process(controls);   // every sample: knobs, and jacks in volts
dsp.Press(SharedDSP::BUTTON_RANGE);          // when a button goes down
SharedDSP::Lights lights = dsp.GetLights();  // how bright each lamp should be
dsp.GetState() / dsp.SetState(state);        // button modes, to save and restore
```

### What differs between the two

| | VCV | Daisy |
|---|---|---|
| FM inputs | DC-coupled | AC-coupled, through the codec's audio inputs |
| Other CV | every sample | once per 4-sample block |
| Anti-aliasing | right-click menu | `kAaMode` in `twisted_waveform.cpp` |
| EQ and output level | right-click menu | `kEqLow`, `kEqMid`, `kEqHigh` and `kOutputLevel` in `twisted_waveform.cpp` |
| Button modes saved | in the patch | in flash, 2 seconds after the last press |

Note that `make -C DaisySP` builds DaisySP for the Daisy's Cortex-M7. The VCV
plugin can't link those objects, so `vcv/Makefile` builds its own x86-64 copy of
DaisySP into `vcv/build/`. You don't need to do anything for that -- `cd vcv && make`
handles it -- but it does mean DaisySP gets compiled twice, once per target.

## Set up (Windows, VSCode)
clone with submodules
```
git clone --recursive https://github.com/jordaneast1/twisted_waveform
```

or

```sh
git clone https://github.com/jordaneast1/twisted_waveform
git submodule update --init
```

## Set up and build Daisy
For all Daisy commands use Git Bash.
Ensure submodules are installed.

First time around build the submodules.
```sh
make -C libDaisy
make -C DaisySP
```

This will only be needed to be done once, unless the submodules are updated.

Now build the project. cd into /daisy 

```sh
cd daisy 
#first build the project, for the one-knob breadboard
make
#or for the full panel. See daisy/README.md
make PANEL=full
#then flash the hardware
# using USB (enter bootloader mode - press and hold BOOT, then pres RESET. Correct driver may need to be installed using Zadig first)
make program-dfu              #add PANEL=full if that is what you built
```

## Updating the submodules

To pull everything for the repo and submodules:

```sh
git pull --recurse-submodules
```

rebuild the libs
```
make -C libDaisy
make -C DaisySP
```

## VCV set-up
Install VCV Rack 2
Follow the VCV doucmentation setup for Windows carefully.
https://vcvrack.com/manual/Building
https://vcvrack.com/manual/PluginDevelopmentTutorial

For all VCV commands use MinGW 64-bit shell from Msys2
Ensure the VCV Rack-SDK is installed and `RACK_DIR` is set to its location


```sh
cd vcv
make
make install
```

The eurorack panel is a separate plugin. Do the same in `vcv_eurorack`. Each has
its own Makefile, version and `build/` folder, so building or installing one
leaves the other alone. See [vcv_eurorack/README.md](vcv_eurorack/README.md).
