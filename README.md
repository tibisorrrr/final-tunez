# TUNEZ: cartoon-style randomizing effect plugin for melodies (VST3)

Smooth, musical effects only (no distortion). Press **RANDOMIZE!** and Tunez builds a brand-new combination of effects, with new settings, a new processing order and new random volume, filter and pan shapes. Every click is a different preset. About 60% of the time it builds around a named combo (Dreamy, Glitch Lab, Outer Space, Seasick, Backwards Day, Tape Meltdown, Swirly, Time Warp, Pump and Float, Chop Shop, Half Speed Hug); the name shows under the button.

## 18 effects

| Group | Effects |
|---|---|
| TIME | Halftime, Stretch, Tape Stop, Reverse, Stutter |
| MOTION | Volume shaper, Pan shaper, Width, Scramble, Wobble |
| TONE | Filter shaper, Pitch, Phaser, Flanger |
| SPACE | Reverb, Rev Verb (reversed reverb), Delay, Granular |

Volume, Pan and Filter follow random smooth curves that are re-drawn on every Randomize. Halftime, Tape Stop, Stutter, Scramble and the shapers follow the host tempo.

## Controls

- **Four big characters** are the four macro knobs: **Bonk = TIME**, **Squig = MOTION**, **Gloop = TONE**, **Zonk = SPACE**. Drag one up or down to turn it. Turn a knob to 0 and its whole group is off.
- **RANDOMIZE!** gives a new preset and also sets the four knobs to new audible positions.
- **BACK** returns to the previous preset (up to 32 steps).
- The row of lights shows which effects the current preset is using.
- The four knobs and a hidden "Randomize" parameter can be automated in FL Studio.
- The window is resizable: drag its corner (it keeps its proportions).
- Effects that are off use no CPU, and every setting glides to its new value, so nothing clicks when you randomize.

## Install (Windows)

1. Upload this folder to your GitHub repository (Add file > Upload files, drag the unzipped `Tunez` folder in, same as before) and commit. This replaces the old files.
2. The **Actions** tab runs "Build Tunez" by itself (about 10 minutes). Wait for the green tick.
3. Open the run, scroll to **Artifacts**, download **Tunez-Windows-VST3**, unzip it. You get a folder named `Tunez.vst3` that contains `Contents`.
4. Copy that whole `Tunez.vst3` folder to `C:\Program Files\Common Files\VST3\` (replace the old one).
5. FL Studio: **Options > Manage plugins > Find installed plugins**, then add Tunez on a mixer insert.

## Notes

- The four characters (Bonk, Squig, Gloop, Zonk) are original designs, drawn in code in a classic cartoon style.
- Built on JUCE 8 (AGPLv3 free for personal use; selling the plugin needs a JUCE commercial license).
- Source layout: `Source/FX.h` all the DSP, `Source/Params.h` effect list, groups and combos, `Source/PluginProcessor.cpp` the preset generator, `Source/PluginEditor.cpp` the interface.
