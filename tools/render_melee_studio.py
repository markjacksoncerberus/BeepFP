#!/usr/bin/env python3
"""
Offline 3D Visual Verification Studio for Kenshi First-Person / Third-Person Melee Rig.

Reuses the REAL Ogre binary `.mesh` and `.skeleton` parsers, Vec3/Quat math, 2-Bone Soft-Knee IK,
and shaded 3D software rasterizer from `tools/render_crossbow_studio.py` — ZERO native game launch!

Renders 6-panel contact sheets for any Kenshi melee weapon with REAL character arms
(Bip01 R/L UpperArm, Forearm, Hand), REAL Bip01 Prop2 (+90 deg Y melee blade alignment so +Z
razor edge aims dead-forward!), and REAL 3D weapon-locked left-hand pommel/tsuka/shaft IK contact!

Panels:
  1. 1P READY STANCE (with real 3D weapon-locked left-hand pommel/shaft grip!)
  2. 1P SPRINT RUN (MID-STRIDE) (with archetype-specific drawn sprint carry!)
  3. 1P BLOCK / GUARD
  4. 1P COMBO HIT 1 (MID-SWING)
  5. 1P THRUST / SPECIALTY (e.g. Polearm sliding-shaft spear thrust / Heavy overhead cleave!)
  6. 3P SIDE / OVER-SHOULDER SILHOUETTE

Zero external dependencies beyond Python standard library + Pillow (PIL).
"""

import argparse
import math
import os
import sys
import time
from typing import Dict, List, Optional, Tuple

from PIL import Image, ImageDraw

# Reuse core parsers, math, IK, and rasterizer directly from render_crossbow_studio.py!
THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if THIS_DIR not in sys.path:
    sys.path.insert(0, THIS_DIR)

from render_crossbow_studio import (
    KENSHI_DATA,
    SKELETON_PATH,
    DEFAULT_OUT_DIR,
    PI,
    DEG2RAD,
    Vec3,
    Quat,
    OgreMesh,
    OgreSkeleton,
    Bone,
    clamp,
    lerp_v,
    smoother_step,
    eval_arc5,
    parse_ogre_mesh,
    parse_ogre_skeleton,
    solve_two_bone_ik,
    build_skeleton_geometry,
    render_perspective_panel,
    load_font,
)

MELEE_MESH_DIR = os.path.join(KENSHI_DATA, "items/weapons/mesh")

# ---------------------------------------------------------------------------
# Representative Kenshi Melee Weapon Catalog (verified from FCS rebirth.mod)
# ---------------------------------------------------------------------------
MELEE_PRESETS: Dict[str, dict] = {
    "katana": {
        "archetype": "katana",
        "label": "Katana (katana05_bare)",
        "mesh": "katana05_bare.mesh",
        "scale_y": 1.00,
    },
    "nodachi": {
        "archetype": "katana",
        "label": "Nodachi (nodachi_bare)",
        "mesh": "nodachi_bare.mesh",
        "scale_y": 1.00,
    },
    "wakizashi": {
        "archetype": "short_blade",
        "label": "Wakizashi (katana05_bare * 0.80)",
        "mesh": "katana05_bare.mesh",
        "scale_y": 0.80,
    },
    "ninja_blade": {
        "archetype": "short_blade",
        "label": "Ninja Blade (katana07_bare)",
        "mesh": "katana07_bare.mesh",
        "scale_y": 1.00,
    },
    "sabre": {
        "archetype": "sabre",
        "label": "Desert Sabre (sabre01_bare)",
        "mesh": "sabre01_bare.mesh",
        "scale_y": 1.00,
    },
    "foreign_sabre": {
        "archetype": "sabre",
        "label": "Foreign Sabre (sabre02_bare)",
        "mesh": "sabre02_bare.mesh",
        "scale_y": 1.00,
    },
    "falling_sun": {
        "archetype": "heavy",
        "label": "Falling Sun (heavy03)",
        "mesh": "heavy03.mesh",
        "scale_y": 1.00,
    },
    "plank": {
        "archetype": "heavy",
        "label": "Plank (flint02)",
        "mesh": "flint02.mesh",
        "scale_y": 1.00,
    },
    "fragment_axe": {
        "archetype": "heavy",
        "label": "Fragment Axe (flint01)",
        "mesh": "flint01.mesh",
        "scale_y": 1.00,
    },
    "paladins_cross": {
        "archetype": "hacker_2h",
        "label": "Paladin's Cross (hacker04_bare)",
        "mesh": "hacker04_bare.mesh",
        "scale_y": 1.00,
    },
    "moon_cleaver": {
        "archetype": "hacker_2h",
        "label": "Moon Cleaver (hacker06)",
        "mesh": "hacker06.mesh",
        "scale_y": 1.00,
    },
    "short_cleaver": {
        "archetype": "hacker_1h",
        "label": "Short-Cleaver (hacker03thin_bare)",
        "mesh": "hacker03thin_bare.mesh",
        "scale_y": 1.00,
    },
    "naginata": {
        "archetype": "polearm",
        "label": "Naginata (polearm05)",
        "mesh": "polearm05.mesh",
        "scale_y": 1.00,
    },
    "staff": {
        "archetype": "polearm",
        "label": "Staff (polearm01)",
        "mesh": "polearm01.mesh",
        "scale_y": 1.00,
    },
    "jitte": {
        "archetype": "blunt",
        "label": "Jitte (jitte01_bare)",
        "mesh": "jitte01_bare.mesh",
        "scale_y": 0.90,
    },
    "spiked_club": {
        "archetype": "blunt",
        "label": "Spiked Club (club03)",
        "mesh": "club03.mesh",
        "scale_y": 1.00,
    },
}

DEFAULT_CORE_SET = [
    "katana",
    "falling_sun",
    "naginata",
    "sabre",
    "paladins_cross",
    "jitte",
]

ALL_REPRESENTATIVE_SET = [
    "katana",
    "nodachi",
    "wakizashi",
    "sabre",
    "falling_sun",
    "plank",
    "paladins_cross",
    "short_cleaver",
    "naginata",
    "staff",
    "jitte",
    "spiked_club",
]

