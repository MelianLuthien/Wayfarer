<p align="center">
  <img src="docs/img/banner.png" alt="Wayfarer, by melianluthien" width="100%">
</p>

<p align="center">
  An in-game cheat menu for<br>
  <strong>The Legend of Zelda: Ocarina of Time Remake</strong>
</p>

<p align="center">
  <a href="https://github.com/MelianLuthien/Wayfarer/releases/latest"><img alt="release" src="https://img.shields.io/github/v/release/MelianLuthien/Wayfarer?label=release&color=f59e0b"></a>
  <a href="https://github.com/MelianLuthien/Wayfarer/releases"><img alt="downloads" src="https://img.shields.io/github/downloads/MelianLuthien/Wayfarer/total?label=downloads&color=3b3bc9"></a>
  <img alt="Ocarina of Time Remake" src="https://img.shields.io/badge/OoT%20Remake-1.1.1-5aa02c">
  <img alt="emulators" src="https://img.shields.io/badge/emulators-Lichii%20%7C%20Fritchii-lightgrey">
  <a href="LICENSE"><img alt="licence" src="https://img.shields.io/badge/licence-GPL--3.0-blue"></a>
</p>

<p align="center">
  <a href="https://github.com/MelianLuthien/Wayfarer/releases/latest">Download</a> ·
  <a href="#installation">Install guide</a> ·
  <a href="https://github.com/MelianLuthien/Wayfarer/releases">Changelog</a> ·
  <a href="#building-from-source">Build from source</a>
</p>

---

Press **R3** while you play and a carved-wood pause menu opens over the game. Wayfarer is a standalone ExeFS mod: it runs inside the emulator with the game, needs no separate trainer, and never goes online.

<p align="center">
  <img src="docs/img/player.png" alt="The Player tab" width="49%">
  <img src="docs/img/teleport.png" alt="The Teleport tab" width="49%">
</p>

<p align="center">
  <img src="docs/img/items.png" alt="The Items tab" width="49%">
  <img src="docs/img/world.png" alt="The World tab" width="49%">
</p>

<p align="center">
  <img src="docs/img/movement.png" alt="The Movement tab" width="49%">
</p>

## Features

### Player

| Cheat | What it does |
| --- | --- |
| **God Mode** | Replenishes your hearts automatically. |
| **Infinite Magic** | Your magic never runs out. |
| **Infinite Rupees** | Your wallet is always full. |
| **Infinite Ammo** | Arrows, bombs, Bombchus, Deku Sticks, Deku Nuts and Deku Seeds refill to your current capacity. |
| **One Hit Kill** | Your hits kill ordinary enemies. Bosses are not affected. |
| **Damage Mult** | Your hits do 1x, 2x, 4x or 8x damage to ordinary enemies. |
| **Switch Age** | Swap between child and adult Link (the map reloads). |

The refills only top you up to what you already have: 30 bombs in a 30-bomb bag, a wallet at its current size. They never raise a capacity, and they leave items you haven't found alone.

### Movement

| Cheat | What it does |
| --- | --- |
| **Chicken Gravity** | Fall slowly and steadily, as if carrying a cucco. Very long falls still play the freefall animation after about three seconds, so pair it with **God Mode** for tall cliffs. |
| **No Fall Damage** | Landing from any height does not hurt. Other damage works as usual. |
| **Flight** | Fly: the left stick moves, **ZR** rises, **ZL** descends. Floors and walls stop you, and coming down never hurts. |
| **Noclip** | Walk through walls and fences: when you push the stick and Link is held back, he is carried through. This is a guess about what you want, so switch it off if he drifts. With **Flight** on, you pass through everything, floors included. |
| **Movement Speed** | Run, swim and climb at 1x, 1.5x, 2x or 3x. |
| **Jump Height** | Jump at 1x, 2x, 3x or 5x. |
| **Flight Speed** | Fly at 1x, 2x, 3x or 5x. |

### Items

Every item in the game, as an icon grid: swords, shields, tunics, boots, bows and bags, the three Gifts (**Improved Spin**, **Doubled Magic**, **Halved Damage**), spiritual stones, medallions, all twelve songs, the **Echo Gem**, the **Gerudo Pass** and Gold Skulltula Tokens. Press **A** to give or take an item, and **X** / **Y** to raise or lower the amount of anything that has a quantity (hold for a second to keep going).

