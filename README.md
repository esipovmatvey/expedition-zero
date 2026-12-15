# Expedition 0 · 0.5

Face the Guardian beneath the monolith marked 100. The Flipper Zero app and browser simulator share the same battle logic and 128 × 64 monochrome graphics. Both support English and Russian.

## Install on Flipper Zero

1. Connect the Flipper Zero over USB and open the file browser in qFlipper.
2. Copy the included `expedition_zero.fap` to `SD Card/apps/Games/`. This file contains all graphics, fonts and translations.
3. Disconnect and open **Apps → Games → Expedition 0** on the device.

The included F7 build targets RogueMaster RM1128-1643-8b29aaa1, API 88.27. It was generated locally with a custom Thumb-2 build and checked under ARM emulation with simulated device services. It has not been tested on physical hardware. If the device reports an API mismatch, use a build for your installed firmware.

For the offline simulator, open `Expedition-0.html` in a browser. Use the keyboard or tap the buttons on the device.

## Language / Язык

Press **Back → Settings**. Select **English** or **Русский** with the arrows and press **OK** to save. **Back** cancels. English is the default. Changing the language pauses the fight and preserves your turn.

Нажмите **Back → Settings**, выберите **Русский** и нажмите **OK**. Для возврата к английскому откройте **Back → Настройки → English** и подтвердите выбор. На компьютере кнопке Back соответствует Esc.

The app writes one byte to `/ext/apps_data/expedition_zero/language` when you change the language. The browser keeps a separate preference in local storage when available.

## How to Play

During battle, press **Back** to pause and choose **How to Play**. Press **Right** or **OK** to open **Defense**. You can read both pages while the battle timer stays paused.

| Flipper Zero | Keyboard | Action |
| --- | --- | --- |
| Left / Right | ← / → | Select Attack, Skill or Heal. Change help pages. |
| Up / Down | ↑ / ↓ | Move through the skill and pause menus. |
| OK | Enter or Space | Confirm a selection. |
| Back | Esc or Backspace | Pause or go back one screen. |

Your HP is on the left. The Guardian's HP is on the right. The diamonds show your action points (AP). You start with 3 AP and can hold up to 6. The marks below the diamonds indicate the battle phase.

### Actions

| Move | AP change | Effect |
| --- | ---: | --- |
| Attack | +1 | Deal 24 damage. |
| Cleave | −2 | Deal 45 damage. |
| Flurry | −3 | Hit three times for 20 damage each. |
| Last Stand | −5 | Deal 90 damage, or 120 if your HP is below 30. |
| Heal | 0 | Restore up to 40 HP. You start with two potions. |

Select **Skill** to see Cleave, Flurry and Last Stand. Browsing the list, canceling or trying a skill you cannot afford keeps your turn.

### Defense

Read the Guardian's warning to anticipate the rhythm. Watch the marker as it moves across the bar. Each strike needs a fresh button press.

- **Parry** with **OK** in the solid black zone to gain 1 AP. Parry the entire attack to counter for 42 damage.
- **Dodge** with **Down** anywhere in the marked zone, including the hatched edges. Dodging prevents damage and breaks the parry streak.

At 120 HP or less, the Guardian enters phase II. Watch for a rapid flurry and a sequence that speeds up with each blow.

## Build for Flipper Zero

To rebuild from source with the standard SDK on Windows, install Python and run these commands from the folder containing `application.fam`.

```powershell
py -m pip install --upgrade ufbt
ufbt
```

The first build needs an internet connection to download the SDK. For custom firmware, use an SDK compatible with your firmware version. Copy the resulting `dist/expedition_zero.fap` to `apps/Games` on the microSD card.

- [uFBT guide](https://github.com/flipperdevices/flipperzero-ufbt)
- [FAP format and API compatibility](https://developer.flipper.net/flipperzero/doxygen/apps_on_sd_card.html)

## Development

- `expedition_zero.c` handles Flipper Zero input and sends the 1,024-byte frame to the display with `canvas_draw_xbm`.
- `battle.c` and `battle.h` implement the battle, timing, menus and one-bit renderer.
- `tools/art.py` defines the sprites and 5 × 7 font. The generated `art.h` and `expedition.png` are already included.
- `tools/strings.txt` stores each message as a key, English text and Russian text. Each line on the display fits at most 21 characters. The build checks both alphabets.
- `tools/build.py` regenerates the art and translates the subset of C used by the battle into JavaScript. Check the translator if you introduce new C syntax.
- `tools/simulator.in` defines the simulator shell and input bindings.

After editing the art, battle or simulator, run the following commands.

```powershell
py -3 -B tools/build.py
node tools/test.mjs
```

The regression suite exercises the generated simulator in Node.js. The native SDK build and physical device require separate checks.
