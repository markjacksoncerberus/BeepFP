#!/usr/bin/env python3
"""
Offline 3D Visual Verification Studio for Kenshi First-Person / Third-Person Crossbow Rig.

Parses REAL Ogre 1.4/1.8/1.10 binary `.mesh` and `.skeleton` files directly from Kenshi's
data directory and renders shaded 1P + 3P contact sheets and orthographic mesh diagnostics
using the EXACT 2-Bone Soft-Knee IK, Spine Cascade, Clavicle Kinematics, Deterministic
Quaternion Hand Orientation, and Bip01 Prop1 Weld math from:
  - src/camera/fp_viewmodel.cpp
  - src/viewmodel/fp_animator.cpp
  - src/camera/fp_camera.cpp
  - src/core/config.h

Zero external dependencies beyond Python standard library + Pillow (PIL).
"""

import argparse
import math
import os
import struct
import sys
import time
from typing import Dict, List, Optional, Tuple

from PIL import Image, ImageDraw, ImageFont

# ---------------------------------------------------------------------------
# Default Kenshi Asset Paths & Weapon Presets
# ---------------------------------------------------------------------------
KENSHI_DATA = os.environ.get(
    "KENSHI_DATA",
    os.path.expanduser("~/.local/share/Steam/steamapps/common/Kenshi/data"),
)
CROSSBOW_DIR = os.path.join(KENSHI_DATA, "items/weapons/crossbow")
SKELETON_PATH = os.path.join(KENSHI_DATA, "character/meshes/male_skeleton/male_skeleton.skeleton")

DEFAULT_OUT_DIR = os.environ.get("BEEPFP_OUT_DIR", os.path.join(os.getcwd(), "out"))

WEAPON_PRESETS = {
    "toothpick": {
        "profile_id": "toothpick",
        "label": "Tooth-Pick / Junkbow",
        "body": "Tooth-Pick.mesh",
        "loaded": "Tooth-Pick LOADED.mesh",
        "unloaded": "Tooth-Pick UNLOADED.mesh",
        "bolt": "Toothpick Bolt.mesh",
    },
    "junkbow": {
        "profile_id": "toothpick",
        "label": "Junkbow (Tooth-Pick)",
        "body": "Tooth-Pick.mesh",
        "loaded": "Tooth-Pick LOADED.mesh",
        "unloaded": "Tooth-Pick UNLOADED.mesh",
        "bolt": "Toothpick Bolt.mesh",
    },
    "ranger": {
        "profile_id": "ranger",
        "label": "Ranger",
        "body": "Handheld Crossbow.mesh",
        "loaded": "Handheld Crossbow_Loaded.mesh",
        "unloaded": "Handheld Crossbow_Unloaded.mesh",
        "bolt": "HandHeld Crossbow Bolt.mesh",
    },
    "handheld": {
        "profile_id": "ranger",
        "label": "Ranger (Handheld Crossbow)",
        "body": "Handheld Crossbow.mesh",
        "loaded": "Handheld Crossbow_Loaded.mesh",
        "unloaded": "Handheld Crossbow_Unloaded.mesh",
        "bolt": "HandHeld Crossbow Bolt.mesh",
    },
    "oldworld_mk1": {
        "profile_id": "oldworld_mk1",
        "label": "Oldworld Bow MkI",
        "body": "Crossbow01.mesh",
        "loaded": "crossbow01_drawn.mesh",
        "unloaded": "Crossbow01_slack.mesh",
        "bolt": "bolt02.mesh",
    },
    "crossbow01": {
        "profile_id": "oldworld_mk1",
        "label": "Oldworld Bow MkI (Crossbow01)",
        "body": "Crossbow01.mesh",
        "loaded": "crossbow01_drawn.mesh",
        "unloaded": "Crossbow01_slack.mesh",
        "bolt": "bolt02.mesh",
    },
    "oldworld_mk2": {
        "profile_id": "oldworld_mk2",
        "label": "Oldworld Bow MkII",
        "body": "crossbow02.mesh",
        "loaded": "crossbow02_drawn.mesh",
        "unloaded": "Crossbow02_slack.mesh",
        "bolt": "bolt02.mesh",
    },
    "spring_bat": {
        "profile_id": "spring_bat",
        "label": "Spring Bat",
        "body": "Spring-Bat.mesh",
        "loaded": "Spring-Bat_LOADED.mesh",
        "unloaded": "Spring-Bat_UNLOADED.mesh",
        "bolt": "Spring-Bat Chisel bolt.mesh",
    },
    "eagles_cross": {
        "profile_id": "eagles_cross",
        "label": "Eagle's Cross",
        "body": "Eagle's_Cross.mesh",
        "loaded": "Eagle's_Cross_Loaded.mesh",
        "unloaded": "Eagle's_Cross_Unloaded.mesh",
        "bolt": "Eagle's Cross  Bolt.mesh",
    },
}

CANONICAL_MODELS = [
    "toothpick",
    "ranger",
    "oldworld_mk1",
    "oldworld_mk2",
    "spring_bat",
    "eagles_cross",
]

# ---------------------------------------------------------------------------
# Per-Model Calibrated Profiles (1:1 parity with src/viewmodel/crossbow_profiles.h)
# ---------------------------------------------------------------------------
CROSSBOW_PROFILES = {
    "toothpick": {
        "display_name": "Tooth-Pick / Junkbow",
        "hip_r_pos": (0.185, -0.225, 0.360),
        "hip_l_pos": (0.025, -0.255, 0.455),
        "hip_r_rot": (-1.540, -0.060, 0.060),
        "hip_l_rot": (0.160, 0.340, -0.160),
        "ads_r_pos": (0.000, -0.255, 0.400),
        "ads_l_pos": (-0.024, -0.282, 0.452),
        "ads_r_rot": (-1.5708, 0.000, 0.000),
        "ads_l_rot": (0.180, 0.400, -0.140),
        "reload_r_pos": (0.085, -0.255, 0.325),
        "reload_l_pos": (0.035, -0.155, 0.445),
        "fp_hip_push": 1.45,
        "fp_ads_push": 3.90,
        "ads_fov_scale": 0.62,
        "recoil_kick_deg": 2.4,
        "recoil_back_z": -0.058,
        "recoil_pitch_up": 0.105,
        "muzzle_fwd_offset": 6.60,
        "muzzle_right_offset": 1.15,
        "muzzle_down_offset": 0.18,
    },
    "ranger": {
        "display_name": "Ranger",
        "hip_r_pos": (0.205, -0.220, 0.360),
        "hip_l_pos": (0.035, -0.258, 0.460),
        "hip_r_rot": (-1.540, -0.055, 0.060),
        "hip_l_rot": (0.160, 0.340, -0.160),
        "ads_r_pos": (0.0245, -0.238, 0.400),
        "ads_l_pos": (-0.005, -0.276, 0.448),
        "ads_r_rot": (-1.5708, 0.000, 0.000),
        "ads_l_rot": (0.180, 0.400, -0.140),
        "reload_r_pos": (0.095, -0.250, 0.325),
        "reload_l_pos": (0.045, -0.150, 0.445),
        "fp_hip_push": 1.50,
        "fp_ads_push": 3.85,
        "ads_fov_scale": 0.56,
        "recoil_kick_deg": 3.0,
        "recoil_back_z": -0.068,
        "recoil_pitch_up": 0.120,
        "muzzle_fwd_offset": 6.85,
        "muzzle_right_offset": 1.20,
        "muzzle_down_offset": 0.19,
    },
    "oldworld_mk1": {
        "display_name": "Oldworld Bow MkI",
        "hip_r_pos": (0.200, -0.265, 0.365),
        "hip_l_pos": (0.025, -0.290, 0.465),
        "hip_r_rot": (-1.540, -0.048, 0.055),
        "hip_l_rot": (0.160, 0.340, -0.160),
        "ads_r_pos": (0.005, -0.288, 0.400),
        "ads_l_pos": (-0.022, -0.305, 0.455),
        "ads_r_rot": (-1.5708, 0.000, 0.000),
        "ads_l_rot": (0.180, 0.400, -0.140),
        "reload_r_pos": (0.090, -0.295, 0.345),
        "reload_l_pos": (0.035, -0.185, 0.450),
        "fp_hip_push": 1.85,
        "fp_ads_push": 4.15,
        "ads_fov_scale": 0.52,
        "recoil_kick_deg": 3.6,
        "recoil_back_z": -0.078,
        "recoil_pitch_up": 0.140,
        "muzzle_fwd_offset": 7.35,
        "muzzle_right_offset": 1.25,
        "muzzle_down_offset": 0.22,
    },
    "oldworld_mk2": {
        "display_name": "Oldworld Bow MkII",
        "hip_r_pos": (0.200, -0.265, 0.370),
        "hip_l_pos": (0.025, -0.290, 0.468),
        "hip_r_rot": (-1.540, -0.048, 0.055),
        "hip_l_rot": (0.160, 0.340, -0.160),
        "ads_r_pos": (0.005, -0.286, 0.400),
        "ads_l_pos": (-0.022, -0.304, 0.456),
        "ads_r_rot": (-1.5708, 0.000, 0.000),
        "ads_l_rot": (0.180, 0.400, -0.140),
        "reload_r_pos": (0.090, -0.295, 0.350),
        "reload_l_pos": (0.035, -0.185, 0.455),
        "fp_hip_push": 1.90,
        "fp_ads_push": 4.25,
        "ads_fov_scale": 0.48,
        "recoil_kick_deg": 3.4,
        "recoil_back_z": -0.074,
        "recoil_pitch_up": 0.132,
        "muzzle_fwd_offset": 7.65,
        "muzzle_right_offset": 1.25,
        "muzzle_down_offset": 0.22,
    },
    "spring_bat": {
        "display_name": "Spring Bat",
        "hip_r_pos": (0.215, -0.238, 0.360),
        "hip_l_pos": (0.032, -0.270, 0.462),
        "hip_r_rot": (-1.540, -0.060, 0.060),
        "hip_l_rot": (0.160, 0.340, -0.160),
        "ads_r_pos": (0.000, -0.255, 0.400),
        "ads_l_pos": (-0.022, -0.284, 0.452),
        "ads_r_rot": (-1.5708, 0.000, 0.000),
        "ads_l_rot": (0.180, 0.400, -0.140),
        "reload_r_pos": (0.090, -0.265, 0.335),
        "reload_l_pos": (0.035, -0.165, 0.448),
        "fp_hip_push": 1.75,
        "fp_ads_push": 4.05,
        "ads_fov_scale": 0.58,
        "recoil_kick_deg": 4.2,
        "recoil_back_z": -0.088,
        "recoil_pitch_up": 0.165,
        "muzzle_fwd_offset": 6.95,
        "muzzle_right_offset": 1.30,
        "muzzle_down_offset": 0.20,
    },
    "eagles_cross": {
        "display_name": "Eagle's Cross",
        "hip_r_pos": (0.235, -0.335, 0.365),
        "hip_l_pos": (0.035, -0.338, 0.468),
        "hip_r_rot": (-1.540, -0.030, 0.050),
        "hip_l_rot": (0.160, 0.340, -0.160),
        "ads_r_pos": (0.000, -0.324, 0.390),
        "ads_l_pos": (-0.026, -0.332, 0.460),
        "ads_r_rot": (-1.5708, 0.000, 0.000),
        "ads_l_rot": (0.180, 0.400, -0.140),
        "reload_r_pos": (0.105, -0.350, 0.365),
        "reload_l_pos": (0.035, -0.235, 0.458),
        "fp_hip_push": 2.45,
        "fp_ads_push": 4.65,
        "ads_fov_scale": 0.42,
        "recoil_kick_deg": 4.6,
        "recoil_back_z": -0.096,
        "recoil_pitch_up": 0.178,
        "muzzle_fwd_offset": 9.40,
        "muzzle_right_offset": 1.35,
        "muzzle_down_offset": 0.24,
    },
}

PI = math.pi
DEG2RAD = PI / 180.0

# ---------------------------------------------------------------------------
# Exact Vec3 & Quat Math (1:1 parity with src/core/math.h)
# ---------------------------------------------------------------------------
class Vec3:
    __slots__ = ("x", "y", "z")

    def __init__(self, x: float = 0.0, y: float = 0.0, z: float = 0.0):
        self.x = float(x)
        self.y = float(y)
        self.z = float(z)

    def __add__(self, o: "Vec3") -> "Vec3":
        return Vec3(self.x + o.x, self.y + o.y, self.z + o.z)

    def __sub__(self, o: "Vec3") -> "Vec3":
        return Vec3(self.x - o.x, self.y - o.y, self.z - o.z)

    def __neg__(self) -> "Vec3":
        return Vec3(-self.x, -self.y, -self.z)

    def __mul__(self, s: float) -> "Vec3":
        return Vec3(self.x * s, self.y * s, self.z * s)

    def __rmul__(self, s: float) -> "Vec3":
        return Vec3(self.x * s, self.y * s, self.z * s)

    def __truediv__(self, s: float) -> "Vec3":
        return Vec3(self.x / s, self.y / s, self.z / s)

    def dot(self, o: "Vec3") -> float:
        return self.x * o.x + self.y * o.y + self.z * o.z

    def cross(self, o: "Vec3") -> "Vec3":
        return Vec3(
            self.y * o.z - self.z * o.y,
            self.z * o.x - self.x * o.z,
            self.x * o.y - self.y * o.x,
        )

    def length_sq(self) -> float:
        return self.x * self.x + self.y * self.y + self.z * self.z

    def length(self) -> float:
        return math.sqrt(self.x * self.x + self.y * self.y + self.z * self.z)

    def normalized(self, eps: float = 1e-6) -> "Vec3":
        l = self.length()
        return (self / l) if l > eps else Vec3(0.0, 0.0, 0.0)

    def tuple(self) -> Tuple[float, float, float]:
        return (self.x, self.y, self.z)

    def __repr__(self) -> str:
        return f"({self.x:.3f}, {self.y:.3f}, {self.z:.3f})"


