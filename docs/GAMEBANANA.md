# GameBanana submission draft (Wayfarer 1.2.0)

Rules read on 2026-12-04: [AI Generated Content Policy](https://gamebanana.com/wikis/2175).
Game page: The Legend of Zelda: Ocarina of Time (Switch 2), ID 26242.

## Before submitting

- The AI policy removes mods made without meaningful human creative contribution. Another mod for this game
  (739804) was trashed under rule R.34 with the note "Directing the AI model isn't doing the work yourself".
  Wayfarer's code and art are mostly AI-made, so ask the moderators first (message below).
- Take in-game screenshots with the menu open. `docs/img/` shows the menu alone, without the game.

## Question for the moderators

> Hi. Before I submit a code mod for Ocarina of Time (Switch 2), I'd like to check it against the AI policy.
> It is an in-game cheat menu. Claude wrote most of the code and Gemini drew the menu art; I decided what it
> does and how it looks, and tested it in game. It is open source: https://github.com/MelianLuthien/Wayfarer
> Would this be accepted if the AI use is fully disclosed?

## Form fields

| Field | Value |
| --- | --- |
| Section | Mods |
| Name | Wayfarer - In-Game Cheat Menu |
| Category | UI (where the other cheat menu found, 747391, is listed) |
| Version | 1.2.0 |
| Short description | A carved-wood cheat menu that opens inside the game with R3: cheats, items, movement and teleport. |
| File | `Wayfarer-v1.2.0.zip` from https://github.com/MelianLuthien/Wayfarer/releases/tag/v1.2.0 |
| Source | https://github.com/MelianLuthien/Wayfarer |
| License | GPL-3.0 (state it in the description if the form has no matching option) |
| Game version tag (Technical tab) | 1.1.1 |

## Description

Press **R3** while you play and a carved-wood pause menu opens over the game. Wayfarer is a standalone ExeFS
mod: it needs no separate trainer and never goes online.

**Features**

- **Player:** God Mode, infinite magic, rupees and ammo, One Hit Kill, 1x to 8x damage, Switch Age.
- **Movement:** Chicken Gravity, No Fall Damage, Flight, Noclip, movement speed, jump height, flight speed.
- **Items:** give or take items, equipment, songs and medallions, set amounts, choose bottle contents.
- **World:** save and return to a position, time of day, free camera.
- **Teleport:** thirty-two places with named arrival spots, favorites, and a return to your last location.

**Requirements:** title ID 0400486024DEC000, game version 1.1.1, build ID
E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348. An emulator may list the update as 2.0.0; the build ID is what
has to match. Tested in Lichii for Windows only. Not tried on a console or in other emulators.

**Install**

1. Close the game. In Lichii, right-click it and choose Open Mod Data Location.
2. Copy the `Wayfarer` folder from the zip there. Its `exefs` folder holds `subsdk8` and an `.ips` file.
3. Start the game, load a save and press R3.

**Warnings:** play with a copy of your save; cheats can crash the game or damage it. Wayfarer uses the
`subsdk8` slot, so don't run it with another mod that uses it. Noclip, One Hit Kill, the damage multiplier,
flight speed, swim and climb speed and the position-only arrival spots have had the least testing.

Source and full documentation: https://github.com/MelianLuthien/Wayfarer (GPL-3.0).

## AI Usage module (check each against what you actually did)

| Area | Level to declare |
| --- | --- |
| Code / Logic | AI did the majority (Claude Code) |
| Art / Visuals | AI did the majority (Gemini; cut and packed by scripts) |
| Audio | N/A |
| Concept / Planning / Design | Shared between you and AI; choose the closest level |
| Submission elements | AI drafted this text; lower it only if you rewrite it |

Software links: https://claude.com/claude-code and https://gemini.google.com

## Credits

| Name | Role |
| --- | --- |
| melianluthien | Author: direction, design decisions, in-game testing |
| Claude (Anthropic) | AI software: code |
| Gemini (Google) | AI software: menu art |
| conongnang | Fix for the clash with Lichii's built-in patches |
| Hookshot contributors | Cheat logic and offsets (GPL-3.0) |
| fxbii.dev | Hyrule Cheat Menu: research on hooks and addresses |
| Clay Mullis | Fast Travel destination list (MIT) |
| Christian Thalmann | Cormorant font (SIL OFL) |
| Nintendo | The game; in-game screenshots were the art's style reference |
