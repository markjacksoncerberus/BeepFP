#!/usr/bin/env python3
"""
BeepFP Dev Testing Room & Firing Range Save Builder (`BeepFP_DevRoom`)

Generates a clean, flat, quiet, reproducible Kenshi save derived from `BeepFP_dev`
(NEVER modifying `BeepFP_dev`!) located on the billiard-table-flat Sinkuun desert
mesa (zone 37.6, Y = 1484.62, 0.000m elevation variance across the 95m shooting lane):
  - Player armed with Masterwork Ranger + Edge Type 3 Katana + Large Backpack
    pre-stocked with all 4 bolt types & medical/repair kits, plus testing stats.
  - 46 ground armory items laid out in a spacious U-shape flanking the firing lane
    (>= 1.1m spacing everywhere, zero overlap, 100% clear sightline to all 8 dummies):
      * Front Row 1 (2.2m ahead): All 7 Masterwork Crossbows
      * Front Row 2 (3.3m ahead): All 4 Bolt Packs (x2 each) + Large Backpack + Med/Repair Kits
      * Right Flank (-X, 3 racks): Katanas & Short Blades (6), Sabres (5), Hackers/Cleavers (5)
      * Left Flank  (+X, 3 racks): Heavy Weapons (3), Polearms (5), Blunt/Clubs (4)
  - 8 calibrated stationary multi-distance & mixed-race target dummies (Starving Bandits_0
    platoon) at 15m, 30m, 55m, and 85m in staggered unobstructed firing lanes:
      * Slender 0.78x Hivers, standard 1.00x Humans, tall broad 1.18x Shek,
        durable 1.20x Skeletons, and a towering 1.55x Heavy Boss dummy.

Usage:
    python3 tools/build_dev_room.py
"""

from __future__ import annotations

import copy
import math
import os
import shutil
import struct
import sys
from typing import Any, Dict, List, Tuple

# =============================================================================
# Paths & Verified Flat Dev Room Coordinates (Sinkuun Plateau, Zone 37.6)
# =============================================================================
STEAM_ROOT = os.environ.get("STEAM_ROOT", os.path.expanduser("~/.local/share/Steam"))
SAVES_ROOT = os.environ.get(
    "KENSHI_SAVES_DIR",
    os.path.join(
        STEAM_ROOT,
        "steamapps/compatdata/233860/pfx/drive_c/users/steamuser/AppData/Local/kenshi/save",
    ),
)
SRC_SAVE_DIR = os.path.join(SAVES_ROOT, "BeepFP_dev")
DST_SAVE_DIR = os.path.join(SAVES_ROOT, "BeepFP_DevRoom")
KENSHI_DATA = os.environ.get(
    "KENSHI_DATA",
    os.path.join(STEAM_ROOT, "steamapps/common/Kenshi/data"),
)

# Verified via fullmap.tif (16385x16385, Y = raw * 9800/65535), areasmap.tga, leveldata.level:
#   Sinkuun plateau: 0.000m variance over 75m x 30m firing lane, 0.060m over 100m x 100m,
#   nearest static structure = 350.3m away, nearest town = 896.6m away, dry Desert mild climate.
DEV_ZONE_X = 37
DEV_ZONE_Z = 6
DEV_BIOME_NAME = "Sinkuun"
DEV_BIOME_SID = "62834-rebirth.mod"

TERRAIN_Y = 1484.62
SPAWN_Y = 1485.00  # +0.38u (3.8cm) above dead-flat mesa so engine snaps cleanly to ground

ORIGIN_X = 25920.0
ORIGIN_Z = -118872.0

# Dummy platoon: reuse quick.save's existing Starving Bandits_0 slot (already hostile to player!)
DUMMY_PLATOON_NAME = "Starving Bandits_0"
DUMMY_FACTION_SID = "1305-gamedata.base"

# =============================================================================
# Verified FCS Item Definitions (gamedata.base / Newwworld / Dialogue / rebirth)
# =============================================================================
CROSSBOWS = [
    ("Toothpick",        "66534-Newwworld.mod", "66533-Newwworld.mod"),
    ("Junkbow",          "95724-Dialogue.mod",  "66533-Newwworld.mod"),
    ("Ranger",           "66169-Newwworld.mod", "66170-Newwworld.mod"),
    ("Oldworld Bow MkI", "65870-rebirth.mod",   "53644-rebirth.mod"),
    ("Oldworld Bow MkII","53643-rebirth.mod",   "53644-rebirth.mod"),
    ("Spring Bat",       "95764-rebirth.mod",   "95869-Newwworld.mod"),
    ("Eagle's Cross",    "66290-Newwworld.mod", "66291-Newwworld.mod"),
]

BOLT_PACKS = [
    ("Bolts [Toothpicks]", "96014-rebirth.mod",   "96015-rebirth.mod",   40.0),
    ("Bolts [Regulars]",   "95781-rebirth.mod",   "96003-Newwworld.mod", 30.0),
    ("Bolts [Heavies]",    "95872-Newwworld.mod", "95998-Newwworld.mod", 20.0),
    ("Bolts [Longs]",      "96000-Newwworld.mod", "95999-Newwworld.mod", 10.0),
]

EDGEWALKERS_COMP = "1070-gamedata.base"
EDGE_TYPE_3_MAT = "1069-gamedata.base"

# All 28 Edge Type 3 Melee Weapons organized by weapon class & sub-type
MELEE_KATANAS = [
    ("Katana",           "476-gamedata.base"),
    ("Nodachi",          "922-gamedata.base"),
    ("Guardless Katana", "923-gamedata.base"),
    ("Topper",           "474-gamedata.base"),
    ("Wakizashi",        "1020-gamedata.base"),
    ("Ninja Blade",      "924-gamedata.base"),
]

MELEE_SABRES = [
    ("Desert Sabre",     "52305-rebirth.mod"),
    ("Foreign Sabre",    "52304-rebirth.mod"),
    ("Holed Sabre",      "52287-rebirth.mod"),
    ("Ringed Sabre",     "903-gamedata.base"),
    ("Longsword",        "901-gamedata.base"),
]

MELEE_HACKERS = [
    ("Paladin's Cross",  "52299-rebirth.mod"),
    ("Combat Cleaver",   "52292-rebirth.mod"),
    ("Moon Cleaver",     "52300-rebirth.mod"),
    ("Long Cleaver",     "478-gamedata.base"),
    ("Short-Cleaver",    "65260-rebirth.mod"),
]

MELEE_HEAVY = [
    ("Falling Sun",      "52306-rebirth.mod"),
    ("Plank",            "902-gamedata.base"),
    ("Fragment Axe",     "477-gamedata.base"),
]

MELEE_POLEARMS = [
    ("Naginata",         "52308-rebirth.mod"),
    ("Naginata Katana",  "52309-rebirth.mod"),
    ("Polearm",          "52301-rebirth.mod"),
    ("Heavy Polearm",    "52307-rebirth.mod"),
    ("Staff",            "52302-rebirth.mod"),
]

MELEE_BLUNT = [
    ("Jitte",            "52303-rebirth.mod"),
    ("Heavy Jitte",      "52290-rebirth.mod"),
    ("Spiked Club",      "52297-rebirth.mod"),
    ("Iron Club",        "52295-rebirth.mod"),
]

EXPECTED_GROUND_ITEMS = (
    len(CROSSBOWS)
    + len(BOLT_PACKS) * 2
    + 3  # Large Backpack, Advanced First Aid Kit, Skeleton Repair Kit
    + len(MELEE_KATANAS)
    + len(MELEE_SABRES)
    + len(MELEE_HACKERS)
    + len(MELEE_HEAVY)
    + len(MELEE_POLEARMS)
    + len(MELEE_BLUNT)
)

LARGE_BACKPACK = ("Large Backpack", "1012-gamedata.base", "686-gamedata.base", 4, 1.0)
ADV_FIRST_AID  = ("Advanced First Aid Kit", "1359-gamedata.base", "5263-lanterns_otto.mod", 1, 1000.0)
SKEL_REPAIR    = ("Skeleton Repair Kit", "18020-gamedata.base", "5263-lanterns_otto.mod", 12, 500.0)