**Bottles:** the Empty Bottle slot stands for all five. Its number is how many you own; **A** cycles it through 1 to 5 and back to none. Press **Y** on it to pick a bottle and choose what is inside: nothing, the three potions, Blue Fire, a fish, Ruto's Letter, a Big Poe, a Poe, bugs, a fairy, milk or half milk. In the list of bottles, **X** empties a bottle that has something in it, and filling a missing one gives it to you.

### World

| Option | What it does |
| --- | --- |
| **Save Position** | Remember where you are standing. A gem on the row turns green once a spot is saved (red when none). Saving again asks before it replaces the old spot (**A** yes, **B** no). |
| **Return to Position** | Go back to your saved spot. |
| **Time of Day** | Pick an hour with Left / Right and apply it with **A**. |
| **Free Camera** | Fly the camera around while Link stands still. Sticks move and look, **ZR** / **ZL** rise and descend, **A** speeds up. |

### Teleport

Thirty-two places, from Kokiri Forest to Ganon's Castle, sorted either **alphabetically** or in the **order you would discover them** on a first playthrough. Press **Y** to switch the sort and **X** to star your favorites; favorites always float to the top.

The first row, **Last Location**, takes you back to where you were before your last teleport; use it again to swap back. It works only while you are the same age, and is forgotten when you close the game.

Press **A** or **Right** on a place to move into its list of arrival spots (an entrance, a warp pad, a boss room), then **A** to go. The cursor starts on the place's usual arrival point, so **A** twice takes you there. The list shows the spots for your current age. Story spots and boss rooms may start a scene when you arrive. Some spots are plain positions rather than entrances; a few of them sit right at a doorway, so Link may walk straight into the next area, and a story or boss spot may leave a black screen that only restarting the game clears.

## Installation

You need the game (title ID `0400486024DEC000`, version **1.1.1**, build ID `E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348`) running in **Lichii**. Your emulator may list the game update as 2.0.0; what has to match is the build ID. Wayfarer ships no game files.

1. Download `Wayfarer-v1.2.0.zip` from the [Releases](../../releases) page and unzip it. You get a folder named `Wayfarer` with an `exefs` folder inside.
2. Close the game. In Lichii, right-click the game and choose **Open Mod Data Location**.
3. Copy the whole `Wayfarer` folder in there. Inside, `exefs` must hold `subsdk8` and a file named after the build ID with the `.ips` extension.
4. Start the game, load a save and click the right stick (**R3**) during gameplay.

**Uninstall:** close the game and delete the `Wayfarer` folder.

> [!IMPORTANT]
> Wayfarer uses the `subsdk8` slot. Don't run it together with another mod that also ships a `subsdk8`, and keep any other in-game menu closed while Wayfarer's is open.

## Using the menu

| Input | Action |
| --- | --- |
| **R3** | Open or close the menu |
| **D-pad Up / Down** | Move the selection (hold to keep moving) |
| **D-pad Left / Right** | Move between the two columns on Player, Movement and World; change a value (damage, speed, jump, hour), with Left at 1x crossing back; on Teleport, Right (or A) moves to a place's spots and Left goes back |
| **A** | Switch the selected cheat on or off, or run the selected action |
| **B** | Close the menu (in a list of spots, go back) |
| **L / R** | Previous / next tab |
| **X / Y** | Items: more / less. Teleport: favorite / sort |
| **Y** on the bottle | Items: open the bottle contents |

The first time you switch a cheat on in a session, Wayfarer warns that cheats are experimental. Press **A** to accept. The first teleport of a session adds a second notice: going somewhere you have not been yet can trigger cutscenes or events, so prefer places you have visited.

While the menu is open the game is paused and doesn't see your inputs (the music keeps playing). **Free Camera**, **Return to Position**, **Time of Day**, **Switch Age** and teleporting close the menu; press **R3** to bring it back. R3 does nothing during scripted scenes and some minigames.

> [!TIP]
> Cheats can crash the game or damage a save. Play with a **copy of your save**. To back one up, close the game, open its save data location from Lichii and copy that folder.

## Status

