[Expedition 0](../README.md) / Development

# Build and test

## Rebuild the simulator

Run these commands from the repository root. The current build was tested with Python 3.12 and Node.js 24. The generator and tests use the standard libraries.

```sh
python -B tools/build.py
node tools/test.mjs
```

The generator writes `art.h`, `expedition.png` and `Expedition-0.html`. The test suite runs the generated game in Node.js. It exercises both languages, combat timings, map routes, fishing and save recovery. A simulator pass does not verify physical controls, audio or vibration.

## Build the device app

To rebuild from source with the standard SDK on Windows, install Python and run these commands from the folder containing `application.fam`.

```powershell
py -m pip install --upgrade ufbt
ufbt
```

The first build needs an internet connection to download the SDK. For custom firmware, use an SDK compatible with your firmware version. Copy the resulting `dist/expedition_zero.fap` to `apps/Games` on the microSD card.

- [uFBT guide](https://github.com/flipperdevices/flipperzero-ufbt)
- [FAP format and API compatibility](https://developer.flipper.net/flipperzero/doxygen/apps_on_sd_card.html)

The bundled `expedition_zero.fap` targets RogueMaster API 88.27. A local uFBT build uses your configured SDK and may produce a different binary.

## Source map

| File | Purpose |
| --- | --- |
| [battle.c](../battle.c) and [battle.h](../battle.h) | Game state, encounters, controls and 1-bit rendering |
| [expedition_zero.c](../expedition_zero.c) | Flipper input, frame delivery, speaker, vibration and storage |
| [journal.json](../tools/journal.json) and [strings.txt](../tools/strings.txt) | English and Russian story cards and interface labels |
| [layout.json](../tools/layout.json) and [scenes.json](../tools/scenes.json) | Routes, locations, inventory icons and panoramas |
| [art.py](../tools/art.py) and [chapter.py](../tools/chapter.py) | Fonts, sprites, backgrounds and music encoding |
| [score.txt](../tools/score.txt) | Monophonic melodies with per-bar timing |
| [build.py](../tools/build.py) and [simulator.in](../tools/simulator.in) | C-to-JavaScript conversion, browser controls and storage |
| [test.mjs](../tools/test.mjs) | Simulator regressions and full chapter route |

Story cards fit six lines of up to 21 characters. The generator checks both alphabets. If you add new C syntax to the shared logic, check that the translator supports it before regenerating the simulator.