# ---------------------------------------------------------------------------
# 1:1 Parity with src/viewmodel/melee_profiles.h (All 9 Archetypes)
# ---------------------------------------------------------------------------
MELEE_PROFILES: Dict[str, dict] = {
    "unarmed": {
        "display_name": "Unarmed (Martial Arts)",
        "is_two_handed": False,
        "is_long_shaft": False,
        "mass_factor": 0.70,
        "swing_time_scale": 0.80,
        "idle_r_pos": (0.24, -0.36, 0.44),
        "idle_r_rot": (0.28, -0.22, 0.14),
        "idle_l_pos": (-0.22, -0.32, 0.50),
        "idle_l_rot": (0.28, 0.26, -0.14),
        "idle_r_pole": (0.74, -0.82, -0.40),
        "idle_l_pole": (-0.74, -0.82, -0.40),
        "idle_torso_yaw": -0.12,
        "idle_torso_pitch": 0.04,
        "sprint_r_pos": (0.28, -0.44, 0.40),
        "sprint_r_rot": (0.52, -0.18, 0.20),
        "sprint_l_pos": (-0.28, -0.44, 0.40),
        "sprint_l_rot": (0.52, 0.18, -0.20),
        "sprint_r_pole": (0.88, -0.62, -0.48),
        "sprint_l_pole": (-0.88, -0.62, -0.48),
        "sprint_torso_pitch": 0.16,
        "sprint_torso_yaw": 0.00,
        "sprint_bob_amp": 0.036,
        "sprint_sway_amp": 0.055,
        "sprint_left_on_weapon": 0.00,
        "block_r_pos": (0.16, -0.18, 0.46),
        "block_r_rot": (0.68, -0.34, 0.24),
        "block_l_pos": (-0.16, -0.18, 0.46),
        "block_l_rot": (0.68, 0.34, -0.24),
        "block_r_pole": (0.66, -0.68, 0.14),
        "block_l_pole": (-0.66, -0.68, 0.14),
        "block_left_on_weapon": 0.00,
        "left_grip_local": (0.00, 0.00, 0.00),
        "left_guard_grip_local": (0.00, 0.00, 0.00),
        "left_sprint_grip_local": (0.00, 0.00, 0.00),
        "left_hand_palm_roll": 0.00,
        "grip_slide_min_y": 0.00,
        "grip_slide_max_y": 0.00,
    },
    "katana": {
        "display_name": "Katana (2H Curved Blade)",
        "is_two_handed": True,
        "is_long_shaft": False,
        "mass_factor": 0.92,
        "swing_time_scale": 0.92,
        "idle_r_pos": (0.18, -0.22, 0.34),
        "idle_r_rot": (-0.28, -0.24, 0.22),
        "idle_l_pos": (0.06, -0.38, 0.30),
        "idle_l_rot": (0.16, 0.38, -0.24),
        "idle_r_pole": (0.84, -0.68, -0.24),
        "idle_l_pole": (-0.68, -0.80, -0.22),
        "idle_torso_yaw": 0.10,
        "idle_torso_pitch": 0.03,
        "sprint_r_pos": (0.22, -0.30, 0.32),
        "sprint_r_rot": (-0.36, -0.58, -0.80),
        "sprint_l_pos": (0.06, -0.40, 0.28),
        "sprint_l_rot": (0.18, 0.52, -0.32),
        "sprint_r_pole": (0.94, -0.56, -0.40),
        "sprint_l_pole": (-0.62, -0.82, -0.28),
        "sprint_torso_pitch": 0.15,
        "sprint_torso_yaw": -0.12,
        "sprint_bob_amp": 0.026,
        "sprint_sway_amp": 0.036,
        "sprint_left_on_weapon": 1.00,
        "block_r_pos": (0.06, -0.15, 0.30),
        "block_r_rot": (0.06, -0.22, 1.06),
        "block_l_pos": (-0.08, -0.22, 0.28),
        "block_l_rot": (0.22, 0.48, -0.34),
        "block_r_pole": (0.72, -0.60, 0.12),
        "block_l_pole": (-0.64, -0.68, 0.10),
        "block_left_on_weapon": 1.00,
        "left_grip_local": (0.00, -1.65, -0.14),
        "left_guard_grip_local": (0.00, -1.72, -0.14),
        "left_sprint_grip_local": (0.00, -1.60, -0.12),
        "left_hand_palm_roll": -0.32,
        "grip_slide_min_y": -2.15,
        "grip_slide_max_y": -1.25,
    },
    "short_blade": {
        "display_name": "Short Blade (1H Shinobi)",
        "is_two_handed": False,
        "is_long_shaft": False,
        "mass_factor": 0.76,
        "swing_time_scale": 0.82,
        "idle_r_pos": (0.24, -0.24, 0.36),
        "idle_r_rot": (-0.38, -0.28, 0.18),
        "idle_l_pos": (-0.24, -0.34, 0.36),
        "idle_l_rot": (0.24, 0.30, -0.16),
        "idle_r_pole": (0.84, -0.66, -0.24),
        "idle_l_pole": (-0.78, -0.76, -0.32),
        "idle_torso_yaw": -0.08,
        "idle_torso_pitch": 0.04,
        "sprint_r_pos": (0.30, -0.34, 0.30),
        "sprint_r_rot": (-0.48, -0.74, -0.62),
        "sprint_l_pos": (-0.24, -0.36, 0.36),
        "sprint_l_rot": (0.46, 0.22, -0.18),
        "sprint_r_pole": (0.94, -0.58, -0.46),
        "sprint_l_pole": (-0.86, -0.64, -0.42),
        "sprint_torso_pitch": 0.16,
        "sprint_torso_yaw": -0.10,
        "sprint_bob_amp": 0.028,
        "sprint_sway_amp": 0.042,
        "sprint_left_on_weapon": 0.00,
        "block_r_pos": (0.14, -0.14, 0.38),
        "block_r_rot": (0.10, -0.24, 1.12),
        "block_l_pos": (-0.20, -0.26, 0.36),
        "block_l_rot": (0.42, 0.42, -0.26),
        "block_r_pole": (0.72, -0.62, 0.14),
        "block_l_pole": (-0.72, -0.66, 0.08),
        "block_left_on_weapon": 0.00,
        "left_grip_local": (0.00, -1.40, -0.06),
        "left_guard_grip_local": (0.00, -1.45, -0.06),
        "left_sprint_grip_local": (0.00, -1.40, -0.06),
        "left_hand_palm_roll": -0.28,
        "grip_slide_min_y": -1.70,
        "grip_slide_max_y": -1.15,
    },
    "sabre": {
        "display_name": "Sabre (1H Duelist Blade)",
        "is_two_handed": False,
        "is_long_shaft": False,
        "mass_factor": 0.96,
        "swing_time_scale": 0.96,
        "idle_r_pos": (0.25, -0.24, 0.36),
        "idle_r_rot": (-0.32, -0.26, 0.16),
        "idle_l_pos": (-0.26, -0.40, 0.30),
        "idle_l_rot": (0.18, 0.24, -0.14),
        "idle_r_pole": (0.86, -0.66, -0.26),
        "idle_l_pole": (-0.82, -0.78, -0.38),
        "idle_torso_yaw": -0.14,
        "idle_torso_pitch": 0.03,
        "sprint_r_pos": (0.30, -0.34, 0.32),
        "sprint_r_rot": (-0.44, -0.78, -0.68),
        "sprint_l_pos": (-0.26, -0.38, 0.34),
        "sprint_l_rot": (0.44, 0.22, -0.18),
        "sprint_r_pole": (0.94, -0.58, -0.44),
        "sprint_l_pole": (-0.88, -0.64, -0.44),
        "sprint_torso_pitch": 0.14,
        "sprint_torso_yaw": -0.10,
        "sprint_bob_amp": 0.030,
        "sprint_sway_amp": 0.044,
        "sprint_left_on_weapon": 0.00,
        "block_r_pos": (0.14, -0.14, 0.38),
        "block_r_rot": (0.08, -0.24, 1.04),
        "block_l_pos": (-0.22, -0.32, 0.36),
        "block_l_rot": (0.30, 0.38, -0.22),
        "block_r_pole": (0.72, -0.60, 0.14),
        "block_l_pole": (-0.76, -0.68, 0.04),
        "block_left_on_weapon": 0.00,
        "left_grip_local": (0.00, -1.55, 0.08),
        "left_guard_grip_local": (0.00, -1.60, 0.08),
        "left_sprint_grip_local": (0.00, -1.55, 0.08),
        "left_hand_palm_roll": -0.25,
        "grip_slide_min_y": -1.95,
        "grip_slide_max_y": -1.20,
    },
    "heavy": {
        "display_name": "Heavy (Colossal 2H Greatsword)",
        "is_two_handed": True,
        "is_long_shaft": False,
        "mass_factor": 1.60,
        "swing_time_scale": 1.38,
        "idle_r_pos": (0.25, -0.09, 0.30),
        "idle_r_rot": (0.14, -0.28, -0.66),
        "idle_l_pos": (0.04, -0.32, 0.32),
        "idle_l_rot": (0.14, 0.46, -0.32),
        "idle_r_pole": (0.96, -0.34, -0.24),
        "idle_l_pole": (-0.68, -0.78, -0.18),
        "idle_torso_yaw": -0.16,
        "idle_torso_pitch": 0.04,
        "sprint_r_pos": (0.24, -0.30, 0.32),
        "sprint_r_rot": (-0.26, -0.54, -0.92),
        "sprint_l_pos": (0.02, -0.40, 0.30),
        "sprint_l_rot": (0.16, 0.54, -0.34),
        "sprint_r_pole": (0.96, -0.52, -0.40),
        "sprint_l_pole": (-0.60, -0.82, -0.24),
        "sprint_torso_pitch": 0.18,
        "sprint_torso_yaw": -0.16,
        "sprint_bob_amp": 0.040,
        "sprint_sway_amp": 0.052,
        "sprint_left_on_weapon": 1.00,
        "block_r_pos": (0.06, -0.16, 0.28),
        "block_r_rot": (0.04, -0.20, 0.96),
        "block_l_pos": (-0.12, -0.26, 0.26),
        "block_l_rot": (0.20, 0.50, -0.36),
        "block_r_pole": (0.78, -0.58, 0.10),
        "block_l_pole": (-0.66, -0.68, 0.08),
        "block_left_on_weapon": 1.00,
        "left_grip_local": (0.00, -2.55, -0.06),
        "left_guard_grip_local": (0.00, -2.75, -0.06),
        "left_sprint_grip_local": (0.00, -2.65, -0.06),
        "left_hand_palm_roll": -0.38,
        "grip_slide_min_y": -3.45,
        "grip_slide_max_y": -1.85,
    },
    "hacker_2h": {
        "display_name": "Hacker 2H (Executioner Cleaver)",
        "is_two_handed": True,
        "is_long_shaft": False,
        "mass_factor": 1.28,
        "swing_time_scale": 1.18,
        "idle_r_pos": (0.22, -0.18, 0.34),
        "idle_r_rot": (0.04, -0.26, -0.22),
        "idle_l_pos": (0.10, -0.36, 0.30),
        "idle_l_rot": (0.16, 0.42, -0.28),
        "idle_r_pole": (0.88, -0.58, -0.24),
        "idle_l_pole": (-0.68, -0.78, -0.22),
        "idle_torso_yaw": -0.08,
        "idle_torso_pitch": 0.04,
        "sprint_r_pos": (0.22, -0.30, 0.32),
        "sprint_r_rot": (-0.34, -0.56, -0.84),
        "sprint_l_pos": (0.04, -0.40, 0.30),
        "sprint_l_rot": (0.18, 0.52, -0.32),
        "sprint_r_pole": (0.94, -0.54, -0.40),
        "sprint_l_pole": (-0.62, -0.82, -0.26),
        "sprint_torso_pitch": 0.16,
        "sprint_torso_yaw": -0.14,
        "sprint_bob_amp": 0.034,
        "sprint_sway_amp": 0.044,
        "sprint_left_on_weapon": 1.00,
        "block_r_pos": (0.06, -0.15, 0.30),
        "block_r_rot": (0.06, -0.20, 1.02),
        "block_l_pos": (-0.10, -0.25, 0.28),
        "block_l_rot": (0.22, 0.48, -0.34),
        "block_r_pole": (0.76, -0.58, 0.12),
        "block_l_pole": (-0.66, -0.68, 0.10),
        "block_left_on_weapon": 1.00,
        "left_grip_local": (0.00, -1.85, -0.06),
        "left_guard_grip_local": (0.00, -2.02, -0.06),
        "left_sprint_grip_local": (0.00, -1.85, -0.06),
        "left_hand_palm_roll": -0.34,
        "grip_slide_min_y": -2.30,
        "grip_slide_max_y": -1.40,
    },
    "hacker_1h": {
        "display_name": "Hacker 1H (Short-Cleaver)",
        "is_two_handed": False,
        "is_long_shaft": False,
        "mass_factor": 0.98,
        "swing_time_scale": 0.94,
        "idle_r_pos": (0.24, -0.22, 0.36),
        "idle_r_rot": (-0.12, -0.26, 0.08),
        "idle_l_pos": (-0.26, -0.36, 0.34),
        "idle_l_rot": (0.22, 0.28, -0.16),
        "idle_r_pole": (0.86, -0.62, -0.26),
        "idle_l_pole": (-0.80, -0.76, -0.34),
        "idle_torso_yaw": -0.10,
        "idle_torso_pitch": 0.04,
        "sprint_r_pos": (0.30, -0.34, 0.32),
        "sprint_r_rot": (-0.40, -0.74, -0.64),
        "sprint_l_pos": (-0.26, -0.38, 0.36),
        "sprint_l_rot": (0.46, 0.22, -0.18),
        "sprint_r_pole": (0.94, -0.58, -0.44),
        "sprint_l_pole": (-0.88, -0.64, -0.42),
        "sprint_torso_pitch": 0.15,
        "sprint_torso_yaw": -0.10,
        "sprint_bob_amp": 0.032,
        "sprint_sway_amp": 0.044,
        "sprint_left_on_weapon": 0.00,
        "block_r_pos": (0.14, -0.14, 0.38),
        "block_r_rot": (0.08, -0.24, 1.06),
        "block_l_pos": (-0.20, -0.28, 0.36),
        "block_l_rot": (0.36, 0.40, -0.24),
        "block_r_pole": (0.72, -0.60, 0.14),
        "block_l_pole": (-0.74, -0.66, 0.08),
        "block_left_on_weapon": 0.00,
        "left_grip_local": (0.00, -1.65, -0.04),
        "left_guard_grip_local": (0.00, -1.75, -0.04),
        "left_sprint_grip_local": (0.00, -1.65, -0.04),
        "left_hand_palm_roll": -0.28,
        "grip_slide_min_y": -2.00,
        "grip_slide_max_y": -1.25,
    },
    "polearm": {
        "display_name": "Polearm (2H Long Shaft)",
        "is_two_handed": True,
        "is_long_shaft": True,
        "mass_factor": 1.34,
        "swing_time_scale": 1.16,
        "idle_r_pos": (0.26, -0.34, 0.08),
        "idle_r_rot": (-0.64, 0.14, 0.30),
        "idle_l_pos": (0.02, -0.22, 0.32),
        "idle_l_rot": (0.14, 0.40, -0.22),
        "idle_r_pole": (0.86, -0.68, -0.40),
        "idle_l_pole": (-0.76, -0.74, -0.16),
        "idle_torso_yaw": -0.14,
        "idle_torso_pitch": 0.05,
        "sprint_r_pos": (0.22, -0.34, 0.12),
        "sprint_r_rot": (-0.36, -0.20, 0.94),
        "sprint_l_pos": (-0.10, -0.20, 0.30),
        "sprint_l_rot": (0.18, 0.46, -0.26),
        "sprint_r_pole": (0.90, -0.62, -0.38),
        "sprint_l_pole": (-0.76, -0.70, -0.18),
        "sprint_torso_pitch": 0.16,
        "sprint_torso_yaw": 0.10,
        "sprint_bob_amp": 0.032,
        "sprint_sway_amp": 0.040,
        "sprint_left_on_weapon": 1.00,
        "block_r_pos": (0.20, -0.32, 0.19),
        "block_r_rot": (-0.12, -0.08, 1.16),
        "block_l_pos": (-0.12, -0.16, 0.30),
        "block_l_rot": (0.20, 0.44, -0.30),
        "block_r_pole": (0.78, -0.64, 0.04),
        "block_l_pole": (-0.74, -0.64, 0.08),
        "block_left_on_weapon": 1.00,
        "left_grip_local": (0.00, 2.45, -0.06),
        "left_guard_grip_local": (0.00, 2.55, -0.06),
        "left_sprint_grip_local": (0.00, 2.40, -0.06),
        "left_hand_palm_roll": 0.42,
        "grip_slide_min_y": 1.50,
        "grip_slide_max_y": 3.40,
    },
    "blunt": {
        "display_name": "Blunt (Club / Jitte)",
        "is_two_handed": False,
        "is_long_shaft": False,
        "mass_factor": 1.15,
        "swing_time_scale": 1.08,
        "idle_r_pos": (0.25, -0.18, 0.34),
        "idle_r_rot": (0.18, -0.26, -0.24),
        "idle_l_pos": (-0.24, -0.32, 0.34),
        "idle_l_rot": (0.28, 0.30, -0.16),
        "idle_r_pole": (0.90, -0.52, -0.26),
        "idle_l_pole": (-0.78, -0.74, -0.32),
        "idle_torso_yaw": -0.12,
        "idle_torso_pitch": 0.04,
        "sprint_r_pos": (0.30, -0.32, 0.30),
        "sprint_r_rot": (-0.32, -0.68, -0.62),
        "sprint_l_pos": (-0.26, -0.36, 0.36),
        "sprint_l_rot": (0.48, 0.22, -0.18),
        "sprint_r_pole": (0.94, -0.56, -0.44),
        "sprint_l_pole": (-0.88, -0.62, -0.42),
        "sprint_torso_pitch": 0.16,
        "sprint_torso_yaw": -0.10,
        "sprint_bob_amp": 0.034,
        "sprint_sway_amp": 0.046,
        "sprint_left_on_weapon": 0.00,
        "block_r_pos": (0.14, -0.14, 0.38),
        "block_r_rot": (0.08, -0.22, 1.08),
        "block_l_pos": (-0.20, -0.28, 0.36),
        "block_l_rot": (0.36, 0.38, -0.22),
        "block_r_pole": (0.74, -0.58, 0.12),
        "block_l_pole": (-0.74, -0.66, 0.06),
        "block_left_on_weapon": 0.00,
        "left_grip_local": (0.00, -1.60, 0.00),
        "left_guard_grip_local": (0.00, -1.70, 0.00),
        "left_sprint_grip_local": (0.00, -1.60, 0.00),
        "left_hand_palm_roll": -0.25,
        "grip_slide_min_y": -2.00,
        "grip_slide_max_y": -1.20,
    },
}