# Calibrated firing range dummies along +Z with >= 4.5 deg angular stagger so all 8 lanes are unobstructed
def _lane_pos(dist_m: float, angle_deg: float) -> Tuple[float, float, float]:
    dist_u = dist_m * 10.0
    rad = math.radians(angle_deg)
    return (
        round(ORIGIN_X + dist_u * math.sin(rad), 2),
        SPAWN_Y,
        round(ORIGIN_Z + dist_u * math.cos(rad), 2),
    )


# Verified official Kenshi race & head SIDs (from gamedata.base / rebirth.mod) + body morph presets:
#   - Hiver Worker / Prince: slender/short 0.78x hitbox
#   - Greenlander Human:     standard 1.00x hitbox
#   - Shek Warrior:          tall & broad 1.18x hitbox
#   - Skeleton:              durable 1.20x robotic frame (200 HP limbs)
#   - Heavy Boss (Shek):     towering 1.55x boss hitbox (200 HP limbs)
RACE_PRESETS: Dict[str, Dict[str, Any]] = {
    "hiver_worker": {
        "race_sid": "18960-gamedata.base",
        "head_sid": "18919-small_changes_otto.mod",
        "limb_hp": 75.0,
        "wear_pants": True,
        "morphs": {
            "Height": 78.0, "Frame": 80.0, "Shoulders": 80.0, "Chest": 78.0,
            "Arm bulk": 76.0, "Legs bulk": 78.0, "Leg length": 92.0,
            "Waist": 80.0, "Stomach": 80.0, "Head size": 92.0,
        },
    },
    "hiver_prince": {
        "race_sid": "5346-stick_people.mod",
        "head_sid": "5347-stick_people.mod",
        "limb_hp": 80.0,
        "wear_pants": True,
        "morphs": {
            "Height": 78.0, "Frame": 82.0, "Shoulders": 82.0, "Chest": 80.0,
            "Arm bulk": 78.0, "Legs bulk": 80.0, "Leg length": 94.0,
            "Waist": 82.0, "Stomach": 82.0, "Head size": 94.0,
        },
    },
    "human": {
        "race_sid": "17-gamedata.quack",
        "head_sid": "5341-chareditor.mod",
        "limb_hp": 100.0,
        "wear_pants": True,
        "morphs": {
            "Height": 100.0, "Frame": 100.0, "Shoulders": 100.0, "Chest": 100.0,
            "Arm bulk": 100.0, "Legs bulk": 100.0, "Leg length": 100.0,
            "Waist": 100.0, "Stomach": 100.0, "Head size": 100.0,
        },
    },
    "shek": {
        "race_sid": "5276-chareditor.mod",
        "head_sid": "5343-chareditor.mod",
        "limb_hp": 125.0,
        "wear_pants": True,
        "morphs": {
            "Height": 118.0, "Frame": 118.0, "Shoulders": 122.0, "Chest": 120.0,
            "Arm bulk": 122.0, "Legs bulk": 118.0, "Leg length": 106.0,
            "Waist": 112.0, "Stomach": 112.0, "Head size": 106.0,
        },
    },
    "skeleton": {
        "race_sid": "17946-stick_people.mod",
        "head_sid": "5347-stick_people.mod",
        "limb_hp": 200.0,
        "wear_pants": False,
        "morphs": {
            "Height": 120.0, "Frame": 116.0, "Shoulders": 118.0, "Chest": 116.0,
            "Arm bulk": 116.0, "Legs bulk": 116.0, "Leg length": 108.0,
            "Waist": 108.0, "Stomach": 108.0, "Head size": 104.0,
        },
    },
    "heavy_boss": {
        "race_sid": "5276-chareditor.mod",
        "head_sid": "5343-chareditor.mod",
        "limb_hp": 200.0,
        "wear_pants": True,
        "morphs": {
            "Height": 155.0, "Frame": 145.0, "Shoulders": 150.0, "Chest": 148.0,
            "Arm bulk": 150.0, "Legs bulk": 145.0, "Leg length": 115.0,
            "Waist": 135.0, "Stomach": 135.0, "Head size": 125.0,
        },
    },
}

# 8 staggered, unobstructed multi-distance & mixed-race lanes (15m, 30m, 55m, 85m).
# Angles span -16.0 deg .. +18.5 deg with >= 4.5 deg separation and 0.000m terrain variance!
# Names match DevRangeController::ParseNominalRangeMeters() ("Range Dummy <N>m (<Tag>)").
RANGE_DUMMIES = [
    # (name, dist_m, pos, is_leader, handle_serial, preset_key)
    ("Range Dummy 15m (Hiver)",    15.0, _lane_pos(15.0, -16.0), True,  1100001015, "hiver_worker"),
    ("Range Dummy 30m (Human)",    30.0, _lane_pos(30.0, -11.0), False, 1100001030, "human"),
    ("Range Dummy 55m (Hiver)",    55.0, _lane_pos(55.0,  -6.0), False, 1100001055, "hiver_prince"),
    ("Range Dummy 85m (Skel)",     85.0, _lane_pos(85.0,  -1.5), False, 1100001085, "skeleton"),
    ("Range Dummy 85m (Boss)",     85.0, _lane_pos(85.0,  +3.5), False, 1100001086, "heavy_boss"),
    ("Range Dummy 55m (Shek)",     55.0, _lane_pos(55.0,  +8.5), False, 1100001056, "shek"),
    ("Range Dummy 30m (Skel)",     30.0, _lane_pos(30.0, +13.5), False, 1100001031, "skeleton"),
    ("Range Dummy 15m (Human)",    15.0, _lane_pos(15.0, +18.5), False, 1100001016, "human"),
]


# =============================================================================
# Binary FCS Save Parser & Writer (filetype 15, byte-exact round-trip)
# =============================================================================
def _read_str(data: bytes, pos: int) -> Tuple[str, int]:
    n = struct.unpack_from("<i", data, pos)[0]
    pos += 4
    return data[pos : pos + n].decode("utf-8", errors="surrogateescape"), pos + n


def _write_str(buf: bytearray, s: str) -> None:
    b = s.encode("utf-8", errors="surrogateescape")
    buf.extend(struct.pack("<i", len(b)))
    buf.extend(b)


def parse_save_fcs(path: str) -> Tuple[int, List[Dict[str, Any]], bytes]:
    with open(path, "rb") as f:
        data = f.read()
    pos = 0
    ft = struct.unpack_from("<i", data, pos)[0]
    pos += 4
    if ft != 15:
        raise ValueError(f"{path}: expected save filetype 15, got {ft}")
    last_id = struct.unpack_from("<i", data, pos)[0]
    pos += 4
    num_rec = struct.unpack_from("<i", data, pos)[0]
    pos += 4

    records: List[Dict[str, Any]] = []
    for _ in range(num_rec):
        inst_flag, rec_type, rec_id = struct.unpack_from("<3i", data, pos)
        pos += 12
        name, pos = _read_str(data, pos)
        sid, pos = _read_str(data, pos)
        dtype = struct.unpack_from("<I", data, pos)[0]
        pos += 4

        def rkv(fmt: str, sz: int) -> List[Tuple[str, Any]]:
            nonlocal pos
            cnt = struct.unpack_from("<i", data, pos)[0]
            pos += 4
            out = []
            for _ in range(cnt):
                k, pos = _read_str(data, pos)
                v = struct.unpack_from(fmt, data, pos)
                pos += sz
                out.append((k, v[0] if len(v) == 1 else v))
            return out

        bools = rkv("<B", 1)
        floats = rkv("<f", 4)
        ints = rkv("<i", 4)
        vec3s = rkv("<3f", 12)
        quats = rkv("<4f", 16)

        n_str = struct.unpack_from("<i", data, pos)[0]
        pos += 4
        strs = []
        for _ in range(n_str):
            k, pos = _read_str(data, pos)
            v, pos = _read_str(data, pos)
            strs.append((k, v))

        n_fn = struct.unpack_from("<i", data, pos)[0]
        pos += 4
        fns = []
        for _ in range(n_fn):
            k, pos = _read_str(data, pos)
            v, pos = _read_str(data, pos)
            fns.append((k, v))

        n_extra = struct.unpack_from("<i", data, pos)[0]
        pos += 4
        extras = []
        for _ in range(n_extra):
            ename, pos = _read_str(data, pos)
            m = struct.unpack_from("<i", data, pos)[0]
            pos += 4
            refs = []
            for _ in range(m):
                rsid, pos = _read_str(data, pos)
                vals = struct.unpack_from("<3i", data, pos)
                pos += 12
                refs.append((rsid, vals))
            extras.append((ename, refs))

        n_inst = struct.unpack_from("<i", data, pos)[0]
        pos += 4
        insts = []
        for _ in range(n_inst):
            iid, pos = _read_str(data, pos)
            tgt, pos = _read_str(data, pos)
            ipos = struct.unpack_from("<3f", data, pos)
            pos += 12
            irot = struct.unpack_from("<4f", data, pos)
            pos += 16
            ns = struct.unpack_from("<i", data, pos)[0]
            pos += 4
            states = []
            for _ in range(ns):
                st, pos = _read_str(data, pos)
                states.append(st)
            insts.append((iid, tgt, ipos, irot, states))

        records.append({
            "inst_flag": inst_flag,
            "type": rec_type,
            "id": rec_id,
            "name": name,
            "sid": sid,
            "dtype": dtype,
            "bools": bools,
            "floats": floats,
            "ints": ints,
            "vec3s": vec3s,
            "quats": quats,
            "strs": strs,
            "fns": fns,
            "extras": extras,
            "insts": insts,
        })

    return last_id, records, data[pos:]


