# BeepFP (`BeepFP_x64.dll`)

[![CI](https://github.com/markjacksoncerberus/BeepFP/actions/workflows/ci.yml/badge.svg)](https://github.com/markjacksoncerberus/BeepFP/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-amber.svg)](LICENSE)

A built-from-scratch native **Ogre3D engine plugin** for **Kenshi (1.0.68 x64)** that transforms Kenshi into a full **First-Person & Seamless Third-Person Action RPG** — reusing your character's real 3D Kenshi body, armor, robotics, weapons, and physics.

---

## Easy 3-Step Install (No Coding Required)

1. **Download** the latest **`BeepFP-v*-win64.zip`** from the [**Releases**](https://github.com/markjacksoncerberus/BeepFP/releases) page and **unzip it**.
2. **Run the installer**:
   - **Windows (Steam / GOG):** Double-click **`INSTALL.bat`** — it automatically finds your Kenshi folder (even on custom Steam library drives, or pops up a folder picker if needed), backs up your original files, and installs the plugin. *(To uninstall anytime, double-click **`UNINSTALL.bat`**.)*
   - **Linux / Steam Deck (Steam Proton):** Open a terminal in the unzipped folder and run `./deploy.sh` *(uninstall anytime with `./deploy.sh --uninstall`)*.
3. **Play!** Launch Kenshi normally, load a save, and press **Right Alt** to jump straight into First-Person!

> Settings are saved to `BeepFP.ini` and logs to `BeepFP.log` inside your Kenshi game directory.

---

## Key Features

- **Real-Model First-Person & Seamless 3rd-Person Action Camera**
  - Smooth scroll-wheel zoom from **True First-Person** (real character body, armor, robotic limbs, clothes, and equipped 3D weapon driven via `Ogre::Skeleton::_getBoneMatrices` hook + analytical 2-Bone IK + head/neck/hair/headgear invisibility) out into an over-the-shoulder **3rd-Person Action RPG Camera** with spring-arm terrain collision.
  - Press **Right Alt** anytime to toggle cleanly between Action Mode (1P/3P) and standard Kenshi World Camera.
  - 1 kHz DirectInput8 raw mouse-look, RPG Sprint (`Shift`), Auto-Run (`Z`), true 3D Jump (`Space`) with ceiling-aware indoor ground probing, and limited-pan immersive unconscious/playing-dead view.

- **7-Archetype Directional Melee, Combos, Martial Arts & Limb Hitboxes**
  - Distinct multi-hit combo choreography & heavy charged attacks (**hold LMB**) tailored to every weapon archetype: **Heavy Weapons**, **Katanas**, **Short Blades**, **Sabres**, **Hackers**, **Polearms**, and **Unarmed Martial Arts** (with skill-level move unlocks, jumping strikes, and flying jump kicks).
  - Continuous sub-stepped swept blade/fist/foot collision against live anatomical **7-limb capsules** (`Head`, `Chest`, `Stomach`, `L/R Arm`, `L/R Leg`), routing damage directly into Kenshi's `MedicalSystem` with armor mitigation, bleeding, stagger, XP, directional dismemberment, manual Block & timed **Perfect Parry** (`RMB`), and Dodge (`Q`).

- **FPS Crossbows, Iron Sights, Scopes & Weapon Modding Workbench**
  - Calibrated 3D Aim-Down-Sights (`RMB`), animated reload sequences, physics bolt limb-damage targeting, and suppressed auto-melee swap in 1P/3P mode.
  - Interactive **Weapon Modding Workbench (`F7`)** and quick optic cycling (`O`) with 5 optical sights/scopes (Iron Sights, Wasteland Reflex, 2.5x Recon Scope, 4.5x Marksman Scope, Skeleton Thermal Rangefinder) plus melee edge, guard, and balance modifications.

- **Chronicles Quest Engine (105 Quest Chains + Infinite Radiant Contracts)**
  - **105 authored multi-stage RPG quest chains** across 10 sagas, 214 unique NPC personas, 12 factions, 24 frontier towns, and infinite procedural **Radiant Contracts**.
  - Supports branching dialogue with skill/item/time-window checks, timed deadlines, honor duels, stealth assassinations, slave liberations, multi-choice rewards (Cats, permanent skill upgrades, weapon forging, companion recruitment, building/town ownership deeds), scrolling compass waypoints, and a full **Chronicles Journal (`L`)** with World Atlas.

- **Kenshi-Native Scrap-Iron UI Suite**
  - Minimal 1P/3P HUD (7-limb paperdoll, unified target limb card, scrolling compass, crossbow reload ring & stance pills, compact clickable squad bar), native-styled scrap-iron FP Dialogue & Chronicles UI, custom Kenshi cursor rendering, and live Dear ImGui tuning overlay (`F10`).

---

## Controls

| Input | Action |
|---|---|
| **Right Alt** | Toggle 1st/3rd-Person Action Mode ↔ Vanilla World Camera |
| **Mouse Wheel** | Smoothly zoom between True 1st-Person and 3rd-Person Action Camera |
| **W A S D** | Camera-relative movement (`Shift` = sprint, `X` = walk/jog/run, `C` = sneak) |
| **Z / Num Lock** | Toggle Auto-Run |
| **Space** | 3D Jump (mid-air LMB = Flying Jump Kick / Plunging Slam; also stands up from Playing Dead) |
| **Left Click (LMB)** | Tap for weapon combo / **Hold** for Heavy Charged Attack / Fire Crossbow |
| **Right Click (RMB)** | Hold to Block / Tap for **Perfect Parry** / Aim Down Sights (Crossbows) |
| **R** | Draw / Sheathe equipped weapon |
| **F** | Switch between Primary (`Weapon I`) and Secondary (`Weapon II`) |
| **Q** | Manual Dodge |
| **E** | Interact / Talk to NPC / Loot (`1–9` selects dialogue replies) |
| **L** | Open / Close Chronicles Quest Journal & World Atlas |
| **F7 / O** | Open Weapon Modding Workbench (`F7`) / Quick-cycle Crossbow Optics (`O`) |
| **I** | Open / Close Kenshi Native Inventory (automatically unlocks cursor) |
| **Left Alt (hold)** | Temporarily release mouse cursor |
| **\[ / \]** | Switch active 1P/3P character across squadmates |
| **F8** | Toggle 3D Limb Hitbox & Blade Trail debug wireframe |
| **F10** | Open / Close live Dear ImGui settings & telemetry overlay |
| **F11** | Capture raw backbuffer screenshot (`BeepFP_shot.bmp`) |

---

## Building From Source

BeepFP cross-compiles cleanly to a native 64-bit Windows DLL (`BeepFP_x64.dll`) on Linux using `llvm-mingw` + `CMake` + `Ninja`.

```bash
# 1. Clone with submodules (Dear ImGui + MinHook)
git clone --recursive https://github.com/markjacksoncerberus/BeepFP.git
cd BeepFP

# 2. Install llvm-mingw into .toolchain/llvm-mingw (or set LLVM_MINGW_BIN)
#    https://github.com/mstorsjo/llvm-mingw/releases

# 3. Build BeepFP_x64.dll
./build.sh

# 4. Deploy into Steam Kenshi (Linux + Proton)
./deploy.sh
```

### Running the Headless ASan/UBSan Simulation Suite (37,800+ Checks)

```bash
g++ -std=c++20 -O1 -g -Wall -Wextra -Werror \
  -Wno-unused-parameter -Wno-missing-field-initializers \
  -DBEEPFP_HEADLESS_TEST -fsanitize=address,undefined \
  -Isrc \
  tests/sim_harness.cpp \
  src/viewmodel/fp_animator.cpp \
  src/viewmodel/melee_choreography.cpp \
  src/core/config.cpp \
  src/rpg/weapon_mods.cpp \
  src/rpg/quest_engine.cpp \
  src/rpg/quest_content.cpp \
  src/rpg/quests_saga_{1..10}.cpp \
  -o /tmp/beepfp_sim_harness && /tmp/beepfp_sim_harness
```

---

## Automated Releases (GitHub Actions)

- **CI ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)):** Runs on every push/PR to `main` — builds `BeepFP_x64.dll`, verifies Ogre plugin exports (`dllStartPlugin`/`dllStopPlugin`), uploads the compiled DLL artifact, and runs the full ASan/UBSan headless test suite.
- **Release ([`.github/workflows/release.yml`](.github/workflows/release.yml)):** Push any version tag (e.g. `git tag v1.0.0 && git push origin v1.0.0`) or trigger manually from the Actions tab to run the test gate, build `BeepFP_x64.dll`, package `BeepFP-<tag>-win64.zip` with installers + `SHA256SUMS.txt`, and publish a GitHub Release automatically.

---

## Credits & License

- Built on top of [Dear ImGui](https://github.com/ocornut/imgui) (MIT) and [MinHook](https://github.com/TsudaKageyu/minhook) (BSD-2-Clause).
- BeepFP is an unofficial community mod for Kenshi (Lo-Fi Games) and ships **zero** proprietary Kenshi assets.
- Released under the [**MIT License**](LICENSE).
