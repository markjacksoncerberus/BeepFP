#pragma once
#include "core/math.h"
#include "engine/offsets.h"

namespace bfp {

// ============================================================================
// Archetype IDs — matches src/viewmodel/melee_profiles.h MeleeArchetype 1:1:
//   0 = Unarmed
//   1 = Katana
//   2 = ShortBlade
//   3 = Sabre
//   4 = Heavy
//   5 = Hacker2H
//   6 = Hacker1H
//   7 = Polearm
//   8 = Blunt
// ============================================================================
namespace ChoreoArchetype {
constexpr int Unarmed    = 0;
constexpr int Katana     = 1;
constexpr int ShortBlade = 2;
constexpr int Sabre      = 3;
constexpr int Heavy      = 4;
constexpr int Hacker2H   = 5;
constexpr int Hacker1H   = 6;
constexpr int Polearm    = 7;
constexpr int Blunt      = 8;
constexpr int Count      = 9;
} // namespace ChoreoArchetype

// Standard melee combo chain window (seconds after previous strike + recovery completes)
constexpr float kMeleeComboWindowSec = 1.55f;

enum class MeleeMoveId : int {
    None = 0,

    // Katana (4-hit flowing samurai chain + thrust + Lv50 Master Downward Double-Cut!)
    KatanaKesaSlash,
    KatanaGyakuRising,
    KatanaWaistNuki,
    KatanaJodanCleave,
    KatanaTsukiThrust,
    KatanaDoubleCut,       // Lv 50+ (vanilla Kenshi 2-hit Downward Combo!)

    // Short Blade (4-hit rapid shinobi / assassin chain + Lv50 Twin Fang Flurry!)
    ShortShinobiFlick,
    ShortCrossGut,
    ShortRisingCut,
    ShortThroatLunge,
    ShortTwinFlurry,       // Lv 50+ (2-hit lightning assassin cross-flurry!)

    // Sabre (4-hit cavalry / duelist chain + Lv50 Duelist Double Riposte!)
    SabreMoulinet,
    SabreBackhandRiposte,
    SabreRisingSweep,
    SabreFencingLunge,
    SabreDoubleRiposte,    // Lv 50+ (2-hit duelist cross-riposte!)

    // Heavy (3-hit colossal momentum chain + battering thrust + Lv50 Titan Cleave!)
    HeavyDiagonalDrag,
    HeavyRisingGolfSwing,
    HeavyGuillotineSlam,
    HeavyBatteringThrust,
    HeavyTitanCleave,      // Lv 50+ (colossal wide-arc titan cleave!)

    // Hacker 2H & 1H (3-hit armor-crushing cleaver chain + spike jab + Lv50 Double-Rend!)
    HackerBeheadChop,
    HackerBackhandHook,
    HackerArmourSplitter,
    HackerSpikeJab,
    HackerDoubleRend,      // Lv 50+ (2-hit armor-cracking cross-rend!)

    // Polearm (4-hit sliding-shaft spear & glaive chain + Lv50 Dragon Twin-Thrust!)
    PolearmSpearThrust,
    PolearmWideGlaiveR,
    PolearmReverseSweepL,
    PolearmOverheadSmash,
    PolearmDoubleThrust,   // Lv 50+ (2-hit sliding-shaft double spear thrust!)

    // Blunt (3-hit crushing baton/club chain + jab + Lv50 Concussive Double-Bash!)
    BluntTempleCrack,
    BluntBackhandSnap,
    BluntSkullBash,
    BluntBatonJab,
    BluntDoubleBash,       // Lv 50+ (2-hit skull-rattling cross-bash!)

