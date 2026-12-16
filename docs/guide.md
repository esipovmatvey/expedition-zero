[Expedition 0](../README.md) / Player guide

# Across the Sea

## On the coast

- **Move** with the direction shown beside a destination and confirm with **OK**. **Back** cancels the selection. Press it again for the map menu. Open **Coast map** to inspect roads without moving.
- **Rest** at camp or at the lowered bridge. Rest restores health and replenishes potions, but some enemies return.
- **Fish** by going down from camp to the pier. Press **OK** to cast, then press it again when **!** appears. **Left** or **Back** leaves the pier. Sell your catch at the market or donate a fish at the infirmary.
- **Return to the title** by holding **Back** on Flipper. Continuing restores the last checkpoint outside combat.

## Inventory

Choose **Back → Inventory** on the map. Use the arrows to select an item and press **OK** to equip it or use a potion. A check mark identifies equipped gear.

| Gear | Attack | Counter |
| --- | ---: | ---: |
| Tide | 24 | 42 |
| Gull | 32 | 32 |
| Echo | 20 | 64 |

## Combat

In battle, open **Back → How to Play** and press **Right** or **OK** to read the defense guide. The battle timer stays paused.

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
- **Dodge** with **Down** or **jump** with **Up** according to the arrow. Use the marked zone, including the hatched edges. Precise evasions earn 1 AP. Either move breaks the parry streak.

The arrow can change between strikes. Relaxed timing gives you more time and a wider parry window. Expert timing shortens both.

<details>
<summary><strong>Route clues and encounter list · spoilers</strong></summary>

The lighthouse and village hold the two items needed for the drawbridge. Move the stone in Mistwood to open a shortcut. Look in the archive for a clue to the bells.

| Location | Opponent | Russian name | HP |
| --- | --- | --- | ---: |
| Old Lighthouse | Shardwalker | Осколочник | 112 |
| Mistwood | Mist Moth | Туманный мотылёк | 125 |
| Ruins | Stone Husk | Панцирник | 175 |
| Cavern | Rift Crawler | Ползун Разлома | 145 |
| City Archive | Ink Scribe | Чернильный писец | 160 |
| Shrine | Hollow Warden | Пустой страж | 260 |
| Bell Tower | Bell Ringer | Звонарь | 205 |
| East Gate | Gatekeeper | Привратник | 390 |

The moth dives, the scribe reverses the marker, and the bell ringer mixes high and low attacks. Roots rise from below. The moth, scribe and bell ringer stay defeated after you rest.

The Gatekeeper starts with 390 HP. At half health the boss enters phase II and the music accelerates. Watch for a rapid flurry and a sequence that speeds up with each blow.

</details>

## Saves

The device alternates between `slotA12` and `slotB12` under `/ext/apps_data/expedition_zero/`. Each 24-byte record contains the format and chapter, sequence, progress, inventory, encounter flags and a CRC32. The game syncs and reads back a new record before switching slots. At startup it selects the latest valid record. If both are missing or unusable, it looks for the 0.10–0.11 `chapter10` file. The old `chapter10` and `language` files remain untouched. Preferences use `controls12`. Progress made in 0.12 is available only in the new format. The browser keeps a separate pair of records in local storage when the browser permits it.