def write_save_fcs(path: str, last_id: int, records: List[Dict[str, Any]], tail: bytes = b"") -> None:
    buf = bytearray()
    buf.extend(struct.pack("<3i", 15, last_id, len(records)))
    for r in records:
        buf.extend(struct.pack("<3i", r["inst_flag"], r["type"], r["id"]))
        _write_str(buf, r["name"])
        _write_str(buf, r["sid"])
        buf.extend(struct.pack("<I", r["dtype"]))

        def wkv(items: List[Tuple[str, Any]], fmt: str) -> None:
            buf.extend(struct.pack("<i", len(items)))
            for k, v in items:
                _write_str(buf, k)
                if isinstance(v, tuple):
                    buf.extend(struct.pack(fmt, *v))
                else:
                    buf.extend(struct.pack(fmt, v))

        wkv(r["bools"], "<B")
        wkv(r["floats"], "<f")
        wkv(r["ints"], "<i")
        wkv(r["vec3s"], "<3f")
        wkv(r["quats"], "<4f")

        buf.extend(struct.pack("<i", len(r["strs"])))
        for k, v in r["strs"]:
            _write_str(buf, k)
            _write_str(buf, v)

        buf.extend(struct.pack("<i", len(r["fns"])))
        for k, v in r["fns"]:
            _write_str(buf, k)
            _write_str(buf, v)

        buf.extend(struct.pack("<i", len(r["extras"])))
        for ename, refs in r["extras"]:
            _write_str(buf, ename)
            buf.extend(struct.pack("<i", len(refs)))
            for rsid, vals in refs:
                _write_str(buf, rsid)
                buf.extend(struct.pack("<3i", *vals))

        buf.extend(struct.pack("<i", len(r["insts"])))
        for iid, tgt, ipos, irot, states in r["insts"]:
            _write_str(buf, iid)
            _write_str(buf, tgt)
            buf.extend(struct.pack("<3f", *ipos))
            buf.extend(struct.pack("<4f", *irot))
            buf.extend(struct.pack("<i", len(states)))
            for st in states:
                _write_str(buf, st)

    buf.extend(tail)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(buf)


def set_kv(kv_list: List[Tuple[str, Any]], key: str, value: Any) -> None:
    for i, (k, _) in enumerate(kv_list):
        if k == key:
            kv_list[i] = (key, value)
            return
    kv_list.append((key, value))


def get_kv(kv_list: List[Tuple[str, Any]], key: str, default: Any = None) -> Any:
    for k, v in kv_list:
        if k == key:
            return v
    return default


def make_empty_record(rec_type: int, rec_id: int, name: str, sid: str) -> Dict[str, Any]:
    return {
        "inst_flag": 0,
        "type": rec_type,
        "id": rec_id,
        "name": name,
        "sid": sid,
        "dtype": 0,
        "bools": [],
        "floats": [],
        "ints": [],
        "vec3s": [],
        "quats": [],
        "strs": [],
        "fns": [],
        "extras": [],
        "insts": [],
    }


def make_inventory_item_record(
    rec_id: int,
    base_sid: str,
    mat_sid: str,
    comp_sid: str,
    section: str,
    item_fn: int,
    inv_x: int = 0,
    inv_y: int = 0,
    level: int = 0,
    quality: float = 100.0,
    charges: float = 1.0,
    quantity: int = 1,
) -> Dict[str, Any]:
    r = make_empty_record(42, rec_id, "0", f"{rec_id}--INGAME")
    r["bools"] = [("death", 0), ("in inventory", 1)]
    r["floats"] = [("charges", float(charges)), ("quality", float(quality))]
    r["ints"] = [
        ("item function", int(item_fn)),
        ("inventory y", int(inv_y)),
        ("insideBuildingI", 0),
        ("level", int(level)),
        ("insideBuildingCS", 0),
        ("insideBuildingC", 0),
        ("insideBuildingS", 0),
        ("insideBuildingTYPE", 11),
        ("ownedbyCS", 0),
        ("ownedbyS", 0),
        ("quantity", int(quantity)),
        ("ownedbyI", 0),
        ("ownedbyC", 0),
        ("inventory x", int(inv_x)),
        ("ownedbyTYPE", 11),
    ]
    r["strs"] = [
        ("uniform", ""),
        ("color sid", ""),
        ("material sid", mat_sid),
        ("company sid", comp_sid),
        ("section", section),
        ("base data sid", base_sid),
    ]
    return r


def make_ground_item_record(
    rec_id: int,
    zone_tag: str,
    base_sid: str,
    mat_sid: str,
    comp_sid: str,
    item_fn: int,
    level: int = 0,
    quality: float = 100.0,
    charges: float = 1.0,
    quantity: int = 1,
) -> Dict[str, Any]:
    r = make_empty_record(4, rec_id, "0", f"{rec_id}-{zone_tag}-INGAME")
    r["bools"] = [("bare weapon", 1), ("death", 0), ("in inventory", 0)]
    r["floats"] = [("charges", float(charges)), ("quality", float(quality))]
    r["ints"] = [
        ("item function", int(item_fn)),
        ("inventory y", 0),
        ("insideBuildingI", 0),
        ("level", int(level)),
        ("insideBuildingCS", 0),
        ("insideBuildingC", 0),
        ("insideBuildingS", 0),
        ("insideBuildingTYPE", 11),
        ("ownedbyCS", 0),
        ("ownedbyS", 0),
        ("quantity", int(quantity)),
        ("ownedbyI", 0),
        ("ownedbyC", 0),
        ("inventory x", 0),
        ("ownedbyTYPE", 11),
    ]
    r["strs"] = [
        ("color sid", ""),
        ("material sid", mat_sid),
        ("company sid", comp_sid),
        ("section", ""),
        ("base data sid", base_sid),
    ]
    return r