    // Official Vanilla Kenshi Martial Arts Skill Unlocks (EXACT FCS Levels!)
    UnarmedBadPunch,       // Lv 0-19  (vanilla ma badpunch: sloppy wild haymaker!)
    UnarmedLowKick,        // Lv 5+    (vanilla ma kicklow: snapping low shin/knee kick!)
    UnarmedLeftJab,        // Lv 15+   (crisp boxing left jab)
    UnarmedPalmStrike,     // Lv 15+   (vanilla ma shotei L: open-palm karate Shotei thrust!)
    UnarmedRightCross,     // Lv 5+    (solid straight right cross)
    UnarmedLeftHook,       // Lv 15+   (whipping left temple hook)
    UnarmedDoubleStrike,   // Lv 25+   (vanilla ma Double strike: 2-hit palm+knifehand!)
    UnarmedJumpKick,       // Lv 30+ / Airborne (vanilla ma jumpkick: soaring flying kick!)
    UnarmedDoublePunch,    // Lv 35+   (vanilla ma Double punch mid: 2-hit Chudan double punch!)
    UnarmedUppercut,       // Lv 20+   (rising jaw uppercut)
    UnarmedMegaKick,       // Lv 45+   (vanilla ma mega kick: devastating spinning roundhouse Mega Kick!)
    UnarmedFlyingKnee,     // Lv 55+   (vanilla ma jump knee: 2-hit soaring master Tiger Knee!)

    // Universal Specials (archetype-adaptive choreography!)
    JumpPlungeSlam,
    GuardParryDeflect,
    WeaponDrawFlourish,
    WeaponSheatheTuck,
    EvasiveDodge,

    Count
};

struct MeleeMoveTiming {
    MeleeMoveId  move = MeleeMoveId::None;
    const char*  moveName = "Idle";
    float        durationSec = 0.60f;
    float        hitStartSec = 0.16f;
    float        hitEndSec = 0.38f;
    float        recoveryAfterSec = 0.14f;
    float        damageMult = 1.0f;
    CutDirection effectiveCutDir = CUT_RIGHT;
    // Optional 2nd hit window for authentic Kenshi 2-hit techniques (Double Strike, Chudan Double, Flying Knee, Katana Double-Cut, etc.)
    float        hit2StartSec = 9.0f;
    float        hit2EndSec = 9.0f;
    float        hit2DamageMult = 1.0f;
    int          requiredSkillLevel = 0;

    bool IsMultiHit() const { return hit2StartSec < durationSec && hit2EndSec > hit2StartSec; }
};

struct MeleeChoreoEval {
    // View-space hand transforms (meters: x=right, y=up, z=forward; rotEuler: x=pitch, y=yaw, z=roll rad)
    Vec3  rPos{0.29f, -0.32f, 0.56f};
    Vec3  rRot{0.14f, -0.20f, 0.12f};
    Vec3  lPos{-0.31f, -0.50f, 0.36f};
    Vec3  lRot{0.14f, 0.22f, -0.12f};

    // Elbow IK pole hints (view-space direction vectors)
    Vec3  rPole{0.84f, -0.68f, -0.28f};
    Vec3  lPole{-0.80f, -0.76f, -0.36f};

    // Spine1 + Spine2 combat coil (x=pitch, y=yaw, z=roll rad)
    Vec3  torsoEuler{};

    // Shoulder-girdle clavicle elevation & protraction (rad)
    float rClavElev = 0.0f;
    float rClavPro  = 0.0f;
    float lClavElev = 0.0f;
    float lClavPro  = 0.0f;

    // Subtle camera micro-weight impulse (pitch, yaw, roll rad)
    Vec3  camKick{};

    // Real 3D Leg IK Drivers (Low Kick, Flying Jump Kick, Spinning Mega Kick, Flying Knee, & Airborne Jump Slam!)
    bool  showJumpKickLeg = false;
    Vec3  kickLegPos{0.06f, -0.85f, 0.30f};
    Vec3  kickLegRot{-0.50f, 0.0f, 0.0f};
    Vec3  kickKneePole{0.25f, 0.90f, 0.0f};
    float jumpSlamTuck = 0.0f;
    bool  isLeftHandStrike = false; // Tracks active striking fist for unarmed 1-hit & 2-hit alternating attacks!