# ---------------------------------------------------------------------------
# Melee Pose Evaluator (Ready, Sprint, Block, Combo Hit 1, Thrust/Specialty, 3P)
# ---------------------------------------------------------------------------
class MeleePose:
    def __init__(self):
        self.r_pos = Vec3()
        self.r_rot = Vec3()
        self.l_pos = Vec3()
        self.l_rot = Vec3()
        self.r_pole = Vec3(0.84, -0.68, -0.28).normalized()
        self.l_pole = Vec3(-0.76, -0.76, -0.28).normalized()
        self.torso_pitch = 0.0
        self.torso_yaw = 0.0
        self.torso_roll = 0.0
        self.r_clav_elev = 0.0
        self.r_clav_pro = 0.0
        self.l_clav_elev = 0.0
        self.l_clav_pro = 0.0
        self.left_lock_weight = 0.0
        self.left_grip_local = Vec3()
        self.left_palm_roll = 0.0


def compute_melee_pose(mode: str, profile: dict, scale_y: float = 1.0) -> MeleePose:
    """
    Evaluate archetype-specific melee pose matching src/viewmodel/melee_profiles.h:
      - 'ready'     : 1P Ready Stance
      - 'sprint'    : 1P Sprint Run (Mid-Stride)
      - 'block'     : 1P Block / Guard
      - 'swing1'    : 1P Combo Hit 1 (Mid-Swing at active strike apex)
      - 'specialty' : 1P Thrust / Specialty (Polearm sliding spear thrust, Heavy overhead cleave, etc.)
      - 'tp_ready'  : 3P Side / Over-Shoulder Silhouette (Ready Stance)
    """
    p = MeleePose()
    two_h = profile["is_two_handed"]
    long_shaft = profile["is_long_shaft"]
    p.left_palm_roll = profile["left_hand_palm_roll"]

    def scale_grip(g_tuple):
        # Scale Y proportionally when mesh has a length scale (e.g. Wakizashi = 0.80)
        return Vec3(g_tuple[0], g_tuple[1] * scale_y, g_tuple[2])

    base_r_pos = Vec3(*profile["idle_r_pos"])
    base_r_rot = Vec3(*profile["idle_r_rot"])
    base_l_pos = Vec3(*profile["idle_l_pos"])
    base_l_rot = Vec3(*profile["idle_l_rot"])
    base_r_pole = Vec3(*profile["idle_r_pole"]).normalized()
    base_l_pole = Vec3(*profile["idle_l_pole"]).normalized()

    if mode in ("ready", "tp_ready"):
        p.r_pos = base_r_pos
        p.r_rot = base_r_rot
        p.l_pos = base_l_pos
        p.l_rot = base_l_rot
        p.r_pole = base_r_pole
        p.l_pole = base_l_pole
        p.torso_yaw = profile["idle_torso_yaw"]
        p.torso_pitch = profile["idle_torso_pitch"]
        p.left_lock_weight = 1.0 if two_h else 0.0
        p.left_grip_local = scale_grip(profile["left_grip_local"])
        if long_shaft:
            p.l_clav_pro = 0.14
            p.r_clav_pro = -0.06
        elif two_h:
            p.l_clav_pro = 0.10
            p.r_clav_elev = 0.08 if profile["mass_factor"] > 1.4 else 0.02

    elif mode == "sprint":
        # Mid-stride sprint phase (sin(walkPhase) = +0.85)
        stride = 0.85
        bob = -0.022 * (profile["sprint_bob_amp"] / 0.032)
        sway = stride * profile["sprint_sway_amp"] * 0.55
        p.r_pos = Vec3(*profile["sprint_r_pos"]) + Vec3(sway * 0.45, bob, -sway * (0.20 if two_h else 0.70))
        p.r_rot = Vec3(*profile["sprint_r_rot"]) + Vec3(0.04 * stride, -0.05 * stride, 0.06 * stride)
        p.l_pos = Vec3(*profile["sprint_l_pos"]) + Vec3(-sway * 0.35, bob + (0.04 * stride if not two_h else 0.0), sway * (0.20 if two_h else 0.90))
        p.l_rot = Vec3(*profile["sprint_l_rot"]) + Vec3(0.08 * stride, 0.0, 0.0)
        p.r_pole = Vec3(*profile["sprint_r_pole"]).normalized()
        p.l_pole = Vec3(*profile["sprint_l_pole"]).normalized()
        p.torso_pitch = profile["sprint_torso_pitch"]
        p.torso_yaw = profile["sprint_torso_yaw"] + 0.06 * stride
        p.torso_roll = -0.04 * stride
        p.left_lock_weight = profile["sprint_left_on_weapon"]
        p.left_grip_local = scale_grip(profile["left_sprint_grip_local"])
        p.l_clav_pro = 0.14 if p.left_lock_weight > 0.5 else 0.10

    elif mode == "block":
        p.r_pos = Vec3(*profile["block_r_pos"])
        p.r_rot = Vec3(*profile["block_r_rot"])
        p.l_pos = Vec3(*profile["block_l_pos"])
        p.l_rot = Vec3(*profile["block_l_rot"])
        p.r_pole = Vec3(*profile["block_r_pole"]).normalized()
        p.l_pole = Vec3(*profile["block_l_pole"]).normalized()
        p.torso_yaw = 0.16
        p.torso_pitch = 0.04
        p.r_clav_elev = 0.10
        p.r_clav_pro = 0.12
        p.l_clav_elev = 0.08
        p.l_clav_pro = 0.14
        p.left_lock_weight = profile["block_left_on_weapon"]
        p.left_grip_local = scale_grip(profile["left_guard_grip_local"])

    elif mode == "swing1":
        # Active mid-swing apex (u = 0.44 on Combo Hit 1 diagonal slash / cleave)
        u = 0.44
        if long_shaft:
            # Polearm sweeping wide harvest cleave across viewport!
            p.r_pos = eval_arc5(base_r_pos, Vec3(0.32, -0.28, 0.08), Vec3(0.14, -0.28, 0.12), Vec3(-0.16, -0.34, 0.16), base_r_pos, u, 0.28, 0.54, 0.78, 1.85)
            p.r_rot = eval_arc5(base_r_rot, Vec3(-0.24, 0.70, -0.76), Vec3(-0.62, 0.26, 0.62), Vec3(-0.56, -0.58, 1.12), base_r_rot, u, 0.28, 0.54, 0.78, 1.90)
            p.r_pole = Vec3(0.76, -0.45, 0.12).normalized()
            p.l_pole = Vec3(-0.72, -0.58, 0.08).normalized()
            p.torso_yaw = 0.24
            p.torso_pitch = 0.10
            p.torso_roll = 0.07
            p.left_lock_weight = 1.0
            p.left_grip_local = scale_grip(profile["left_grip_local"])
        elif profile["mass_factor"] >= 1.45:
            # Heavy Vom-Tag diagonal descending cleave!
            p.r_pos = eval_arc5(base_r_pos, Vec3(0.36, 0.02, 0.26), Vec3(0.08, -0.18, 0.40), Vec3(-0.26, -0.36, 0.32), base_r_pos, u, 0.30, 0.56, 0.80, 1.90)
            p.r_rot = eval_arc5(base_r_rot, Vec3(0.52, 0.50, -0.78), Vec3(-0.36, -0.28, 0.48), Vec3(-0.56, -0.94, 1.18), base_r_rot, u, 0.30, 0.56, 0.80, 1.95)
            p.r_pole = Vec3(0.76, -0.32, 0.20).normalized()
            p.l_pole = Vec3(-0.64, -0.64, 0.14).normalized()
            p.torso_yaw = 0.26
            p.torso_pitch = 0.12
            p.torso_roll = 0.09
            p.left_lock_weight = 1.0
            p.left_grip_local = scale_grip(profile["left_grip_local"])
        else:
            # Crisp diagonal R->L kesa-giri / cavalry slash!
            p.r_pos = eval_arc5(base_r_pos, Vec3(0.38, -0.04, 0.28), Vec3(0.08, -0.18, 0.42), Vec3(-0.28, -0.34, 0.34), base_r_pos, u, 0.27, 0.54, 0.76, 1.85)
            p.r_rot = eval_arc5(base_r_rot, Vec3(0.34, 0.64, -0.82), Vec3(-0.38, -0.36, 0.56), Vec3(-0.36, -1.04, 1.18), base_r_rot, u, 0.27, 0.54, 0.76, 1.95)
            p.l_pos = Vec3(-0.28, -0.32, 0.34)
            p.l_rot = Vec3(0.22, 0.30, -0.18)
            p.r_pole = Vec3(0.70, -0.38, 0.22).normalized()
            p.l_pole = Vec3(-0.68, -0.72, 0.08).normalized()
            p.torso_yaw = 0.26
            p.torso_pitch = 0.09
            p.torso_roll = 0.08
            p.left_lock_weight = 1.0 if two_h else 0.0
            p.left_grip_local = scale_grip(profile["left_grip_local"])
        p.r_clav_pro = 0.18
        p.l_clav_pro = 0.12 if two_h else -0.06

    elif mode == "specialty":
        if long_shaft:
            # Polearm TRUE SLIDING-SHAFT SPEAR THRUST (u = 0.48 peak extension!)
            # Right hand drives forward while left hand slides along the shaft to gripSlideMinY!
            p.r_pos = Vec3(0.18, -0.28, 0.16)
            p.r_rot = Vec3(-1.18, 0.18, 0.22)
            p.r_pole = Vec3(0.68, -0.62, -0.16).normalized()
            p.l_pole = Vec3(-0.68, -0.68, -0.06).normalized()
            p.torso_yaw = 0.22
            p.torso_pitch = 0.12
            p.r_clav_pro = 0.24
            p.l_clav_pro = 0.22
            p.left_lock_weight = 1.0
            # Left hand slid smoothly back along shaft toward right hand as spear drives forward!
            p.left_grip_local = Vec3(0.0, profile["grip_slide_min_y"] * scale_y, -0.06)
        elif profile["mass_factor"] >= 1.25:
            # Heavy / Hacker 2H OVERHEAD CRUSHING CLEAVE (mid-drop u = 0.44!)
            p.r_pos = Vec3(0.08, -0.06, 0.40)
            p.r_rot = Vec3(-0.42, -0.08, 0.10)
            p.r_pole = Vec3(0.76, -0.14, 0.28).normalized()
            p.l_pole = Vec3(-0.74, -0.20, 0.26).normalized()
            p.torso_pitch = 0.16
            p.torso_yaw = 0.04
            p.r_clav_elev = 0.14
            p.l_clav_elev = 0.12
            p.r_clav_pro = 0.20
            p.l_clav_pro = 0.18
            p.left_lock_weight = 1.0
            p.left_grip_local = scale_grip(profile["left_grip_local"])
        else:
            # Katana / Sabre / Short Blade / Blunt FORWARD THRUST LUNGE (u = 0.48!)
            p.r_pos = Vec3(0.12, -0.18, 0.44)
            p.r_rot = Vec3(-1.28, -0.08, 0.10)
            p.l_pos = Vec3(-0.24, -0.34, 0.30)
            p.l_rot = Vec3(0.24, 0.28, -0.18)
            p.r_pole = Vec3(0.62, -0.58, -0.12).normalized()
            p.l_pole = Vec3(-0.72, -0.72, -0.14).normalized()
            p.torso_yaw = 0.22
            p.torso_pitch = 0.12
            p.r_clav_pro = 0.24
            p.l_clav_pro = 0.14 if two_h else -0.10
            p.left_lock_weight = 1.0 if two_h else 0.0
            p.left_grip_local = scale_grip(profile["left_grip_local"])

    return p