# =============================================================================
# Step 1: Build quick.save (relocate player + activate Starving Bandits_0 + register zone 37.6)
# =============================================================================
def build_quick_save(src_path: str, dst_path: str) -> Tuple[int, int]:
    last_id, records, tail = parse_save_fcs(src_path)

    dummy_handle_c = 37
    dummy_handle_cs = -429366784

    for r in records:
        if r["type"] == 56:
            # Game world state & camera
            # Camera sits at player +10.5u height, rotated to face +Z (downrange) pitched down slightly
            set_kv(r["vec3s"], "pos", (ORIGIN_X, SPAWN_Y + 10.5, ORIGIN_Z))
            set_kv(r["quats"], "rot", (0.0, 0.0, 0.9659258, -0.2588191))
            set_kv(r["strs"], "area", DEV_BIOME_NAME)
            set_kv(r["strs"], "biome_text_groud", DEV_BIOME_SID)
            set_kv(r["ints"], "time day", 1)
            set_kv(r["ints"], "time hour", 10)
            set_kv(r["ints"], "time minute", 30)
            set_kv(r["floats"], "sky clouds density", 0.08)

            # Register zone (37, 6) in zones extra list if not present
            for i, (ename, refs) in enumerate(r["extras"]):
                if ename == "zones":
                    has_dev_zone = any(
                        vals[0] == DEV_ZONE_X and vals[1] == DEV_ZONE_Z
                        for _, vals in refs
                    )
                    if not has_dev_zone:
                        refs.append((str(len(refs)), (DEV_ZONE_X, DEV_ZONE_Z, 1)))
                    r["extras"][i] = (ename, refs)

        elif r["type"] == 34 and r["name"] == "Nameless_0":
            set_kv(r["vec3s"], "position", (ORIGIN_X, SPAWN_Y, ORIGIN_Z))
            set_kv(r["ints"], "currenttownTYPE", 11)
            set_kv(r["ints"], "currenttownC", 0)
            set_kv(r["ints"], "currenttownCS", 0)
            set_kv(r["ints"], "currenttownI", 0)
            set_kv(r["ints"], "currenttownS", 0)
            set_kv(r["strs"], "map area name", DEV_BIOME_NAME)
            set_kv(r["strs"], "map area sid", DEV_BIOME_SID)

        elif r["type"] == 34 and r["name"] == DUMMY_PLATOON_NAME:
            dummy_handle_c = get_kv(r["ints"], "handleC", 37)
            dummy_handle_cs = get_kv(r["ints"], "handleCS", -429366784)
            set_kv(r["bools"], "never been activated", 0)
            set_kv(r["bools"], "persistent", 1)
            set_kv(r["bools"], "dead", 0)
            set_kv(r["bools"], "imprisoned", 0)
            set_kv(r["bools"], "runningAwayMode", 0)
            set_kv(r["bools"], "intact", 1)
            set_kv(r["ints"], "char count", len(RANGE_DUMMIES))
            set_kv(r["ints"], "currenttownTYPE", 11)
            set_kv(r["ints"], "currenttownC", 0)
            set_kv(r["ints"], "currenttownCS", 0)
            set_kv(r["ints"], "currenttownI", 0)
            set_kv(r["ints"], "currenttownS", 0)
            set_kv(r["ints"], "hometownTYPE", 11)
            set_kv(r["ints"], "hometownC", 0)
            set_kv(r["ints"], "hometownCS", 0)
            set_kv(r["ints"], "hometownI", 0)
            set_kv(r["ints"], "hometownS", 0)
            set_kv(r["vec3s"], "position", (ORIGIN_X, SPAWN_Y, ORIGIN_Z + 300.0))
            set_kv(r["strs"], "basetown", "")
            set_kv(r["strs"], "currentPackage", "")
            set_kv(r["strs"], "map area name", DEV_BIOME_NAME)
            set_kv(r["strs"], "map area sid", DEV_BIOME_SID)

    write_save_fcs(dst_path, last_id, records, tail)
    return dummy_handle_c, dummy_handle_cs


# =============================================================================
# Step 2: Build platoon/Nameless_0.platoon (Player character + full testing loadout)
# =============================================================================
def build_player_platoon(src_path: str, dst_path: str) -> None:
    last_id, records, tail = parse_save_fcs(src_path)

    # Keep non-item records (types 30, 36, 67, 57, 25, 66, 41) and rebuild items cleanly!
    kept_records = [r for r in records if r["type"] != 42]
    # Preserve original pants (id=8 in BeepFP_dev) if present
    orig_pants = next(
        (r for r in records if r["type"] == 42 and get_kv(r["strs"], "section") == "legs"),
        None,
    )

    next_id = max(r["id"] for r in kept_records) + 1
    inv_rec = next(r for r in kept_records if r["type"] == 41)
    inv_rec["insts"] = []
    item_records: List[Dict[str, Any]] = []

    def add_inv_item(rec: Dict[str, Any]) -> None:
        idx = str(len(inv_rec["insts"]) + 1)
        inv_rec["insts"].append((idx, rec["sid"], (0.0, 0.0, 0.0), (1.0, 0.0, 0.0, 0.0), []))
        item_records.append(rec)

    # 1. Equip Large Backpack FIRST so backpack_content attaches cleanly!
    bp_rec = make_inventory_item_record(
        next_id, LARGE_BACKPACK[1], LARGE_BACKPACK[2], "", "backpack_attach",
        LARGE_BACKPACK[3], 0, 0, level=0, quality=100.0, charges=1.0,
    )
    next_id += 1
    add_inv_item(bp_rec)

    # 2. Equip Masterwork Ranger in 'back' slot & Edge Type 3 Katana in 'hip' slot
    add_inv_item(make_inventory_item_record(
        next_id, "66169-Newwworld.mod", "66170-Newwworld.mod", "", "back",
        0, 0, 0, level=95, quality=100.0, charges=1.0,
    ))
    next_id += 1

    add_inv_item(make_inventory_item_record(
        next_id, "476-gamedata.base", EDGE_TYPE_3_MAT, EDGEWALKERS_COMP, "hip",
        5, 0, 0, level=80, quality=100.0, charges=1.0,
    ))
    next_id += 1

    # 3. Keep pants in 'legs'
    if orig_pants is not None:
        p = copy.deepcopy(orig_pants)
        p["id"] = next_id
        p["sid"] = f"{next_id}--INGAME"
        next_id += 1
        add_inv_item(p)

    # 4. Main inventory (6x10): 2 stacks of Regular Bolts ready for immediate Ranger reloads
    for row in range(2):
        add_inv_item(make_inventory_item_record(
            next_id, "95781-rebirth.mod", "96003-Newwworld.mod", "", "main",
            16, inv_x=0, inv_y=row, level=0, quality=100.0, charges=30.0,
        ))
        next_id += 1

    # 5. Backpack content (12x20): All 4 bolt types + Advanced First Aid + Skeleton Repair Kit
    # Row y=0: 3x Toothpicks (w=3, h=1)
    for col in (0, 3, 6):
        add_inv_item(make_inventory_item_record(
            next_id, "96014-rebirth.mod", "96015-rebirth.mod", "", "backpack_content",
            16, inv_x=col, inv_y=0, level=0, quality=100.0, charges=40.0,
        ))
        next_id += 1
    # Row y=1: 3x Regulars (w=4, h=1)
    for col in (0, 4, 8):
        add_inv_item(make_inventory_item_record(
            next_id, "95781-rebirth.mod", "96003-Newwworld.mod", "", "backpack_content",
            16, inv_x=col, inv_y=1, level=0, quality=100.0, charges=30.0,
        ))
        next_id += 1
    # Row y=2..3: 3x Heavies (w=3, h=2)
    for col in (0, 3, 6):
        add_inv_item(make_inventory_item_record(
            next_id, "95872-Newwworld.mod", "95998-Newwworld.mod", "", "backpack_content",
            16, inv_x=col, inv_y=2, level=0, quality=100.0, charges=20.0,
        ))
        next_id += 1
    # Rows y=4, y=5: 4x Longs (w=5, h=1)
    for row in (4, 5):
        for col in (0, 5):
            add_inv_item(make_inventory_item_record(
                next_id, "96000-Newwworld.mod", "95999-Newwworld.mod", "", "backpack_content",
                16, inv_x=col, inv_y=row, level=0, quality=100.0, charges=10.0,
            ))
            next_id += 1
    # Row y=6..7: Advanced First Aid Kit (w=3, h=2) + Skeleton Repair Kit (w=3, h=2)
    add_inv_item(make_inventory_item_record(
        next_id, ADV_FIRST_AID[1], ADV_FIRST_AID[2], "", "backpack_content",
        ADV_FIRST_AID[3], inv_x=0, inv_y=6, level=0, quality=100.0, charges=ADV_FIRST_AID[4],
    ))
    next_id += 1
    add_inv_item(make_inventory_item_record(
        next_id, SKEL_REPAIR[1], SKEL_REPAIR[2], "", "backpack_content",
        SKEL_REPAIR[3], inv_x=3, inv_y=6, level=0, quality=100.0, charges=SKEL_REPAIR[4],
    ))
    next_id += 1

    # Update player position, facing (+Z downrange), stats, and full health
    for r in kept_records:
        if r["type"] == 30:
            new_insts = []
            for iid, tgt, _ipos, _irot, states in r["insts"]:
                # Facing +Z: identity quaternion (1, 0, 0, 0)
                new_insts.append((iid, tgt, (ORIGIN_X, SPAWN_Y, ORIGIN_Z), (1.0, 0.0, 0.0, 0.0), states))
            r["insts"] = new_insts
        elif r["type"] == 36:
            set_kv(r["ints"], "isindoorsTYPE", 11)
            set_kv(r["ints"], "isindoorsC", 0)
            set_kv(r["ints"], "isindoorsCS", 0)
            set_kv(r["ints"], "isindoorsI", 0)
            set_kv(r["ints"], "isindoorsS", 0)
            set_kv(r["bools"], "ranged mode", 1)
            set_kv(r["bools"], "passive mode", 0)
        elif r["type"] == 57:
            for k in ("coma", "dead", "unconcious", "incapacitated"):
                set_kv(r["bools"], k, 0)
            set_kv(r["floats"], "blood", 100.0)
            set_kv(r["floats"], "bleeding", 0.0)
            set_kv(r["floats"], "hung", 3.0)
            set_kv(r["floats"], "KO", 0.0)
            for idx in range(7):
                set_kv(r["floats"], f"flesh{idx}", 200.0)
                set_kv(r["floats"], f"stun{idx}", 0.0)
                set_kv(r["floats"], f"wear{idx}", 0.0)
                set_kv(r["floats"], f"bandage{idx}", 0.0)
        elif r["type"] == 25:
            # Boost dev tester stats so heavy weapons & crossbows handle crisply
            dev_stats = {
                "strength": 75.0, "dexterity": 65.0, "toughness2": 65.0,
                "athletics": 65.0, "bow": 65.0, "perception": 65.0,
                "ff": 80.0, "attack": 55.0, "defence": 55.0,
                "katana": 55.0, "sabres": 55.0, "heavy weapons": 55.0,
                "hackers": 55.0, "poles": 55.0, "blunt": 55.0,
                "unarmed": 50.0, "dodge": 50.0, "medic": 60.0, "robotics": 60.0,
            }
            for sk, val in dev_stats.items():
                set_kv(r["floats"], sk, val)

    all_records = kept_records + item_records
    new_last_id = max(r["id"] for r in all_records)
    write_save_fcs(dst_path, new_last_id, all_records, tail)