    // Exact Hand-to-Weapon Contact Drivers for fp_viewmodel.cpp 3D handle IK lock:
    //   leftHandOnWeaponWeight: 1.0 = locked tightly to 3D handle/tsuka/shaft; 0.0 = free off-hand
    //   leftHandSlideY:         delta along weapon +Y shaft in Kenshi units (e.g. -2.2u on Polearm thrust, +1.2u on guard)
    float leftHandOnWeaponWeight = 0.0f;
    float leftHandSlideY = 0.0f;
    bool  useGuardGrip   = false;
    bool  useSprintGrip  = false;
};

// Returns true for two-handed archetypes (Katana, Heavy, Hacker2H, Polearm).
bool IsArchetypeTwoHanded(int archetypeId);

// Returns the signature combo chain length (2..4) unlocked at the given weapon/MA skill level.
int GetComboChainLength(int archetypeId, float skillLevel = 60.0f);

// Returns a short HUD label describing the highest special technique unlocked at this skill level!
const char* GetSkillUnlockTag(int archetypeId, float skillLevel);

// Selects the next bespoke melee attack timing & move ID for an archetype & live skill level:
//   - Respects exact vanilla Kenshi Martial Arts unlocks (Lv0 Bad Punch, Lv5 Low Kick, Lv15 Shotei Palm,
//     Lv25 Double Strike, Lv30 Jump Kick, Lv35 Chudan Double Punch, Lv45 Mega Kick, Lv55 Flying Knee)
//     and weapon-skill mastery tiers (Lv0 Novice -> Lv15 Adept -> Lv30 Veteran -> Lv50 Master Specials)!
MeleeMoveTiming SelectMeleeComboMove(
    int archetypeId,
    CutDirection requestedDir,
    int comboStep,
    bool airborne,
    bool directionalOverride,
    float skillLevel = 60.0f);

// Selects the archetype's signature Hold-LMB Heavy Power Attack scaled to live skill level!
MeleeMoveTiming SelectMeleeHeavyMove(int archetypeId, float chargeFrac = 1.0f, float skillLevel = 60.0f);

// Direct timing lookup for any MeleeMoveId (including specials like GuardParryDeflect, Draw, Sheathe, Dodge).
MeleeMoveTiming GetMeleeMoveTiming(MeleeMoveId move, int archetypeId = ChoreoArchetype::Katana);

// Blends archetype-specific Hold-LMB heavy attack wind-up / charge coil onto inOutPose!
// Smoothly draws weapon back into a dramatic, recognizable power-attack chamber with subtle full-charge tension.
void EvalHeavyChargePose(
    int archetypeId,
    float chargeFrac,
    float breathPhase,
    MeleeChoreoEval& inOutPose);

// Blends archetype-specific drawn-weapon walk -> jog -> sprint locomotion onto inOutPose.
// Smoothly transitions idle stance -> athletic jog -> bespoke sprint carry with stride bounce,
// hip/shoulder trail, off-hand counter-pump, torso forward lean, and exact 2H contact drivers.
void EvalDrawnSprintPose(
    int archetypeId,
    float walkPhase,
    float moveBlend,
    float sprintBlend,
    float strafeInput,
    MeleeChoreoEval& inOutPose,
    float locoSpeed = 0.82f);

// Blends archetype-specific manual block / guard stance (with crisp parry-window tension) onto inOutPose.
void EvalWeaponGuardPose(
    int archetypeId,
    float blockBlend,
    bool isParryWindow,
    float breathPhase,
    MeleeChoreoEval& inOutPose);

// Evaluates smooth C1/C2 5-keyframe curved choreography for any MeleeMoveId at normalized progress u in [0, 1].
// Guarantees finite vectors, anatomically reachable right/left hand bounds, blade-edge alignment
// into every slash plane, and exact 3D hand-to-weapon contact weights / shaft slide deltas.
void EvalMeleeMove(
    MeleeMoveId move,
    int archetypeId,
    float u,
    float strafeInput,
    const MeleeChoreoEval& baseStance,
    MeleeChoreoEval& outPose);

} // namespace bfp