# ---------------------------------------------------------------------------
# Exact Port of fp_viewmodel.cpp Melee Rig + 3D Weapon-Locked Left-Hand IK
# ---------------------------------------------------------------------------
def apply_melee_rig(
    skel: OgreSkeleton,
    pose: MeleePose,
    using_fp_view: bool = True,
    vm_height_offset: float = -0.80,
    vm_forward_offset: float = 1.60,
    eye_up_offset: float = 2.10,
    eye_forward: float = 0.80,
) -> dict:
    """
    Matches src/camera/fp_viewmodel.cpp VERBATIM for melee weapons:
      - M2K = 9.0u/m
      - vmUserOff = (0, vmHeightOffset * 0.08, vmForwardOffset * 0.05) in 1P
      - qHandBase = Quat::FromBasis(fOrth, uOrth, rOrth)
      - qGripCant = Quat::FromAxisAngle(rOrth, -0.22f)
      - qAction   = R_f(-rot.z * 0.68) * R_u(rot.y * 0.72) * R_r(rot.x * 0.85)
      - Bip01 Prop2 melee alignment = handOri * Quat::FromAxisAngle({0, 1, 0}, +PI/2)
      - REAL 3D Weapon-Locked Left-Hand IK: solves Bip01 L Hand DIRECTLY onto
        livePropPos + livePropOri.Rotate(pose.left_grip_local)!
    """
    skel.reset_all()

    b_head = skel.get("Bip01 Head")
    b_spine1 = skel.get("Bip01 Spine1")
    b_spine2 = skel.get("Bip01 Spine2")
    b_r_clav = skel.get("Bip01 R Clavicle")
    b_r_upper = skel.get("Bip01 R UpperArm")
    b_r_fore = skel.get("Bip01 R Forearm")
    b_r_hand = skel.get("Bip01 R Hand")
    b_l_clav = skel.get("Bip01 L Clavicle")
    b_l_upper = skel.get("Bip01 L UpperArm")
    b_l_fore = skel.get("Bip01 L Forearm")
    b_l_hand = skel.get("Bip01 L Hand")
    b_prop2 = skel.get("Bip01 Prop2")

    f_orth = Vec3(0.0, 0.0, 1.0)
    u_orth = Vec3(0.0, 1.0, 0.0)
    r_orth = f_orth.cross(u_orth).normalized()  # (-1, 0, 0)

    head_pos = b_head.derived_pos if b_head else Vec3(-0.04, 17.42, 0.14)
    eye_pos = head_pos + Vec3(0.0, eye_up_offset, 0.0) + f_orth * eye_forward

    M2K = 9.0
    tp_width_scale = 1.0 if using_fp_view else 1.04
    tp_anchor_off = Vec3() if using_fp_view else Vec3(0.0, -1.65, -0.30)
    anchor_skel = eye_pos + tp_anchor_off

    def view_to_skel_pos(vp: Vec3) -> Vec3:
        return (
            anchor_skel
            + r_orth * (vp.x * M2K * tp_width_scale)
            + u_orth * (vp.y * M2K)
            + f_orth * (vp.z * M2K)
        )

    def view_dir_to_skel(vd: Vec3) -> Vec3:
        return (r_orth * vd.x + u_orth * vd.y + f_orth * vd.z).normalized()

    # 1. Spine cascade (Spine1 32% + Spine2 68%)
    coil_scale = 1.00 if using_fp_view else 1.20
    total_pitch = clamp(pose.torso_pitch * coil_scale, -0.62, 0.62)
    total_yaw = clamp(pose.torso_yaw * coil_scale, -0.58, 0.58)
    total_roll = clamp(pose.torso_roll * coil_scale, -0.26, 0.26)
    for bone, frac in ((b_spine1, 0.32), (b_spine2, 0.68)):
        if bone is not None:
            q_s = (
                Quat.from_axis_angle(u_orth, total_yaw * frac)
                * Quat.from_axis_angle(f_orth, total_roll * frac)
                * Quat.from_axis_angle(r_orth, total_pitch * frac)
            )
            skel.rotate_quat_world(bone, q_s)
    skel.update_transforms()

    # Melee vmUserOff from fp_viewmodel.cpp line 722
    vm_user_off = (
        Vec3(0.0, vm_height_offset * 0.08, vm_forward_offset * 0.05)
        if using_fp_view
        else Vec3(0.0, 0.0, 0.06)
    )
    r_hand_target = view_to_skel_pos(pose.r_pos + vm_user_off)
    l_hand_target = view_to_skel_pos(pose.l_pos + vm_user_off)

    # 2. Clavicle kinematics
    def apply_clavicle(clav, upper, mid, end, target, base_elev, base_pro, side_sign):
        if not (clav and upper and mid and end):
            return
        p_u, p_m, p_e = upper.derived_pos, mid.derived_pos, end.derived_pos
        arm_len = (p_m - p_u).length() + (p_e - p_m).length()
        to_t = target - p_u
        reach_ratio = (to_t.length() / arm_len) if arm_len > 0.5 else 0.0
        reach_boost = clamp((reach_ratio - 0.78) * 0.55, 0.0, 0.22)
        elev = clamp(base_elev + clamp(to_t.dot(u_orth) / max(arm_len, 1.0), -0.3, 0.6) * 0.26, -0.24, 0.36)
        pro = clamp(base_pro + reach_boost, -0.26, 0.34)
        q_clav = (
            Quat.from_axis_angle(u_orth, side_sign * pro)
            * Quat.from_axis_angle(f_orth, -side_sign * elev)
        )
        skel.rotate_quat_world(clav, q_clav)

    apply_clavicle(b_r_clav, b_r_upper, b_r_fore, b_r_hand, r_hand_target, pose.r_clav_elev, pose.r_clav_pro, +1.0)
    skel.update_transforms()

    # 3. Right Arm 2-Bone IK + Deterministic Melee Hand Orientation
    r_pole = view_dir_to_skel(pose.r_pole)
    solve_two_bone_ik(skel, b_r_upper, b_r_fore, b_r_hand, r_hand_target, r_pole)

    if b_r_fore is not None and b_r_hand is not None:
        fa_axis = (b_r_hand.derived_pos - b_r_fore.derived_pos).normalized()
        if fa_axis.length_sq() > 0.5:
            fore_roll = -pose.r_rot.z * 0.28
            skel.rotate_quat_world(b_r_fore, Quat.from_axis_angle(fa_axis, fore_roll))
            skel.update_transforms()

    if b_r_hand is not None:
        q_hand_base = Quat.from_basis(f_orth, u_orth, r_orth)
        q_grip_cant = Quat.from_axis_angle(r_orth, -0.22)
        q_action = (
            Quat.from_axis_angle(f_orth, -pose.r_rot.z * 0.68)
            * Quat.from_axis_angle(u_orth, pose.r_rot.y * 0.72)
            * Quat.from_axis_angle(r_orth, pose.r_rot.x * 0.85)
        )
        target_r_ori = (q_action * q_grip_cant * q_hand_base).normalized()
        q_delta_r = (target_r_ori * b_r_hand.derived_ori.inverse()).normalized()
        skel.rotate_quat_world(b_r_hand, q_delta_r)
        skel.update_transforms()

    # 4. Weld Bip01 Prop2 to Bip01 R Hand with +90 deg Y MELEE BLADE ALIGNMENT!
    #    (+Y = tip, +Z = cutting edge -> +fOrth!)
    prop_pos = b_r_hand.derived_pos if b_r_hand else r_hand_target
    prop_ori = (
        (b_r_hand.derived_ori * Quat.from_axis_angle(Vec3(0.0, 1.0, 0.0), PI * 0.5)).normalized()
        if b_r_hand
        else Quat.identity()
    )
    if b_prop2 is not None and b_r_hand is not None:
        skel.translate_world(b_prop2, prop_pos - b_prop2.derived_pos)
        delta_q = (prop_ori * b_prop2.derived_ori.inverse()).normalized()
        skel.rotate_quat_world(b_prop2, delta_q)
        skel.update_transforms()
        prop_pos = b_prop2.derived_pos
        prop_ori = b_prop2.derived_ori

    # 5. Compute REAL 3D Weapon-Locked Left-Hand Grip Point in Skeleton Space!
    grip_skel = prop_pos + prop_ori.rotate(pose.left_grip_local)
    eff_l_target = l_hand_target
    if pose.left_lock_weight > 0.01:
        eff_l_target = lerp_v(l_hand_target, grip_skel, pose.left_lock_weight)

    # Apply left clavicle toward actual left target so left shoulder reaches naturally!
    apply_clavicle(b_l_clav, b_l_upper, b_l_fore, b_l_hand, eff_l_target, pose.l_clav_elev, pose.l_clav_pro, -1.0)
    skel.update_transforms()

    # Soft anatomical reach clamp (97.5% of L1 + L2) to avoid hyper-extension
    if b_l_upper and b_l_fore and b_l_hand:
        l_sh = b_l_upper.derived_pos
        max_l = ((b_l_fore.derived_pos - l_sh).length() + (b_l_hand.derived_pos - b_l_fore.derived_pos).length()) * 0.975
        d_l = eff_l_target - l_sh
        dl = d_l.length()
        if dl > max_l and max_l > 1.0:
            eff_l_target = l_sh + d_l * (max_l / dl)

    # 6. Left Arm 2-Bone IK + Weapon-Aligned Palm Orientation
    l_pole = view_dir_to_skel(pose.l_pole)
    solve_two_bone_ik(skel, b_l_upper, b_l_fore, b_l_hand, eff_l_target, l_pole)

    if b_l_fore is not None and b_l_hand is not None:
        fa_axis = (b_l_hand.derived_pos - b_l_fore.derived_pos).normalized()
        if fa_axis.length_sq() > 0.5:
            fore_roll = (pose.left_palm_roll * 0.45) if pose.left_lock_weight > 0.5 else (0.12 - pose.l_rot.z * 0.14)
            skel.rotate_quat_world(b_l_fore, Quat.from_axis_angle(fa_axis, fore_roll))
            skel.update_transforms()

    if b_l_hand is not None:
        if pose.left_lock_weight > 0.5:
            # Orient left hand directly around the 3D weapon handle/shaft!
            shaft_up = prop_ori.rotate(Vec3(0.0, 1.0, 0.0)).normalized()
            edge_fwd = prop_ori.rotate(Vec3(0.0, 0.0, 1.0)).normalized()
            # Fingers wrap around shaft (+X along edge_fwd), thumb-down along -shaft_up
            l_side = edge_fwd.cross(-shaft_up).normalized()
            if l_side.length_sq() < 0.5:
                l_side = (-r_orth)
            q_grip_l = Quat.from_basis(edge_fwd, -shaft_up, l_side)
            q_roll = Quat.from_axis_angle(shaft_up, pose.left_palm_roll)
            target_l_ori = (q_roll * q_grip_l).normalized()
        else:
            q_l_base = Quat.from_basis(f_orth, -u_orth, -r_orth)
            q_l_act = (
                Quat.from_axis_angle(f_orth, 0.16 - pose.l_rot.z * 0.35)
                * Quat.from_axis_angle(u_orth, pose.l_rot.y * 0.42)
                * Quat.from_axis_angle(r_orth, pose.l_rot.x * 0.45)
            )
            target_l_ori = (q_l_act * q_l_base).normalized()
        q_delta_l = (target_l_ori * b_l_hand.derived_ori.inverse()).normalized()
        skel.rotate_quat_world(b_l_hand, q_delta_l)
        skel.update_transforms()

    return {
        "eye_pos": eye_pos,
        "head_pos": head_pos,
        "f_orth": f_orth,
        "u_orth": u_orth,
        "r_orth": r_orth,
        "r_target": r_hand_target,
        "l_target": eff_l_target,
        "r_actual": b_r_hand.derived_pos if b_r_hand else r_hand_target,
        "l_actual": b_l_hand.derived_pos if b_l_hand else eff_l_target,
        "prop_pos": prop_pos,
        "prop_ori": prop_ori,
        "grip_skel": grip_skel,
        "left_lock_weight": pose.left_lock_weight,
    }