# =============================================================================
# Step 3: Build platoon/Starving Bandits_0.platoon (8 Multi-Distance Mixed-Race Range Dummies)
# =============================================================================
def build_dummy_platoon(
    template_platoon_path: str,
    dst_path: str,
    handle_c: int,
    handle_cs: int,
) -> None:
    # Clone exact engine-generated NPC state schemas from Vagrants_0.platoon!
    _, tpl_recs, _ = parse_save_fcs(template_platoon_path)
    by_sid = {r["sid"]: r for r in tpl_recs}
    tpl_list = next(r for r in tpl_recs if r["type"] == 30)
    # Use the second character entry as schema template (types 36, 67, 41, 57, 25, 66)
    _, tpl_char_base, _, _, tpl_state_sids = tpl_list["insts"][1]
    tpl_by_type = {by_sid[s]["type"]: by_sid[s] for s in tpl_state_sids}

    platoon_list = make_empty_record(30, 1, "0", "1--INGAME")
    platoon_list["ints"] = [("char count", len(RANGE_DUMMIES))]

    out_records: List[Dict[str, Any]] = []
    next_id = 2

    # Facing -Z (looking directly back at the player): 180 deg around +Y -> (w=0, x=0, y=1, z=0)
    FACE_PLAYER_QUAT = (0.0, 0.0, 1.0, 0.0)

    for idx, (dname, _dist_m, dpos, is_leader, h_serial, preset_key) in enumerate(RANGE_DUMMIES, start=1):
        preset = RACE_PRESETS[preset_key]
        inst_id = f"{next_id}--INGAME"
        next_id += 1

        # Appearance (type 66): real Kenshi race SID, race-matched head SID & body morph scales
        r_app = copy.deepcopy(tpl_by_type[66])
        r_app["id"] = next_id
        r_app["sid"] = f"{next_id}--INGAME"
        set_kv(r_app["bools"], "sex female", 0)
        set_kv(r_app["strs"], "head", preset["head_sid"])
        set_kv(r_app["strs"], "hair style", "")
        set_kv(r_app["strs"], "beard", "")
        set_kv(r_app["strs"], "idle stance", "idle_stand_normal")
        r_app["extras"] = [("race", [(preset["race_sid"], (0, 0, 0))])]
        for mkey, mval in preset["morphs"].items():
            set_kv(r_app["floats"], mkey, float(mval))
        next_id += 1

        # Stats (type 25)
        r_stats = copy.deepcopy(tpl_by_type[25])
        r_stats["id"] = next_id
        r_stats["sid"] = f"{next_id}--INGAME"
        r_stats["name"] = dname
        dummy_stats = {
            "strength": 35.0, "dexterity": 35.0, "toughness2": 30.0,
            "attack": 35.0, "defence": 35.0, "katana": 35.0,
            "dodge": 15.0, "athletics": 25.0, "unarmed": 20.0,
        }
        for sk, val in dummy_stats.items():
            set_kv(r_stats["floats"], sk, val)
        next_id += 1

        # Medical (type 57) — 100% healthy with authentic race limb HP
        limb_hp = float(preset["limb_hp"])
        r_med = copy.deepcopy(tpl_by_type[57])
        r_med["id"] = next_id
        r_med["sid"] = f"{next_id}--INGAME"
        for k in ("coma", "dead", "unconcious", "incapacitated"):
            set_kv(r_med["bools"], k, 0)
        set_kv(r_med["floats"], "blood", 100.0)
        set_kv(r_med["floats"], "bleeding", 0.0)
        set_kv(r_med["floats"], "hung", 3.0)
        set_kv(r_med["floats"], "KO", 0.0)
        for p in range(7):
            set_kv(r_med["floats"], f"flesh{p}", limb_hp)
            set_kv(r_med["floats"], f"stun{p}", 0.0)
            set_kv(r_med["floats"], f"wear{p}", 0.0)
            set_kv(r_med["floats"], f"bandage{p}", 0.0)
        next_id += 1

        # Inventory container (type 41) + simple clothes (organic races) + Katana for sparring mode
        r_inv = make_empty_record(41, next_id, "0", f"{next_id}--INGAME")
        next_id += 1

        inv_items: List[Dict[str, Any]] = []
        if preset["wear_pants"]:
            # Pants (light cargo pants, clearly visible limbs & torso)
            r_pants = make_inventory_item_record(
                next_id, "18911-gamedata.base", "18910-gamedata.base", "", "legs",
                6, 0, 0, level=20, quality=100.0, charges=1.0,
            )
            next_id += 1
            inv_items.append(r_pants)

        # Katana in 'back' slot (Catun No.2, ready when user toggles Dummies Fight Back ON!)
        r_weap = make_inventory_item_record(
            next_id, "476-gamedata.base", "1061-gamedata.base", "1057-gamedata.base", "back",
            5, 0, 0, level=35, quality=100.0, charges=1.0,
        )
        next_id += 1
        inv_items.append(r_weap)

        r_inv["insts"] = [
            (str(i), it["sid"], (0.0, 0.0, 0.0), (1.0, 0.0, 0.0, 0.0), [])
            for i, it in enumerate(inv_items, start=1)
        ]

        # AI (type 67)
        r_ai = make_empty_record(67, next_id, "ai", f"{next_id}--INGAME")
        r_ai["bools"] = [("jobs", 0)]
        next_id += 1

        # Character core state (type 36)
        r_char = copy.deepcopy(tpl_by_type[36])
        r_char["id"] = next_id
        r_char["sid"] = f"{next_id}--INGAME"
        set_kv(r_char["strs"], "name", dname)
        set_kv(r_char["strs"], "owner faction ID", DUMMY_FACTION_SID)
        set_kv(r_char["strs"], "sheath", "")
        set_kv(r_char["bools"], "is leader", 1 if is_leader else 0)
        set_kv(r_char["bools"], "passive mode", 1)
        set_kv(r_char["bools"], "stealth", 0)
        set_kv(r_char["bools"], "carrying", 0)
        set_kv(r_char["bools"], "kidn", 0)
        set_kv(r_char["bools"], "escap", 0)
        set_kv(r_char["ints"], "handleTYPE", 1)
        set_kv(r_char["ints"], "handleC", handle_c)
        set_kv(r_char["ints"], "handleCS", handle_cs)
        set_kv(r_char["ints"], "handleI", idx)
        set_kv(r_char["ints"], "handleS", h_serial)
        set_kv(r_char["ints"], "isindoorsTYPE", 11)
        set_kv(r_char["ints"], "isindoorsC", 0)
        set_kv(r_char["ints"], "isindoorsCS", 0)
        set_kv(r_char["ints"], "isindoorsI", 0)
        set_kv(r_char["ints"], "isindoorsS", 0)
        set_kv(r_char["ints"], "in something", 0)
        set_kv(r_char["ints"], "in whatTYPE", 11)
        set_kv(r_char["ints"], "carryingTYPE", 11)
        set_kv(r_char["ints"], "slavestate", 0)
        next_id += 1

        # Link all 6 state records in the exact order Kenshi expects
        state_sids = [
            r_char["sid"], r_ai["sid"], r_inv["sid"],
            r_med["sid"], r_stats["sid"], r_app["sid"],
        ]
        platoon_list["insts"].append((inst_id, tpl_char_base, dpos, FACE_PLAYER_QUAT, state_sids))

        out_records.extend([r_char, r_ai, r_inv] + inv_items + [r_med, r_stats, r_app])

    out_records.append(platoon_list)
    last_id = max(r["id"] for r in out_records)
    write_save_fcs(dst_path, last_id, out_records, b"")


