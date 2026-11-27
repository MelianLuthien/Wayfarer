# Wayfarer: research notes

Target: Ocarina of Time Remake 1.1.1, title `0400486024DEC000`, update v131072, main build ID
`E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348`, running on Lichii (Windows). Single player only.

## Goal

A standalone ExeFS mod (`subsdk8` + IPS) that opens a menu on **R3**:

- God Mode (keep current hearts full, never raise the maximum)
- Infinite Rupees, Items, Magic: **top up to the current capacity only**, never above it
  (30/30 bombs, not 99/30; wallet size, not 999)
- Teleport to key places (new)

## Addresses

Guest address = file offset in the decompressed `main` + `0x80020000` (the Hookshot recompiler's convention).
Use file offsets in the mod. Derived by matching Hookshot's function table against `main` prologues.

| What | main offset | Notes |
|---|---|---|
| Event manager slot | `0x4C7E090` | holder -> EventMgr; `+104` non-zero = event playing |
| GameDataMgr slot | `0x4C7E180` | holder -> GameDataMgr |
| GameData bool getter | `0x20D9C0` | `(mgr, out, hash)`; hash `0xEF2B60C2` Sequence_IsLoadingBanc, `0xCEA220D3` Sequence_IsChildhood |
| GameData string getter | `0xCB0EA0` | hash `0x1D6189DA` CurrentBanc, `0xEE27BF71` ReservedNextBanc |
| Make event arg | `0xD79F10` | `x0 = arg buffer` (0x1B20 bytes on stack) |
| Request event | `0xD7A820` | `x0 = EventMgr, x1 = arg` |
| Set starter link | `0x2BC440` | `x0 = arg+0x1950, x1 = actor, x2 = 0` |
| Release link | `0x20B6F0` | cleanup for arg+0x1950 and arg+0x1968 after storing vtable `0x4974B20` |
| Pouch count by name | `0x5963E0` | `x0 = *0x4E78E28 manager, x1 = &name, x2 = 0, x3 = 0` |
| Pouch add/remove | `0x28B4A70` | see Hookshot `oot_pouch_change` |
| Life CAS (God Mode) | `0x49DDF8` | patched by rc1 and by Hookshot's `nx2/oot_patches.py` |

## Teleport algorithm (from Hookshot `host/hos_main.c`, `oot_teleport`, GPL-3.0)

1. Refuse if a request was made in the last 8 s, an event is playing, or `Sequence_IsLoadingBanc` is true.
2. Read `Sequence_IsChildhood` and choose the child or adult map from the destination table.
3. Build an event request named `Dm_SY_BancChangeGo` with args `NextBanc`, `NextStartPos`, `BootEventName`
   (strings, pointers must stay valid) and `IsCheckAir` (bool, false), then set the starter actor and call request.
4. Release the two actor links.

31 destinations are in Hookshot `host/hos_main.c` lines 569-632.

## Mod structure (from rc1 `subsdk8` and its IPS)

- **IPS offsets are memory offsets + 0x100** (Atmosphere adds the NSO header). Every hook-site offset listed
  below and in the IPS files is an IPS offset; subtract 0x100 to index the flat `main` image. (The Hookshot
  function addresses in the table above are memory offsets already.) Verified: `cas w11,w12,[x13]` is at
  memory 0x49DCF8 (IPS 0x49DDF8).
- The IPS patches 17 sites in `main`. Each jumps to a trampoline in a code cave in the padding after `.text` (`GAPS` in `tools/mkips.py`; it was one block at memory
  `0x3C46280+`, then `0x3C46C00+`, each of which Lichii or Fritchii built-in patches also wrote) that loads a
  function pointer from a bridge table at `0x4E9F800+` (8-byte slots) and branches to it when non-null,
  otherwise runs the original instruction.
- Padding use (checked against Fritchii v6.5 source and the Lichii ranges from pull request 1): the first three
  gaps are clear of both. The last gap (`0x3C46C00-0x3C46DC0`) is clear of built-ins, but a community ultrawide
  mod and some cheats (`0x3C46CC0-0x3C46DB0`, written while the game runs) use it, so they can clash with
  Wayfarer. Avoiding that needs a much shorter camera trampoline. Recheck when either emulator is updated.
- rc1 module init (DT_INIT at text 0xE0): checks the title id with `svc 0x29`, finds `main` by walking
  `QueryMemory` downward for the RX region of size 0x3C47000 whose word at +4 is 0x3C4705C, checks the bridge
  table is empty, then fills slots. The module's `ret` at text 0 and MOD0 offset at text 4 are the NSO entry.
- Slot map of rc1, not Wayfarer's (see `tools/mkips.py` for the current one) (IPS site -> slot): npad readers 34695F8/3469624/3469650/346976C/3469798 -> 0x800/0x808/0x810/
  0x818/0x820 (each `bl`s one of five `nn::hid` pad-state functions at memory 0x3C427F0/810/820/800/830;
  signature `long fn(State *out, int count, const u32 *npad_id)`, buttons u64 at `out+8`, R3 = StickR = bit 5);
  render hook 346C0F0/346C1D4 -> 0x828; scene reset 32C1EB0/32D8600/32BBDE0 -> 0x830/0x838/0x840;
  per-frame actor update 49D9C0 -> 0x848 (finds Link by the name "Player"); damage 2F8E860 -> 0x850;
  movement speed 934A90/280FC44 -> 0x858/0x860, 27CD040/27D08E4 -> 0x868; life CAS 49DDF8 -> 0x870 (a data
  slot holding the life pointer, compared in the trampoline).
- rc1 `subsdk8`: text 0x3B7C+, a ~36 MB bss used as an overlay staging buffer, NVN function lookups
  (`nvnQueuePresentTexture`, `nvnWindowInitialize`, ...), menu state struct in bss, rows in a label table.
- rc1 hook sites (main offsets): `49D9C0, 49DDF8, 934A90, 27CD040, 27D08E4, 280FC44, 2F8E860, 32BBDE0,
  32C1EB0, 32D8600, 34695F8, 3469624, 3469650, 346976C, 3469798, 346C0F0, 346C1D4`.
  Their individual purposes still need to be decoded.

## Stage 1 result (verified in the emulator log)

The module loads, the IPS applies, the five npad hooks fire: `[wayfarer] R3 pressed` is logged.
Lessons: the NSO header's bss size counts from the unaligned end of data; MOD0 needs a runtime
module object offset pointing at reserved bss (rtld writes there). Lichii's log is
`%APPDATA%\fritchii\log\eden_log.txt` (previous run in `eden_log.txt.old.txt`); the module's
`svc 0x27` lines show up as `Debug.Emulated ... OutputDebugString`.

## Stage 2 notes (drawing)

- The game loads NVN through `main` 0x129E290 (IPS 0x129E390): `fn(x0, x1 = getProcAddress)` resolves NVN
  functions by name and stores them in a pointer table around `0x4C8D000 + 0xBE8...`. The call sites
  at IPS 346C0F0/346C1D4 are the hook point (bridge slot 0x828): rc1 lets the loader run, then
  swaps entries in that table for its own wrappers (present, memory pool, command buffer).
- Plan: wrap present; on a frame where the menu is open, draw the menu on the CPU (bitmap font,
  rectangles) into a staging buffer and copy it onto the swapchain texture with an NVN command
  buffer before presenting. Avoids needing compiled shaders.

## Tooling

- `tools/nso.py` loads an NSO (LZ4 handled), `tools/pe.py` parses Windows PE files.
- Zig 0.17.1 builds ARM64 (`zig cc -target aarch64-freestanding`).
- The update `main` in the raw dump is packed (`ZBIC`); use an unpacked `main` (Hookshot's `.hookshot_exefs`).

## Licence

Teleport logic derives from Hookshot (GPL-3.0). Wayfarer is therefore GPL-3.0.

## 1.2: pause, fall damage, arrival spots (untested until the user runs it)

Offsets are main memory offsets, checked by disassembly; the starting points came from research in Hyrule
Cheat Menu (fxbii.dev).

- Pause: `request_pause` `0xAFB980` and `release_pause` `0xAFBA70` take a manager and a pause hash. Entries are
  reference counted; request returns nonzero only for the first holder, release never goes below zero. Hash
  `0xB5B0A658` ("GameOverPause") stops actors, physics and timers, not the music. Link's update stops too, so
  work that must happen with the menu open runs from the controller hook (`paused_step`).
- Fall damage: queued by `0x4858D0`; its only airborne-to-ground call is `0x482A54` (IPS `0x482B54`, bridge slot
  `0x830`). The request has the amount at `+0` and the cause at `+0x14` (4 = fall); the actor is at `state+8`.
- Arrival spots: `tools/genspots.py` builds `src/spots.h` from the destination registry of Fast Travel (Clay
  Mullis, MIT). A spot with no known boot event uses `Dm_SY_BancChangeArrive`.
- Minigame restart positions must not be used as arrival spots: `BombchuBowlingStartPos` gave a black screen, the
  request was accepted (result 1) and every later one was refused (result 0) until the game was restarted. The
  other positions of that kind are left out for the same reason, without having been tried.

## 1.2 extras: movement, combat, positions (untested until the user runs it)

Main memory offsets checked by disassembly; starting points from research in Hyrule Cheat Menu (fxbii.dev).

- Swim: the `bl` at `0x280FB44` calls `0x3019C50` `(actor, history, mode, special, float target, float step)`.
  The hook scales `target` for Link. Bridge slot `0x850`.
- Climb: the `bl`s at `0x27CCF40` and `0x27D07E4` call `0x320B1E0` `(controller, request)`. The request has the
  owner's physics handle at `+0` (`*(*(*(*(link+0x270)+0x50)+0x20)+0x10)` for Link), a kind in {0, 1, 4} at `+0x18`
  and a translation vec3 at `+0x1C`. Slot `0x858`.
- Damage: `ldadd w8,w8,[x9]` at `0x4899FC` adds a hit to the target's queue (`x20` state, `x19` request, `w8`
  amount; `x16`/`x17` unused by the function). Request: `+0x14` cause (2 = contact hit), `+0x18`/`+0x1C` cap and
  flag, `+0x28` attacker handle, `+0x30` generation; handle `+0x40` actor, `+0x48` generation. State: `+8` target,
  `+0x18` queued. Only actors named `Enemy_*` are changed. Slot `0x860`.
- Padding is nearly full, so the damage trampoline only jumps into the module (the register saving lives there),
  and call sites with the same slot and target share one trampoline.
- Positions: request event `DefaultParentEvent`, then queue into game data the next scene (hash `0xEE27BF71`), an
  empty start position (`0x0B570AB2`), the position (`0x52046B85`) and a zero rotation (`0x1662143E`) with the
  text writer `0xD24E50` and vector writer `0xE856D0`.
- Flight: two data pointers are swapped at run time (no patch space needed). `main+0x4C35630` points to the state
  step `0x7290C0` `(states, x1, float out[3], context)`, whose context has the body handle at `+0x58`;
  `main+0x4C36840` points to the member-job runner `0x130180`, and after the member `0x3890A80` the body's velocity
  is set with `0x9D8440` (controller `*(body+8)`, vtable `0x4C34F10`). Collision stays with the game. With Noclip on,
  Flight writes the position instead. Fall damage is dropped until Link settles after a flight.
- Noclip is not a collision change: when the stick is pushed and Link made little progress, he is moved along the
  camera-relative stick direction.

## Stage 2 implementation (untested until the user runs it)

- Loader hook (slot 0x828) runs the game's NVN loader, resolves 31 NVN procs, checks that the game's four
  function slots (`main+0x4C8DDE8+{0,0x20,0xA8,0xB0}`, each a pointer to a slot) still hold the resolved procs,
  then swaps in wrappers for present, window-builder-set-textures, window-initialize and window-finalize.
- The pool, syncs and command buffers are created lazily the first time the menu draws.
- On a present with the menu open: copy the panel rectangle of the swapchain texture to a pool buffer, wait for
  the GPU, blend the panel on the CPU (bilinear-scaled Aileron font, CC0), copy back, then present.
- Input: the npad hooks feed button edges to the menu (R3 toggles, D-pad moves, A toggles, B closes) and zero
  buttons and sticks in the returned samples while the menu is open. The world is not paused yet.
- Formats handled: 37 and 56 (RGBA), 55 (BGRA). Anything else logs "unsupported" and draws nothing.

## Stage 3: how the cheats work (decoded from rc1, untested until run)

- Per-frame hook on the player actor update (IPS 0x49D9C0, slot 0x848). Link is recognised by walking
  owner+0x18 (vtable main+0x4B25E18) -> +0x270 -> +0x320 (back pointer, vtable main+0x4B4C460 at -0x1D50) and the
  name "Player" at (component-0x1D40)+0x58. Life word = [owner+0x1C10]+8, max = [owner+0x1C18]+8 (quarter hearts, <= 0x50).
- God Mode: refill life to max each frame, plus the life CAS trampoline (IPS 0x49DDF8, slot 0x870 = address of the life
  word) which never lets a write lower it.
- Everything else every ~30 frames, only when no event is playing and Sequence_IsLoadingBanc is false:
  rupees = game-data getter 0x17B3B0 / setter 0x9B39E0 with ctx = pouch manager + 0x3BC0, hashes wallet max 0x39E8A20D,
  rupees 0xCBCA2F4D; magic = 0xA676A0 (max) / 0xA67C30 (current), setter hash 0xC995BBB8;
  items = 0x5963E0 (count), 0x595CF0 (capacity of the current pouch), 0x110D570 (add) for Arrow, Bomb, DekuSeed,
  DekuNut, DekuStick, Bombchu (age-filtered; bow/bomb bag/slingshot ownership decides arrows/bombs/seeds).
- rc1 data tables use R_AARCH64_RELATIVE relocations (a real .rela.dyn); Wayfarer has none, so it avoids pointer tables.

## Stage 4: teleport (v261111.3, untested until the user runs it)

- `tools/gendest.py` turns Hookshot's destination table into `src/destinations.h` (two string blobs, no pointer
  tables: names, then six strings per place). Menu: Teleport row opens a scrolling list (Up/Down, Left/Right jump 7,
  A go, B back); A queues `g_tp_req`, closes the menu.
- The request is served on the game thread inside the player-actor hook (`do_teleport` in `cheats.h`), following
  Hookshot's `oot_teleport`: refuse within 8 s of the last one, while an event plays, or while a map loads; pick
  the child or adult map from `Sequence_IsChildhood` (hash 0xcea220d3, getter 0x20d9c0); build the
  `Dm_SY_BancChangeGo` event argument in a static 0x1b20-byte buffer (strings copied to static buffers, since the
  request does not copy them), set the starter actor (Link), request it, release the two actor links.
- Magic lesson: the HUD's magic is a component of Link's actor (`0x944e50(actor)`, vtable main+0x4b4dfc0, shown value
  at +0x1bbc, busy counter at +0x1b90, refill `0x2e80f80(component)`); the data-store pair (hashes 0x39e8a20d max,
  0xcbca2f4d current) alone does not move the meter. The pair read as "wallet" with `0xa676a0/0xa67c30` is rupees.