# ---------------------------------------------------------------------------
# Shaded Melee Weapon Mesh Triangulation (with Distinct Handle / Guard / Blade Colors!)
# ---------------------------------------------------------------------------
def build_melee_mesh_tris(
    mesh: OgreMesh,
    pos: Vec3,
    ori: Quat,
    scale_y: float = 1.0,
    is_long_shaft: bool = False,
    grip_local: Optional[Vec3] = None,
    show_grip_marker: bool = False,
) -> List[tuple]:
    """Transform real Kenshi melee .mesh into skeleton space with material-aware part shading."""
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = ori.to_mat3()
    px, py, pz = pos.x, pos.y, pos.z

    scaled_verts = [(vx, vy * scale_y, vz) for (vx, vy, vz) in mesh.verts]
    xformed = [
        (
            px + m00 * vx + m01 * vy + m02 * vz,
            py + m10 * vx + m11 * vy + m12 * vz,
            pz + m20 * vx + m21 * vy + m22 * vz,
        )
        for (vx, vy, vz) in scaled_verts
    ]

    mn, mx, _ = mesh.bounds()
    max_y_s = mx[1] * scale_y

    # Distinct visual coding so handle wrap, guard, shaft, spine, and razor edge read instantly!
    c_handle = (118, 74, 46)     # Leather / wood tsuka / shaft wrap
    c_guard = (178, 152, 92)     # Brass / bronze tsuba or crossguard
    c_blade = (182, 194, 210)    # Forged steel blade body
    c_edge = (228, 238, 250)     # Bright honed cutting edge (+Z side!)
    ol_dark = (36, 40, 48)

    # Determine shaft-to-blade cutoff for polearms vs swords
    shaft_top_y = max_y_s * 0.42 if is_long_shaft else 0.72 * scale_y
    if is_long_shaft and max_y_s > 13.5:
        # Staff has uniform thickness all the way to tip; naginata/polearm gets thin blade in X
        thin_vs = [vy for (vx, vy, vz) in scaled_verts if vy > 2.5 and abs(vx) < 0.12]
        if thin_vs:
            shaft_top_y = min(thin_vs) - 0.35
        else:
            shaft_top_y = max_y_s + 1.0  # Pure wooden staff!

    out = []
    for i0, i1, i2 in mesh.tris:
        v0, v1, v2 = scaled_verts[i0], scaled_verts[i1], scaled_verts[i2]
        my = (v0[1] + v1[1] + v2[1]) / 3.0
        mx_a = abs((v0[0] + v1[0] + v2[0]) / 3.0)
        mz = (v0[2] + v1[2] + v2[2]) / 3.0
        if is_long_shaft:
            if my < shaft_top_y:
                col = c_handle
            elif my < shaft_top_y + 0.75:
                col = c_guard
            else:
                col = c_edge if mz > 0.12 else c_blade
        else:
            if my < 0.58 * scale_y:
                col = c_handle
            elif my < 1.38 * scale_y and (mx_a > 0.18 or abs(mz) > 0.48):
                col = c_guard
            else:
                col = c_edge if mz > 0.16 else c_blade
        out.append((xformed[i0], xformed[i1], xformed[i2], col, ol_dark))

    # Optional tiny bright cyan grip-target diamond so 3D left-hand lock is verifiable at a glance
    if show_grip_marker and grip_local is not None:
        gp = pos + ori.rotate(grip_local)
        r = 0.22
        pts = [
            (gp + Vec3(r, 0, 0)).tuple(),
            (gp + Vec3(-r, 0, 0)).tuple(),
            (gp + Vec3(0, r, 0)).tuple(),
            (gp + Vec3(0, -r, 0)).tuple(),
            (gp + Vec3(0, 0, r)).tuple(),
            (gp + Vec3(0, 0, -r)).tuple(),
        ]
        c_mk = (70, 255, 220)
        for a, b, c in (
            (0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4),
            (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5),
        ):
            out.append((pts[a], pts[b], pts[c], c_mk, (10, 90, 80)))

    return out