# =============================================================================
# Step 4: Build zone/zone.37.6.zone (46 Ground Armory Items in a U-Shape!)
# =============================================================================
def build_dev_zone(dst_path: str) -> List[Tuple[str, str, str, Tuple[float, float, float]]]:
    zone_tag = f"zone{DEV_ZONE_X}.{DEV_ZONE_Z}"

    # Collect ground armory specs:
    #   (section, label, base_sid, mat_sid, comp_sid, fn, lvl, qual, charges, pos)
    layout: List[Tuple[str, str, str, str, str, int, int, float, float, Tuple[float, float, float]]] = []

    # -------------------------------------------------------------------------
    # Front Ranged Bench (low-profile, immediately in front of spawn):
    # -------------------------------------------------------------------------
    # Row 1 (2.2m ahead, Z = ORIGIN_Z + 22u): All 7 Masterwork Crossbows (1.20m spacing)
    row1_z = ORIGIN_Z + 22.0
    for i, (nm, bsid, msid) in enumerate(CROSSBOWS):
        x = ORIGIN_X + (i - (len(CROSSBOWS) - 1) * 0.5) * 12.0
        layout.append((
            "Row 1: Crossbows", nm, bsid, msid, "", 0, 95, 100.0, 1.0,
            (round(x, 2), SPAWN_Y, row1_z),
        ))

    # Row 2 (3.3m ahead, Z = ORIGIN_Z + 33u): 2x each of the 4 Bolt Packs + 3 Supplies (1.10m spacing)
    row2_items = []
    for nm, bsid, msid, chg in BOLT_PACKS:
        row2_items.append((nm, bsid, msid, "", 16, 0, 100.0, chg))
        row2_items.append((nm + " #2", bsid, msid, "", 16, 0, 100.0, chg))
    row2_items.append((LARGE_BACKPACK[0], LARGE_BACKPACK[1], LARGE_BACKPACK[2], "", LARGE_BACKPACK[3], 0, 100.0, LARGE_BACKPACK[4]))
    row2_items.append((ADV_FIRST_AID[0],  ADV_FIRST_AID[1],  ADV_FIRST_AID[2],  "", ADV_FIRST_AID[3],  0, 100.0, ADV_FIRST_AID[4]))
    row2_items.append((SKEL_REPAIR[0],    SKEL_REPAIR[1],    SKEL_REPAIR[2],    "", SKEL_REPAIR[3],    0, 100.0, SKEL_REPAIR[4]))

    row2_z = ORIGIN_Z + 33.0
    for i, (nm, bsid, msid, csid, fn, lvl, qual, chg) in enumerate(row2_items):
        x = ORIGIN_X + (i - (len(row2_items) - 1) * 0.5) * 11.0
        layout.append((
            "Row 2: Bolts & Supplies", nm, bsid, msid, csid, fn, lvl, qual, chg,
            (round(x, 2), SPAWN_Y, row2_z),
        ))

    # -------------------------------------------------------------------------
    # Flanking Melee Armory Wings (100% clear central firing corridor dx in [-7.0m, +7.0m]!):
    #   In Kenshi (+Z forward, +Y up): -X is player's RIGHT flank, +X is player's LEFT flank.
    #   All melee racks run neatly along +Z (0.0m..6.0m) with 1.2m-1.3m item spacing and 1.3m aisles.
    # -------------------------------------------------------------------------
    def add_melee_rack(
        section: str,
        weapons: List[Tuple[str, str]],
        dx_m: float,
        z_start_m: float,
        z_step_m: float,
    ) -> None:
        x = round(ORIGIN_X + dx_m * 10.0, 2)
        for i, (nm, bsid) in enumerate(weapons):
            z = round(ORIGIN_Z + (z_start_m + i * z_step_m) * 10.0, 2)
            layout.append((
                section, nm, bsid, EDGE_TYPE_3_MAT, EDGEWALKERS_COMP, 5, 80, 100.0, 1.0,
                (x, SPAWN_Y, z),
            ))

    # Right Wing (-X flank): Blades & Cleavers (16 Edge Type 3)
    add_melee_rack("Row 3 (Right Rack 1): Katanas & Short Blades", MELEE_KATANAS, -7.2, 0.0, 1.2)
    add_melee_rack("Row 4a (Right Rack 2): Sabres",               MELEE_SABRES,  -8.5, 0.6, 1.2)
    add_melee_rack("Row 4b (Right Rack 3): Hackers & Cleavers",   MELEE_HACKERS, -9.8, 0.6, 1.2)

    # Left Wing (+X flank): Heavy, Polearms & Blunt (12 Edge Type 3)
    add_melee_rack("Row 5a (Left Rack 1): Heavy Weapons",         MELEE_HEAVY,   +7.2, 1.2, 1.3)
    add_melee_rack("Row 5b (Left Rack 2): Polearms",              MELEE_POLEARMS,+8.5, 0.6, 1.2)
    add_melee_rack("Row 5c (Left Rack 3): Blunt & Clubs",         MELEE_BLUNT,   +9.8, 1.2, 1.2)

    bldg_list = make_empty_record(30, 1, "0", "0-buildinglist")
    item_list = make_empty_record(30, 2, "0", "1-itemlist")

    records: List[Dict[str, Any]] = []
    manifest: List[Tuple[str, str, str, Tuple[float, float, float]]] = []
    next_id = 10

    for idx, (sec, nm, bsid, msid, csid, fn, lvl, qual, chg, pos) in enumerate(layout, start=1):
        rec = make_ground_item_record(
            next_id, zone_tag, bsid, msid, csid, fn,
            level=lvl, quality=qual, charges=chg, quantity=1,
        )
        records.append(rec)
        item_list["insts"].append((str(idx), rec["sid"], pos, (1.0, 0.0, 0.0, 0.0), []))
        manifest.append((sec, nm, bsid, pos))
        next_id += 1

    records.append(bldg_list)
    records.append(item_list)
    last_id = max(r["id"] for r in records)

    # Trailing empty unused-ID array (int32 count = 0) matching zone.*.zone binary format
    write_save_fcs(dst_path, last_id, records, struct.pack("<i", 0))
    return manifest