Wayfarer 1.0 was the first public release; 1.1 adds saved favorites, a steadier Chicken Gravity, working song icons and a marker that shows whether a position is saved. 1.1.1 stops Wayfarer from blocking the emulator's built-in frame-rate patches (FPS Unlock, Dynamic FPS, High refresh fixes and others). 1.2 adds named arrival spots, pausing while the menu is open, No Fall Damage, Return to Last Location, the Movement tab, Noclip, Flight Speed, swim and climb speed, One Hit Kill and the damage multiplier.

- Tested by hand on **Lichii for Windows** with game version 1.1.1. It has not been tried on real hardware or in other emulators.
- God Mode, the infinite refills, Movement Speed, Flight, Free Camera and Teleport have had the most play-testing. **One Hit Kill**, **Damage Mult**, **Noclip**, **Flight Speed**, swimming and climbing speed and the position-only arrival spots are the newest and have had the least.
- Teleport favorites and the sort order are saved to `wayfarer/favorites.bin` on the emulator's SD card, so they survive a restart. If the emulator doesn't give the game an SD card, they last only until you close the game.
- Savestates: loading one gives Wayfarer no signal to reset, so a refill may need a moment to catch up.

Found a bug? Please open an [issue](../../issues) with what you were doing and the game's log if you have it.

## Building from source

You need **Python 3.9+** with `Pillow` and `NumPy`, and **[Zig](https://ziglang.org/download/)** as the compiler (it cross-compiles to the Switch's AArch64). No game files are needed.

```text
pip install pillow numpy
python tools/build.py --zig path/to/zig
```

The result is in `dist/exefs/`: `subsdk8` and the `.ips` patch. Put them in a `Wayfarer/exefs/` folder as described above.

You can also try the menu without the game. `tools/mockbuild.py` compiles the real menu code to WebAssembly and `tools/mockserver.py` serves it as a page you can play with the keyboard, so you can change the layout and watch it live:

```text
python tools/mockbuild.py --zig path/to/zig
python tools/mockserver.py
```

### How it works

The module is a single C file compiled freestanding for AArch64 and wrapped as an NSO. A small IPS patch installs hooks in the game's `main` for the controller and for the graphics present call; the menu is painted in software into a buffer and drawn over the frame. Because the module has no relocations, all text lives in NUL-separated string blobs, and the art is embedded as raw bytes.

| Path | What is in it |
| --- | --- |
| `src/wayfarer.c` | Entry point, hooks, menu state and input |
| `src/ui.h` | All the drawing: panel, toggles, steppers, text |
| `src/cheats*.h` | The cheats (health, refills, flight, camera, speed, combat, teleport) |
| `src/items.h`, `src/destinations.h`, `src/spots.h` | Generated item, teleport and arrival-spot tables |
| `third_party/` | Licenses of reused data |
| `art/` | The finished icons, frame and logo that get embedded |
| `fonts/` | Cormorant Garamond (SIL OFL) |
| `tools/` | Build, art packing, generators and the browser mockup |
| `docs/` | Research notes: addresses and how each cheat works |

## Credits and license

Wayfarer is free software under the **GNU GPL v3**; see [LICENSE](LICENSE).

- Made by **melianluthien**.
- Most of the code was written with AI assistance, using [Claude Code](https://claude.com/claude-code) (Anthropic).
- **conongnang** fixed the clash with the emulator's built-in frame-rate patches.
- The cheat logic and offsets draw on **Hookshot** (GPL-3.0), and the hook layout was worked out from **Hyrule Cheat Menu** by fxbii.dev. See [docs/RESEARCH.md](docs/RESEARCH.md).
- The named arrival spots come from the destination list of **Fast Travel** by Clay Mullis, MIT license ([third_party/Fast-Travel-LICENSE.txt](third_party/Fast-Travel-LICENSE.txt)).
- The addresses behind pausing, No Fall Damage, swimming, climbing and combat damage were found with the help of research in **Hyrule Cheat Menu** by fxbii.dev; the code here is Wayfarer's own.
- Menu art: the carved frame, icons and logo were generated for this project with [Gemini](https://gemini.google.com) (Google), using in-game screenshots as a style reference.
- Font: [Cormorant](https://github.com/CatharsisFonts/Cormorant) by Christian Thalmann, SIL Open Font License.

*The Legend of Zelda: Ocarina of Time* is a trademark and copyright of Nintendo. This is an unofficial fan project; it is not affiliated with or endorsed by Nintendo, and it contains no game code or assets.