# ---------------------------------------------------------------------------
# 6-Panel Studio Renderer & Telemetry Reporter
# ---------------------------------------------------------------------------
def render_melee_sheet(
    wkey: str,
    skel: OgreSkeleton,
    args,
) -> dict:
    wk = wkey.lower()
    if wk in MELEE_PRESETS:
        preset = MELEE_PRESETS[wk]
        label = preset["label"]
        arch_key = preset["archetype"]
        profile = MELEE_PROFILES[arch_key]
        mesh_path = os.path.join(MELEE_MESH_DIR, preset["mesh"])
        scale_y = preset["scale_y"]
    else:
        mesh_path = wkey if os.path.isabs(wkey) else os.path.join(MELEE_MESH_DIR, wkey)
        label = os.path.basename(mesh_path)
        arch_key = "katana"
        profile = MELEE_PROFILES[arch_key]
        scale_y = 1.0

    mesh = parse_ogre_mesh(mesh_path)
    mn, mx, _ = mesh.bounds()
    len_y = (mx[1] - mn[1]) * scale_y

    font_title = load_font(15, mono=False)
    font_sub = load_font(12, mono=True)
    font_sm = load_font(11, mono=True)

    spec_label = (
        "5. 1P SLIDING SPEAR THRUST"
        if profile["is_long_shaft"]
        else ("5. 1P OVERHEAD CLEAVE" if profile["mass_factor"] >= 1.25 else "5. 1P THRUST LUNGE")
    )

    pw, ph = 640, 420
    panels_spec = [
        ("1. 1P READY STANCE (FOV 85)",         "ready",     85.0, True),
        ("2. 1P SPRINT RUN - MID-STRIDE",       "sprint",    90.0, True),
        ("3. 1P BLOCK / GUARD",                 "block",     85.0, True),
        ("4. 1P COMBO HIT 1 (MID-SWING)",       "swing1",    85.0, True),
        (spec_label,                            "specialty", 85.0, True),
        ("6. 3P SIDE / OVER-SHOULDER SILHOUETTE", "tp_ready", 48.0, False),
    ]

    print("=" * 102)
    print(f"MELEE STUDIO: {label} | Archetype={arch_key.upper()} ({profile['display_name']}) | "
          f"2H={profile['is_two_handed']} LongShaft={profile['is_long_shaft']}")
    print(f"  Mesh Y:[{mn[1]*scale_y:+.2f}, {mx[1]*scale_y:+.2f}] (len={len_y:.2f}u) | "
          f"LeftGripLocal={profile['left_grip_local']} | GuardGrip={profile['left_guard_grip_local']}")
    print("-" * 102)

    rendered_panels = []
    ready_telemetry = {}

    for title, mode, fov_deg, is_fp in panels_spec:
        pose = compute_melee_pose(mode, profile, scale_y=scale_y)
        info = apply_melee_rig(
            skel,
            pose,
            using_fp_view=is_fp,
            vm_height_offset=args.vm_height,
            vm_forward_offset=args.vm_forward,
            eye_up_offset=args.eye_up,
            eye_forward=args.eye_fwd,
        )

        tris = build_skeleton_geometry(skel, include_head_and_legs=(not is_fp))
        p_pos = info["prop_pos"]
        p_ori = info["prop_ori"]

        tris.extend(
            build_melee_mesh_tris(
                mesh,
                p_pos,
                p_ori,
                scale_y=scale_y,
                is_long_shaft=profile["is_long_shaft"],
                grip_local=pose.left_grip_local,
                show_grip_marker=(pose.left_lock_weight > 0.5),
            )
        )

        # Telemetry metrics
        eye = info["eye_pos"]
        f_orth = info["f_orth"]
        edge_world = p_ori.rotate(Vec3(0.0, 0.0, 1.0)).normalized()
        edge_fwd_dot = edge_world.dot(f_orth)

        r_err = (info["r_actual"] - info["r_target"]).length()
        l_err = (info["l_actual"] - info["l_target"]).length()
        l_grip_err = (
            (info["l_actual"] - info["grip_skel"]).length()
            if pose.left_lock_weight > 0.5
            else -1.0
        )

        # Forward clearance relative to camera eye (nearClip = 0.55u)
        hilt_f = (p_pos - eye).dot(f_orth)
        all_f = [
            ((p_pos + p_ori.rotate(Vec3(vx, vy * scale_y, vz))) - eye).dot(f_orth)
            for (vx, vy, vz) in mesh.verts
        ]
        butt_min_f = min(all_f) if all_f else hilt_f
        # For polearms, rear shaft tucks past the right hip off-screen; report HiltF & ButtMinF cleanly!
        clear_val = hilt_f if profile["is_long_shaft"] else butt_min_f
        clear_lbl = "HiltF" if profile["is_long_shaft"] else "ButtMinF"

        grip_str = f"{l_grip_err:.3f}u" if l_grip_err >= 0.0 else "1H-free"
        print(
            f"  {title:39s} | LHand-Grip={grip_str:7s} | EdgeFwd={edge_fwd_dot:+.2f} | "
            f"IK=({r_err:.2f},{l_err:.2f}) | {clear_lbl}={clear_val:+.2f}u (HiltF={hilt_f:+.2f}u)"
        )

        if mode == "ready":
            ready_telemetry = {
                "weapon": wk,
                "label": label,
                "archetype": arch_key,
                "l_grip_err": l_grip_err,
                "edge_fwd_dot": edge_fwd_dot,
                "r_err": r_err,
                "l_err": l_err,
                "hilt_f": hilt_f,
                "butt_min_f": butt_min_f,
                "clear_val": clear_val,
                "is_long_shaft": profile["is_long_shaft"],
            }

        if is_fp:
            panel_img = render_perspective_panel(
                pw, ph, tris,
                cam_pos=eye,
                cam_fwd=info["f_orth"],
                cam_up=info["u_orth"],
                fov_y_deg=fov_deg,
                near_clip=0.55,
                draw_reticle=True,
                draw_horizon=True,
            )
        else:
            # Crisp 3P heroic three-quarter side/over-shoulder silhouette camera
            cam_3p_pos = Vec3(-21.0, 17.5, -10.5)
            look_at = Vec3(-0.5, 13.5, 3.0)
            panel_img = render_perspective_panel(
                pw, ph, tris,
                cam_pos=cam_3p_pos,
                cam_fwd=(look_at - cam_3p_pos).normalized(),
                cam_up=Vec3(0.0, 1.0, 0.0),
                fov_y_deg=fov_deg,
                near_clip=0.55,
                draw_reticle=False,
                draw_horizon=False,
            )

        pdraw = ImageDraw.Draw(panel_img)
        pdraw.rectangle([0, 0, pw, 28], fill=(14, 17, 24))
        pdraw.text((10, 5), title, fill=(242, 245, 250), font=font_title)

        pdraw.rectangle([0, ph - 24, pw, ph], fill=(14, 17, 24))
        footer = (
            f"L-Grip={grip_str} | EdgeFwd={edge_fwd_dot:+.2f} | IK={r_err:.2f}/{l_err:.2f} | "
            f"{clear_lbl}={clear_val:+.2f}u"
        )
        pdraw.text((10, ph - 19), footer, fill=(175, 225, 245), font=font_sm)
        pdraw.rectangle([0, 0, pw - 1, ph - 1], outline=(78, 86, 102), width=1)
        rendered_panels.append(panel_img)

    # Assemble 3x2 Contact Sheet
    header_h = 48
    sheet = Image.new("RGB", (pw * 3, ph * 2 + header_h), (14, 16, 22))
    sdraw = ImageDraw.Draw(sheet)
    sdraw.text(
        (16, 6),
        f"KENSHI MELEE 1P/3P STUDIO  |  {label}  |  Archetype: {profile['display_name']}",
        fill=(255, 232, 165),
        font=font_title,
    )
    sdraw.text(
        (16, 27),
        f"Mesh Y:[{mn[1]*scale_y:+.2f},{mx[1]*scale_y:+.2f}] (len={len_y:.2f}u) | 2H={profile['is_two_handed']} | "
        f"LeftGrip={profile['left_grip_local']} | Blue=R Arm, Olive=L Arm, Cyan=3D Grip Lock, Bright Steel=+Z Edge",
        fill=(185, 196, 212),
        font=font_sub,
    )
    for idx, pimg in enumerate(rendered_panels):
        col = idx % 3
        row = idx // 3
        sheet.paste(pimg, (col * pw, header_h + row * ph))

    safe_wk = wk.replace("/", "_").replace(".mesh", "")
    out_path = os.path.join(args.out_dir, f"melee_sheet_{safe_wk}.png")
    sheet.save(out_path)
    ready_telemetry["sheet_path"] = out_path
    return ready_telemetry