# =============================================================================
# Verification: Parse back every generated file, verify FCS SIDs & terrain!
# =============================================================================
def _load_game_fcs_sids(data_dir: str) -> Dict[str, Tuple[int, str]]:
    """Parse all 4 official Kenshi base/mod files and return {sid: (rec_type, name)}."""
    mod_files = ("gamedata.base", "Newwworld.mod", "Dialogue.mod", "rebirth.mod")
    all_sids: Dict[str, Tuple[int, str]] = {}
    for fn in mod_files:
        path = os.path.join(data_dir, fn)
        if not os.path.isfile(path):
            raise FileNotFoundError(f"Missing Kenshi data file for SID verification: {path}")
        with open(path, "rb") as f:
            data = f.read()
        pos = 0
        ft = struct.unpack_from("<i", data, pos)[0]
        pos += 4
        if ft >= 17:
            hdr_len = struct.unpack_from("<i", data, pos)[0]
            pos += 4 + hdr_len
        else:
            pos += 4  # version
            for _ in range(4):  # author, desc, deps, refs
                _, pos = _read_str(data, pos)
        pos += 4  # last_id
        num_rec = struct.unpack_from("<i", data, pos)[0]
        pos += 4
        for _ in range(num_rec):
            _, rec_type, _ = struct.unpack_from("<3i", data, pos)
            pos += 12
            name, pos = _read_str(data, pos)
            sid, pos = _read_str(data, pos)
            pos += 4  # dtype
            for sz in (1, 4, 4, 12, 16):
                cnt = struct.unpack_from("<i", data, pos)[0]
                pos += 4
                for _ in range(cnt):
                    _, pos = _read_str(data, pos)
                    pos += sz
            for _ in range(2):  # strs, fns
                cnt = struct.unpack_from("<i", data, pos)[0]
                pos += 4
                for _ in range(cnt):
                    _, pos = _read_str(data, pos)
                    _, pos = _read_str(data, pos)
            n_extra = struct.unpack_from("<i", data, pos)[0]
            pos += 4
            for _ in range(n_extra):
                _, pos = _read_str(data, pos)
                m = struct.unpack_from("<i", data, pos)[0]
                pos += 4
                for _ in range(m):
                    _, pos = _read_str(data, pos)
                    pos += 12
            n_inst = struct.unpack_from("<i", data, pos)[0]
            pos += 4
            for _ in range(n_inst):
                _, pos = _read_str(data, pos)
                _, pos = _read_str(data, pos)
                pos += 28
                ns = struct.unpack_from("<i", data, pos)[0]
                pos += 4
                for _ in range(ns):
                    _, pos = _read_str(data, pos)
            all_sids[sid] = (rec_type, name)
    return all_sids


def _verify_terrain_clearance(
    item_positions: List[Tuple[str, Tuple[float, float, float]]],
    dummy_positions: List[Tuple[str, Tuple[float, float, float]]],
) -> Tuple[float, float]:
    """Sample fullmap.tif at every armory item, dummy, and player spawn to verify clearance."""
    tif_path = os.path.join(KENSHI_DATA, "newland", "land", "fullmap.tif")
    if not os.path.isfile(tif_path):
        raise FileNotFoundError(f"Heightmap not found for terrain verification: {tif_path}")
    from PIL import Image  # type: ignore

    Image.MAX_IMAGE_PIXELS = None
    img = Image.open(tif_path)
    w, h = img.size
    world_size = 294912.0
    half = world_size * 0.5

    def sample_y(x: float, z: float) -> float:
        fx = (x + half) / world_size * (w - 1)
        fz = (z + half) / world_size * (h - 1)
        x0, z0 = int(fx), int(fz)
        tx, tz = fx - x0, fz - z0
        v00 = img.getpixel((x0, z0))
        v10 = img.getpixel((x0 + 1, z0))
        v01 = img.getpixel((x0, z0 + 1))
        v11 = img.getpixel((x0 + 1, z0 + 1))
        v = (v00 * (1.0 - tx) + v10 * tx) * (1.0 - tz) + (v01 * (1.0 - tx) + v11 * tx) * tz
        return v * 9800.0 / 65535.0

    armory_ys = [sample_y(ORIGIN_X, ORIGIN_Z)]
    for label, pos in item_positions:
        ty = sample_y(pos[0], pos[2])
        armory_ys.append(ty)
        clearance = pos[1] - ty
        assert 0.10 <= clearance <= 1.00, (
            f"Ground item '{label}' bad terrain clearance: pos_y={pos[1]:.2f}, terrain_y={ty:.2f}"
        )
    armory_var_m = (max(armory_ys) - min(armory_ys)) * 0.1
    assert armory_var_m <= 0.005, f"Armory terrain variance too high: {armory_var_m:.4f}m"

    all_ys = list(armory_ys)
    for label, pos in dummy_positions:
        ty = sample_y(pos[0], pos[2])
        all_ys.append(ty)
        clearance = pos[1] - ty
        assert 0.10 <= clearance <= 1.00, (
            f"Dummy '{label}' bad terrain clearance: pos_y={pos[1]:.2f}, terrain_y={ty:.2f}"
        )

    # Also verify unobstructed flat Sinkuun Plateau clearance all the way out to 95m downrange!
    for probe_m in (15.0, 30.0, 55.0, 75.0, 85.0, 95.0):
        for ang_deg in (-8.0, -4.0, 0.0, +4.0, +8.0, +14.0, +18.0):
            px, py, pz = _lane_pos(probe_m, ang_deg)
            ty = sample_y(px, pz)
            all_ys.append(ty)
            clearance = py - ty
            assert 0.10 <= clearance <= 1.00, (
                f"95m range probe ({probe_m:.0f}m @ {ang_deg:+.0f}deg) bad clearance: "
                f"pos_y={py:.2f}, terrain_y={ty:.2f}"
            )

    range_var_m = (max(all_ys) - min(all_ys)) * 0.1
    assert range_var_m <= 0.010, f"Firing range terrain variance too high: {range_var_m:.4f}m"
    return armory_var_m, range_var_m


