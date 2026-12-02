"""Generate src/spots.h, the named arrival points shown inside each Teleport place.

usage: python tools/genspots.py "<path to destinations.inc>"

The input is the destination registry of Fast Travel v1.0.0 by Clay Mullis (MIT, see
third_party/Fast-Travel-LICENSE.txt). An entry has either a start-position name or plain coordinates;
the grouping into Wayfarer's places is our own and follows src/destinations.h.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Lake Hylia shares its map with Hyrule Field; these start positions belong to the lake.
LAKE = {"LakeHylia_FromGerudoValley", "ZoraLakeHylia_FromZoraDomain", "MiniGame_Fishing_PlayerStart",
        "WaterSerenade", "OutsideOfWaterTemple"}
# Left out: arriving there walks Link straight back out of the map, or into guards.
SKIP = {"GerudoValley_FromLakeHylia", "GerudoFortress_FromGerudoTrainingGround"}
# Left out: lands within a few steps of the lake path in the field (child).
SKIP |= {"DoorOfTime_MeetImpa_EndPos"}
# Our names for registry entries that are named after something else.
RENAME = {"Market square": "Potion shop"}
# Lon Lon Ranch is part of the Hyrule Field map but gets its own place; these are its spots and our names
# for them. The cucco game's start position is a minigame restart too, so it is reached by coordinates.
RANCH = {"FindCuccoStartPos": "House", "StartPos_Get_Epona_Race": "Epona race start",
         "Lon Lon Ranch: house": "House", "Lon Lon Ranch: pasture": "Pasture"}
BY_POSITION = {"FindCuccoStartPos"}
# Start positions with an arrival of their own (waking up, rewards, warp songs, dream return, temple warps,
# and two that never finished with ours). Forcing our boot event over it left a black screen, so these are
# reached the way the reference menu does: a plain event, then the map and start position written to the game data.
SCRIPTED = re.compile(r"StartPos_|Warp|LinkBed|ReturnFromDreamWorld|LightPrelude|ForestMinuet|FireBolero|"
                      r"WaterSerenade|SpiritRequiem|ClearJabuJabu|After_DekuWither|DoorOfTime_|RunningRace|Lear$|"
                      r"BombchuBowlingStartPos|HitTargetStartPos|MiniGame|DodongoCavernFront|HyruleField_FromLakeHylia|_before$|^4$|^Front$|FromMountainTrail")
# Registry coordinates that sit on the exit trigger itself (arriving there loads the next map at once):
# moved by this much on the third axis.
NUDGE = {"Castle door": 20.0}
# Boot event for a start position we had none for before.
DEFAULT_BOOT = "Dm_SY_BancChangeArrive"


# Shorter names for the menu: no "From the", no notes in brackets, and a few wordy ones.
SHORT = {"Blue warp arrival": "Blue warp", "Dream return spot": "Dream return", "Dream return": "Dream return",
         "Trail return spot": "Trail return", "Near the entrance": "Near entrance",
         "Bombchu bowling alley": "Bowling alley", "Treasure chest game": "Chest game",
         "Back of the graveyard": "Back", "Front of the graveyard": "Front", "Windmill tunnel end": "Windmill tunnel",
         "Statue's right hand": "Right hand", "Statue's left hand": "Left hand", "Before the boss room": "Before boss room",
         "Minuet of Forest warp": "Minuet warp", "Bolero of Fire warp": "Bolero warp",
         "Requiem of Spirit warp": "Requiem warp", "Deku Tree Sprout": "Deku Tree sprout",
         "Right hand door": "Right hand", "Left hand door": "Left hand", "Bottom of the Well": "Well", "Gerudo river": "Gerudo river"}
def short(label):
    if label == "From the Ice Cavern (lower)":
        return "From Ice Cavern, lower"
    out = re.sub(r"\s*\(([^)]*)\)", "", label).strip()
    # "From X" says where Link comes from, so it stays; only the "the" goes
    m = re.match(r"From (inside the |the )?(.*)$", out)
    if m:
        rest = m.group(2)
        rest = rest[:1].upper() + rest[1:]
        return "From " + ("inside the " if m.group(1) == "inside the " else "") + SHORT.get(rest, rest)
    out = out[:1].upper() + out[1:]
    return SHORT.get(out, out)

registry = open(sys.argv[1], encoding="utf-8").read()
areas = re.findall(r'\{"([^"]*)", "([^"]*)", (\d), \w+\}', registry)   # scene, name, age (0 child)
entries = re.findall(r'\{0x[0-9a-f]+u, (\d+), "([^"]*)", "([^"]*)", \{([^}]*)\}', registry)
# Spots the registry lacks, taken from positions saved in the game: (scene, label, "x, y, z").
EXTRA = [("HyruleCastle", "Zelda's garden", "4.972723f, 127.828308f, -254.788651f"),
         ("HyruleField_Child", "Lon Lon Ranch: pasture", "-89.548538f, 150.595718f, 249.922531f"),
         ("HyruleField_Adult", "Lon Lon Ranch: pasture", "-89.548538f, 150.595718f, 249.922531f")]
for scene_name, label, xyz in EXTRA:
    entries.append((str([a[0] for a in areas].index(scene_name)), label, "", xyz))

ours = open(os.path.join(ROOT, "src", "destinations.h"), encoding="utf-8").read()
names_part, dest_part = ours.split("tp_names[] =")[1].split("tp_dest[] =")
literal = r'^    "(.*)\\0";?$'
places = re.findall(literal, names_part, re.M)
v = re.findall(literal, dest_part, re.M)
assert len(v) == len(places) * 6, (len(v), len(places))
lake, field = places.index("Lake Hylia"), places.index("Hyrule Field")
ranch = places.index("Lon Lon Ranch")
known_boot = {(v[i], v[i + 1]): v[i + 2] for i in range(0, len(v), 3) if v[i]}

spots = []   # (place, age bit, scene, spawn, boot, label, position or None)
for area, label, spawn, xyz in entries:
    scene, _, age = areas[int(area)]
    if spawn in SKIP:
        continue
    ranch_name = RANCH.get(spawn) or RANCH.get(label)
    if spawn in BY_POSITION:
        spawn = ""
    position = None if spawn else tuple(float(v.strip().rstrip("f")) for v in xyz.split(","))
    if position and label in NUDGE:
        position = (position[0], position[1], position[2] + NUDGE[label])
    label = RENAME.get(label, label)
    age = int(age)
    owners = [p for p in range(len(places)) if v[p * 6 + 3 * age] == scene]
    if not owners:   # a dungeon our table lists with the same map for both ages
        owners = [p for p in range(len(places)) if scene in (v[p * 6], v[p * 6 + 3])]
    if set(owners) == {field, lake}:
        owners = [lake if spawn in LAKE or label.startswith("Lake Hylia") else field]
        label = label.replace("Lake Hylia: ", "").replace("Field: ", "")
        label = label[:1].upper() + label[1:]
    if ranch_name:
        owners, label = [ranch], ranch_name
    assert len(owners) == 1, (scene, spawn, owners)
    boot = known_boot.get((scene, spawn), DEFAULT_BOOT) if spawn else ""
    if SCRIPTED.search(spawn):
        boot = ""   # no boot event: a plain event, so the start position plays its own arrival
    spots.append((owners[0], age, scene, spawn, boot, short(label), position))

spots.sort(key=lambda s: (s[0], s[1]))   # stable: registry order inside a place


def blob(items):
    return "\n".join('    "%s\\0"' % s.replace('"', '\\"') for s in items)


coords = [i for i, s in enumerate(spots) if s[6]]
out = ["/* Generated by tools/genspots.py. Do not edit.",
       " * Start positions and their names from the destination registry of Fast Travel v1.0.0,",
       " * copyright 2026 Clay Mullis, MIT license (third_party/Fast-Travel-LICENSE.txt). */",
       "#define SPOT_COUNT %d" % len(spots),
       "/* Per spot: the place (index into tp_names) and the age it belongs to (0 child, 1 adult). */",
       "static const unsigned char spot_place[SPOT_COUNT] = {%s};" % ", ".join(str(s[0]) for s in spots),
       "static const unsigned char spot_age[SPOT_COUNT] = {%s};" % ", ".join(str(s[1]) for s in spots),
       "/* Per spot: map, start position, arrival event. */",
       "static const char spot_dest[] =", blob([x for s in spots for x in s[2:5]]) + ";",
       "static const char spot_names[] =", blob([s[5] for s in spots]) + ";",
       "/* A spot with no start position is reached by coordinates: spot_xyz is 1 + its row in spot_pos, else 0. */",
       "static const unsigned char spot_xyz[SPOT_COUNT] = {%s};" % ", ".join(
           str(1 + coords.index(i)) if i in coords else "0" for i in range(len(spots))),
       "static const float spot_pos[%d][3] = {" % len(coords),
       ",\n".join("    {%s}" %", ".join("%.6ff" % v for v in spots[i][6]) for i in coords),
       "};", ""]
open(os.path.join(ROOT, "src", "spots.h"), "w", encoding="utf-8", newline="\n").write("\n".join(out))
print("wrote src/spots.h:", len(spots), "spots in", len({s[0] for s in spots}), "places,", len(coords), "by coordinates")
