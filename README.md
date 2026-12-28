# Stereo Equalizer

![The Stereo Equalizer panel on the MPC's screen](docs/screenshot.png)

A three-band stepped equalizer for Akai MPC standalone, by lolfireball. It is modelled on the W 495 B schematic (30.3.81) and checked against the September 1985 datasheet.

## Controls

| Control | What it does |
|---|---|
| Low Freq | 40 Hz, 60 Hz, 100 Hz |
| Low Gain | -15, -9, -6, -4, -2, 0, +2, +4, +6, +9, +15 dB |
| Mid Freq | 175 Hz, 250 Hz, 350 Hz, 500 Hz, 700 Hz, 1 kHz, 1.4 kHz, 2 kHz, 2.8 kHz, 4 kHz, 5.6 kHz |
| Mid Gain | -10, -8, -6, -4, -2, 0, +2, +4, +6, +8, +10 dB |
| Mid Q | Broad, Middle, Narrow |
| High Freq | 7 kHz, 10 kHz, 14 kHz |
| High Gain | -15, -9, -6, -4, -2, 0, +2, +4, +6, +9, +15 dB |
| IN L | Filters of the left channel in or out. The other controls act on both channels |
| IN R | Filters of the right channel in or out. The other controls act on both channels |

Nothing from the hardware front was left out. There are no presets.

## How close it is

* Filters alone (measured on version 1.0.0, filter code unchanged): within 0.004 dB of the circuit solved directly at all 429 single-band positions, 44.1 kHz. 1.1.0 and later add the transformers' bass rolloff on top, so `tools/response.py` will show that difference.
* Against the analog circuit, from the digital frequency squeeze: high shelf up to 0.6 dB to 16 kHz and 0.9 dB at 20 kHz, mid up to 0.4 dB, low 0.0 dB.
* Against the printed datasheet curves: high shelf and mid lie on them by eye. Maximum low boost is stronger below about 60 Hz (at 20 Hz about +19.8 dB on 100 Hz and +18.5 dB on 60 Hz; printed about +16 and +15.5). The printed 60 Hz curves also sit a little higher in frequency than the schematic gives.

## Analog path (1.2.0)

Input transformer, filters, output stage and output transformer, as on the W 495 B (the mono unit; the datasheet says the stereo STB has no output transformer of its own). IN off removes only the filters.

0 dBFS stands for +22 dB (0.775 V = 0 dB), the unit's maximum. **Anything louder is limited at about +1 dBFS**, so a big boost on a hot signal now saturates.

| | Plugin (44.1 kHz) | Datasheet limit |
|---|---|---|
| Distortion at 0 dBFS, 40 Hz | 0.21 % | 0.3 % |
| Distortion at 0 dBFS, 20 Hz | 1.7 % | not stated |
| Level at 40 Hz | -0.14 dB | 0.3 dB |
| Noise, flat | about -120 dBFS | -121 dBFS (-99 dB unweighted) |

Each transformer is a circuit model: source resistance and primary inductance, with a core that saturates and has hysteresis (a Prandtl-Ishlinskii model, four friction elements). Both use the same values. It is not a measured copy of the originals.

These are estimates, not measurements of a unit: the transformers' inductance, saturation and hysteresis, the point where the output stage limits and the spread of the noise. There are no even harmonics, no amplifier distortion below the limit, no leakage inductance or winding capacitance (so no high frequency transformer resonance), because there is no data for them. The schematic names the transformers 09 426 (input) and 09 463 (output); no Haufe type number is confirmed.

## Tested

Version 1.0.0 was tested by lolfireball on an MPC Live III, where everything worked. Version 1.2.0 has only been tested as an x86 build on a PC, not built for ARM or run on an MPC.

## Install

Standalone MPC with MPC OS 3.10.1 or later:

1. Build it (below). The [Releases page](https://github.com/lolfireball/stereo-equalizer/releases) may still hold an older version.
2. Copy the folder `lolfireball - VST - Stereo Equalizer` into a folder named `VST2 Plugins` at the top level of a USB drive, an SD card or the internal drive.
3. On the MPC, open Preferences > Enhancements (Beta) and switch on Enable Enhancements and External Plugin Support.
4. The plugin is under External Plugins, as an insert effect.

After an update that changes the panel, replace the whole folder and restart the MPC. It also runs on an MPC Sample (firmware 1.4.0 or later) as a Knob FX.

inMusic and Akai do not support third-party plugins. Save your work often.

## Build

You need Python 3.9 or later, Git, and the [MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) (made with version 1.2), which fetches its own compiler:

```
git clone https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
cd mpc-plugin-builder-sdk
cd ../stereo-equalizer
MPC_SDK=../mpc-plugin-builder-sdk python3 build.py
python3 ../mpc-plugin-builder-sdk/tools/package.py .
```

The plugin folder is then in `build/` and a zip in `dist/`. Use this project's `build.py`, not the SDK's: the model needs the SDK's own rounding setting.

## Credits

- **lolfireball**: the MPC version, the changes listed above, and the panel design.
- **inMusic** made the [MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk).

Thank you to them.

## Licence

MIT, see [LICENSE](LICENSE). If you pass this plugin on, pass its source on too. Other people's code and its licences are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

This is an independent project. It is not made, sponsored or endorsed by the authors of the W 495 B, by inMusic or Akai, or by any maker of the original hardware. "MPC" and "Akai Professional" are trademarks of inMusic Brands, Inc. "VST" is a trademark of Steinberg Media Technologies GmbH.