def verify_dev_room_save(save_dir: str) -> Tuple[int, float, float, float]:
    # 1. Verify quick.save
    q_path = os.path.join(save_dir, "quick.save")
    _, q_recs, q_tail = parse_save_fcs(q_path)
    p = 0
    while p < len(q_tail):
        cnt = struct.unpack_from("<i", q_tail, p)[0]
        p += 4 + cnt * 4
    assert p == len(q_tail), "quick.save tail corruption!"
    st = next(r for r in q_recs if r["type"] == 56)
    zones = dict(st["extras"]).get("zones", [])
    assert any(v[0] == DEV_ZONE_X and v[1] == DEV_ZONE_Z for _, v in zones), "zone 37.6 missing from quick.save!"
    n0 = next(r for r in q_recs if r["type"] == 34 and r["name"] == "Nameless_0")
    sb0 = next(r for r in q_recs if r["type"] == 34 and r["name"] == DUMMY_PLATOON_NAME)
    assert get_kv(sb0["bools"], "never been activated") == 0, "Dummy platoon still inactive!"
    assert get_kv(sb0["ints"], "char count") == len(RANGE_DUMMIES), "Dummy char count mismatch!"

    # 2. Verify Nameless_0.platoon
    p_path = os.path.join(save_dir, "platoon", "Nameless_0.platoon")
    _, p_recs, p_tail = parse_save_fcs(p_path)
    assert len(p_tail) == 0, "Nameless_0.platoon unexpected trailing bytes!"
    p_by_sid = {r["sid"]: r for r in p_recs}
    p_inv = next(r for r in p_recs if r["type"] == 41)
    assert len(p_inv["insts"]) >= 18, f"Expected >=18 inventory items, got {len(p_inv['insts'])}"
    for _, tgt, *_ in p_inv["insts"]:
        assert tgt in p_by_sid, f"Broken inventory link {tgt}"

    # 3. Verify Starving Bandits_0.platoon
    d_path = os.path.join(save_dir, "platoon", f"{DUMMY_PLATOON_NAME}.platoon")
    _, d_recs, d_tail = parse_save_fcs(d_path)
    assert len(d_tail) == 0, "Dummy platoon unexpected trailing bytes!"
    d_by_sid = {r["sid"]: r for r in d_recs}
    d_list = next(r for r in d_recs if r["type"] == 30)
    assert len(d_list["insts"]) == len(RANGE_DUMMIES), "Dummy inst count mismatch!"
    dummy_positions: List[Tuple[str, Tuple[float, float, float]]] = []
    for idx_d, (_iid, _base, pos, _rot, states) in enumerate(d_list["insts"]):
        assert len(states) == 6, "Expected 6 state records per dummy"
        for s in states:
            assert s in d_by_sid, f"Missing dummy state record {s}"
        dx = pos[0] - ORIGIN_X
        dz = pos[2] - ORIGIN_Z
        dist_m = math.hypot(dx, dz) * 0.1
        assert 14.9 <= dist_m <= 85.1, f"Unexpected dummy range {dist_m}m"
        dummy_positions.append((RANGE_DUMMIES[idx_d][0], pos))

    # Verify angular separation between all firing lanes (>= 4.0 deg so sightlines never overlap!)
    lane_angles = sorted(
        math.degrees(math.atan2(pos[0] - ORIGIN_X, pos[2] - ORIGIN_Z))
        for _, pos in dummy_positions
    )
    for i in range(len(lane_angles) - 1):
        sep = lane_angles[i + 1] - lane_angles[i]
        assert sep >= 4.0, f"Firing lanes overlap/too close: {sep:.2f} deg"

    # 4. Verify zone.37.6.zone
    z_path = os.path.join(save_dir, "zone", f"zone.{DEV_ZONE_X}.{DEV_ZONE_Z}.zone")
    _, z_recs, z_tail = parse_save_fcs(z_path)
    assert z_tail == struct.pack("<i", 0), "zone.37.6.zone tail mismatch!"
    z_by_sid = {r["sid"]: r for r in z_recs}
    z_items = next(r for r in z_recs if r["type"] == 30 and r["sid"] == "1-itemlist")
    assert len(z_items["insts"]) == EXPECTED_GROUND_ITEMS, (
        f"Expected {EXPECTED_GROUND_ITEMS} ground items, got {len(z_items['insts'])}"
    )
    item_positions: List[Tuple[str, Tuple[float, float, float]]] = []
    for _iid, tgt, pos, _rot, _ in z_items["insts"]:
        assert tgt in z_by_sid, f"Missing ground item record {tgt}"
        assert abs(pos[1] - SPAWN_Y) < 0.01, f"Bad item Y {pos[1]}"
        rec = z_by_sid[tgt]
        item_positions.append((get_kv(rec["strs"], "base data sid", tgt), pos))

    # 5. Verify pairwise spacing (>= 1.05m) & unobstructed central firing corridor beyond 3.5m
    min_spacing_m = float("inf")
    for i in range(len(item_positions)):
        for j in range(i + 1, len(item_positions)):
            p1, p2 = item_positions[i][1], item_positions[j][1]
            d_m = math.hypot(p1[0] - p2[0], p1[2] - p2[2]) * 0.1
            if d_m < min_spacing_m:
                min_spacing_m = d_m
            assert d_m >= 1.05, (
                f"Items too close ({d_m:.2f}m): {item_positions[i]} vs {item_positions[j]}"
            )
    for label, pos in item_positions:
        dx_m = (pos[0] - ORIGIN_X) * 0.1
        dz_m = (pos[2] - ORIGIN_Z) * 0.1
        if dz_m > 3.5:
            assert abs(dx_m) >= 6.5, (
                f"Item '{label}' intrudes into central firing lane at (dx={dx_m:.2f}m, dz={dz_m:.2f}m)"
            )
        for dname, dpos in dummy_positions:
            dd_m = math.hypot(pos[0] - dpos[0], pos[2] - dpos[2]) * 0.1
            assert dd_m >= 3.5, (
                f"Item '{label}' too close ({dd_m:.2f}m) to {dname}"
            )

    # 6. Verify 100% of referenced FCS SIDs (items, races, heads) exist across the 4 official base/mod files
    game_sids = _load_game_fcs_sids(KENSHI_DATA)
    checked_sids = set()
    for rec in z_recs + p_recs + d_recs:
        if rec["type"] in (4, 42):
            for key in ("base data sid", "material sid", "company sid"):
                val = get_kv(rec["strs"], key, "")
                if val:
                    assert val in game_sids, f"Missing FCS SID in game data: {key}='{val}'"
                    checked_sids.add(val)
        elif rec["type"] == 66:
            head_sid = get_kv(rec["strs"], "head", "")
            if head_sid:
                assert head_sid in game_sids, f"Missing head FCS SID in game data: '{head_sid}'"
                checked_sids.add(head_sid)
            for ename, refs in rec["extras"]:
                if ename == "race":
                    for rsid, _ in refs:
                        assert rsid in game_sids, f"Missing race FCS SID in game data: '{rsid}'"
                        checked_sids.add(rsid)

    # 7. Verify terrain clearance for player spawn, all ground items, and all dummies
    armory_var_m, range_var_m = _verify_terrain_clearance(item_positions, dummy_positions)
    return len(checked_sids), min_spacing_m, armory_var_m, range_var_m


def main() -> int:
    if not os.path.isdir(SRC_SAVE_DIR):
        print(f"ERROR: Source save not found: {SRC_SAVE_DIR}", file=sys.stderr)
        return 1
    if os.path.abspath(SRC_SAVE_DIR) == os.path.abspath(DST_SAVE_DIR):
        print("ERROR: Refusing to overwrite source save!", file=sys.stderr)
        return 1

    # Cleanly clone BeepFP_dev -> BeepFP_DevRoom (preserving portraits, untouched distant platoons/zones)
    if os.path.exists(DST_SAVE_DIR):
        shutil.rmtree(DST_SAVE_DIR)
    shutil.copytree(SRC_SAVE_DIR, DST_SAVE_DIR)

    # 1. quick.save
    dummy_hc, dummy_hcs = build_quick_save(
        os.path.join(SRC_SAVE_DIR, "quick.save"),
        os.path.join(DST_SAVE_DIR, "quick.save"),
    )

    # 2. Player platoon
    build_player_platoon(
        os.path.join(SRC_SAVE_DIR, "platoon", "Nameless_0.platoon"),
        os.path.join(DST_SAVE_DIR, "platoon", "Nameless_0.platoon"),
    )

    # 3. Stationary Range Dummies platoon
    build_dummy_platoon(
        os.path.join(SRC_SAVE_DIR, "platoon", "Vagrants_0.platoon"),
        os.path.join(DST_SAVE_DIR, "platoon", f"{DUMMY_PLATOON_NAME}.platoon"),
        dummy_hc,
        dummy_hcs,
    )

    # 4. Ground armory zone
    zone_file = os.path.join(DST_SAVE_DIR, "zone", f"zone.{DEV_ZONE_X}.{DEV_ZONE_Z}.zone")
    manifest = build_dev_zone(zone_file)

    # 5. Full parse-back, FCS SID & terrain clearance verification
    verified_sids, min_spacing_m, armory_var_m, range_var_m = verify_dev_room_save(DST_SAVE_DIR)

    print("=" * 78)
    print("BeepFP_DevRoom generated & verified cleanly!")
    print(f"  Save Path     : {DST_SAVE_DIR}")
    print(f"  Location      : {DEV_BIOME_NAME} Plateau (zone {DEV_ZONE_X}.{DEV_ZONE_Z})")
    print(f"  Origin        : ({ORIGIN_X:.1f}, {SPAWN_Y:.2f}, {ORIGIN_Z:.1f})  [terrain Y={TERRAIN_Y:.2f}]")
    print(f"  Verification  : 100% binary round-trip | {verified_sids} unique FCS SIDs OK (0 missing)")
    print(f"  Spacing/Flat  : min_item_spacing={min_spacing_m:.2f}m | armory_var={armory_var_m:.4f}m | range_var={range_var_m:.4f}m")
    print(f"  Dummies       : {len(RANGE_DUMMIES)} in platoon/{DUMMY_PLATOON_NAME}.platoon")
    for nm, dm, pos, _, _, preset_key in RANGE_DUMMIES:
        actual_m = math.hypot(pos[0] - ORIGIN_X, pos[2] - ORIGIN_Z) * 0.1
        ang_deg = math.degrees(math.atan2(pos[0] - ORIGIN_X, pos[2] - ORIGIN_Z))
        print(f"    - {nm:26s} [{preset_key:12s}] @ ({pos[0]:8.2f}, {pos[1]:.2f}, {pos[2]:10.2f})  dist={actual_m:5.2f}m  ang={ang_deg:+5.1f}deg")
    print(f"  Ground Armory ({len(manifest)} items in zone/zone.{DEV_ZONE_X}.{DEV_ZONE_Z}.zone):")
    cur_sec = None
    for sec, nm, bsid, pos in manifest:
        if sec != cur_sec:
            print(f"    [{sec}]")
            cur_sec = sec
        dx_m = (pos[0] - ORIGIN_X) * 0.1
        dz_m = (pos[2] - ORIGIN_Z) * 0.1
        print(f"      - {nm:24s} [{bsid:20s}] @ ({pos[0]:8.2f}, {pos[1]:.2f}, {pos[2]:10.2f})  rel=({dx_m:+5.2f}m, {dz_m:+5.2f}m)")
    print("=" * 78)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
