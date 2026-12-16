<p align="center">
  <img src="docs/images/cover.png" width="100%" alt="Expedition 0 · Chapter I · Across the Sea">
</p>

<p align="center">
  <strong><a href="https://github.com/esipovmatvey/expedition-zero/raw/refs/heads/main/expedition_zero.fap">Download for Flipper Zero (.fap)</a></strong>
  &nbsp; · &nbsp;
  <a href="https://github.com/esipovmatvey/expedition-zero/raw/refs/heads/main/Expedition-0.html">Offline browser version (.html)</a>
  &nbsp; · &nbsp;
  <a href="docs/ru.md">Русский</a>
</p>

**Expedition 0** is a turn-based RPG for the 128 × 64 screen of a Flipper Zero. After the Fracture, Simon joins a rescue mission across the sea. Start at the old lighthouse, look for survivors and ask what became of Aline.

<p align="center">
  <img src="docs/images/coast-en.png" width="32%" alt="The coast near Mistwood">
  <img src="docs/images/parry-en.gif" width="32%" alt="Simon parries both strikes of the Mist Moth and counters">
  <img src="docs/images/pier-en.png" width="32%" alt="A bite at the fishing pier">
</p>

Explore **15 locations** along one coast. Catch fish to trade at the market, learn a tune for the bell tower and face **8 enemies** with **10 attack patterns**. Parry a whole sequence and Simon strikes back.

## Play Chapter I

| Platform | Getting started |
| --- | --- |
| **Flipper Zero** | Copy `expedition_zero.fap` to `SD Card/apps/Games/` with qFlipper. Open **Apps → Games → Expedition 0**. |
| **Desktop browser** | Save `Expedition-0.html` and open it locally. Use the arrow keys, **Enter** and **Esc**, or click the controls. No server required. |

**v0.12** targets Flipper Zero F7 with RogueMaster API 88.27. The chapter has passed ARM emulation and simulator tests. Physical device testing is pending. The browser and Flipper keep separate saves.

**Русский язык** можно включить в меню **Settings → Language → вправо → OK**.

## Your first trip

From camp, press **↑** to select the lighthouse, then **OK** to travel. The flag marks your position. Look for **!** to find your objective, or press **Back → Objective** to read it. On a locked route, **OK** shows what you need.

| During an attack | Timing |
| --- | --- |
| **OK** · Parry | Press in the solid part of the bar. Parry every strike in the sequence to counterattack. |
| **↓** · Dodge | Follow the down arrow. The hatched edges count too. |
| **↑** · Jump | Follow the up arrow to clear a low attack. Watch for a change of direction mid-combo. |

A precise dodge or jump earns one action point. You can adjust timing, music, sound effects and vibration in **Settings**.

[Player guide](docs/guide.md) · [Build and test](docs/development.md) · [Русская версия](docs/ru.md)

---

An unofficial fan project inspired by *Clair Obscur: Expedition 33*. This chapter tells an original story about the first expedition. It is independent of Sandfall Interactive and Kepler Interactive.