def main():
    t0 = time.perf_counter()
    parser = argparse.ArgumentParser(description="Kenshi Melee Offline 3D Visual Verification Studio")
    parser.add_argument(
        "--weapon",
        default="katana",
        help=f"Weapon preset ({', '.join(MELEE_PRESETS.keys())}) or path to .mesh file",
    )
    parser.add_argument("--core", action="store_true", help="Render the 6 core archetype sheets")
    parser.add_argument("--all", action="store_true", help="Render all 12 representative melee weapons")
    parser.add_argument("--out-dir", default=DEFAULT_OUT_DIR, help="Output directory for PNG contact sheets")
    parser.add_argument("--vm-height", type=float, default=-0.80, help="cfg.vmHeightOffset (default -0.80)")
    parser.add_argument("--vm-forward", type=float, default=1.60, help="cfg.vmForwardOffset (default 1.60)")
    parser.add_argument("--eye-up", type=float, default=2.10, help="cfg.eyeUpOffset (default 2.10)")
    parser.add_argument("--eye-fwd", type=float, default=0.80, help="cfg.eyeForward (default 0.80)")
    args = parser.parse_args()

    os.makedirs(args.out_dir, exist_ok=True)
    skel = parse_ogre_skeleton(SKELETON_PATH)

    if args.all:
        targets = ALL_REPRESENTATIVE_SET
    elif args.core:
        targets = DEFAULT_CORE_SET
    else:
        targets = [w.strip() for w in args.weapon.split(",") if w.strip()]

    results = []
    for wk in targets:
        results.append(render_melee_sheet(wk, skel, args))

    print("\n" + "=" * 102)
    print("MELEE STUDIO VERIFICATION SUMMARY (1P READY STANCE)")
    print("=" * 102)
    for r in results:
        ok_grip = "PASS" if (r["l_grip_err"] < 0 or r["l_grip_err"] < 0.08) else "WARN"
        ok_ik = "PASS" if (r["r_err"] < 0.08 and r["l_err"] < 0.08) else "WARN"
        ok_clr = "PASS" if (r["clear_val"] > 0.55) else "FAIL"
        gtxt = f"{r['l_grip_err']:.3f}u" if r["l_grip_err"] >= 0 else "1H-free"
        print(
            f"  {r['label']:34s} | L-Grip={gtxt:7s} [{ok_grip}] | EdgeFwd={r['edge_fwd_dot']:+.2f} | "
            f"IK=({r['r_err']:.2f},{r['l_err']:.2f}) [{ok_ik}] | Clear={r['clear_val']:+5.2f}u [{ok_clr}]"
        )
        print(f"      -> {r['sheet_path']}")
    print("=" * 102)
    print(f"[TIME] Total melee studio runtime: {time.perf_counter() - t0:.2f}s")


if __name__ == "__main__":
    main()