class Quat:
    __slots__ = ("w", "x", "y", "z")

    def __init__(self, w: float = 1.0, x: float = 0.0, y: float = 0.0, z: float = 0.0):
        self.w = float(w)
        self.x = float(x)
        self.y = float(y)
        self.z = float(z)

    @staticmethod
    def identity() -> "Quat":
        return Quat(1.0, 0.0, 0.0, 0.0)

    @staticmethod
    def from_axis_angle(axis: Vec3, rad: float) -> "Quat":
        if axis.length_sq() < 1e-8:
            return Quat.identity()
        a = axis.normalized()
        h = rad * 0.5
        s = math.sin(h)
        return Quat(math.cos(h), a.x * s, a.y * s, a.z * s)

    @staticmethod
    def from_to_rotation(frm: Vec3, to: Vec3) -> "Quat":
        if frm.length_sq() < 1e-8 or to.length_sq() < 1e-8:
            return Quat.identity()
        f = frm.normalized()
        t = to.normalized()
        d = max(-1.0, min(1.0, f.dot(t)))
        if d > 0.9999:
            return Quat.identity()
        if d < -0.9999:
            axis = Vec3(1.0, 0.0, 0.0).cross(f)
            if axis.length_sq() < 1e-4:
                axis = Vec3(0.0, 1.0, 0.0).cross(f)
            return Quat.from_axis_angle(axis.normalized(), PI)
        c = f.cross(t)
        s = math.sqrt((1.0 + d) * 2.0)
        invs = 1.0 / s
        return Quat(s * 0.5, c.x * invs, c.y * invs, c.z * invs).normalized()

    @staticmethod
    def from_basis(x_axis: Vec3, y_axis: Vec3, z_axis: Vec3) -> "Quat":
        m00, m01, m02 = x_axis.x, y_axis.x, z_axis.x
        m10, m11, m12 = x_axis.y, y_axis.y, z_axis.y
        m20, m21, m22 = x_axis.z, y_axis.z, z_axis.z
        trace = m00 + m11 + m22
        if trace > 0.0:
            s = math.sqrt(trace + 1.0) * 2.0
            q = Quat(0.25 * s, (m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s)
        elif m00 > m11 and m00 > m22:
            s = math.sqrt(max(1e-8, 1.0 + m00 - m11 - m22)) * 2.0
            q = Quat((m21 - m12) / s, 0.25 * s, (m01 + m10) / s, (m02 + m20) / s)
        elif m11 > m22:
            s = math.sqrt(max(1e-8, 1.0 + m11 - m00 - m22)) * 2.0
            q = Quat((m02 - m20) / s, (m01 + m10) / s, 0.25 * s, (m12 + m21) / s)
        else:
            s = math.sqrt(max(1e-8, 1.0 + m22 - m00 - m11)) * 2.0
            q = Quat((m10 - m01) / s, (m02 + m20) / s, (m12 + m21) / s, 0.25 * s)
        return q.normalized()

    def __mul__(self, r: "Quat") -> "Quat":
        return Quat(
            self.w * r.w - self.x * r.x - self.y * r.y - self.z * r.z,
            self.w * r.x + self.x * r.w + self.y * r.z - self.z * r.y,
            self.w * r.y - self.x * r.z + self.y * r.w + self.z * r.x,
            self.w * r.z + self.x * r.y - self.y * r.x + self.z * r.w,
        )

    def normalized(self) -> "Quat":
        l = math.sqrt(self.w * self.w + self.x * self.x + self.y * self.y + self.z * self.z)
        if l < 1e-6:
            return Quat.identity()
        return Quat(self.w / l, self.x / l, self.y / l, self.z / l)

    def inverse(self) -> "Quat":
        n2 = self.w * self.w + self.x * self.x + self.y * self.y + self.z * self.z
        if n2 < 1e-8:
            return Quat.identity()
        inv = 1.0 / n2
        return Quat(self.w * inv, -self.x * inv, -self.y * inv, -self.z * inv)

    def rotate(self, v: Vec3) -> Vec3:
        qx, qy, qz, qw = self.x, self.y, self.z, self.w
        vx, vy, vz = v.x, v.y, v.z
        ux = qy * vz - qz * vy
        uy = qz * vx - qx * vz
        uz = qx * vy - qy * vx
        uux = qy * uz - qz * uy
        uuy = qz * ux - qx * uz
        uuz = qx * uy - qy * ux
        return Vec3(
            vx + 2.0 * (qw * ux + uux),
            vy + 2.0 * (qw * uy + uuy),
            vz + 2.0 * (qw * uz + uuz),
        )

    def to_mat3(self) -> Tuple[float, ...]:
        w, x, y, z = self.w, self.x, self.y, self.z
        xx, yy, zz = x * x, y * y, z * z
        xy, xz, yz = x * y, x * z, y * z
        wx, wy, wz = w * x, w * y, w * z
        return (
            1.0 - 2.0 * (yy + zz), 2.0 * (xy - wz),       2.0 * (xz + wy),
            2.0 * (xy + wz),       1.0 - 2.0 * (xx + zz), 2.0 * (yz - wx),
            2.0 * (xz - wy),       2.0 * (yz + wx),       1.0 - 2.0 * (xx + yy),
        )


def clamp(v: float, lo: float, hi: float) -> float:
    return lo if v < lo else (hi if v > hi else v)


def lerp_v(a: Vec3, b: Vec3, t: float) -> Vec3:
    t = clamp(t, 0.0, 1.0)
    return a + (b - a) * t


def smoother_step(e0: float, e1: float, x: float) -> float:
    t = clamp((x - e0) / max(1e-5, e1 - e0), 0.0, 1.0)
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def catmull_rom(p0: Vec3, p1: Vec3, p2: Vec3, p3: Vec3, t: float) -> Vec3:
    t = clamp(t, 0.0, 1.0)
    t2 = t * t
    t3 = t2 * t
    return (
        p1 * 2.0
        + (p2 - p0) * t
        + (p0 * 2.0 - p1 * 5.0 + p2 * 4.0 - p3) * t2
        + (-p0 + p1 * 3.0 - p2 * 3.0 + p3) * t3
    ) * 0.5


def eval_arc5(
    k0: Vec3, k1: Vec3, k2: Vec3, k3: Vec3, k4: Vec3,
    u: float, t1: float, t2: float, t3: float, strike_punch_exp: float = 1.65
) -> Vec3:
    u = clamp(u, 0.0, 1.0)
    if u <= t1:
        s = smoother_step(0.0, t1, u)
        return catmull_rom(k0 - (k1 - k0) * 0.35, k0, k1, k2, s)
    elif u <= t2:
        lin = (u - t1) / max(1e-4, t2 - t1)
        s = 1.0 - math.pow(1.0 - lin, strike_punch_exp)
        return catmull_rom(k0, k1, k2, k3, s)
    elif u <= t3:
        lin = (u - t2) / max(1e-4, t3 - t2)
        s = smoother_step(0.0, 1.0, lin)
        return catmull_rom(k1, k2, k3, k4, s)
    else:
        s = smoother_step(t3, 1.0, u)
        return catmull_rom(k2, k3, k4, k4 + (k4 - k3) * 0.25, s)


class Spring1D:
    def __init__(self, val: float = 0.0):
        self.val = val
        self.vel = 0.0

    def update(self, target: float, omega: float, zeta: float, dt: float):
        f = 1.0 + 2.0 * dt * zeta * omega
        oo = omega * omega
        hoo = dt * oo
        hhoo = dt * hoo
        det_inv = 1.0 / max(1e-6, f + hhoo)
        det_x = f * self.val + dt * self.vel + hhoo * target
        det_v = self.vel + hoo * (target - self.val)
        self.val = det_x * det_inv
        self.vel = det_v * det_inv

    def impulse(self, dv: float):
        self.vel += dv


class Spring3D:
    def __init__(self):
        self.x = Spring1D()
        self.y = Spring1D()
        self.z = Spring1D()

    def value(self) -> Vec3:
        return Vec3(self.x.val, self.y.val, self.z.val)

    def update(self, t: Vec3, omega: float, zeta: float, dt: float):
        self.x.update(t.x, omega, zeta, dt)
        self.y.update(t.y, omega, zeta, dt)
        self.z.update(t.z, omega, zeta, dt)

    def impulse(self, dv: Vec3):
        self.x.impulse(dv.x)
        self.y.impulse(dv.y)
        self.z.impulse(dv.z)


# ---------------------------------------------------------------------------
# REAL Ogre Binary .mesh Parser (v1.4 / v1.8 / v1.10)
# ---------------------------------------------------------------------------
class OgreMesh:
    def __init__(self, name: str, version: str):
        self.name = name
        self.version = version
        self.verts: List[Tuple[float, float, float]] = []
        self.tris: List[Tuple[int, int, int]] = []
        self.submeshes: List[dict] = []

    def bounds(self):
        if not self.verts:
            return (0, 0, 0), (0, 0, 0), (0, 0, 0)
        xs = [v[0] for v in self.verts]
        ys = [v[1] for v in self.verts]
        zs = [v[2] for v in self.verts]
        mn = (min(xs), min(ys), min(zs))
        mx = (max(xs), max(ys), max(zs))
        ct = (sum(xs) / len(xs), sum(ys) / len(ys), sum(zs) / len(zs))
        return mn, mx, ct


def _read_ogre_str(data: bytes, pos: int) -> Tuple[str, int]:
    nl = data.find(b"\n", pos)
    if nl == -1:
        return data[pos:].decode("ascii", errors="replace"), len(data)
    return data[pos:nl].decode("ascii", errors="replace"), nl + 1


def parse_ogre_mesh(path: str) -> OgreMesh:
    with open(path, "rb") as f:
        data = f.read()

    pos = 0
    cid = struct.unpack_from("<H", data, pos)[0]
    pos += 2
    if cid != 0x1000:
        raise ValueError(f"{path}: Expected Ogre header 0x1000, got {hex(cid)}")
    ver, pos = _read_ogre_str(data, pos)
    mesh = OgreMesh(os.path.basename(path), ver)

    def read_geometry(p: int) -> Tuple[List[Tuple[float, float, float]], int]:
        vcount = struct.unpack_from("<I", data, p)[0]
        p += 4
        decl = []
        buffers = {}
        while p + 6 <= len(data):
            scid, _ = struct.unpack_from("<HI", data, p)
            if scid == 0x5100:  # M_GEOMETRY_VERTEX_DECLARATION
                p += 6
                while p + 6 <= len(data):
                    ecid, _ = struct.unpack_from("<HI", data, p)
                    if ecid != 0x5110:
                        break
                    p += 6
                    source, vtype, semantic, offset, index = struct.unpack_from("<HHHHH", data, p)
                    p += 10
                    decl.append((source, vtype, semantic, offset, index))
            elif scid == 0x5200:  # M_GEOMETRY_VERTEX_BUFFER
                p += 6
                bind_idx, v_size = struct.unpack_from("<HH", data, p)
                p += 4
                dcid, _ = struct.unpack_from("<HI", data, p)
                p += 6
                if dcid != 0x5210:
                    raise ValueError(f"{path}: Expected M_GEOMETRY_VERTEX_BUFFER_DATA 0x5210, got {hex(dcid)}")
                buf = data[p : p + vcount * v_size]
                p += vcount * v_size
                buffers[bind_idx] = (v_size, buf)
            else:
                break

        pos_elems = [d for d in decl if d[2] == 1]  # VES_POSITION = 1
        if not pos_elems:
            raise ValueError(f"{path}: No VES_POSITION vertex element found")
        src, _vtype, _sem, off, _idx = pos_elems[0]
        v_size, buf = buffers[src]
        verts = [struct.unpack_from("<fff", buf, i * v_size + off) for i in range(vcount)]
        return verts, p

    cid, _ = struct.unpack_from("<HI", data, pos)
    pos += 6
    if cid != 0x3000:
        raise ValueError(f"{path}: Expected M_MESH 0x3000, got {hex(cid)}")
    _skel_anim = data[pos]
    pos += 1

    shared_verts: Optional[List[Tuple[float, float, float]]] = None
    shared_base_offset = 0

    while pos + 6 <= len(data):
        cid, clen = struct.unpack_from("<HI", data, pos)
        if cid == 0x5000:  # M_GEOMETRY (shared)
            pos += 6
            shared_base_offset = len(mesh.verts)
            shared_verts, pos = read_geometry(pos)
            mesh.verts.extend(shared_verts)
        elif cid == 0x4000:  # M_SUBMESH
            pos += 6
            mat_name, pos = _read_ogre_str(data, pos)
            use_shared = data[pos] != 0
            pos += 1
            idx_count = struct.unpack_from("<I", data, pos)[0]
            pos += 4
            idx_32 = data[pos] != 0
            pos += 1
            if idx_count > 0:
                fmt = f"<{idx_count}I" if idx_32 else f"<{idx_count}H"
                indices = struct.unpack_from(fmt, data, pos)
                pos += idx_count * (4 if idx_32 else 2)
            else:
                indices = ()

            if use_shared:
                v_base = shared_base_offset
                local_vcount = len(shared_verts) if shared_verts else 0
            else:
                gcid, _ = struct.unpack_from("<HI", data, pos)
                pos += 6
                if gcid != 0x5000:
                    raise ValueError(f"{path}: Expected submesh M_GEOMETRY 0x5000, got {hex(gcid)}")
                v_base = len(mesh.verts)
                sub_verts, pos = read_geometry(pos)
                local_vcount = len(sub_verts)
                mesh.verts.extend(sub_verts)

            op = 4  # OT_TRIANGLE_LIST
            while pos + 6 <= len(data):
                scid, sclen = struct.unpack_from("<HI", data, pos)
                if scid == 0x4010:  # M_SUBMESH_OPERATION
                    pos += 6
                    op = struct.unpack_from("<H", data, pos)[0]
                    pos += 2
                elif scid == 0x4100:  # M_SUBMESH_BONE_ASSIGNMENT
                    pos += 6 + 10
                elif scid == 0x4200:  # M_SUBMESH_TEXTURE_ALIAS
                    pos += 6
                    _, pos = _read_ogre_str(data, pos)
                    _, pos = _read_ogre_str(data, pos)
                else:
                    break

            sub_tris = []
            if op == 4:  # OT_TRIANGLE_LIST
                for i in range(0, len(indices) - 2, 3):
                    a, b, c = indices[i] + v_base, indices[i + 1] + v_base, indices[i + 2] + v_base
                    sub_tris.append((a, b, c))
            elif op == 5:  # OT_TRIANGLE_STRIP
                for i in range(len(indices) - 2):
                    if i % 2 == 0:
                        a, b, c = indices[i], indices[i + 1], indices[i + 2]
                    else:
                        a, b, c = indices[i + 1], indices[i], indices[i + 2]
                    if a != b and b != c and a != c:
                        sub_tris.append((a + v_base, b + v_base, c + v_base))
            elif op == 6:  # OT_TRIANGLE_FAN
                for i in range(1, len(indices) - 1):
                    sub_tris.append((indices[0] + v_base, indices[i] + v_base, indices[i + 1] + v_base))

            mesh.tris.extend(sub_tris)
            mesh.submeshes.append({
                "material": mat_name,
                "vcount": local_vcount,
                "tcount": len(sub_tris),
            })
        elif cid == 0x9000:  # M_MESH_BOUNDS
            pos += 6 + 28
        elif cid == 0x6000:  # M_MESH_SKELETON_LINK
            pos += 6
            _, pos = _read_ogre_str(data, pos)
        elif cid == 0x7000:  # M_MESH_BONE_ASSIGNMENT
            pos += 6 + 10
        elif cid == 0x8000:  # M_MESH_LOD
            # All submesh geometry has already been parsed before LOD/edge/bounds tail chunks
            break
        elif cid == 0xA000:  # M_SUBMESH_NAME_TABLE
            pos += 6
            while pos + 6 <= len(data):
                scid, _ = struct.unpack_from("<HI", data, pos)
                if scid == 0xA100:
                    pos += 6 + 2
                    _, pos = _read_ogre_str(data, pos)
                else:
                    break
        elif cid in (0xB000, 0xC000, 0xD000):  # Edge lists / Poses / Animations
            break
        else:
            break

    return mesh


# ---------------------------------------------------------------------------
# REAL Ogre Binary .skeleton Parser + Live Hierarchy + Exact Ogre TS_WORLD Ops
# ---------------------------------------------------------------------------
class Bone:
    def __init__(self, handle: int, name: str, pos: Vec3, ori: Quat, scale: Vec3):
        self.handle = handle
        self.name = name
        self.init_pos = pos
        self.init_ori = ori.normalized()
        self.init_scale = scale
        self.pos = Vec3(pos.x, pos.y, pos.z)
        self.ori = Quat(self.init_ori.w, self.init_ori.x, self.init_ori.y, self.init_ori.z)
        self.scale = Vec3(scale.x, scale.y, scale.z)
        self.parent: Optional["Bone"] = None
        self.children: List["Bone"] = []
        self.derived_pos = Vec3()
        self.derived_ori = Quat.identity()
        self.derived_scale = Vec3(1.0, 1.0, 1.0)

    def reset_to_initial(self):
        self.pos = Vec3(self.init_pos.x, self.init_pos.y, self.init_pos.z)
        self.ori = Quat(self.init_ori.w, self.init_ori.x, self.init_ori.y, self.init_ori.z)
        self.scale = Vec3(self.init_scale.x, self.init_scale.y, self.init_scale.z)


class OgreSkeleton:
    def __init__(self, bones: Dict[int, Bone], roots: List[Bone]):
        self.bones_by_handle = bones
        self.bones_by_name: Dict[str, Bone] = {b.name: b for b in bones.values()}
        self.roots = roots
        self.update_transforms()

    def get(self, name: str) -> Optional[Bone]:
        return self.bones_by_name.get(name)

    def reset_all(self):
        for b in self.bones_by_handle.values():
            b.reset_to_initial()
        self.update_transforms()

    def update_transforms(self):
        def _upd(b: Bone, p_pos: Optional[Vec3], p_ori: Optional[Quat], p_scl: Optional[Vec3]):
            if p_pos is None:
                b.derived_pos = Vec3(b.pos.x, b.pos.y, b.pos.z)
                b.derived_ori = b.ori.normalized()
                b.derived_scale = Vec3(b.scale.x, b.scale.y, b.scale.z)
            else:
                scaled = Vec3(b.pos.x * p_scl.x, b.pos.y * p_scl.y, b.pos.z * p_scl.z)
                b.derived_pos = p_pos + p_ori.rotate(scaled)
                b.derived_ori = (p_ori * b.ori).normalized()
                b.derived_scale = Vec3(p_scl.x * b.scale.x, p_scl.y * b.scale.y, p_scl.z * b.scale.z)
            for c in b.children:
                _upd(c, b.derived_pos, b.derived_ori, b.derived_scale)

        for r in self.roots:
            _upd(r, None, None, None)

    def rotate_quat_world(self, bone: Optional[Bone], q_world: Quat):
        """Exact Ogre::OldNode::rotate(q_world, TS_WORLD)."""
        if bone is None:
            return
        d_ori = bone.derived_ori
        # Ogre: mOrientation = mOrientation * _getDerivedOrientation().Inverse() * q_world * _getDerivedOrientation()
        bone.ori = (bone.ori * d_ori.inverse() * q_world * d_ori).normalized()

    def translate_world(self, bone: Optional[Bone], d_world: Vec3):
        """Exact Ogre::OldNode::translate(d_world, TS_WORLD)."""
        if bone is None:
            return
        if bone.parent is not None:
            p_ori = bone.parent.derived_ori
            p_scl = bone.parent.derived_scale
            local_d = p_ori.inverse().rotate(d_world)
            bone.pos = bone.pos + Vec3(
                local_d.x / (p_scl.x if abs(p_scl.x) > 1e-6 else 1.0),
                local_d.y / (p_scl.y if abs(p_scl.y) > 1e-6 else 1.0),
                local_d.z / (p_scl.z if abs(p_scl.z) > 1e-6 else 1.0),
            )
        else:
            bone.pos = bone.pos + d_world


def parse_ogre_skeleton(path: str) -> OgreSkeleton:
    with open(path, "rb") as f:
        data = f.read()

    pos = 0
    cid = struct.unpack_from("<H", data, pos)[0]
    pos += 2
    if cid != 0x1000:
        raise ValueError(f"{path}: Expected skeleton header 0x1000, got {hex(cid)}")
    _ver, pos = _read_ogre_str(data, pos)

    bones: Dict[int, Bone] = {}
    parents: Dict[int, int] = {}

    while pos + 6 <= len(data):
        cid, clen = struct.unpack_from("<HI", data, pos)
        if cid == 0x1010:  # SKELETON_BLENDMODE
            pos += 6 + 2
        elif cid == 0x2000:  # SKELETON_BONE
            pos += 6
            name, pos = _read_ogre_str(data, pos)
            handle = struct.unpack_from("<H", data, pos)[0]
            pos += 2
            px, py, pz = struct.unpack_from("<fff", data, pos)
            pos += 12
            qx, qy, qz, qw = struct.unpack_from("<ffff", data, pos)
            pos += 16
            sx, sy, sz = 1.0, 1.0, 1.0
            if clen >= 48:
                sx, sy, sz = struct.unpack_from("<fff", data, pos)
                pos += 12
            bones[handle] = Bone(handle, name, Vec3(px, py, pz), Quat(qw, qx, qy, qz), Vec3(sx, sy, sz))
        elif cid == 0x3000:  # SKELETON_BONE_PARENT
            pos += 6
            child_h, parent_h = struct.unpack_from("<HH", data, pos)
            pos += 4
            parents[child_h] = parent_h
        elif cid == 0x4000:  # SKELETON_ANIMATION (bind pose finished!)
            break
        else:
            break

    roots: List[Bone] = []
    for h, b in bones.items():
        if h in parents and parents[h] in bones:
            p = bones[parents[h]]
            b.parent = p
            p.children.append(b)
        else:
            roots.append(b)

    return OgreSkeleton(bones, roots)


# ---------------------------------------------------------------------------
# EXACT C++ Port: FPAnimator Crossbow Poses & FPViewmodel 2-Bone Soft-Knee IK
# ---------------------------------------------------------------------------
class PoseState:
    def __init__(self):
        self.r_pos = Vec3(0.20, -0.23, 0.50)
        self.r_rot = Vec3(-1.54, -0.04, 0.04)
        self.l_pos = Vec3(0.06, -0.25, 0.68)
        self.l_rot = Vec3(0.16, 0.34, -0.16)
        self.r_pole = Vec3(0.84, -0.68, -0.28).normalized()
        self.l_pole = Vec3(-0.80, -0.76, -0.36).normalized()
        self.torso_pitch = 0.0
        self.torso_yaw = 0.0
        self.torso_roll = 0.0
        self.r_clav_elev = 0.0
        self.r_clav_pro = 0.0
        self.l_clav_elev = 0.0
        self.l_clav_pro = 0.0
        self.whip_euler = Vec3()


def compute_crossbow_pose(
    mode: str,
    reload_frac: float = 0.0,
    profile: Optional[dict] = None,
) -> PoseState:
    """
    Replicates src/viewmodel/fp_animator.cpp + src/viewmodel/crossbow_profiles.h verbatim
    for all crossbow states and all 6 calibrated Kenshi crossbow models:
      - 'hip'          : 1P Hip-Fire Ready (blockBlend=0, reloadBlend=0)
      - 'ads'          : 1P Iron Sights ADS (blockBlend=1, reloadBlend=0)
      - 'recoil_peak'  : 1P Shoot Recoil Peak (ADS + CrossbowFire at u=0.20 + springs)
      - 'reload'       : 1P Reload at crossbowReloadFrac in [0, 1]
      - 'tp_aim'       : 3P Over-Shoulder Aim (blockBlend=1)
    """
    if profile is None:
        profile = CROSSBOW_PROFILES["toothpick"]

    p = PoseState()
    block_blend = 1.0 if mode in ("ads", "recoil_peak", "tp_aim") else 0.0
    reload_blend = 1.0 if mode == "reload" else 0.0

    # Per-model Hip-Fire Ready Stance
    r_pos = Vec3(*profile["hip_r_pos"])
    r_rot = Vec3(*profile["hip_r_rot"])
    l_pos = Vec3(*profile["hip_l_pos"])
    l_rot = Vec3(*profile["hip_l_rot"])

    ads_r_pos = Vec3(*profile["ads_r_pos"])
    ads_r_rot = Vec3(*profile["ads_r_rot"])
    ads_l_pos = Vec3(*profile["ads_l_pos"])
    ads_l_rot = Vec3(*profile["ads_l_rot"])

    target_r_pole = Vec3(0.76, -0.78, -0.30)
    target_l_pole = Vec3(-0.72, -0.82, -0.26)
    target_torso = Vec3(0.0, 0.0, 0.0)
    r_clav_e = 0.06
    r_clav_p = 0.10
    l_clav_e = 0.06
    l_clav_p = 0.24

    # Per-model Iron-Sights ADS
    if block_blend > 0.01 and mode != "recoil_peak":
        r_pos = lerp_v(r_pos, ads_r_pos, block_blend)
        r_rot = lerp_v(r_rot, ads_r_rot, block_blend)
        l_pos = lerp_v(l_pos, ads_l_pos, block_blend)
        l_rot = lerp_v(l_rot, ads_l_rot, block_blend)
        target_r_pole = lerp_v(target_r_pole, Vec3(0.58, -0.82, -0.20), block_blend)
        target_l_pole = lerp_v(target_l_pole, Vec3(-0.46, -0.86, 0.04), block_blend)
        target_torso.y += 0.14 * block_blend
        r_clav_e = lerp_v(Vec3(r_clav_e, 0, 0), Vec3(0.10, 0, 0), block_blend).x
        r_clav_p = lerp_v(Vec3(r_clav_p, 0, 0), Vec3(0.18, 0, 0), block_blend).x
        l_clav_e = lerp_v(Vec3(l_clav_e, 0, 0), Vec3(0.10, 0, 0), block_blend).x
        l_clav_p = lerp_v(Vec3(l_clav_p, 0, 0), Vec3(0.32, 0, 0), block_blend).x

    # Multi-Stage Crossbow Reload (anchored to per-model reloadRPos / reloadLPos!)
    if reload_blend > 0.01:
        f = clamp(reload_frac, 0.0, 1.0)
        r_chest_pos = Vec3(*profile["reload_r_pos"])
        r_chest_rot = Vec3(-1.20, -0.28, -0.44)
        l_draw_start = Vec3(*profile["reload_l_pos"])
        l_draw_end = l_draw_start + Vec3(-0.11, -0.16, -0.22)
        l_quiver_pos = l_draw_end + Vec3(-0.15, -0.17, 0.01)
        l_seat_pos = l_draw_start + Vec3(-0.02, -0.02, -0.06)
        r_seat_pos = r_chest_pos + Vec3(0.04, 0.03, 0.02)

        r_rel_pos = r_chest_pos
        r_rel_rot = r_chest_rot
        l_rel_pos = l_draw_start
        l_rel_rot = Vec3(0.18, 0.36, -0.18)
        rel_torso = Vec3(0.08, -0.10, -0.05)

        if f < 0.18:
            t = smoother_step(0.0, 0.18, f)
            r_rel_pos = lerp_v(r_pos, r_chest_pos, t)
            r_rel_rot = lerp_v(r_rot, r_chest_rot, t)
            l_rel_pos = lerp_v(l_pos, l_draw_start, t)
        elif f < 0.68:
            t = smoother_step(0.18, 0.68, f)
            strain = math.sin(t * PI)
            r_rel_pos = r_chest_pos + Vec3(-0.015 * strain, -0.025 * strain, -0.030 * strain)
            r_rel_rot = r_chest_rot + Vec3(0.07 * strain, -0.05 * t, -0.05 * strain)
            l_rel_pos = lerp_v(l_draw_start, l_draw_end, t)
            l_rel_rot = lerp_v(Vec3(0.18, 0.36, -0.18), Vec3(0.42, 0.65, -0.45), t)
            rel_torso = Vec3(0.10 * strain, -0.16 * t, -0.06 * strain)
            target_l_pole = lerp_v(target_l_pole, Vec3(-0.88, -0.45, -0.36), t * reload_blend)
        elif f < 0.88:
            t = smoother_step(0.68, 0.88, f)
            r_rel_pos = lerp_v(r_chest_pos, r_seat_pos, t)
            r_rel_rot = lerp_v(r_chest_rot, Vec3(-1.38, -0.16, -0.20), t)
            if t < 0.50:
                q = smoother_step(0.0, 0.50, t)
                l_rel_pos = lerp_v(l_draw_end, l_quiver_pos, q)
            else:
                q = smoother_step(0.50, 1.0, t)
                l_rel_pos = lerp_v(l_quiver_pos, l_seat_pos, q)
            rel_torso = Vec3(0.05 * (1.0 - t), -0.06 * (1.0 - t), 0.0)
        else:
            t = smoother_step(0.88, 1.0, f)
            r_rel_pos = lerp_v(r_seat_pos, r_pos, t)
            r_rel_rot = lerp_v(Vec3(-1.38, -0.16, -0.20), r_rot, t)
            l_rel_pos = lerp_v(l_seat_pos, l_pos, t)
            rel_torso = Vec3(0.0, 0.0, 0.0)

        r_pos = lerp_v(r_pos, r_rel_pos, reload_blend)
        r_rot = lerp_v(r_rot, r_rel_rot, reload_blend)
        l_pos = lerp_v(l_pos, l_rel_pos, reload_blend)
        l_rot = lerp_v(l_rot, l_rel_rot, reload_blend)
        target_torso = lerp_v(target_torso, rel_torso, reload_blend)

    # CrossbowFire Action Peak (scaled by per-model recoilBackZ & recoilPitchUp!)
    rec_p = Vec3()
    rec_r = Vec3()
    if mode == "recoil_peak":
        kick_scale = abs(profile["recoil_back_z"]) / 0.068
        pitch_scale = profile["recoil_pitch_up"] / 0.120
        sp_pos = Spring3D()
        sp_rot = Spring3D()
        sp_pos.impulse(Vec3(0.0, 0.08 * kick_scale, -0.65 * kick_scale))
        sp_rot.impulse(Vec3(0.55 * pitch_scale, 0.02, 0.04))
        dt = 1.0 / 240.0
        for _ in range(int(0.052 / dt)):
            sp_pos.update(Vec3(), 13.5, 0.86, dt)
            sp_rot.update(Vec3(), 12.5, 0.86, dt)
        rec_p = sp_pos.value()
        rec_r = sp_rot.value()

        u = 0.20
        aim_base_r = ads_r_pos
        aim_base_l = ads_l_pos
        aim_rot_r = ads_r_rot
        back_z = profile["recoil_back_z"]
        pitch_up = profile["recoil_pitch_up"]
        kick_r = aim_base_r + Vec3(0.003, 0.016 * kick_scale, back_z)
        kick_l = aim_base_l + Vec3(0.000, 0.018 * kick_scale, back_z * 0.85)
        r_pos = eval_arc5(aim_base_r, kick_r, aim_base_r + Vec3(0.0, 0.007 * kick_scale, back_z * 0.32), aim_base_r, aim_base_r, u, 0.20, 0.54, 0.82, 1.9)
        l_pos = eval_arc5(aim_base_l, kick_l, aim_base_l + Vec3(0.0, 0.007 * kick_scale, back_z * 0.24), aim_base_l, aim_base_l, u, 0.20, 0.54, 0.82, 1.9)
        r_rot = eval_arc5(aim_rot_r, aim_rot_r + Vec3(pitch_up, 0.01, 0.02), aim_rot_r + Vec3(pitch_up * 0.25, 0.0, 0.01), aim_rot_r, aim_rot_r, u, 0.20, 0.54, 0.82, 1.9)
        target_torso = eval_arc5(Vec3(0.0, 0.14, 0.0), Vec3(-0.06 * kick_scale, 0.14, 0.0), Vec3(-0.02 * kick_scale, 0.14, 0.0), Vec3(0.0, 0.14, 0.0), Vec3(0.0, 0.14, 0.0), u, 0.20, 0.54, 0.82, 1.7)
        target_r_pole = Vec3(0.58, -0.82, -0.20)
        target_l_pole = Vec3(-0.46, -0.86, 0.04)
        r_clav_e, r_clav_p = 0.10, 0.18
        l_clav_e, l_clav_p = 0.10, 0.32

    # Crossbow Forestock Support Coupling (using exact per-model hip/ads left-hand delta!)
    if reload_blend < 0.15:
        hip_stock_off = Vec3(*profile["hip_l_pos"]) - Vec3(*profile["hip_r_pos"])
        ads_stock_off = ads_l_pos - ads_r_pos
        stock_off = lerp_v(hip_stock_off, ads_stock_off, block_blend)
        stock_target = r_pos + stock_off
        l_pos = lerp_v(l_pos, stock_target, 0.92 * (1.0 - reload_blend))

    # Apply recoil springs (fp_animator.cpp lines 817-820)
    r_pos = r_pos + rec_p
    l_pos = l_pos + rec_p * 0.78
    r_rot = r_rot + rec_r
    l_rot = l_rot + rec_r * 0.65

    p.r_pos = r_pos
    p.r_rot = r_rot
    p.l_pos = l_pos
    p.l_rot = l_rot
    p.r_pole = target_r_pole.normalized()
    p.l_pole = target_l_pole.normalized()
    p.torso_pitch = target_torso.x
    p.torso_yaw = target_torso.y
    p.torso_roll = target_torso.z
    p.r_clav_elev = r_clav_e
    p.r_clav_pro = r_clav_p
    p.l_clav_elev = l_clav_e
    p.l_clav_pro = l_clav_p
    p.ads_blend = block_blend
    p.reload_blend = reload_blend
    return p


def solve_two_bone_ik(
    skel: OgreSkeleton,
    b_upper: Optional[Bone],
    b_mid: Optional[Bone],
    b_end: Optional[Bone],
    target_skel: Vec3,
    pole_skel: Vec3,
):
    """Exact port of FirstPersonViewmodel::SolveTwoBoneIK (src/camera/fp_viewmodel.cpp)."""
    if b_upper is None or b_mid is None or b_end is None:
        return
    p_u = b_upper.derived_pos
    p_m = b_mid.derived_pos
    p_e = b_end.derived_pos
    L1 = (p_m - p_u).length()
    L2 = (p_e - p_m).length()
    if L1 < 0.2 or L2 < 0.2:
        return

    to_target = target_skel - p_u
    dist = to_target.length()
    if dist < 1e-4:
        return

    # Soft-knee hyperbolic reach cushion (91.5% -> 99.0% of L1 + L2)
    min_reach = abs(L1 - L2) + 0.18
    max_reach = (L1 + L2) * 0.990
    soft_start = (L1 + L2) * 0.915
    clamped_dist = dist
    if clamped_dist < min_reach:
        clamped_dist = min_reach
    elif clamped_dist > soft_start:
        excess = clamped_dist - soft_start
        span = max(0.05, max_reach - soft_start)
        clamped_dist = soft_start + span * math.tanh(excess / span)

    dir_ut = to_target / dist
    clamped_target = p_u + dir_ut * clamped_dist

    cos_a = clamp((L1 * L1 + clamped_dist * clamped_dist - L2 * L2) / (2.0 * L1 * clamped_dist), -1.0, 1.0)
    sin_a = math.sqrt(max(0.0, 1.0 - cos_a * cos_a))

    bend_dir = pole_skel - dir_ut * pole_skel.dot(dir_ut)
    if bend_dir.length_sq() < 1e-5:
        bend_dir = Vec3(0.0, -1.0, 0.0) - dir_ut * Vec3(0.0, -1.0, 0.0).dot(dir_ut)
        if bend_dir.length_sq() < 1e-5:
            bend_dir = Vec3(1.0, 0.0, 0.0)
    bend_dir = bend_dir.normalized()

    desired_mid = p_u + dir_ut * (L1 * cos_a) + bend_dir * (L1 * sin_a)

    # Step 1: Rotate UpperArm
    cur_upper = (p_m - p_u) / L1
    des_upper = (desired_mid - p_u).normalized()
    q_upper = Quat.from_to_rotation(cur_upper, des_upper)
    skel.rotate_quat_world(b_upper, q_upper)
    skel.update_transforms()

    # Step 2: Rotate Forearm
    p_m2 = b_mid.derived_pos
    p_e2 = b_end.derived_pos
    cur_lower = p_e2 - p_m2
    des_lower = clamped_target - p_m2
    if cur_lower.length_sq() > 1e-4 and des_lower.length_sq() > 1e-4:
        q_lower = Quat.from_to_rotation(cur_lower.normalized(), des_lower.normalized())
        skel.rotate_quat_world(b_mid, q_lower)
        skel.update_transforms()


def apply_fp_viewmodel_rig(
    skel: OgreSkeleton,
    pose: PoseState,
    using_fp_view: bool = True,
    vm_height_offset: float = -0.80,
    vm_forward_offset: float = 1.60,
    eye_up_offset: float = 2.10,
    eye_forward: float = 0.80,
    profile: Optional[dict] = None,
) -> dict:
    """
    Exact port of FirstPersonViewmodel::OnPreGetBoneMatrices (src/camera/fp_viewmodel.cpp).
    Character stands at origin facing +Z, camera looking straight forward (+Z), level (pitch=0).
    Returns camera eye pos, basis vectors, hand targets, and Prop1 transform for rendering & diagnostics.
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

    # Skeleton-space camera basis (character faces +Z, up = +Y, screen-right = f x u = -X)
    f_orth = Vec3(0.0, 0.0, 1.0)
    u_orth = Vec3(0.0, 1.0, 0.0)
    r_orth = f_orth.cross(u_orth).normalized()  # (-1, 0, 0)

    # Exact eye position from fp_camera.cpp: headBase + (0, eyeUpOffset, 0) + fwd * eyeForward
    head_pos = b_head.derived_pos if b_head else Vec3(-0.04, 17.42, 0.14)
    eye_pos = head_pos + Vec3(0.0, eye_up_offset, 0.0) + f_orth * eye_forward

    M2K = 9.0
    tp_width_scale = 1.0 if using_fp_view else 1.04
    # In 3P, tuck the crossbow snugly at true right-shoulder/cheek level (-2.2u below eyePos)!
    tp_anchor_off = Vec3() if using_fp_view else Vec3(-0.85, -2.25, -0.25)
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

    # 3a. Multi-joint spine cascade (Spine1 32% + Spine2 68%)
    coil_scale = 1.00 if using_fp_view else 1.25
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

    # Crossbows use precision zero-offset iron-sight alignment (ignore melee vmHeightOffset/vmForwardOffset!)
    vm_user_off = Vec3(0.0, 0.0, 0.0)
    r_hand_target = view_to_skel_pos(pose.r_pos + vm_user_off)
    l_hand_target = view_to_skel_pos(pose.l_pos + vm_user_off)

    # 3b. Anatomical Clavicle Kinematics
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
    apply_clavicle(b_l_clav, b_l_upper, b_l_fore, b_l_hand, l_hand_target, pose.l_clav_elev, pose.l_clav_pro, -1.0)
    skel.update_transforms()

    # 3c. Right Arm 2-Bone Soft-Knee IK + Deterministic Crossbow Hand Orientation
    r_pole = view_dir_to_skel(pose.r_pole)
    solve_two_bone_ik(skel, b_r_upper, b_r_fore, b_r_hand, r_hand_target, r_pole)

    r_total_rot = pose.r_rot + pose.whip_euler
    if b_r_hand is not None:
        q_hand_base = Quat.from_basis(f_orth, u_orth, r_orth)
        q_action = (
            Quat.from_axis_angle(f_orth, -r_total_rot.z * 0.85)
            * Quat.from_axis_angle(u_orth, r_total_rot.y * 0.85)
            * Quat.from_axis_angle(r_orth, r_total_rot.x * 1.00)
        )
        target_r_ori = (q_action * q_hand_base).normalized()
        q_delta_r = (target_r_ori * b_r_hand.derived_ori.inverse()).normalized()
        skel.rotate_quat_world(b_r_hand, q_delta_r)

    # 3d. Left Arm 2-Bone Soft-Knee IK + Forearm Roll + Left Hand Orientation
    l_pole = view_dir_to_skel(pose.l_pole)
    solve_two_bone_ik(skel, b_l_upper, b_l_fore, b_l_hand, l_hand_target, l_pole)

    if b_l_fore is not None and b_l_hand is not None:
        fa_axis = (b_l_hand.derived_pos - b_l_fore.derived_pos).normalized()
        if fa_axis.length_sq() > 0.5:
            fore_roll = 0.12 - pose.l_rot.z * 0.14
            skel.rotate_quat_world(b_l_fore, Quat.from_axis_angle(fa_axis, fore_roll))
            skel.update_transforms()

    if b_l_hand is not None:
        q_l_base = Quat.from_basis(f_orth, -u_orth, -r_orth)
        q_l_act = (
            Quat.from_axis_angle(f_orth, 0.16 - pose.l_rot.z * 0.30)
            * Quat.from_axis_angle(u_orth, pose.l_rot.y * 0.36)
            * Quat.from_axis_angle(r_orth, pose.l_rot.x * 0.40)
        )
        target_l_ori = (q_l_act * q_l_base).normalized()
        q_delta_l = (target_l_ori * b_l_hand.derived_ori.inverse()).normalized()
        skel.rotate_quat_world(b_l_hand, q_delta_l)

    # 3g. Weld REAL weapon attachment bone Bip01 Prop2 to Bip01 R Hand LAST!
    # In 1st-Person View, push Bip01 Prop2 forward along +fOrth so the crossbow buttstock NEVER
    # clips nearClip (0.55u) and ADS gives an unobstructed iron-sight view over the rail & bow prod!
    skel.update_transforms()
    if b_prop2 is not None and b_r_hand is not None:
        hand_pos = b_r_hand.derived_pos
        hand_ori = b_r_hand.derived_ori
        ads_b = getattr(pose, "ads_blend", 0.0)
        rel_b = getattr(pose, "reload_blend", 0.0)
        p_hip = profile["fp_hip_push"] if profile else 1.35
        p_ads = profile["fp_ads_push"] if profile else 3.90
        fp_push = (p_hip + (p_ads - p_hip) * ads_b) * (1.0 - rel_b * 0.75) if using_fp_view else 0.0
        desired_prop_pos = hand_pos + f_orth * fp_push
        prop_pos = b_prop2.derived_pos
        prop_ori = b_prop2.derived_ori
        skel.translate_world(b_prop2, desired_prop_pos - prop_pos)
        delta_q = (hand_ori * prop_ori.inverse()).normalized()
        skel.rotate_quat_world(b_prop2, delta_q)
        skel.update_transforms()

    return {
        "eye_pos": eye_pos,
        "head_pos": head_pos,
        "f_orth": f_orth,
        "u_orth": u_orth,
        "r_orth": r_orth,
        "r_target": r_hand_target,
        "l_target": l_hand_target,
        "r_actual": b_r_hand.derived_pos if b_r_hand else r_hand_target,
        "l_actual": b_l_hand.derived_pos if b_l_hand else l_hand_target,
        "prop1_pos": b_prop2.derived_pos if b_prop2 else r_hand_target,
        "prop1_ori": b_prop2.derived_ori if b_prop2 else Quat.identity(),
        "vm_user_off": vm_user_off,
    }


# ---------------------------------------------------------------------------
# Procedural 3D Limb / Capsule / Box Geometry Generators for Skeleton Body
# ---------------------------------------------------------------------------
def make_capsule_tris(
    p0: Vec3,
    p1: Vec3,
    r0: float,
    r1: float,
    segs: int = 10,
    color: Tuple[int, int, int] = (180, 145, 118),
    outline: Optional[Tuple[int, int, int]] = None,
) -> List[tuple]:
    """Build a shaded tapered cylinder + hemispherical caps between p0 and p1."""
    axis = p1 - p0
    length = axis.length()
    if length < 1e-4:
        return []
    z_ax = axis / length
    ref = Vec3(0.0, 1.0, 0.0) if abs(z_ax.y) < 0.9 else Vec3(1.0, 0.0, 0.0)
    x_ax = ref.cross(z_ax).normalized()
    y_ax = z_ax.cross(x_ax).normalized()

    ring0 = []
    ring1 = []
    for i in range(segs):
        ang = (2.0 * PI * i) / segs
        ca, sa = math.cos(ang), math.sin(ang)
        d = x_ax * ca + y_ax * sa
        ring0.append((p0 + d * r0).tuple())
        ring1.append((p1 + d * r1).tuple())

    cap0 = (p0 - z_ax * (r0 * 0.72)).tuple()
    cap1 = (p1 + z_ax * (r1 * 0.72)).tuple()

    out = []
    for i in range(segs):
        j = (i + 1) % segs
        a0, b0 = ring0[i], ring0[j]
        a1, b1 = ring1[i], ring1[j]
        out.append((a0, b0, b1, color, outline))
        out.append((a0, b1, a1, color, outline))
        out.append((cap0, b0, a0, color, outline))
        out.append((cap1, a1, b1, color, outline))
    return out


def make_hand_block(
    hand_bone: Bone,
    color: Tuple[int, int, int],
    is_left: bool = False,
) -> List[tuple]:
    """Build a clean anatomical palm/fist block aligned to the real Bip01 Hand orientation."""
    p = hand_bone.derived_pos
    q = hand_bone.derived_ori
    # Bip01 Hand local +X points toward fingers
    hx, hy, hz = 0.62, 0.34, 0.36
    # Shift slightly forward along +X so wrist sits at hand_bone origin
    corners_local = [
        Vec3(-0.12, -hy, -hz), Vec3(hx * 1.65, -hy * 0.85, -hz * 0.9),
        Vec3(hx * 1.65,  hy * 0.85, -hz * 0.9), Vec3(-0.12,  hy, -hz),
        Vec3(-0.12, -hy,  hz), Vec3(hx * 1.65, -hy * 0.85,  hz * 0.9),
        Vec3(hx * 1.65,  hy * 0.85,  hz * 0.9), Vec3(-0.12,  hy,  hz),
    ]
    pts = [(p + q.rotate(c)).tuple() for c in corners_local]
    faces = [
        (0, 1, 2, 3), (4, 7, 6, 5), (0, 4, 5, 1),
        (2, 6, 7, 3), (1, 5, 6, 2), (0, 3, 7, 4),
    ]
    out = []
    ol = (max(0, color[0] - 40), max(0, color[1] - 40), max(0, color[2] - 40))
    for a, b, c, d in faces:
        out.append((pts[a], pts[b], pts[c], color, ol))
        out.append((pts[a], pts[c], pts[d], color, ol))
    return out


def build_skeleton_geometry(skel: OgreSkeleton, include_head_and_legs: bool = False) -> List[tuple]:
    """Build shaded 3D skeleton arms, shoulders, torso (and head/legs in 3P)."""
    tris: List[tuple] = []

    def bp(name: str) -> Optional[Vec3]:
        b = skel.get(name)
        return b.derived_pos if b else None

    c_torso = (68, 76, 86)       # Dark drifter tunic/armor
    c_pelvis = (56, 62, 72)
    c_head = (196, 158, 130)
    c_r_upper = (92, 118, 148)   # Right sleeve (cool steel-blue so R arm is crystal clear)
    c_r_fore = (198, 158, 128)   # Right forearm (skin)
    c_r_hand = (165, 118, 86)    # Right leather glove/hand
    c_l_upper = (108, 134, 108)  # Left sleeve (muted olive so L arm is clearly distinct from R arm)
    c_l_fore = (192, 152, 122)   # Left forearm (skin)
    c_l_hand = (154, 110, 78)    # Left leather glove/hand

    segs = 10

    # Torso & shoulders
    p_pel = bp("Bip01 Pelvis")
    p_sp1 = bp("Bip01 Spine1")
    p_sp2 = bp("Bip01 Spine2")
    p_nck = bp("Bip01 Neck")
    p_r_sh = bp("Bip01 R UpperArm")
    p_l_sh = bp("Bip01 L UpperArm")

    if p_pel and p_sp1:
        tris.extend(make_capsule_tris(p_pel, p_sp1, 1.35, 1.42, segs, c_pelvis))
    if p_sp1 and p_sp2:
        tris.extend(make_capsule_tris(p_sp1, p_sp2, 1.45, 1.62, segs, c_torso))
    if p_sp2 and p_nck:
        tris.extend(make_capsule_tris(p_sp2, p_nck, 1.55, 0.85, segs, c_torso))
    if p_r_sh and p_l_sh:
        # Shoulder yoke / chest breadth
        tris.extend(make_capsule_tris(p_r_sh, p_l_sh, 0.92, 0.92, segs, c_torso))

    if include_head_and_legs:
        p_hd = bp("Bip01 Head")
        p_hn = bp("Bip01 HeadNub")
        if p_nck and p_hd:
            tris.extend(make_capsule_tris(p_nck, p_hd, 0.52, 0.55, 8, c_head))
        if p_hd and p_hn:
            tris.extend(make_capsule_tris(p_hd, p_hn, 0.88, 0.82, 10, c_head))
        for side in ("L", "R"):
            p_th = bp(f"Bip01 {side} Thigh")
            p_cf = bp(f"Bip01 {side} Calf")
            p_ft = bp(f"Bip01 {side} Foot")
            if p_th and p_cf:
                tris.extend(make_capsule_tris(p_th, p_cf, 0.82, 0.62, 8, c_pelvis))
            if p_cf and p_ft:
                tris.extend(make_capsule_tris(p_cf, p_ft, 0.58, 0.44, 8, (50, 52, 58)))

    # Right Arm
    p_r_el = bp("Bip01 R Forearm")
    p_r_hn = bp("Bip01 R Hand")
    if p_r_sh and p_r_el:
        tris.extend(make_capsule_tris(p_r_sh, p_r_el, 0.62, 0.50, segs, c_r_upper))
    if p_r_el and p_r_hn:
        tris.extend(make_capsule_tris(p_r_el, p_r_hn, 0.46, 0.34, segs, c_r_fore))
    b_r_hand = skel.get("Bip01 R Hand")
    if b_r_hand:
        tris.extend(make_hand_block(b_r_hand, c_r_hand, is_left=False))

    # Left Arm
    p_l_el = bp("Bip01 L Forearm")
    p_l_hn = bp("Bip01 L Hand")
    if p_l_sh and p_l_el:
        tris.extend(make_capsule_tris(p_l_sh, p_l_el, 0.62, 0.50, segs, c_l_upper))
    if p_l_el and p_l_hn:
        tris.extend(make_capsule_tris(p_l_el, p_l_hn, 0.46, 0.34, segs, c_l_fore))
    b_l_hand = skel.get("Bip01 L Hand")
    if b_l_hand:
        tris.extend(make_hand_block(b_l_hand, c_l_hand, is_left=True))

    return tris


def transform_mesh_to_tris(
    mesh: OgreMesh,
    pos: Vec3,
    ori: Quat,
    color: Tuple[int, int, int],
    outline: Optional[Tuple[int, int, int]] = None,
    verts_override: Optional[List[Tuple[float, float, float]]] = None,
    highlight_rail: bool = False,
) -> List[tuple]:
    """Transform OgreMesh vertices into skeleton space by (pos, ori) and emit shaded triangle tuples."""
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = ori.to_mat3()
    px, py, pz = pos.x, pos.y, pos.z
    src_verts = verts_override if verts_override is not None else mesh.verts
    xformed = [
        (
            px + m00 * vx + m01 * vy + m02 * vz,
            py + m10 * vx + m11 * vy + m12 * vz,
            pz + m20 * vx + m21 * vy + m22 * vz,
        )
        for (vx, vy, vz) in src_verts
    ]

    out = []
    if not highlight_rail:
        for i0, i1, i2 in mesh.tris:
            out.append((xformed[i0], xformed[i1], xformed[i2], color, outline))
    else:
        # Subtle part shading in mesh local space so stock, rail, and bow prod are unmistakable!
        c_stock = (138, 92, 58)      # Weathered wood buttstock (Y < 0.0)
        c_rail = (128, 134, 142)     # Scrap iron barrel/rail
        c_prod = (164, 144, 112)     # Leaf-spring bow prod wings (|Z| > 0.45)
        c_sight = (196, 178, 148)    # Top sight ridge (-X high)
        for i0, i1, i2 in mesh.tris:
            v0, v1, v2 = src_verts[i0], src_verts[i1], src_verts[i2]
            my = (v0[1] + v1[1] + v2[1]) / 3.0
            mz = abs((v0[2] + v1[2] + v2[2]) / 3.0)
            mx = (v0[0] + v1[0] + v2[0]) / 3.0
            if mz > 0.45:
                col = c_prod
            elif my < -0.2:
                col = c_stock
            elif mx < -1.04:
                col = c_sight
            else:
                col = c_rail
            out.append((xformed[i0], xformed[i1], xformed[i2], col, outline))
    return out


def make_bolt_on_rail_verts(
    bolt_mesh: OgreMesh,
    loaded_mesh: Optional[OgreMesh],
    offset_y: float = 0.0,
    offset_x: float = 0.0,
    offset_z: float = 0.0,
    body_mesh: Optional[OgreMesh] = None,
) -> List[Tuple[float, float, float]]:
    """
    Transform standalone Kenshi projectile bolt mesh (which flies along +Z with tail at minZ)
    onto the crossbow's +Y rail at the bowstring nock point!
    """
    b_mn, b_mx, _ = bolt_mesh.bounds()
    tail_z = b_mn[2]
    bolt_cx = 0.5 * (b_mn[0] + b_mx[0])
    bolt_cy = 0.5 * (b_mn[1] + b_mx[1])

    # Determine actual rail centerline Z and rail top X from body_mesh + loaded_mesh
    center_z = 0.0
    if body_mesh and body_mesh.verts:
        rail_vs = [v for v in body_mesh.verts if 1.5 <= v[1] <= 5.0 and abs(v[2]) < 0.65]
        if rail_vs:
            zs = [v[2] for v in rail_vs]
            center_z = 0.5 * (min(zs) + max(zs))

    if loaded_mesh and loaded_mesh.verts:
        l_mn, l_mx, _ = loaded_mesh.bounds()
        # Use string vertices near the rail center to find true nock Y & X!
        nock_vs = [v for v in loaded_mesh.verts if abs(v[2] - center_z) < 0.35 and v[1] >= 0.75]
        if nock_vs:
            nock_y = min(v[1] for v in nock_vs)
            rail_x = min(v[0] for v in nock_vs) - 0.04
        else:
            nock_y = max(1.0, l_mn[1])
            rail_x = 0.5 * (l_mn[0] + l_mx[0]) - 0.05
    else:
        nock_y = 1.07
        rail_x = -0.94

    # Map bolt local (+Z=forward tip, +Y=up, +X=width) -> crossbow local (+Y=forward, -X=up, +Z=width)
    return [
        (
            rail_x - (by - bolt_cy) + offset_x,
            nock_y + (bz - tail_z) + offset_y,
            center_z + (bx - bolt_cx) + offset_z,
        )
        for (bx, by, bz) in bolt_mesh.verts
    ]


def morph_bowstring_verts(
    unloaded_mesh: OgreMesh, loaded_mesh: OgreMesh, t: float
) -> List[Tuple[float, float, float]]:
    """Interpolate bowstring mesh vertices from unloaded -> loaded when topologies match."""
    t = clamp(t, 0.0, 1.0)
    if len(unloaded_mesh.verts) != len(loaded_mesh.verts):
        return loaded_mesh.verts if t > 0.5 else unloaded_mesh.verts
    inv = 1.0 - t
    return [
        (a[0] * inv + b[0] * t, a[1] * inv + b[1] * t, a[2] * inv + b[2] * t)
        for a, b in zip(unloaded_mesh.verts, loaded_mesh.verts)
    ]


# ---------------------------------------------------------------------------
# Fast Pure-Python + PIL Shaded 3D Rasterizer (Painter's Algorithm + Near-Plane Clip)
# ---------------------------------------------------------------------------
def _clip_tri_near(
    v0: Tuple[float, float, float],
    v1: Tuple[float, float, float],
    v2: Tuple[float, float, float],
    near: float,
) -> List[Tuple[float, float, float]]:
    """Sutherland-Hodgman polygon clip against camera-space z >= near."""
    poly = [v0, v1, v2]
    out = []
    n = 3
    for i in range(n):
        a = poly[i]
        b = poly[(i + 1) % n]
        a_in = a[2] >= near
        b_in = b[2] >= near
        if a_in:
            out.append(a)
        if a_in != b_in:
            t = (near - a[2]) / (b[2] - a[2])
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, near))
    return out


def render_perspective_panel(
    width: int,
    height: int,
    tris: List[tuple],
    cam_pos: Vec3,
    cam_fwd: Vec3,
    cam_up: Vec3,
    fov_y_deg: float = 85.0,
    near_clip: float = 0.55,
    bg_top: Tuple[int, int, int] = (24, 30, 40),
    bg_bot: Tuple[int, int, int] = (46, 44, 42),
    draw_reticle: bool = True,
    draw_horizon: bool = True,
) -> Image.Image:
    """Render a 3D perspective panel with flat-shaded directional + hemisphere lighting."""
    img = Image.new("RGB", (width, height), bg_top)
    draw = ImageDraw.Draw(img)

    # Subtle sky-to-desert horizon gradient so silhouette & elevation read cleanly!
    mid_y = height // 2
    for y in range(0, height, 4):
        if y < mid_y:
            t = y / max(1, mid_y)
            c = (
                int(bg_top[0] + (bg_bot[0] - bg_top[0]) * t * 0.65),
                int(bg_top[1] + (bg_bot[1] - bg_top[1]) * t * 0.65),
                int(bg_top[2] + (bg_bot[2] - bg_top[2]) * t * 0.65),
            )
        else:
            t = (y - mid_y) / max(1, height - mid_y)
            c = (
                int(bg_bot[0] * (1.0 - 0.30 * t)),
                int(bg_bot[1] * (1.0 - 0.32 * t)),
                int(bg_bot[2] * (1.0 - 0.34 * t)),
            )
        draw.rectangle([0, y, width, min(height, y + 4)], fill=c)

    if draw_horizon:
        draw.line([(0, mid_y), (width, mid_y)], fill=(72, 74, 78), width=1)

    # Camera orthonormal basis: screen-right = f x u, screen-up = r x f
    f = cam_fwd.normalized()
    r = f.cross(cam_up).normalized()
    u = r.cross(f).normalized()

    cx, cy, cz = cam_pos.x, cam_pos.y, cam_pos.z
    rx, ry, rz = r.x, r.y, r.z
    ux, uy, uz = u.x, u.y, u.z
    fx, fy, fz = f.x, f.y, f.z

    focal = (0.5 * height) / math.tan(0.5 * fov_y_deg * DEG2RAD)
    half_w = 0.5 * width
    half_h = 0.5 * height

    # Dual-light setup in world/skeleton space (key upper-right-front + cool rim)
    l1 = Vec3(-0.45, 0.78, 0.44).normalized()
    l2 = Vec3(0.60, 0.30, -0.74).normalized()
    l1x, l1y, l1z = l1.x, l1.y, l1.z
    l2x, l2y, l2z = l2.x, l2.y, l2.z

    render_list = []
    for p0, p1, p2, base_col, outline in tris:
        # Transform to camera space
        d0x, d0y, d0z = p0[0] - cx, p0[1] - cy, p0[2] - cz
        c0 = (d0x * rx + d0y * ry + d0z * rz, d0x * ux + d0y * uy + d0z * uz, d0x * fx + d0y * fy + d0z * fz)
        d1x, d1y, d1z = p1[0] - cx, p1[1] - cy, p1[2] - cz
        c1 = (d1x * rx + d1y * ry + d1z * rz, d1x * ux + d1y * uy + d1z * uz, d1x * fx + d1y * fy + d1z * fz)
        d2x, d2y, d2z = p2[0] - cx, p2[1] - cy, p2[2] - cz
        c2 = (d2x * rx + d2y * ry + d2z * rz, d2x * ux + d2y * uy + d2z * uz, d2x * fx + d2y * fy + d2z * fz)

        z0, z1, z2 = c0[2], c1[2], c2[2]
        if z0 < near_clip and z1 < near_clip and z2 < near_clip:
            continue

        # World-space face normal for two-sided flat lighting
        e1x, e1y, e1z = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        e2x, e2y, e2z = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
        nx = e1y * e2z - e1z * e2y
        ny = e1z * e2x - e1x * e2z
        nz = e1x * e2y - e1y * e2x
        nlen = math.sqrt(nx * nx + ny * ny + nz * nz)
        if nlen < 1e-9:
            continue
        inv_n = 1.0 / nlen
        nx *= inv_n
        ny *= inv_n
        nz *= inv_n

        # Two-sided diffuse + subtle hemisphere + rim so thin geometry never goes black
        nd1 = abs(nx * l1x + ny * l1y + nz * l1z)
        nd2 = abs(nx * l2x + ny * l2y + nz * l2z)
        hemi = 0.5 + 0.5 * ny
        shade = 0.24 + 0.62 * nd1 + 0.20 * nd2 + 0.10 * hemi
        col = (
            min(255, int(base_col[0] * shade)),
            min(255, int(base_col[1] * shade)),
            min(255, int(base_col[2] * shade)),
        )

        if z0 >= near_clip and z1 >= near_clip and z2 >= near_clip:
            pts_cam = (c0, c1, c2)
        else:
            pts_cam = _clip_tri_near(c0, c1, c2, near_clip)
            if len(pts_cam) < 3:
                continue

        # Project
        pts_2d = []
        z_sum = 0.0
        min_x = 1e9
        max_x = -1e9
        min_y = 1e9
        max_y = -1e9
        for vx, vy, vz in pts_cam:
            inv_z = focal / vz
            sx = half_w + vx * inv_z
            sy = half_h - vy * inv_z
            pts_2d.append((sx, sy))
            z_sum += vz
            if sx < min_x: min_x = sx
            if sx > max_x: max_x = sx
            if sy < min_y: min_y = sy
            if sy > max_y: max_y = sy

        if max_x < 0 or min_x > width or max_y < 0 or min_y > height:
            continue

        avg_z = z_sum / len(pts_cam)
        render_list.append((avg_z, pts_2d, col, outline))

    # Painter's algorithm: far -> near
    render_list.sort(key=lambda item: item[0], reverse=True)

    for _z, pts_2d, col, outline in render_list:
        if outline is not None:
            draw.polygon(pts_2d, fill=col, outline=outline)
        else:
            draw.polygon(pts_2d, fill=col)

    # Crisp 1P Crosshair & Sightline Overlay
    if draw_reticle:
        cx_i, cy_i = width // 2, height // 2
        # Subtle vertical/horizontal alignment guides
        draw.line([(cx_i, cy_i - 22), (cx_i, cy_i - 6)], fill=(120, 255, 160), width=1)
        draw.line([(cx_i, cy_i + 6), (cx_i, cy_i + 22)], fill=(120, 255, 160), width=1)
        draw.line([(cx_i - 22, cy_i), (cx_i - 6, cy_i)], fill=(120, 255, 160), width=1)
        draw.line([(cx_i + 6, cy_i), (cx_i + 22, cy_i)], fill=(120, 255, 160), width=1)
        # Bright center aim dot
        draw.ellipse([cx_i - 3, cy_i - 3, cx_i + 3, cy_i + 3], fill=(255, 64, 64), outline=(255, 255, 255))

    return img


def render_ortho_panel(
    width: int,
    height: int,
    tris: List[tuple],
    view_dir: Vec3,
    up_hint: Vec3,
    center: Vec3,
    world_span: float,
    title: str,
    axis_labels: bool = True,
    font=None,
    font_sm=None,
) -> Image.Image:
    """Render an orthographic technical view with labeled RGB XYZ axes and unit grid."""
    img = Image.new("RGB", (width, height), (22, 25, 32))
    draw = ImageDraw.Draw(img)

    f = view_dir.normalized()  # vector FROM camera TOWARD scene
    r = f.cross(up_hint)
    if r.length_sq() < 1e-6:
        r = f.cross(Vec3(0.0, 0.0, 1.0))
    r = r.normalized()
    u = r.cross(f).normalized()

    scale = min(width, height) * 0.80 / max(1e-4, world_span)
    half_w = 0.5 * width
    half_h = 0.5 * height

    def proj(pt: Vec3) -> Tuple[float, float, float]:
        d = pt - center
        vx = d.dot(r)
        vy = d.dot(u)
        vz = d.dot(f)
        return (half_w + vx * scale, half_h - vy * scale, vz)

    # Background 1-unit measurement grid centered at origin (0,0,0)
    ox, oy, _ = proj(Vec3(0.0, 0.0, 0.0))
    grid_col = (34, 39, 48)
    step_px = scale
    if step_px >= 10.0:
        for k in range(-20, 21):
            gx = ox + k * step_px
            gy = oy + k * step_px
            if 0 <= gx <= width:
                draw.line([(gx, 0), (gx, height)], fill=grid_col, width=1)
            if 0 <= gy <= height:
                draw.line([(0, gy), (width, gy)], fill=grid_col, width=1)

    l1 = Vec3(-0.5, 0.7, 0.5).normalized()
    l2 = (f * -1.0).normalized()

    render_list = []
    cx, cy, cz = center.x, center.y, center.z
    rx, ry, rz = r.x, r.y, r.z
    ux, uy, uz = u.x, u.y, u.z
    fx, fy, fz = f.x, f.y, f.z

    for p0, p1, p2, base_col, outline in tris:
        e1x, e1y, e1z = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        e2x, e2y, e2z = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
        nx = e1y * e2z - e1z * e2y
        ny = e1z * e2x - e1x * e2z
        nz = e1x * e2y - e1y * e2x
        nlen = math.sqrt(nx * nx + ny * ny + nz * nz)
        if nlen < 1e-9:
            continue
        inv_n = 1.0 / nlen
        nx *= inv_n
        ny *= inv_n
        nz *= inv_n
        shade = 0.28 + 0.48 * abs(nx * l1.x + ny * l1.y + nz * l1.z) + 0.30 * abs(nx * l2.x + ny * l2.y + nz * l2.z)
        col = (
            min(255, int(base_col[0] * shade)),
            min(255, int(base_col[1] * shade)),
            min(255, int(base_col[2] * shade)),
        )

        pts_2d = []
        z_sum = 0.0
        for px, py, pz in (p0, p1, p2):
            dx, dy, dz = px - cx, py - cy, pz - cz
            sx = half_w + (dx * rx + dy * ry + dz * rz) * scale
            sy = half_h - (dx * ux + dy * uy + dz * uz) * scale
            vz = dx * fx + dy * fy + dz * fz
            pts_2d.append((sx, sy))
            z_sum += vz
        render_list.append((z_sum / 3.0, pts_2d, col, outline))

    render_list.sort(key=lambda it: it[0], reverse=True)
    for _z, pts_2d, col, outline in render_list:
        draw.polygon(pts_2d, fill=col, outline=outline)

    # Draw RGB XYZ Coordinate Axes from origin (0,0,0) (the Prop1 Grip Origin!)
    if axis_labels:
        axis_len = 2.6
        p_o = proj(Vec3(0, 0, 0))
        axes = [
            (Vec3(axis_len, 0, 0), (255, 85, 85), "+X (down)"),
            (Vec3(-axis_len, 0, 0), (255, 165, 140), "-X (UP/rail)"),
            (Vec3(0, axis_len * 1.4, 0), (85, 255, 110), "+Y (FWD/tip)"),
            (Vec3(0, -axis_len, 0), (140, 210, 140), "-Y (stock)"),
            (Vec3(0, 0, axis_len), (90, 175, 255), "+Z (RIGHT/prod)"),
        ]
        for vec, col, lbl in axes:
            p_e = proj(vec)
            dx = p_e[0] - p_o[0]
            dy = p_e[1] - p_o[1]
            if dx * dx + dy * dy > 100.0:
                draw.line([(p_o[0], p_o[1]), (p_e[0], p_e[1])], fill=col, width=2)
                draw.ellipse([p_e[0] - 3, p_e[1] - 3, p_e[0] + 3, p_e[1] + 3], fill=col)
                draw.text((p_e[0] + 5, p_e[1] - 7), lbl, fill=col, font=font_sm)
        # Origin marker (Prop1 attachment point)
        draw.ellipse([p_o[0] - 5, p_o[1] - 5, p_o[0] + 5, p_o[1] + 5], fill=(255, 230, 60), outline=(0, 0, 0))
        draw.text((p_o[0] + 7, p_o[1] + 4), "ORIGIN (0,0,0) = Prop1 Grip", fill=(255, 235, 100), font=font_sm)

    # Title banner
    draw.rectangle([0, 0, width, 30], fill=(14, 16, 22))
    draw.text((10, 6), title, fill=(240, 244, 250), font=font)
    draw.rectangle([0, 0, width - 1, height - 1], outline=(70, 78, 92), width=1)
    return img


# ---------------------------------------------------------------------------
# Diagnostics & Studio Pipeline
# ---------------------------------------------------------------------------
def load_font(size: int, mono: bool = False):
    candidates = (
        ["/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"]
        if mono
        else ["/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
              "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"]
    )
    for c in candidates:
        if os.path.exists(c):
            return ImageFont.truetype(c, size)
    return ImageFont.load_default()


def print_mesh_diagnostics(
    body: OgreMesh,
    loaded: Optional[OgreMesh],
    unloaded: Optional[OgreMesh],
    bolt: Optional[OgreMesh],
):
    print("=" * 78)
    print("REAL KENSHI BINARY .MESH GEOMETRIC DIAGNOSTICS")
    print("=" * 78)
    for tag, m in [("BODY", body), ("LOADED STRING", loaded), ("UNLOADED STRING", unloaded), ("BOLT", bolt)]:
        if m is None:
            continue
        mn, mx, ct = m.bounds()
        ext = (mx[0] - mn[0], mx[1] - mn[1], mx[2] - mn[2])
        print(f"[{tag:15s}] {m.name} ({m.version}) | verts={len(m.verts):5d}, tris={len(m.tris):5d}")
        print(f"    min=({mn[0]:+6.2f}, {mn[1]:+6.2f}, {mn[2]:+6.2f})  max=({mx[0]:+6.2f}, {mx[1]:+6.2f}, {mx[2]:+6.2f})")
        print(f"    ext=({ext[0]:6.2f}, {ext[1]:6.2f}, {ext[2]:6.2f})  centroid=({ct[0]:+6.2f}, {ct[1]:+6.2f}, {ct[2]:+6.2f})")

    # Slice along Y to prove stock vs grip vs rail vs bow prod
    mn, mx, _ = body.bounds()
    y0, y1 = mn[1], mx[1]
    print(f"\n[{body.name}] Cross-Sectional Profile Along Local Y (Stock -> Tip):")
    nbins = 8
    step = (y1 - y0) / nbins if y1 > y0 else 1.0
    for b in range(nbins):
        lo = y0 + b * step
        hi = lo + step + (0.01 if b == nbins - 1 else 0.0)
        sl = [v for v in body.verts if lo <= v[1] < hi]
        if not sl:
            continue
        xs = [v[0] for v in sl]
        zs = [v[2] for v in sl]
        z_span = max(zs) - min(zs)
        x_span = max(xs) - min(xs)
        part = ""
        if z_span > 2.0:
            part = "<- BOW PROD / LIMBS (widest Z)"
        elif b == 0:
            part = "<- BUTTSTOCK (tallest +X drop)"
        elif min(xs) < -1.10:
            part = "<- TRIGGER BOX / TOP SIGHT RAIL (-X peak)"
        else:
            part = "<- BARREL / BOLT RAIL"
        print(f"    Y=[{lo:+5.2f}..{hi:+5.2f}]: n={len(sl):4d}  X=[{min(xs):+5.2f},{max(xs):+5.2f}] (h={x_span:4.2f})  Z=[{min(zs):+5.2f},{max(zs):+5.2f}] (w={z_span:4.2f})  {part}")

    print("\nVERIFIED LOCAL AXIS ORIENTATION (for Bip01 Prop1 weld):")
    print("  - Local +Y = FORWARD (Buttstock at -Y -> Trigger/Grip near 0 -> Bow Prod & Front Tip at +Y)")
    print("  - Local -X = UP      (Top sight rail & bowstring at X ~ -0.88..-1.25; stock/grip drops to +X ~ +0.76)")
    print("  - Local +Z = RIGHT   (Symmetric bow prod wings spanning -Z .. +Z; Z=0 is center sightline)")
    if loaded and unloaded:
        lmn, lmx, _ = loaded.bounds()
        umn, umx, _ = unloaded.bounds()
        print(f"  - Bowstring X(height): [{lmn[0]:+.2f}, {lmx[0]:+.2f}] (center {(lmn[0]+lmx[0])*0.5:+.2f})")
        print(f"  - Bowstring draw travel along Y: unloaded Y_min={umn[1]:+.2f} -> loaded Y_min={lmn[1]:+.2f} (prod tips at Y={lmx[1]:+.2f}, Z=+/-{lmx[2]:.2f})")
    print("=" * 78)


def render_weapon_studio(
    wkey: str,
    skel: OgreSkeleton,
    args,
    save_suffix: Optional[str] = None,
    render_orthos: bool = True,
) -> dict:
    # Resolve weapon mesh set & per-model profile
    wk = wkey.lower()
    if wk in WEAPON_PRESETS:
        preset = WEAPON_PRESETS[wk]
        weapon_label = preset["label"]
        prof_id = preset["profile_id"]
        profile = CROSSBOW_PROFILES[prof_id]
        body_path = os.path.join(CROSSBOW_DIR, preset["body"])
        loaded_path = os.path.join(CROSSBOW_DIR, preset["loaded"])
        unloaded_path = os.path.join(CROSSBOW_DIR, preset["unloaded"])
        bolt_path = os.path.join(CROSSBOW_DIR, preset["bolt"])
    else:
        body_path = wkey if os.path.isabs(wkey) else os.path.join(CROSSBOW_DIR, wkey)
        weapon_label = os.path.basename(body_path)
        prof_id = "toothpick"
        profile = CROSSBOW_PROFILES[prof_id]
        loaded_path = ""
        unloaded_path = ""
        bolt_path = ""

    body_mesh = parse_ogre_mesh(body_path)
    loaded_mesh = parse_ogre_mesh(loaded_path) if loaded_path and os.path.exists(loaded_path) else None
    unloaded_mesh = parse_ogre_mesh(unloaded_path) if unloaded_path and os.path.exists(unloaded_path) else None
    bolt_mesh = parse_ogre_mesh(bolt_path) if bolt_path and os.path.exists(bolt_path) else None

    print_mesh_diagnostics(body_mesh, loaded_mesh, unloaded_mesh, bolt_mesh)

    font_title = load_font(16, mono=False)
    font_sub = load_font(12, mono=True)
    font_sm = load_font(11, mono=True)

    # Find exact rail centerline Z and rail top X directly from this mesh!
    rail_vs = [v for v in body_mesh.verts if 1.5 <= v[1] <= 5.5 and abs(v[2]) < 0.65]
    center_z = 0.5 * (min(v[2] for v in rail_vs) + max(v[2] for v in rail_vs)) if rail_vs else 0.0
    rail_top_x = min(v[0] for v in rail_vs) if rail_vs else -1.00
    all_center_vs = [v for v in body_mesh.verts if abs(v[2] - center_z) < 0.45]
    if loaded_mesh:
        all_center_vs.extend([v for v in loaded_mesh.verts if abs(v[2] - center_z) < 0.45])
    peak_center_x = min(v[0] for v in all_center_vs) if all_center_vs else rail_top_x
    b_mn, b_mx, _ = body_mesh.bounds()

    bolt_on_rail_verts = make_bolt_on_rail_verts(bolt_mesh, loaded_mesh, body_mesh=body_mesh) if bolt_mesh else None

    ortho_out_path = ""
    if render_orthos:
        ortho_tris: List[tuple] = []
        ortho_tris.extend(transform_mesh_to_tris(body_mesh, Vec3(), Quat.identity(), (140, 125, 110), outline=(45, 42, 40), highlight_rail=True))
        if loaded_mesh:
            ortho_tris.extend(transform_mesh_to_tris(loaded_mesh, Vec3(), Quat.identity(), (245, 210, 95), outline=(140, 105, 30)))
        if bolt_mesh and bolt_on_rail_verts:
            ortho_tris.extend(transform_mesh_to_tris(bolt_mesh, Vec3(), Quat.identity(), (235, 95, 75), outline=(120, 35, 25), verts_override=bolt_on_rail_verts))

        all_v = body_mesh.verts + (loaded_mesh.verts if loaded_mesh else [])
        xs = [v[0] for v in all_v]
        ys = [v[1] for v in all_v]
        zs = [v[2] for v in all_v]
        mesh_center = Vec3(0.5 * (min(xs) + max(xs)), 0.5 * (min(ys) + max(ys)), 0.5 * (min(zs) + max(zs)))
        mesh_span = max(max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs)) * 0.94

        ow, oh = 680, 520
        o_front = render_ortho_panel(ow, oh, ortho_tris, Vec3(0, -1, 0), Vec3(-1, 0, 0), mesh_center, mesh_span * 0.80,
                                     "FRONT VIEW (Looking from +Y Muzzle -> -Y Stock | -X UP)", font=font_title, font_sm=font_sm)
        o_side = render_ortho_panel(ow, oh, ortho_tris, Vec3(0, 0, -1), Vec3(-1, 0, 0), mesh_center, mesh_span,
                                    "SIDE PROFILE (Looking from +Z -> -Z | -X UP, +Y RIGHT)", font=font_title, font_sm=font_sm)
        o_top = render_ortho_panel(ow, oh, ortho_tris, Vec3(1, 0, 0), Vec3(0, 1, 0), mesh_center, mesh_span,
                                   "TOP-DOWN VIEW (Looking from -X Top -> +X Bottom | +Y UP)", font=font_title, font_sm=font_sm)
        o_iso = render_ortho_panel(ow, oh, ortho_tris, Vec3(0.45, -0.58, -0.68), Vec3(-1, 0, 0), mesh_center, mesh_span * 1.02,
                                   f"ISOMETRIC 3D ({weapon_label} + Loaded String + Bolt)", font=font_title, font_sm=font_sm)

        ortho_sheet = Image.new("RGB", (ow * 2, oh * 2 + 48), (14, 16, 22))
        odraw = ImageDraw.Draw(ortho_sheet)
        odraw.text((16, 7), f"KENSHI REAL .MESH ORTHO DIAGNOSTICS: {weapon_label}", fill=(245, 232, 175), font=font_title)
        odraw.text(
            (16, 28),
            f"Body X:[{b_mn[0]:+.2f},{b_mx[0]:+.2f}] Y:[{b_mn[1]:+.2f},{b_mx[1]:+.2f}] Z:[{b_mn[2]:+.2f},{b_mx[2]:+.2f}] | CenterZ={center_z:+.2f} | Gold=Loaded, Red=Bolt",
            fill=(185, 196, 212),
            font=font_sub,
        )
        ortho_sheet.paste(o_front, (0, 48))
        ortho_sheet.paste(o_side, (ow, 48))
        ortho_sheet.paste(o_top, (0, 48 + oh))
        ortho_sheet.paste(o_iso, (ow, 48 + oh))

        ortho_name = f"crossbow_orthos_{save_suffix}.png" if save_suffix else "crossbow_mesh_orthos.png"
        ortho_out_path = os.path.join(args.out_dir, ortho_name)
        ortho_sheet.save(ortho_out_path)

    # 3. Render 6-Panel Contact Sheet with exact per-model ADS FOV & recoil kick!
    ads_fov = 85.0 * profile["ads_fov_scale"]
    recoil_fov = ads_fov + profile["recoil_kick_deg"]
    pw, ph = 640, 420
    panels_spec = [
        ("1. 1P HIP-FIRE READY (FOV 85 deg)",                       "hip",         0.0,  85.0,       True,  "loaded",   True),
        (f"2. 1P IRON SIGHTS ADS (FOV {ads_fov:.1f} deg)",          "ads",         0.0,  ads_fov,    True,  "loaded",   True),
        (f"3. 1P SHOOT RECOIL PEAK (FOV {recoil_fov:.1f} deg)",     "recoil_peak", 0.0,  recoil_fov, True,  "unloaded", False),
        ("4. 1P RELOAD 45% - DRAWING STRING (FOV 85)",              "reload",      0.45, 85.0,       True,  "morph45",  False),
        ("5. 1P RELOAD 80% - SEATING BOLT (FOV 85)",                "reload",      0.80, 85.0,       True,  "loaded",   "seating"),
        ("6. 3P SIDE / OVER-SHOULDER AIM VIEW",                     "tp_aim",      0.0,  52.0,       False, "loaded",   True),
    ]

    rendered_panels = []
    ads_metrics = {}
    print(f"\n[RIG] Pose & Sightline Telemetry for {weapon_label} (adsFovScale={profile['ads_fov_scale']:.2f}):")
    for title, mode, rfrac, fov_deg, is_fp, str_mode, bolt_mode in panels_spec:
        pose = compute_crossbow_pose(mode, reload_frac=rfrac, profile=profile)
        info = apply_fp_viewmodel_rig(
            skel,
            pose,
            using_fp_view=is_fp,
            vm_height_offset=args.vm_height,
            vm_forward_offset=args.vm_forward,
            eye_up_offset=args.eye_up,
            eye_forward=args.eye_fwd,
            profile=profile,
        )

        tris = build_skeleton_geometry(skel, include_head_and_legs=(not is_fp))
        p_pos = info["prop1_pos"]
        p_ori = info["prop1_ori"]

        tris.extend(transform_mesh_to_tris(body_mesh, p_pos, p_ori, (140, 125, 110), outline=(42, 38, 36), highlight_rail=True))

        if str_mode == "loaded" and loaded_mesh:
            tris.extend(transform_mesh_to_tris(loaded_mesh, p_pos, p_ori, (250, 215, 95), outline=(140, 105, 25)))
        elif str_mode == "unloaded" and unloaded_mesh:
            tris.extend(transform_mesh_to_tris(unloaded_mesh, p_pos, p_ori, (215, 185, 110), outline=(110, 90, 45)))
        elif str_mode == "morph45" and unloaded_mesh and loaded_mesh:
            t_draw = smoother_step(0.18, 0.68, rfrac)
            mv = morph_bowstring_verts(unloaded_mesh, loaded_mesh, t_draw)
            tris.extend(transform_mesh_to_tris(loaded_mesh, p_pos, p_ori, (255, 220, 100), outline=(150, 110, 30), verts_override=mv))

        if bolt_mesh and bolt_mode:
            if bolt_mode == "seating":
                bv = make_bolt_on_rail_verts(bolt_mesh, loaded_mesh, offset_x=-0.55, offset_y=-0.65, offset_z=-0.35, body_mesh=body_mesh)
                tris.extend(transform_mesh_to_tris(bolt_mesh, p_pos, p_ori, (240, 95, 72), outline=(120, 35, 25), verts_override=bv))
            else:
                tris.extend(transform_mesh_to_tris(bolt_mesh, p_pos, p_ori, (240, 95, 72), outline=(120, 35, 25), verts_override=bolt_on_rail_verts))

        # Exact sightline & buttstock clearance relative to 1P camera eye!
        eye = info["eye_pos"]
        check_verts = body_mesh.verts + (loaded_mesh.verts if loaded_mesh else [])
        butt_min_f = min(
            ((p_pos + p_ori.rotate(Vec3(vx, vy, vz))) - eye).dot(info["f_orth"])
            for (vx, vy, vz) in check_verts
        )
        # Highest point along center sight corridor relative to eye!
        center_max_u = max(
            ((p_pos + p_ori.rotate(Vec3(vx, vy, vz))) - eye).dot(info["u_orth"])
            for (vx, vy, vz) in all_center_vs
        ) if all_center_vs else -1.0

        rail_world = p_pos + p_ori.rotate(Vec3(rail_top_x, b_mx[1] * 0.70, center_z))
        rail_rel = rail_world - eye
        rail_right = rail_rel.dot(info["r_orth"])
        rail_up = rail_rel.dot(info["u_orth"])
        rail_fwd = rail_rel.dot(info["f_orth"])
        r_err = (info["r_actual"] - info["r_target"]).length()
        l_err = (info["l_actual"] - info["l_target"]).length()
        print(
            f"  {title:48s} | IK=({r_err:.2f},{l_err:.2f}) | "
            f"ButtMinF={butt_min_f:+.2f}u | PeakU={center_max_u:+.2f}u | "
            f"Rail=(R={rail_right:+.2f}, U={rail_up:+.2f}, F={rail_fwd:+.2f})"
        )

        if mode == "ads":
            ads_metrics = {
                "weapon": prof_id,
                "label": weapon_label,
                "butt_min_f": butt_min_f,
                "peak_u": center_max_u,
                "rail_r": rail_right,
                "rail_u": rail_up,
                "rail_f": rail_fwd,
                "r_err": r_err,
                "l_err": l_err,
                "ads_fov": ads_fov,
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
            cam_3p_pos = Vec3(-18.5, 16.8, -9.2)
            look_at = Vec3(-0.5, 14.2, 4.4)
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
            f"ButtMinF={butt_min_f:+.2f}u | PeakU={center_max_u:+.2f}u | Rail R={rail_right:+.2f} U={rail_up:+.2f} | IK={r_err:.2f}/{l_err:.2f}"
        )
        pdraw.text((10, ph - 19), footer, fill=(175, 215, 240), font=font_sm)
        pdraw.rectangle([0, 0, pw - 1, ph - 1], outline=(78, 86, 102), width=1)
        rendered_panels.append(panel_img)

    header_h = 48
    sheet = Image.new("RGB", (pw * 3, ph * 2 + header_h), (14, 16, 22))
    sdraw = ImageDraw.Draw(sheet)
    sdraw.text(
        (16, 7),
        f"KENSHI CROSSBOW 1P/3P RIG VERIFICATION STUDIO  |  Weapon: {weapon_label}  |  adsFovScale={profile['ads_fov_scale']:.2f}",
        fill=(255, 232, 165),
        font=font_title,
    )
    sdraw.text(
        (16, 28),
        f"Profile={prof_id}  fpPush=(hip:{profile['fp_hip_push']:.2f}, ads:{profile['fp_ads_push']:.2f})  recoil=(kick:{profile['recoil_kick_deg']:.1f}d, z:{profile['recoil_back_z']:+.3f})  |  Blue=R Arm, Olive=L Arm, Gold=String, Red=Bolt",
        fill=(185, 196, 212),
        font=font_sub,
    )

    for idx, pimg in enumerate(rendered_panels):
        col = idx % 3
        row = idx // 3
        sheet.paste(pimg, (col * pw, header_h + row * ph))

    sheet_name = f"crossbow_sheet_{save_suffix}.png" if save_suffix else "crossbow_sheet.png"
    sheet_out_path = os.path.join(args.out_dir, sheet_name)
    sheet.save(sheet_out_path)
    ads_metrics["sheet_path"] = sheet_out_path
    ads_metrics["ortho_path"] = ortho_out_path
    return ads_metrics


def main():
    t0 = time.perf_counter()
    parser = argparse.ArgumentParser(description="Kenshi Crossbow Offline 3D Visual Verification Studio")
    parser.add_argument(
        "--weapon",
        default="toothpick",
        help=f"Weapon preset ({', '.join(WEAPON_PRESETS.keys())}) or path to .mesh file",
    )
    parser.add_argument("--all", action="store_true", help="Render contact sheets for ALL 6 Kenshi crossbow models")
    parser.add_argument("--no-orthos", action="store_true", help="Skip rendering orthographic diagnostic sheets")
    parser.add_argument("--out-dir", default=DEFAULT_OUT_DIR, help="Output directory for rendered PNGs")
    parser.add_argument("--vm-height", type=float, default=-0.80, help="cfg.vmHeightOffset (default -0.80 from config.h)")
    parser.add_argument("--vm-forward", type=float, default=1.60, help="cfg.vmForwardOffset (default 1.60 from config.h)")
    parser.add_argument("--eye-up", type=float, default=2.10, help="cfg.eyeUpOffset (default 2.10 from config.h)")
    parser.add_argument("--eye-fwd", type=float, default=0.80, help="cfg.eyeForward (default 0.80 from config.h)")
    args = parser.parse_args()

    os.makedirs(args.out_dir, exist_ok=True)
    skel = parse_ogre_skeleton(SKELETON_PATH)

    b_r_sh = skel.get("Bip01 R UpperArm")
    b_r_el = skel.get("Bip01 R Forearm")
    b_r_hn = skel.get("Bip01 R Hand")
    b_hd = skel.get("Bip01 Head")
    L1 = (b_r_el.derived_pos - b_r_sh.derived_pos).length()
    L2 = (b_r_hn.derived_pos - b_r_el.derived_pos).length()
    print(f"[SKELETON] male_skeleton.skeleton ({len(skel.bones_by_handle)} bones)")
    print(f"    Bip01 Head={b_hd.derived_pos}  EyePos={b_hd.derived_pos + Vec3(0, args.eye_up, args.eye_fwd)}")
    print(f"    R Shoulder={b_r_sh.derived_pos}  L1(upper)={L1:.2f}  L2(forearm)={L2:.2f}  MaxReach={L1+L2:.2f}")

    if args.all:
        summary = []
        for wk in CANONICAL_MODELS:
            m = render_weapon_studio(wk, skel, args, save_suffix=wk, render_orthos=(not args.no_orthos))
            summary.append(m)
        print("\n" + "=" * 100)
        print("ALL 6 KENSHI CROSSBOWS — 1P ADS CALIBRATION SUMMARY")
        print("=" * 100)
        for m in summary:
            ok_butt = "PASS" if m["butt_min_f"] >= 2.8 else "FAIL"
            ok_peak = "PASS" if m["peak_u"] <= -0.15 else "FAIL"
            ok_cent = "PASS" if abs(m["rail_r"]) <= 0.05 else "FAIL"
            ok_ik   = "PASS" if (m["r_err"] < 0.05 and m["l_err"] < 0.05) else "FAIL"
            print(
                f"  {m['label']:22s} | ButtMinF={m['butt_min_f']:+5.2f}u [{ok_butt}] | "
                f"PeakU={m['peak_u']:+5.2f}u [{ok_peak}] | RailR={m['rail_r']:+5.2f}u [{ok_cent}] | "
                f"IK=({m['r_err']:.2f},{m['l_err']:.2f}) [{ok_ik}] | FOV={m['ads_fov']:4.1f}d"
            )
            print(f"      -> {m['sheet_path']}")
        print("=" * 100)
    else:
        m = render_weapon_studio(args.weapon, skel, args, save_suffix=None, render_orthos=(not args.no_orthos))
        print(f"\n[DONE] Contact Sheet: {m['sheet_path']}")
        if m["ortho_path"]:
            print(f"[DONE] Ortho Sheet  : {m['ortho_path']}")

    elapsed = time.perf_counter() - t0
    print(f"[TIME] Total studio runtime: {elapsed:.2f}s")


if __name__ == "__main__":
    main()
