# Expedition 0 · 0.11 · Those Who Remain

Симон отправляется в составе первой экспедиции на поиски выживших. Эта глава представляет авторскую версию событий. На карте побережья 15 мест, пять боёв и короткая дорога через лес.

Скопируйте сборку в SD Card/apps/Games/ через qFlipper. Язык меняется в Settings → Language → вправо → OK. На схеме флажок отмечает текущее место. Справа указаны кнопки для каждого маршрута. Нажмите стрелку, затем OK. Замок означает, что проход закрыт. Нажмите OK на закрытом маршруте, чтобы узнать причину. Подробная карта доступна через Back → Карта побережья. Прогресс 0.10 сохраняется. Back отменяет выбор или открывает меню. Чтобы попасть на пирс из лагеря, нажмите вниз и OK. Забросьте леску кнопкой OK и нажмите её ещё раз, когда появится восклицательный знак. Влево или Back возвращает на карту.

## Install on Flipper Zero

Copy the FAP to SD Card/apps/Games/ in qFlipper. The F7 build targets RogueMaster API 88.27. The local Thumb-2 build was tested under ARM emulation with simulated device services. Physical hardware remains untested.

Open Expedition-0.html for the offline simulator. The browser has separate progress. The device stores this chapter in /ext/apps_data/expedition_zero/chapter10 and keeps preferences in /ext/apps_data/expedition_zero/language. The chapter9 save is untouched.

## Coast

- Advance the story with OK and skip it with Back. On the map, the flag marks your position. The arrows beside each name show which button to press. Check the detailed view with Back → Coast map. Select a locked road and press OK to learn how to open it. This build shares progress with 0.10. Pick a direction and confirm with OK. Back cancels the destination or opens the pause menu. Hold Back on the device to return to the title.
- From the map, choose Back → Inventory. The check marks the equipped item. Move with the arrows and press OK to equip an item or use a potion.
- Head down from camp to the pier. Press OK to cast and again when the exclamation mark appears. Left and Back leave the pier. Sell your catch at the market or donate a fish at the infirmary.
- The lighthouse and village hold the two items needed for the drawbridge. Move the stone in Mistwood to open a shortcut. Look in the archive for a clue to the bells.
- Rest at camp or at the lowered bridge to restore health and replenish potions. Ordinary enemies return. Defeating the shrine guardian increases your potion allowance.

| Gear | Attack | Counter |
| --- | ---: | ---: |
| Tide | 24 | 42 |
| Gull | 32 | 32 |
| Echo | 20 | 64 |

## How to Play

During battle, press **Back** to pause and choose **How to Play**. Press **Right** or **OK** to open **Defense**. You can read both pages while the battle timer stays paused.

| Flipper Zero | Keyboard | Action |
| --- | --- | --- |
| Left / Right | ← / → | Select Attack, Skill or Potion. Change help pages. |
| Up / Down | ↑ / ↓ | Move through the skill and pause menus. |
| OK | Enter or Space | Confirm a selection. |
| Back | Esc or Backspace | Pause or go back one screen. |

Your HP is on the left. The enemy's HP is on the right. The diamonds show your action points (AP). You start with 3 AP and can hold up to 6. The marks below the diamonds indicate the battle phase.

### Actions

| Move | AP change | Effect |
| --- | ---: | --- |
| Attack | +1 | Deal damage based on gear. |
| Cleave | −2 | Deal 45 damage. |
| Flurry | −3 | Hit three times for 20 damage each. |
| Last Stand | −5 | Deal 90 damage, or 120 if your HP is below 30. |
| Potion | 0 | Restore up to 40 HP. You start with two potions. |

Select **Skill** to see Cleave, Flurry and Last Stand. Browsing the list, canceling or trying a skill you cannot afford keeps your turn.

### Defense

Read the enemy's warning to anticipate the rhythm. Watch the marker as it moves across the bar. Each strike needs a fresh button press.

- **Parry** with **OK** in the solid black zone to gain 1 AP. Parry the entire attack to trigger a counter with the equipped weapon.
- **Dodge** with **Down** anywhere in the marked zone, including the hatched edges. Dodging prevents damage and breaks the parry streak.

The Gatekeeper starts with 390 HP. At half health the boss enters phase II and the music accelerates. Watch for a rapid flurry and a sequence that speeds up with each blow.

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

- `tools/journal.json` contains both translations. The generator paginates them in six-line blocks.
- `tools/scenes.json` contains the three opening illustrations, the coastal map and the location backgrounds. The 15 map positions, road connections and inventory icons are in tools/layout.json.

- `tools/score.txt` stores the note sequences. Each bar starts with its beat length in milliseconds. Use a slash for note length, an underscore for a rest, and a dot for staccato.
- `tools/chapter.py` encodes the score and enemy art and loads packed monochrome backgrounds from `tools/landscapes.json`.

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
