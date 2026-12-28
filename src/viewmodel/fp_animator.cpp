#include "viewmodel/fp_animator.h"
#include "camera/fp_camera.h"
#include "core/log.h"
#include <algorithm>
#include <cmath>

namespace bfp {

namespace {

// C2-continuous Quintic smootherstep (zero velocity & zero acceleration at endpoints!)
float SmootherStep(float e0, float e1, float x) {
    float t = std::clamp((x - e0) / std::max(1e-5f, e1 - e0), 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

Vec3 LerpV(const Vec3& a, const Vec3& b, float t) {
    return a + (b - a) * std::clamp(t, 0.0f, 1.0f);
}

// Smooth Catmull-Rom cubic spline segment between p1 and p2 (using p0, p3 as tangents)
Vec3 CatmullRom(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float t2 = t * t;
    float t3 = t2 * t;
    return (p1 * 2.0f
          + (p2 - p0) * t
          + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2
          + (-p0 + p1 * 3.0f - p2 * 3.0f + p3) * t3) * 0.5f;
}

// Non-uniform timed 5-keyframe C1-continuous Catmull-Rom choreography curve:
//   Rest (0.0) -> Coil/Windup (t1) -> StrikeApex (t2) -> FollowThrough (t3) -> Rest (1.0)
// Gives genuine curved martial arcs (never rigid straight-line segments or sharp velocity corners!)
Vec3 EvalArc5(
    const Vec3& k0, const Vec3& k1, const Vec3& k2, const Vec3& k3, const Vec3& k4,
    float u, float t1, float t2, float t3, float strikePunchExp = 1.65f)
{
    u = std::clamp(u, 0.0f, 1.0f);
    if (u <= t1) {
        // Deliberate, weighted anticipation coil
        float s = SmootherStep(0.0f, t1, u);
        return CatmullRom(k0 - (k1 - k0) * 0.35f, k0, k1, k2, s);
    } else if (u <= t2) {
        // Explosive snap acceleration through the strike arc!
        float lin = (u - t1) / std::max(1e-4f, t2 - t1);
        float s = 1.0f - std::pow(1.0f - lin, strikePunchExp);
        return CatmullRom(k0, k1, k2, k3, s);
    } else if (u <= t3) {
        // Momentum carry & natural elastic deceleration into follow-through
        float lin = (u - t2) / std::max(1e-4f, t3 - t2);
        float s = SmootherStep(0.0f, 1.0f, lin);
        return CatmullRom(k1, k2, k3, k4, s);
    } else {
        // Smooth relaxed recovery back into ready guard
        float s = SmootherStep(t3, 1.0f, u);
        return CatmullRom(k2, k3, k4, k4 + (k4 - k3) * 0.25f, s);
    }
}

Vec3 RotateXYZ(const Vec3& v, const Vec3& euler) {
    float cx = std::cos(euler.x), sx = std::sin(euler.x);
    float cy = std::cos(euler.y), sy = std::sin(euler.y);
    float cz = std::cos(euler.z), sz = std::sin(euler.z);

    Vec3 p{v.x, v.y * cx - v.z * sx, v.y * sx + v.z * cx};
    Vec3 q{p.x * cy + p.z * sy, p.y, -p.x * sy + p.z * cy};
    return {q.x * cz - q.y * sz, q.x * sz + q.y * cz, q.z};
}

} // namespace

static FPAnimator g_fpAnim;
FPAnimator& GetFPAnimator() { return g_fpAnim; }

void FPAnimator::CaptureBlendOrigin() {
    blendStartRPos_ = lastFinalRPos_;
    blendStartRRot_ = lastFinalRRot_;
    blendStartLPos_ = lastFinalLPos_;
    blendStartLRot_ = lastFinalLRot_;
    entryBlendTimer_ = entryBlendDur_;
}

MeleeMoveTiming FPAnimator::TriggerComboAttack(
    MeleeArchetype arch,
    CutDirection dir,
    int comboStep,
    bool airborne,
    bool directionalOverride,
    float speedMult,
    float skillLevel)
{
    CaptureBlendOrigin();
    entryBlendDur_ = 0.068f;
    entryBlendTimer_ = entryBlendDur_;
    actionTime_ = 0.0f;
    hitstopTimer_ = 0.0f;

    float safeSpd = std::isfinite(speedMult) ? std::clamp(speedMult, 0.65f, 1.85f) : 1.0f;
    float invSpd = 1.0f / safeSpd;
    MeleeMoveTiming timing = SelectMeleeComboMove(
        static_cast<int>(arch), dir, comboStep, airborne, directionalOverride, skillLevel);
    timing.durationSec      *= invSpd;
    timing.hitStartSec      *= invSpd;
    timing.hitEndSec        *= invSpd;
    if (timing.IsMultiHit()) {
        timing.hit2StartSec *= invSpd;
        timing.hit2EndSec   *= invSpd;
    }
    timing.recoveryAfterSec *= invSpd;

    activeMove_     = timing.move;
    activeMoveArch_ = arch;
    lastMeleeArch_  = arch;
    actionDuration_ = timing.durationSec;
    hitStart_       = timing.hitStartSec;
    hitEnd_         = timing.hitEndSec;
    hit2Start_      = timing.IsMultiHit() ? timing.hit2StartSec : -1.0f;
    hit2End_        = timing.IsMultiHit() ? timing.hit2EndSec   : -1.0f;
    activeMoveName_ = timing.moveName ? timing.moveName : "";

    if (timing.move == MeleeMoveId::UnarmedJumpKick ||
        timing.move == MeleeMoveId::UnarmedLowKick ||
        timing.move == MeleeMoveId::UnarmedMegaKick ||
        timing.move == MeleeMoveId::UnarmedFlyingKnee) {
        action_ = FPAnimAction::JumpKick;
        float kickImp = (timing.move == MeleeMoveId::UnarmedLowKick) ? 0.14f : 0.25f;
        camWeightSpring_.Impulse({-kickImp, 0.0f, -kickImp * 0.72f});
    } else if (timing.move == MeleeMoveId::JumpPlungeSlam) {
        action_ = FPAnimAction::JumpSlam;
        camWeightSpring_.Impulse({-0.22f, 0.0f, 0.0f});
    } else if (timing.move == MeleeMoveId::UnarmedLeftJab ||
               timing.move == MeleeMoveId::UnarmedLeftHook ||
               timing.move == MeleeMoveId::UnarmedPalmStrike) {
        action_ = FPAnimAction::PunchLeftJab;
    } else if (timing.move == MeleeMoveId::UnarmedRightCross ||
               timing.move == MeleeMoveId::UnarmedBadPunch ||
               timing.move == MeleeMoveId::UnarmedDoubleStrike ||
               timing.move == MeleeMoveId::UnarmedDoublePunch) {
        action_ = FPAnimAction::PunchRightCross;
    } else if (timing.move == MeleeMoveId::UnarmedUppercut) {
        action_ = FPAnimAction::PunchUppercut;
    } else if (timing.effectiveCutDir == CUT_THRUST) {
        action_ = FPAnimAction::ThrustLunge;
    } else if (timing.effectiveCutDir == CUT_DOWNWARD) {
        action_ = FPAnimAction::OverheadCleave;
    } else if (timing.effectiveCutDir == CUT_LEFT) {
        action_ = FPAnimAction::SlashLeft;
    } else {
        action_ = FPAnimAction::SlashRight;
    }

    LogInfo("[ANIM] Triggered %s (arch=%d step=%d skill=%.0f dur=%.2fs dmg=%.2fx%s)",
            timing.moveName ? timing.moveName : "Melee",
            static_cast<int>(arch), comboStep, skillLevel, timing.durationSec, timing.damageMult,
            timing.IsMultiHit() ? " [2-HIT]" : "");
    return timing;
}

MeleeMoveTiming FPAnimator::TriggerHeavyAttack(
    MeleeArchetype arch,
    float chargeFrac,
    float speedMult,
    float skillLevel)
{
    CaptureBlendOrigin();
    entryBlendDur_ = (arch == MARCH_HEAVY) ? 0.105f : 0.072f;
    entryBlendTimer_ = entryBlendDur_;
    actionTime_ = 0.0f;
    hitstopTimer_ = 0.0f;
    heavyChargeBlend_ = 0.0f;

    float cf = std::isfinite(chargeFrac) ? std::clamp(chargeFrac, 0.0f, 1.0f) : 1.0f;
    float safeSpd = std::isfinite(speedMult) ? std::clamp(speedMult, 0.65f, 1.85f) : 1.0f;
    float invSpd = 1.0f / safeSpd;
    MeleeMoveTiming timing = SelectMeleeHeavyMove(static_cast<int>(arch), cf, skillLevel);
    timing.durationSec      *= invSpd;
    timing.hitStartSec      *= invSpd;
    timing.hitEndSec        *= invSpd;
    if (timing.IsMultiHit()) {
        timing.hit2StartSec *= invSpd;
        timing.hit2EndSec   *= invSpd;
    }
    timing.recoveryAfterSec *= invSpd;

    activeMove_     = timing.move;
    activeMoveArch_ = arch;
    lastMeleeArch_  = arch;
    actionDuration_ = timing.durationSec;
    hitStart_       = timing.hitStartSec;
    hitEnd_         = timing.hitEndSec;
    hit2Start_      = timing.IsMultiHit() ? timing.hit2StartSec : -1.0f;
    hit2End_        = timing.IsMultiHit() ? timing.hit2EndSec   : -1.0f;
    activeMoveName_ = timing.moveName ? timing.moveName : "";

    if (timing.move == MeleeMoveId::UnarmedMegaKick ||
        timing.move == MeleeMoveId::UnarmedFlyingKnee ||
        timing.move == MeleeMoveId::UnarmedJumpKick) {
        action_ = FPAnimAction::JumpKick;
    } else if (timing.move == MeleeMoveId::UnarmedUppercut) {
        action_ = FPAnimAction::PunchUppercut;
    } else if (timing.move == MeleeMoveId::UnarmedDoubleStrike ||
               timing.move == MeleeMoveId::UnarmedDoublePunch) {
        action_ = FPAnimAction::PunchRightCross;
    } else if (timing.effectiveCutDir == CUT_THRUST) {
        action_ = FPAnimAction::ThrustLunge;
    } else if (timing.effectiveCutDir == CUT_DOWNWARD) {
        action_ = FPAnimAction::OverheadCleave;
    } else if (timing.effectiveCutDir == CUT_LEFT) {
        action_ = FPAnimAction::SlashLeft;
    } else {
        action_ = FPAnimAction::SlashRight;
    }

    // Visceral release burst impulse scaled by charge level!
    float punch = 0.16f + 0.16f * cf;
    camWeightSpring_.Impulse({punch * 0.65f, 0.0f, -punch * 0.45f});
    glowPulse_ = std::max(glowPulse_, 0.45f + 0.45f * cf);

    LogInfo("[ANIM] Triggered HEAVY %s (arch=%d skill=%.0f charge=%.0f%% dur=%.2fs dmg=%.2fx%s)",
            timing.moveName ? timing.moveName : "Heavy",
            static_cast<int>(arch), skillLevel, cf * 100.0f, timing.durationSec, timing.damageMult,
            timing.IsMultiHit() ? " [2-HIT]" : "");
    return timing;
}

void FPAnimator::TriggerAttack(CutDirection dir, WeaponStyle style, bool airborne, float speedMult) {
    MeleeArchetype arch = DetectMeleeArchetype(style, "");
    int step = (style == WSTYLE_UNARMED) ? (unarmedCombo_++) : 0;
    bool dirOverride = (style != WSTYLE_UNARMED);
    TriggerComboAttack(arch, dir, step, airborne, dirOverride, speedMult);
}

void FPAnimator::TriggerDrawWeapon(WeaponStyle style, MeleeArchetype arch) {
    CaptureBlendOrigin();
    entryBlendDur_ = 0.06f;
    entryBlendTimer_ = entryBlendDur_;
    action_ = FPAnimAction::DrawWeapon;
    actionTime_ = 0.0f;
    if (style == WSTYLE_CROSSBOW) {
        activeMove_ = MeleeMoveId::None;
        actionDuration_ = 0.46f;
    } else {
        activeMove_ = MeleeMoveId::WeaponDrawFlourish;
        activeMoveArch_ = arch;
        lastMeleeArch_ = arch;
        MeleeMoveTiming timing = GetMeleeMoveTiming(MeleeMoveId::WeaponDrawFlourish, static_cast<int>(arch));
        actionDuration_ = timing.durationSec;
    }
    hitStart_ = 9.0f;
    hitEnd_ = 9.0f;
    hit2Start_ = -1.0f;
    hit2End_ = -1.0f;
    activeMoveName_ = "";
    recoilRotSpring_.Impulse({0.35f, -0.40f, 0.55f});
}

void FPAnimator::TriggerSheatheWeapon() {
    CaptureBlendOrigin();
    entryBlendDur_ = 0.06f;
    entryBlendTimer_ = entryBlendDur_;
    action_ = FPAnimAction::SheatheWeapon;
    activeMove_ = MeleeMoveId::WeaponSheatheTuck;
    activeMoveArch_ = lastMeleeArch_;
    actionTime_ = 0.0f;
    MeleeMoveTiming timing = GetMeleeMoveTiming(MeleeMoveId::WeaponSheatheTuck, static_cast<int>(lastMeleeArch_));
    actionDuration_ = timing.durationSec;
    hitStart_ = 9.0f;
    hitEnd_ = 9.0f;
    hit2Start_ = -1.0f;
    hit2End_ = -1.0f;
    activeMoveName_ = "";
}

void FPAnimator::TriggerCrossbowFire(CrossbowModelId model, float recoilMult) {
    CaptureBlendOrigin();
    entryBlendDur_ = 0.025f;
    entryBlendTimer_ = entryBlendDur_;
    action_ = FPAnimAction::CrossbowFire;
    activeMove_ = MeleeMoveId::None;
    actionTime_ = 0.0f;
    actionDuration_ = 0.26f;
    hitStart_ = 9.0f;
    hitEnd_ = 9.0f;
    hit2Start_ = -1.0f;
    hit2End_ = -1.0f;
    activeMoveName_ = "";
    reloadBoltImpulseFired_ = false;
    lastCrossbowModel_ = model;
    float rm = std::isfinite(recoilMult) ? std::clamp(recoilMult, 0.25f, 2.0f) : 1.0f;
    lastCrossbowRecoilMult_ = rm;
    const CrossbowModelProfile& xp = GetCrossbowProfile(model);
    float scaleKick = (xp.recoilKickDeg / 3.0f) * rm;
    recoilPosSpring_.Impulse({0.0f, 0.08f * scaleKick, -0.65f * scaleKick});
    recoilRotSpring_.Impulse({0.55f * scaleKick, 0.02f * scaleKick, 0.04f * scaleKick});
    camWeightSpring_.Impulse({-0.28f * scaleKick, 0.02f * scaleKick, 0.04f * scaleKick});
    shakeTimer_ = 0.12f;
    shakeAmp_ = 0.014f * std::clamp(scaleKick, 0.4f, 1.8f);
    LogInfo("[ANIM] Triggered CrossbowFire (%s, recoilMult=%.2f)!", xp.displayName, rm);
}

void FPAnimator::TriggerDodge() {
    CaptureBlendOrigin();
    entryBlendDur_ = 0.06f;
    entryBlendTimer_ = entryBlendDur_;
    action_ = FPAnimAction::DodgeRoll;
    activeMove_ = MeleeMoveId::EvasiveDodge;
    activeMoveArch_ = lastMeleeArch_;
    actionTime_ = 0.0f;
    MeleeMoveTiming timing = GetMeleeMoveTiming(MeleeMoveId::EvasiveDodge, static_cast<int>(lastMeleeArch_));
    actionDuration_ = timing.durationSec;
    hitStart_ = 9.0f;
    hitEnd_ = 9.0f;
    hit2Start_ = -1.0f;
    hit2End_ = -1.0f;
    activeMoveName_ = "";
    landSpring_.Impulse(-1.1f);
    camWeightSpring_.Impulse({0.14f, 0.0f, 0.30f});
}

void FPAnimator::TriggerHitImpact(bool isParry, bool isClash, bool isLimbHit) {
    if (isParry) {
        CaptureBlendOrigin();
        entryBlendDur_ = 0.088f;
        entryBlendTimer_ = entryBlendDur_;
        action_ = FPAnimAction::ParryDeflect;
        activeMove_ = MeleeMoveId::GuardParryDeflect;
        activeMoveArch_ = lastMeleeArch_;
        actionTime_ = 0.0f;
        MeleeMoveTiming timing = GetMeleeMoveTiming(MeleeMoveId::GuardParryDeflect, static_cast<int>(lastMeleeArch_));
        actionDuration_ = timing.durationSec;
        hitStart_ = 9.0f;
        hitEnd_ = 9.0f;
        hit2Start_ = -1.0f;
        hit2End_ = -1.0f;
        activeMoveName_ = "";
        hitstopTimer_ = 0.060f;
        shakeTimer_ = 0.22f;
        shakeAmp_ = 0.028f;
        glowPulse_ = 1.0f;
        recoilPosSpring_.Impulse({-0.10f, 0.08f, -0.18f});
        recoilRotSpring_.Impulse({0.75f, -0.95f, 1.60f});
        camWeightSpring_.Impulse({-0.45f, 0.28f, -0.40f});
    } else if (isClash) {
        hitstopTimer_ = 0.055f;
        shakeTimer_ = 0.18f;
        shakeAmp_ = 0.024f;
        glowPulse_ = 0.85f;
        recoilPosSpring_.Impulse({0.35f, 0.25f, -1.05f});
        recoilRotSpring_.Impulse({1.6f, 1.2f, -2.1f});
        camWeightSpring_.Impulse({-0.30f, -0.22f, 0.25f});
    } else if (isLimbHit) {
        // Visceral Elden Ring / Chivalry 2 meaty hitstop micro-freeze + elastic wrist recoil!
        hitstopTimer_ = 0.048f;
        shakeTimer_ = 0.16f;
        shakeAmp_ = 0.020f;
        bloodStain_ = std::min(1.0f, bloodStain_ + 0.35f);
        recoilPosSpring_.Impulse({0.0f, -0.18f, -0.68f});
        recoilRotSpring_.Impulse({0.95f, -0.55f, 0.85f});
        camWeightSpring_.Impulse({0.22f, 0.12f, -0.16f});
    }
}

void FPAnimator::OnJumpTakeoff() {
    landSpring_.Impulse(1.15f);
    camWeightSpring_.Impulse({-0.16f, 0.0f, 0.0f});
}

void FPAnimator::OnJumpLand(float impactSpeed) {
    if (!std::isfinite(impactSpeed)) return;
    float punch = std::clamp(std::fabs(impactSpeed) * 0.055f, 1.0f, 2.8f);
    landSpring_.Impulse(-punch);
    recoilRotSpring_.Impulse({-punch * 0.35f, 0.0f, 0.0f});
    camWeightSpring_.Impulse({punch * 0.18f, 0.0f, 0.06f});
}

void FPAnimator::CancelAction() {
    action_ = FPAnimAction::Idle;
    activeMove_ = MeleeMoveId::None;
    actionTime_ = 0.0f;
    hit2Start_ = -1.0f;
    hit2End_ = -1.0f;
    activeMoveName_ = "";
    hitstopTimer_ = 0.0f;
    pose_.showJumpKickLeg = false;
    pose_.isLeftHandStrike = false;
    pose_.activeHitWindow = false;
    pose_.activeHitPhase = 0;
    pose_.activeMoveName = "";
}

void FPAnimator::Reset() {
    CancelAction();
    entryBlendTimer_ = 0.0f;
    smoothLeftWeaponWeight_ = 0.0f;
    smoothLeftSlideY_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeAmp_ = 0.0f;
    bloodStain_ = 0.0f;
    glowPulse_ = 0.0f;
    moveBlend_ = 0.0f;
    sprintBlend_ = 0.0f;
    locoSpeed_ = 0.82f;
    blockBlend_ = 0.0f;
    heavyChargeBlend_ = 0.0f;
    reloadBlend_ = 0.0f;
    reloadFrac_ = 0.0f;
    reloadBoltImpulseFired_ = false;
    healBlend_ = 0.0f;
    healPhase_ = 0.0f;
    activeHealMode_ = HealAnimMode::None;
    airBlend_ = 0.0f;
    hasPrevR_ = false;
    smoothMouseDx_ = 0.0f;
    smoothMouseDy_ = 0.0f;
    velPSmooth_ = {};
    velRSmooth_ = {};
    landSpring_.Reset();
    stepImpulseSpring_.Reset();
    swayPosSpring_.Set({});
    swayRotSpring_.Set({});
    whipSpring_.Set({});
    recoilPosSpring_.Set({});
    recoilRotSpring_.Set({});
    torsoSpring_.Set({});
    camWeightSpring_.Set({});
    rClavElevSpring_.Reset();
    rClavProSpring_.Reset();
    lClavElevSpring_.Reset();
    lClavProSpring_.Reset();
    pose_.slashTrail.clear();
    pose_.cameraShake = {};
    pose_.bloodStain = 0.0f;
    pose_.glowPulse = 0.0f;
    pose_.jumpSlamTuck = 0.0f;
    pose_.leftHandOnWeaponWeight = 0.0f;
    pose_.leftHandSlideY = 0.0f;
    pose_.useGuardGrip = false;
    pose_.useSprintGrip = false;
    pose_.crossbowSprintLeftOnForend = 1.0f;
    pose_.crossbowSprintPushScale = 1.0f;
}

void FPAnimator::Update(
    float dt,
    const WeaponInfo& weapon,
    bool isMoving,
    float sprintFactor,
    bool isAirborne,
    bool isBlocking,
    bool isParryWindow,
    float mouseDx,
    float mouseDy,
    float strafeInput,
    bool isCrossbowReloading,
    float crossbowReloadFrac,
    float adsSpeedMult,
    float swayMult,
    bool enclosedScopeActive,
    float heavyChargeFrac,
    HealAnimMode healMode,
    float locoSpeed)
{
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    dt = std::clamp(dt, 0.0005f, 0.045f);
    if (!std::isfinite(sprintFactor)) sprintFactor = 0.0f;
    if (!std::isfinite(mouseDx)) mouseDx = 0.0f;
    if (!std::isfinite(mouseDy)) mouseDy = 0.0f;
    if (!std::isfinite(strafeInput)) strafeInput = 0.0f;
    if (!std::isfinite(heavyChargeFrac)) heavyChargeFrac = 0.0f;
    if (!std::isfinite(crossbowReloadFrac)) crossbowReloadFrac = 0.0f;
    if (!std::isfinite(adsSpeedMult)) adsSpeedMult = 1.0f;
    if (!std::isfinite(blockBlend_)) blockBlend_ = 0.0f;
    if (!std::isfinite(locoSpeed)) locoSpeed = 0.82f;
    sprintFactor = std::clamp(sprintFactor, 0.0f, 1.0f);
    strafeInput = std::clamp(strafeInput, -1.0f, 1.0f);
    heavyChargeFrac = std::clamp(heavyChargeFrac, 0.0f, 1.0f);
    locoSpeed = std::clamp(locoSpeed, 0.15f, 1.25f);

    if (!springsInited_) {
        rPoleSpring_.Set({0.82f, -0.68f, -0.25f});
        lPoleSpring_.Set({-0.82f, -0.68f, -0.25f});
        springsInited_ = true;
    }

    // Decay visual feedback
    bloodStain_ = std::max(0.0f, bloodStain_ - dt * 0.018f);
    glowPulse_  = std::max(0.0f, glowPulse_ - dt * 2.8f);
    if (shakeTimer_ > 0.0f) shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    if (entryBlendTimer_ > 0.0f) entryBlendTimer_ = std::max(0.0f, entryBlendTimer_ - dt);

    // Hitstop micro-freeze holds the strike cleanly at impact!
    float animDt = dt;
    if (hitstopTimer_ > 0.0f) {
        hitstopTimer_ = std::max(0.0f, hitstopTimer_ - dt);
        animDt = dt * 0.06f; // 94% impact slow-mo freeze!
    }

    // Advance action clock
    if (action_ != FPAnimAction::Idle) {
        actionTime_ += animDt;
        if (!std::isfinite(actionDuration_) || actionDuration_ <= 1e-4f || actionTime_ >= actionDuration_) {
            action_ = FPAnimAction::Idle;
            activeMove_ = MeleeMoveId::None;
            actionTime_ = 0.0f;
            hit2Start_ = -1.0f;
            hit2End_ = -1.0f;
            activeMoveName_ = "";
        }
    }

    // Mass factor & archetype detection: heavy greatswords/polearms/sniper crossbows have lusher inertia lag;
    // fists/short blades/light scrap crossbows snap faster!
    const bool isCrossbow = (weapon.style == WSTYLE_CROSSBOW);
    const bool armed = (weapon.style != WSTYLE_UNARMED);
    const MeleeArchetype meleeArch = isCrossbow
        ? MARCH_UNARMED
        : DetectMeleeArchetype(weapon.style, weapon.weaponName.c_str());
    if (!isCrossbow) {
        lastMeleeArch_ = meleeArch;
    }
    const MeleeWeaponProfile& mp = GetMeleeProfile(meleeArch);
    const CrossbowModelProfile& xp = GetCrossbowProfile(weapon.crossbowModel);
    const bool twoHanded = isCrossbow ? false : mp.isTwoHanded;
    float massFactor = isCrossbow ? xp.massFactor : mp.massFactor;

    // Smooth locomotion, breathing, & stance blends (wrap phases mod 2*PI to prevent multi-hour drift!)
    breathPhase_ += dt * (1.85f + sprintBlend_ * 1.45f);
    if (breathPhase_ > 2.0f * PI) breathPhase_ = std::fmod(breathPhase_, 2.0f * PI);
    float targetMove = (isMoving && !isAirborne) ? 1.0f : 0.0f;
    moveBlend_   += (targetMove - moveBlend_) * std::clamp(dt * 8.5f, 0.0f, 1.0f);
    sprintBlend_ += (sprintFactor - sprintBlend_) * std::clamp(dt * 7.5f, 0.0f, 1.0f);
    float targetLocoSpeed = std::max(locoSpeed, sprintFactor);
    locoSpeed_   += (targetLocoSpeed - locoSpeed_) * std::clamp(dt * 8.5f, 0.0f, 1.0f);
    bool wantReloadAnim = isCrossbow && isCrossbowReloading && (action_ == FPAnimAction::Idle);
    reloadBlend_ += ((wantReloadAnim ? 1.0f : 0.0f) - reloadBlend_) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
    if (!wantReloadAnim && reloadBlend_ < 0.005f) reloadBlend_ = 0.0f;
    if (wantReloadAnim) {
        reloadFrac_ = std::clamp(crossbowReloadFrac, 0.0f, 1.0f);
    } else if (reloadBlend_ <= 0.005f) {
        reloadFrac_ = 0.0f;
    }
    bool effectiveBlock = isBlocking && !wantReloadAnim;
    float blockRate = 14.0f * (isCrossbow ? std::clamp(adsSpeedMult, 0.50f, 2.25f) : 1.0f);
    blockBlend_  += ((effectiveBlock ? 1.0f : 0.0f) - blockBlend_) * std::clamp(dt * blockRate, 0.0f, 1.0f);
    float targetHeavyCharge = (!isCrossbow && !effectiveBlock && action_ == FPAnimAction::Idle) ? heavyChargeFrac : 0.0f;
    heavyChargeBlend_ += (targetHeavyCharge - heavyChargeBlend_) * std::clamp(dt * 16.0f, 0.0f, 1.0f);
    if (targetHeavyCharge <= 0.001f && heavyChargeBlend_ < 0.004f) heavyChargeBlend_ = 0.0f;

    // Smooth Medic / Robotics Repair Kit animation blend (yields instantly to attacks, blocks, reloads, or jumping!)
    bool wantHealAnim = (healMode != HealAnimMode::None) &&
                        (action_ == FPAnimAction::Idle) &&
                        !effectiveBlock && !wantReloadAnim && !isAirborne &&
                        (heavyChargeBlend_ < 0.05f);
    if (wantHealAnim) {
        if (activeHealMode_ != healMode) {
            activeHealMode_ = healMode;
            if (healBlend_ < 0.05f) healPhase_ = 0.0f;
        }
        float cycleSec = (healMode == HealAnimMode::RepairSelf || healMode == HealAnimMode::RepairOther) ? 2.20f : 2.05f;
        healPhase_ = std::fmod(healPhase_ + dt / cycleSec, 1.0f);
    }
    float healRate = wantHealAnim ? 10.5f : 12.0f;
    healBlend_ += ((wantHealAnim ? 1.0f : 0.0f) - healBlend_) * std::clamp(dt * healRate, 0.0f, 1.0f);
    if (!wantHealAnim && healBlend_ < 0.005f) {
        healBlend_ = 0.0f;
        activeHealMode_ = HealAnimMode::None;
    }

    airBlend_    += ((isAirborne ? 1.0f : 0.0f) - airBlend_) * std::clamp(dt * 9.0f, 0.0f, 1.0f);

    // Weapon-specific stride clock driven by bespoke walkStrideFreq / sprintStrideFreq modulated by locoSpeed & sprintBlend!
    if (moveBlend_ > 0.02f) {
        float baseWalkFreq = isCrossbow ? xp.walkStrideFreq : mp.walkStrideFreq;
        float baseSprFreq  = isCrossbow ? xp.sprintStrideFreq : mp.sprintStrideFreq;
        float speedScale   = std::clamp(0.62f + 0.46f * locoSpeed_, 0.68f, 1.05f);
        float walkCadence  = baseWalkFreq * speedScale;
        float strideFreq   = walkCadence + (baseSprFreq - walkCadence) * sprintBlend_;
        walkPhase_ += dt * strideFreq;
        if (walkPhase_ > 2.0f * PI) walkPhase_ = std::fmod(walkPhase_, 2.0f * PI);
        float curSin = std::sin(walkPhase_);
        // Detect stride zero-crossing (foot plant!) for tactile weight-scaled heel-strike impulse!
        if ((prevWalkSin_ < 0.0f && curSin >= 0.0f) || (prevWalkSin_ > 0.0f && curSin <= 0.0f)) {
            float stepDamp = isCrossbow
                ? ((1.0f - blockBlend_ * (1.0f - xp.adsWalkDamp)) * (1.0f - reloadBlend_ * 0.85f))
                : (1.0f - blockBlend_ * 0.45f);
            float speedImp = std::clamp(0.45f + 0.55f * locoSpeed_, 0.50f, 1.05f) * (0.75f + 0.55f * sprintBlend_);
            stepImpulseSpring_.Impulse(-0.24f * moveBlend_ * std::clamp(massFactor, 0.65f, 1.65f) * speedImp * stepDamp);
        }
        prevWalkSin_ = curSin;
    }

    // Critically-damped 2nd-order springs + low-pass mouse filter eliminate weapon twitching completely!
    float mouseAlpha = 1.0f - std::exp(-dt * 20.0f);
    smoothMouseDx_ += (std::clamp(mouseDx, -45.0f, 45.0f) - smoothMouseDx_) * mouseAlpha;
    smoothMouseDy_ += (std::clamp(mouseDy, -45.0f, 45.0f) - smoothMouseDy_) * mouseAlpha;

    landSpring_.Update(0.0f, 10.0f, 0.86f, dt);
    stepImpulseSpring_.Update(0.0f, 14.0f, 0.88f, dt);

    float swayOmega = 11.5f / std::sqrt(massFactor);
    Vec3 targetSwayPos{
        std::clamp(-smoothMouseDx_ * 0.0020f * massFactor, -0.075f, 0.075f),
        std::clamp( smoothMouseDy_ * 0.0016f * massFactor, -0.060f, 0.060f),
        std::clamp(-std::fabs(smoothMouseDx_) * 0.0004f, -0.020f, 0.0f)
    };
    Vec3 targetSwayRot{
        std::clamp(-smoothMouseDy_ * 0.0038f * massFactor, -0.14f, 0.14f),
        std::clamp(-smoothMouseDx_ * 0.0052f * massFactor, -0.18f, 0.18f),
        std::clamp(-smoothMouseDx_ * 0.0046f * massFactor - strafeInput * 0.09f, -0.20f, 0.20f)
    };
    swayPosSpring_.Update(targetSwayPos, swayOmega, 0.94f, dt);
    swayRotSpring_.Update(targetSwayRot, swayOmega * 0.92f, 0.92f, dt);

    recoilPosSpring_.Update({0, 0, 0}, 13.5f, 0.86f, dt);
    recoilRotSpring_.Update({0, 0, 0}, 12.5f, 0.86f, dt);
    camWeightSpring_.Update({0, 0, 0}, 12.0f, 0.85f, dt);

    // Breathing + physical inertia springs ONLY (NO universal fig8X/Y/Z — each weapon owns its bespoke locomotion wave!)
    float breathY = std::sin(breathPhase_) * (0.008f + sprintBlend_ * 0.005f);
    float breathPitch = std::cos(breathPhase_) * 0.018f;

    Vec3 swayP = swayPosSpring_.Value();
    Vec3 swayR = swayRotSpring_.Value();
    Vec3 recP  = recoilPosSpring_.Value();
    Vec3 recR  = recoilRotSpring_.Value();

    Vec3 globalOff{
        swayP.x,
        breathY + swayP.y + std::clamp(landSpring_.val, -0.22f, 0.16f)
            + stepImpulseSpring_.val * (0.036f * std::clamp(massFactor, 0.70f, 1.55f))
            - airBlend_ * 0.04f,
        swayP.z
    };

    // ---- DEFAULT READY STANCES, SPRINT CARRIES, GUARDS, & BESPOKE CHOREOGRAPHY ----
    // Per-gun studio-calibrated crossbow hip/walk/sprint/ADS/reload profiles across ALL 7 Kenshi crossbows!
    float u = (actionDuration_ > 1e-4f) ? std::clamp(actionTime_ / actionDuration_, 0.0f, 1.0f) : 0.0f;
    bool showLeg = false;
    bool leftHandStrike = false;
    float jumpSlamTuck = 0.0f;
    Vec3 legPos{0.06f, -0.85f, 0.30f};
    Vec3 legRot{-0.5f, 0.0f, 0.0f};
    Vec3 kickKneePole{0.25f, 0.90f, 0.0f};
    Vec3 actionCamKick{};
    float desiredLeftWeaponWeight = 0.0f;
    float desiredLeftSlideY = 0.0f;
    bool useGuardGrip = false;
    bool useSprintGrip = false;
    float crossbowLeftOnForendOut = 1.0f;
    float crossbowPushScaleOut = 1.0f;

    Vec3 rPos{};
    Vec3 rRot{};
    Vec3 lPos{};
    Vec3 lRot{};
    Vec3 targetRPole{0.84f, -0.68f, -0.28f};
    Vec3 targetLPole{-0.80f, -0.76f, -0.36f};
    Vec3 targetTorso{0.0f, 0.0f, -strafeInput * 0.05f};
    float targetRClavE = 0.0f;
    float targetRClavP = 0.0f;
    float targetLClavE = 0.0f;
    float targetLClavP = 0.0f;

    if (isCrossbow) {
        // ---- CALIBRATED CROSSBOW PIPELINE (ALL 7 KENSHI CROSSBOWS, 100% PRESERVED!) ----
        rPos = xp.hipRPos;
        rRot = xp.hipRRot + Vec3{breathPitch * 0.35f, 0.0f, 0.0f};
        lPos = xp.hipLPos;
        lRot = xp.hipLRot;
        targetRPole = {0.76f, -0.78f, -0.30f};
        targetLPole = {-0.72f, -0.82f, -0.26f};
        targetRClavE = 0.06f;
        targetRClavP = 0.10f;
        targetLClavE = 0.06f;
        targetLClavP = 0.24f;

        // Smooth locomotion damping: cleanly damps hip walk/sprint motion to zero as ADS or Reload approaches 1.0!
        const float adsDamp   = 1.0f - SmootherStep(0.0f, 1.0f, blockBlend_);
        const float relDamp   = 1.0f - SmootherStep(0.0f, 1.0f, reloadBlend_);
        const float locoDamp  = ((action_ == FPAnimAction::Idle) ? 1.0f : 0.0f) * adsDamp * relDamp;
        const float moveW     = SmootherStep(0.0f, 1.0f, moveBlend_);
        const float sprintW   = SmootherStep(0.0f, 1.0f, sprintBlend_) * locoDamp;
        const float paceScale = std::clamp(0.45f + 0.67f * locoSpeed_, 0.55f, 1.15f);

        const float xLag  = std::clamp((xp.massFactor - 0.70f) * 0.45f, 0.0f, 0.42f);
        const float s1    = std::sin(walkPhase_);
        const float s2    = std::sin(walkPhase_ * 2.0f);
        const float c2    = std::cos(walkPhase_ * 2.0f);
        const float s1Lag = std::sin(walkPhase_ - xLag);
        const float c2Lag = std::cos(walkPhase_ * 2.0f - xLag * 1.4f);
        const float bob2    = -0.5f * c2 - 0.5f;
        const float bob2Lag = -0.5f * c2Lag - 0.5f;

        // Per-model Crossbow Walk / Jog / Run locomotion (distinct weight, lag, & posture across all 6 models!)
        const float walkHipW = moveW * paceScale * locoDamp * (1.0f - sprintW);
        if (walkHipW > 0.005f) {
            Vec3 wOffR{
                s1 * xp.walkSwayAmp * walkHipW,
                bob2Lag * xp.walkBobAmp * walkHipW,
                s2 * (xp.walkBobAmp * 0.45f) * walkHipW
            };
            Vec3 wRotR{
                c2Lag * xp.walkRotAmp * walkHipW,
                s1Lag * (xp.walkRotAmp * 1.15f) * walkHipW,
                -s1 * (xp.walkRotAmp * 1.35f) * walkHipW
            };
            // Distinct per-model Walk patrol silhouette (clears crosshair 100% & gives each crossbow unique character!)
            switch (xp.id) {
                case XBOW_JUNKBOW:
                case XBOW_TOOTHPICK:
                    // Nimble outward-canted light scout patrol
                    wOffR.x += 0.032f * walkHipW;
                    wOffR.y -= 0.072f * walkHipW;
                    wRotR.x -= 0.080f * walkHipW;
                    wRotR.y -= 0.100f * walkHipW;
                    wRotR.z -= (0.180f + s1 * 0.018f) * walkHipW;
                    break;
                case XBOW_RANGER:
                    // Crisp tactical pistol-carbine patrol
                    wOffR.x += 0.022f * walkHipW;
                    wOffR.y -= 0.044f * walkHipW;
                    wRotR.x += 0.040f * walkHipW;
                    wRotR.y += 0.080f * walkHipW;
                    wRotR.z += 0.100f * walkHipW;
                    break;
                case XBOW_OLDWORLD_MK1:
                    // Classic 2H infantry rifle low-port march
                    wOffR.x += 0.024f * walkHipW;
                    wOffR.y -= 0.058f * walkHipW;
                    wRotR.x -= 0.100f * walkHipW;
                    wRotR.y += 0.160f * walkHipW;
                    wRotR.z += 0.120f * walkHipW;
                    break;
                case XBOW_OLDWORLD_MK2:
                    // Disciplined rock-steady marksman muzzle-down stalk
                    wRotR.x *= 0.65f;
                    wRotR.z *= 0.65f;
                    wOffR.x += 0.024f * walkHipW;
                    wOffR.y -= 0.055f * walkHipW;
                    wRotR.x -= 0.140f * walkHipW;
                    wRotR.y += 0.080f * walkHipW;
                    wRotR.z += 0.040f * walkHipW;
                    break;
                case XBOW_SPRING_BAT:
                    // Chunky hip-slung heavy torsion breacher stomp
                    wOffR.x += 0.045f * walkHipW;
                    wOffR.y -= 0.092f * walkHipW;
                    wRotR.x -= 0.060f * walkHipW;
                    wRotR.y -= 0.120f * walkHipW;
                    wRotR.z -= 0.220f * walkHipW;
                    break;
                case XBOW_EAGLES_CROSS:
                    // Heavy barrel-down anti-materiel sniper stride
                    wOffR.x += 0.034f * walkHipW;
                    wOffR.y -= 0.094f * walkHipW;
                    wRotR.x -= 0.160f * walkHipW;
                    wRotR.y += 0.140f * walkHipW;
                    wRotR.z += 0.080f * walkHipW;
                    break;
                default:
                    break;
            }
            rPos += wOffR;
            rRot += wRotR;
            rRot.x = std::clamp(rRot.x, -1.78f, -1.28f);
            lPos += Vec3{wOffR.x * 0.90f, wOffR.y * 0.92f, wOffR.z * 0.85f};
            targetTorso.x += std::min(0.06f, (0.025f + 0.025f * paceScale) * moveW * locoDamp * (1.0f - sprintW));
            targetTorso.y += s1 * 0.024f * walkHipW;
            targetTorso.z += -s1 * 0.016f * walkHipW;
        }

        // Per-model Crossbow Sprint Carry (all 6 models unique; rRot.x strictly inside [-1.78, -1.28]!)
        if (sprintW > 0.005f) {
            float sprBob  = bob2Lag * (xp.walkBobAmp * 1.45f);
            float sprSway = s1 * (xp.walkSwayAmp * 1.40f);
            float sprLagP = c2Lag * (xp.walkRotAmp * 1.10f);
            float sprLagY = s1Lag * (xp.walkRotAmp * 1.30f);
            float sprRoll = -s1 * (xp.walkRotAmp * 1.25f);

            Vec3 rSprPos = xp.sprintRPos + Vec3{sprSway, sprBob, s2 * 0.012f};
            Vec3 rSprRot = xp.sprintRRot + Vec3{sprLagP, sprLagY, sprRoll};
            rSprRot.x = std::clamp(rSprRot.x, -1.78f, -1.28f);

            Vec3 lSprPos = xp.sprintLPos;
            Vec3 lSprRot = xp.sprintLRot;
            if (xp.sprintLeftOnForend < 0.5f) {
                // Agile 1H-sprintable crossbow (Junkbow / Toothpick / Ranger): free pumping left arm!
                float pump = s1 * 0.095f;
                lSprPos += Vec3{-sprSway * 0.35f, bob2 * (xp.walkBobAmp * 1.25f) + std::max(0.0f, pump) * 0.48f, pump};
                lSprRot += Vec3{pump * 1.28f, 0.0f, -pump * 0.32f};
                targetLClavP += pump * 0.78f * sprintW;
            } else {
                // Heavy / rifle 2H crossbow sprint: left hand rides smoothly on the forend!
                lSprPos += Vec3{sprSway * 0.90f, sprBob * 0.95f, s2 * 0.010f};
                lSprRot += Vec3{sprLagP * 0.55f, sprLagY * 0.45f, sprRoll * 0.55f};
            }

            rPos = LerpV(rPos, rSprPos, sprintW);
            rRot = LerpV(rRot, rSprRot, sprintW);
            rRot.x = std::clamp(rRot.x, -1.78f, -1.28f);
            lPos = LerpV(lPos, lSprPos, sprintW);
            lRot = LerpV(lRot, lSprRot, sprintW);
            targetTorso.x = std::min(0.18f, targetTorso.x + (xp.sprintTorsoPitch + c2 * 0.014f) * sprintW);
            targetTorso.y += (xp.sprintTorsoYaw + s1 * 0.045f) * sprintW;
            targetTorso.z += -s1 * 0.025f * sprintW;
            targetRPole = LerpV(targetRPole, xp.sprintRPole, sprintW);
            targetLPole = LerpV(targetLPole, xp.sprintLPole, sprintW);
        }

        // Crossbow sprint left-hand forend lock & 1P forward push scale (exported on pose_!)
        crossbowLeftOnForendOut = 1.0f + (xp.sprintLeftOnForend - 1.0f) * sprintW;
        crossbowPushScaleOut    = 1.0f + (xp.sprintPushScale    - 1.0f) * sprintW;

        // Crossbow iron-sights / enclosed optical scope ADS
        if (blockBlend_ > 0.01f && action_ == FPAnimAction::Idle) {
            float scopeTuck = enclosedScopeActive ? SmootherStep(0.62f, 0.96f, blockBlend_) : 0.0f;
            Vec3 scopeDrop{0.0f, -0.18f * scopeTuck, -0.04f * scopeTuck};
            rPos = LerpV(rPos, xp.adsRPos + scopeDrop, blockBlend_);
            rRot = LerpV(rRot, xp.adsRRot, blockBlend_);
            lPos = LerpV(lPos, xp.adsLPos + scopeDrop, blockBlend_);
            lRot = LerpV(lRot, xp.adsLRot, blockBlend_);
            // Subtle residual ADS walk bob scaled by xp.adsWalkDamp * xp.massFactor (zero when stationary!)
            if (moveW > 0.005f && relDamp > 0.01f) {
                float adsWalkW = moveW * std::clamp(0.45f + 0.55f * locoSpeed_, 0.50f, 1.0f)
                               * blockBlend_ * relDamp * xp.adsWalkDamp * xp.massFactor;
                Vec3 adsBobP{
                    s1 * 0.009f * adsWalkW,
                    bob2 * 0.008f * adsWalkW,
                    s2 * 0.004f * adsWalkW
                };
                Vec3 adsBobR{
                    c2Lag * 0.012f * adsWalkW,
                    s1Lag * 0.010f * adsWalkW,
                    -s1 * 0.012f * adsWalkW
                };
                rPos += adsBobP;
                lPos += adsBobP * 0.92f;
                rRot += adsBobR;
                rRot.x = std::clamp(rRot.x, -1.78f, -1.28f);
            }
            targetRPole = LerpV(targetRPole, {0.58f, -0.82f, -0.20f}, blockBlend_);
            targetLPole = LerpV(targetLPole, {-0.46f, -0.86f, 0.04f}, blockBlend_);
            targetTorso.y += 0.14f * blockBlend_;
            targetRClavE += 0.04f * blockBlend_;
            targetRClavP += 0.08f * blockBlend_;
            targetLClavE += 0.04f * blockBlend_;
            targetLClavP += 0.08f * blockBlend_;
        }

        // Multi-stage two-handed crossbow reload (1:1 synced to crossbowReloadFrac + 3D bow-contact IK!)
        if (reloadBlend_ > 0.01f && action_ == FPAnimAction::Idle) {
            float f = std::clamp(crossbowReloadFrac, 0.0f, 1.0f);
            Vec3 rChestPos = xp.reloadRPos;
            Vec3 rChestRot{-1.24f, -0.22f, -0.38f};
            Vec3 rRelPos = rChestPos;
            Vec3 rRelRot = rChestRot;
            Vec3 lRelPos = xp.reloadLPos;
            Vec3 lRelRot{0.18f, 0.36f, -0.18f};
            Vec3 relTorso{0.07f, -0.09f, -0.04f};

            if (f < 0.16f) {
                float t = SmootherStep(0.0f, 0.16f, f);
                rRelPos = LerpV(rPos, rChestPos, t);
                rRelRot = LerpV(rRot, rChestRot, t);
                lRelPos = LerpV(lPos, xp.reloadLPos, t);
                reloadBoltImpulseFired_ = false;
            } else if (f < 0.62f) {
                float t = SmootherStep(0.16f, 0.62f, f);
                float strain = std::sin(t * PI);
                rRelPos = rChestPos + Vec3{-0.012f * strain, -0.020f * strain, -0.026f * strain};
                rRelRot = rChestRot + Vec3{0.055f * strain, -0.045f * t, -0.045f * strain};
                lRelPos = LerpV(xp.reloadLPos, xp.reloadLPos + Vec3{-0.10f, -0.14f, -0.20f}, t);
                lRelRot = LerpV({0.18f, 0.36f, -0.18f}, {0.42f, 0.62f, -0.44f}, t);
                relTorso = {0.09f * strain, -0.15f * t, -0.05f * strain};
                targetLPole = LerpV(targetLPole, {-0.90f, -0.42f, -0.34f}, t * reloadBlend_);
            } else if (f < 0.89f) {
                float t = SmootherStep(0.62f, 0.89f, f);
                Vec3 rSeatPos = LerpV(rChestPos, rPos, 0.25f);
                Vec3 rSeatRot = LerpV(rChestRot, {-1.38f, -0.14f, -0.18f}, t);
                rRelPos = LerpV(rChestPos, rSeatPos, t);
                rRelRot = rSeatRot;
                if (t < 0.48f) {
                    float q = SmootherStep(0.0f, 0.48f, t);
                    lRelPos = LerpV(xp.reloadLPos + Vec3{-0.10f, -0.14f, -0.20f}, {-0.22f, -0.48f, 0.24f}, q);
                } else {
                    float q = SmootherStep(0.48f, 1.0f, t);
                    lRelPos = LerpV({-0.22f, -0.48f, 0.24f}, xp.reloadLPos + Vec3{-0.01f, -0.01f, -0.05f}, q);
                    if (q > 0.88f && !reloadBoltImpulseFired_) {
                        reloadBoltImpulseFired_ = true;
                        recoilPosSpring_.Impulse({0.0f, -0.13f, -0.14f});
                        recoilRotSpring_.Impulse({-0.16f, 0.0f, 0.05f});
                    }
                }
                relTorso = {0.04f * (1.0f - t), -0.05f * (1.0f - t), 0.0f};
            } else {
                float t = SmootherStep(0.89f, 1.0f, f);
                Vec3 rSeatPos = LerpV(rChestPos, rPos, 0.25f);
                rRelPos = LerpV(rSeatPos, rPos, t);
                rRelRot = LerpV({-1.38f, -0.14f, -0.18f}, rRot, t);
                lRelPos = LerpV(xp.reloadLPos + Vec3{-0.01f, -0.01f, -0.05f}, lPos, t);
                relTorso = {0.0f, 0.0f, 0.0f};
            }

            rPos = LerpV(rPos, rRelPos, reloadBlend_);
            rRot = LerpV(rRot, rRelRot, reloadBlend_);
            lPos = LerpV(lPos, lRelPos, reloadBlend_);
            lRot = LerpV(lRot, lRelRot, reloadBlend_);
            targetTorso = LerpV(targetTorso, relTorso, reloadBlend_);
        }

        // Crossbow actions (Fire, Draw, Sheathe, Dodge)
        switch (action_) {
            case FPAnimAction::CrossbowFire: {
                const CrossbowModelProfile& fxp = GetCrossbowProfile(lastCrossbowModel_);
                float rm = lastCrossbowRecoilMult_;
                Vec3 aimBaseR = LerpV(rPos, fxp.adsRPos, blockBlend_);
                Vec3 aimBaseL = LerpV(lPos, fxp.adsLPos, blockBlend_);
                Vec3 aimRotR  = LerpV(rRot, fxp.adsRRot, blockBlend_);
                Vec3 kickR = aimBaseR + Vec3{0.003f * rm, 0.016f * rm, fxp.recoilBackZ * rm};
                Vec3 kickL = aimBaseL + Vec3{0.000f,      0.018f * rm, fxp.recoilBackZ * 0.85f * rm};
                rPos = EvalArc5(aimBaseR, kickR, aimBaseR + Vec3{0.0f, 0.007f * rm, fxp.recoilBackZ * 0.32f * rm}, aimBaseR, aimBaseR, u, 0.20f, 0.54f, 0.82f, 1.9f);
                lPos = EvalArc5(aimBaseL, kickL, aimBaseL + Vec3{0.0f, 0.007f * rm, fxp.recoilBackZ * 0.24f * rm}, aimBaseL, aimBaseL, u, 0.20f, 0.54f, 0.82f, 1.9f);
                rRot = EvalArc5(aimRotR, aimRotR + Vec3{fxp.recoilPitchUp * rm, 0.01f * rm, 0.02f * rm}, aimRotR + Vec3{fxp.recoilPitchUp * 0.25f * rm, 0.0f, 0.01f * rm}, aimRotR, aimRotR, u, 0.20f, 0.54f, 0.82f, 1.9f);
                targetTorso = EvalArc5(targetTorso, {-0.06f * rm, 0.14f * blockBlend_, 0.0f}, {-0.02f * rm, 0.14f * blockBlend_, 0.0f}, targetTorso, targetTorso, u, 0.20f, 0.54f, 0.82f, 1.7f);
                actionCamKick = {(u < 0.28f) ? (-0.015f * rm) : 0.0f, 0.0f, (u < 0.28f) ? (0.006f * rm) : 0.0f};
                break;
            }
            case FPAnimAction::DrawWeapon: {
                rPos = EvalArc5({0.14f, -0.68f, 0.30f}, {-0.06f, -0.48f, 0.52f}, {0.42f, -0.16f, 0.76f}, {0.38f, -0.28f, 0.72f}, rPos, u, 0.26f, 0.62f, 0.82f, 1.75f);
                rRot = EvalArc5({-0.85f, -0.95f, 1.15f}, {-0.40f, -0.45f, 0.75f}, {0.32f, 0.18f, -0.20f}, {0.20f, -0.12f, 0.08f}, rRot, u, 0.26f, 0.62f, 0.82f, 1.75f);
                break;
            }
            case FPAnimAction::SheatheWeapon: {
                rPos = EvalArc5(rPos, {0.26f, -0.44f, 0.56f}, {0.04f, -0.66f, 0.34f}, {0.22f, -0.48f, 0.48f}, rPos, u, 0.25f, 0.60f, 0.82f, 1.6f);
                rRot = EvalArc5(rRot, {-0.35f, -0.55f, 0.65f}, {-0.90f, -0.85f, 1.05f}, {-0.20f, -0.35f, 0.35f}, rRot, u, 0.25f, 0.60f, 0.82f, 1.6f);
                break;
            }
            case FPAnimAction::DodgeRoll: {
                rPos = EvalArc5(rPos, {0.44f, -0.40f, 0.46f}, {0.42f, -0.46f, 0.42f}, {0.38f, -0.36f, 0.52f}, rPos, u, 0.24f, 0.58f, 0.82f, 1.6f);
                lPos = EvalArc5(lPos, {-0.44f, -0.40f, 0.46f}, {-0.42f, -0.46f, 0.42f}, {-0.38f, -0.36f, 0.52f}, lPos, u, 0.24f, 0.58f, 0.82f, 1.6f);
                targetTorso = {0.16f, 0.0f, -strafeInput * 0.18f};
                break;
            }
            default:
                break;
        }

        // Crossbow forestock support (disabled during reload/draw/sheathe; gated by lerp(1, xp.sprintLeftOnForend, sprintW)!)
        if (reloadBlend_ < 0.15f && action_ != FPAnimAction::SheatheWeapon && action_ != FPAnimAction::DrawWeapon) {
            Vec3 hipStockOff   = xp.hipLPos - xp.hipRPos;
            Vec3 sprStockOff   = xp.sprintLPos - xp.sprintRPos;
            Vec3 carryStockOff = LerpV(hipStockOff, sprStockOff, sprintW);
            Vec3 adsStockOff   = xp.adsLPos - xp.adsRPos;
            Vec3 stockOff      = LerpV(carryStockOff, adsStockOff, blockBlend_);
            float stockLockW   = 0.92f * (1.0f - reloadBlend_) * crossbowLeftOnForendOut;
            lPos = LerpV(lPos, rPos + stockOff, stockLockW);
        }
    } else {
        // ---- GIGA MELEE CHOREOGRAPHY PIPELINE (ALL 9 ARCHETYPES, BESPOKE COMBOS, DRAWN SPRINTS, 3D GRIP IK!) ----
        MeleeChoreoEval choreo{};
        choreo.rPos = mp.idleRPos;
        choreo.rRot = mp.idleRRot + Vec3{breathPitch, 0.0f, 0.0f};
        choreo.lPos = mp.idleLPos;
        choreo.lRot = mp.idleLRot + Vec3{breathPitch, 0.0f, 0.0f};
        choreo.rPole = mp.idleRPole;
        choreo.lPole = mp.idleLPole;
        choreo.torsoEuler = {mp.idleTorsoPitch, mp.idleTorsoYaw, -strafeInput * 0.05f};
        choreo.leftHandOnWeaponWeight = mp.isTwoHanded ? 1.0f : 0.0f;
        choreo.leftHandSlideY = 0.0f;
        choreo.useGuardGrip = false;
        choreo.useSprintGrip = false;

        if (action_ == FPAnimAction::Idle) {
            if (moveBlend_ > 0.01f || sprintBlend_ > 0.01f) {
                EvalDrawnSprintPose(static_cast<int>(meleeArch), walkPhase_, moveBlend_, sprintBlend_, strafeInput, choreo, locoSpeed_);
            }
            if (blockBlend_ > 0.01f) {
                EvalWeaponGuardPose(static_cast<int>(meleeArch), blockBlend_, isParryWindow, breathPhase_, choreo);
            }
            if (heavyChargeBlend_ > 0.01f) {
                EvalHeavyChargePose(static_cast<int>(meleeArch), heavyChargeBlend_, breathPhase_, choreo);
            }
        } else {
            MeleeMoveId evalMove = activeMove_;
            int evalArch = static_cast<int>(activeMoveArch_);
            if (evalMove == MeleeMoveId::None) {
                evalArch = static_cast<int>(meleeArch);
                switch (action_) {
                    case FPAnimAction::JumpKick:       evalMove = MeleeMoveId::UnarmedJumpKick;    break;
                    case FPAnimAction::JumpSlam:       evalMove = MeleeMoveId::JumpPlungeSlam;     break;
                    case FPAnimAction::ParryDeflect:   evalMove = MeleeMoveId::GuardParryDeflect;  break;
                    case FPAnimAction::DrawWeapon:     evalMove = MeleeMoveId::WeaponDrawFlourish; break;
                    case FPAnimAction::SheatheWeapon:  evalMove = MeleeMoveId::WeaponSheatheTuck;  break;
                    case FPAnimAction::DodgeRoll:      evalMove = MeleeMoveId::EvasiveDodge;       break;
                    default: {
                        CutDirection fallbackDir = CUT_RIGHT;
                        if      (action_ == FPAnimAction::SlashLeft)      fallbackDir = CUT_LEFT;
                        else if (action_ == FPAnimAction::OverheadCleave) fallbackDir = CUT_DOWNWARD;
                        else if (action_ == FPAnimAction::ThrustLunge)    fallbackDir = CUT_THRUST;
                        evalMove = SelectMeleeComboMove(evalArch, fallbackDir, 0, false, true).move;
                        break;
                    }
                }
            }
            MeleeChoreoEval actOut{};
            EvalMeleeMove(evalMove, evalArch, u, strafeInput, choreo, actOut);
            choreo = actOut;
        }

        rPos = choreo.rPos;
        rRot = choreo.rRot;
        lPos = choreo.lPos;
        lRot = choreo.lRot;
        targetRPole = choreo.rPole;
        targetLPole = choreo.lPole;
        targetTorso = choreo.torsoEuler;
        targetRClavE = choreo.rClavElev;
        targetRClavP = choreo.rClavPro;
        targetLClavE = choreo.lClavElev;
        targetLClavP = choreo.lClavPro;
        actionCamKick = choreo.camKick;
        showLeg = choreo.showJumpKickLeg;
        leftHandStrike = choreo.isLeftHandStrike;
        legPos = choreo.kickLegPos;
        legRot = choreo.kickLegRot;
        kickKneePole = choreo.kickKneePole;
        jumpSlamTuck = choreo.jumpSlamTuck;
        desiredLeftWeaponWeight = armed ? std::clamp(choreo.leftHandOnWeaponWeight, 0.0f, 1.0f) : 0.0f;
        desiredLeftSlideY = std::clamp(choreo.leftHandSlideY, -4.5f, 4.5f);
        useGuardGrip = choreo.useGuardGrip;
        useSprintGrip = choreo.useSprintGrip;
    }

    // ---- DEDICATED MEDIC & ROBOTICS REPAIR KIT ANIMATIONS (SEPARATE SELF vs OTHER!) ----
    if (healBlend_ > 0.005f && activeHealMode_ != HealAnimMode::None) {
        const float p = std::clamp(healPhase_, 0.0f, 1.0f);
        const float hb = SmootherStep(0.0f, 1.0f, healBlend_);

        Vec3 hRPos = rPos, hRRot = rRot, hLPos = lPos, hLRot = lRot;
        Vec3 hRPole{0.78f, -0.72f, -0.26f};
        Vec3 hLPole{-0.78f, -0.74f, -0.26f};
        Vec3 hTorso{0.12f, 0.0f, 0.0f};
        float hRClavE = 0.02f, hRClavP = 0.14f, hLClavE = 0.02f, hLClavP = 0.16f;

        switch (activeHealMode_) {
            case HealAnimMode::MedicSelf: {
                // Left forearm raised steadily across lower-left chest while right hand wraps
                // two circular bandage passes around the forearm, pulls taut, and smooths flat!
                float breath = std::sin(p * 2.0f * PI) * 0.008f;
                float tugPull = (p >= 0.66f && p < 0.84f) ? std::sin(((p - 0.66f) / 0.18f) * PI) : 0.0f;
                hLPos  = {-0.14f + 0.015f * tugPull, -0.34f + breath, 0.44f};
                hLRot  = {0.26f, 0.72f, -0.60f};
                hLPole = {-0.76f, -0.78f, -0.30f};

                if (p < 0.66f) {
                    float t = p / 0.66f;
                    float ang = t * 4.0f * PI; // 2 clean circular gauze wraps around left forearm
                    float slideX = -0.02f - 0.08f * t;
                    hRPos  = {slideX + 0.022f * std::sin(ang * 0.5f),
                              -0.30f + 0.068f * std::sin(ang),
                               0.48f + 0.062f * std::cos(ang)};
                    hRRot  = {0.40f + 0.28f * std::cos(ang),
                             -0.56f - 0.14f * std::sin(ang),
                              0.32f + 0.24f * std::sin(ang)};
                } else if (p < 0.84f) {
                    // Pull bandage roll outward-right to cinch dressing snug
                    float s = SmootherStep(0.66f, 0.75f, p) * (1.0f - SmootherStep(0.76f, 0.84f, p));
                    hRPos  = LerpV({-0.08f, -0.30f, 0.52f}, {0.14f, -0.26f, 0.49f}, s);
                    hRRot  = LerpV({0.42f, -0.56f, 0.34f}, {0.28f, -0.34f, 0.48f}, s);
                } else {
                    // Smooth & pat dressing securely onto the forearm
                    float t = (p - 0.84f) / 0.16f;
                    float pat = std::sin(t * 2.0f * PI) * 0.018f;
                    hRPos  = {-0.07f + 0.03f * t, -0.31f + pat, 0.48f - 0.015f * std::fabs(pat)};
                    hRRot  = {0.24f, -0.52f, 0.18f};
                }
                hRPole  = {0.78f, -0.74f, -0.28f};
                hTorso  = {0.13f, 0.06f + 0.03f * tugPull, -0.02f};
                hRClavP = 0.14f;
                hLClavP = 0.18f;
                break;
            }
            case HealAnimMode::MedicOther: {
                // Treating an ally/patient: both hands reach forward & slightly downward,
                // left hand anchoring the bandage pad while right hand performs broad figure-8
                // wrapping passes followed by twin firm bleed-stopping compressions!
                float sway = std::sin(p * 2.0f * PI);
                float compress = (p >= 0.64f) ? std::pow(std::sin(((p - 0.64f) / 0.36f) * 2.0f * PI), 2.0f) : 0.0f;
                hLPos  = {-0.18f + 0.018f * sway, -0.33f - 0.022f * compress, 0.60f + 0.016f * compress};
                hLRot  = {0.22f, 0.34f, -0.24f};
                hLPole = {-0.78f, -0.70f, -0.16f};

                if (p < 0.64f) {
                    float t = p / 0.64f;
                    float a = t * 2.0f * PI;
                    hRPos  = {0.06f + 0.135f * std::sin(a),
                             -0.27f + 0.058f * std::sin(2.0f * a),
                              0.64f + 0.048f * std::cos(a)};
                    hRRot  = {0.32f - 0.16f * std::cos(a),
                             -0.34f + 0.22f * std::sin(a),
                              0.20f + 0.14f * std::cos(a)};
                } else {
                    // Twin firm pressure compressions on the wound
                    hRPos  = {0.03f, -0.29f - 0.055f * compress, 0.64f + 0.025f * compress};
                    hRRot  = {0.18f + 0.14f * compress, -0.30f, 0.14f};
                }
                hRPole  = {0.78f, -0.68f, -0.16f};
                hTorso  = {0.18f + 0.03f * compress, 0.05f * sway, 0.0f};
                hRClavP = 0.22f;
                hLClavP = 0.20f;
                break;
            }
            case HealAnimMode::RepairSelf: {
                // Skeleton self-repair: left robotic forearm angled in front of chest exposing
                // the servo joint while right hand performs 3 crisp ratchet torque turns, a
                // fine micro-vibrating arc-weld pass along the casing, and a firm plate snap-seat!
                float inspectTilt = 0.05f * std::sin(p * 2.0f * PI);
                hLPos  = {-0.15f, -0.30f, 0.45f};
                hLRot  = {0.24f, 0.78f, -0.50f + inspectTilt};
                hLPole = {-0.74f, -0.76f, -0.28f};

                if (p < 0.42f) {
                    // 3 crisp mechanical ratchet turns on forearm servo bolt
                    float sub = std::fmod((p / 0.42f) * 3.0f, 1.0f);
                    float crank = (sub < 0.45f)
                        ? SmootherStep(0.0f, 0.45f, sub)
                        : (1.0f - SmootherStep(0.45f, 1.0f, sub));
                    hRPos  = {-0.02f + 0.035f * crank, -0.28f - 0.030f * crank, 0.48f};
                    hRRot  = {0.32f, -0.54f, 0.16f + 0.44f * crank};
                } else if (p < 0.78f) {
                    // Steady precision arc-weld / calibration pass along forearm seam
                    float t = (p - 0.42f) / 0.36f;
                    float vib = std::sin(p * 115.0f) * 0.0045f;
                    hRPos  = {-0.02f - 0.105f * t + vib, -0.27f - 0.028f * t + vib, 0.49f};
                    hRRot  = {0.44f, -0.60f, 0.28f + vib * 4.0f};
                } else {
                    // Pull back briefly then press-seat the chassis plate firmly
                    float t = (p - 0.78f) / 0.22f;
                    float tap = std::sin(t * PI);
                    hRPos  = {-0.06f + 0.08f * (1.0f - tap), -0.26f - 0.035f * tap, 0.47f + 0.02f * tap};
                    hRRot  = {0.26f, -0.52f, 0.16f};
                }
                hRPole  = {0.80f, -0.72f, -0.26f};
                hTorso  = {0.11f, 0.08f, -0.02f};
                hRClavP = 0.15f;
                hLClavP = 0.18f;
                break;
            }
            case HealAnimMode::RepairOther: {
                // Repairing an ally's Skeleton chassis: left hand braces the frame forward while
                // right hand alternates heavy mechanical wrench torque turns on the upper joint
                // and a steady lower-servo arc-welding sweep!
                float sway = std::sin(p * 2.0f * PI);
                hLPos  = {-0.20f, -0.29f + 0.010f * sway, 0.62f};
                hLRot  = {0.18f, 0.38f, -0.22f};
                hLPole = {-0.78f, -0.68f, -0.14f};

                if (p < 0.48f) {
                    // 3 heavy mechanical wrench torque pulls on upper joint
                    float sub = std::fmod((p / 0.48f) * 3.0f, 1.0f);
                    float torque = (sub < 0.42f)
                        ? SmootherStep(0.0f, 0.42f, sub)
                        : (1.0f - SmootherStep(0.42f, 1.0f, sub));
                    hRPos  = {0.11f + 0.045f * torque, -0.22f - 0.055f * torque, 0.67f};
                    hRRot  = {0.26f + 0.14f * torque, -0.32f, -0.08f + 0.52f * torque};
                } else if (p < 0.84f) {
                    // Precision lower-chassis welding sweep with subtle torch micro-oscillation
                    float t = (p - 0.48f) / 0.36f;
                    float vib = std::sin(p * 120.0f) * 0.005f;
                    hRPos  = {0.06f - 0.12f * t + vib, -0.34f + 0.015f * std::sin(t * PI) + vib, 0.68f};
                    hRRot  = {0.38f, -0.40f + 0.14f * t, 0.22f};
                } else {
                    // Smooth return hover before next repair pass
                    float t = SmootherStep(0.84f, 1.0f, p);
                    hRPos  = LerpV({-0.06f, -0.34f, 0.68f}, {0.11f, -0.22f, 0.67f}, t);
                    hRRot  = LerpV({0.38f, -0.26f, 0.22f}, {0.26f, -0.32f, -0.08f}, t);
                }
                hRPole  = {0.80f, -0.66f, -0.14f};
                hTorso  = {0.16f, -0.03f + 0.05f * sway, 0.0f};
                hRClavP = 0.24f;
                hLClavP = 0.20f;
                break;
            }
            case HealAnimMode::None:
            default:
                break;
        }

        rPos = LerpV(rPos, hRPos, hb);
        rRot = LerpV(rRot, hRRot, hb);
        lPos = LerpV(lPos, hLPos, hb);
        lRot = LerpV(lRot, hLRot, hb);
        targetRPole = LerpV(targetRPole, hRPole, hb);
        targetLPole = LerpV(targetLPole, hLPole, hb);
        targetTorso = LerpV(targetTorso, hTorso, hb);
        targetRClavE = targetRClavE + (hRClavE - targetRClavE) * hb;
        targetRClavP = targetRClavP + (hRClavP - targetRClavP) * hb;
        targetLClavE = targetLClavE + (hLClavE - targetLClavE) * hb;
        targetLClavP = targetLClavP + (hLClavP - targetLClavP) * hb;
        desiredLeftWeaponWeight *= (1.0f - hb);
        useGuardGrip = false;
        useSprintGrip = false;
    }

    // Smooth 3D hand-to-weapon grip coupling & Polearm shaft slide (prevents instant snap/pop!)
    float gripAlpha = 1.0f - std::exp(-dt * 24.0f);
    smoothLeftWeaponWeight_ += (desiredLeftWeaponWeight - smoothLeftWeaponWeight_) * gripAlpha;
    smoothLeftSlideY_       += (desiredLeftSlideY       - smoothLeftSlideY_)       * gripAlpha;
    if (smoothLeftWeaponWeight_ < 0.004f) smoothLeftWeaponWeight_ = 0.0f;

    // Smooth entry-blend from previous pose (eliminates ANY frame-to-frame pop when triggering actions!)
    if (entryBlendTimer_ > 0.0f && entryBlendDur_ > 1e-4f) {
        float k = SmootherStep(0.0f, 1.0f, 1.0f - (entryBlendTimer_ / entryBlendDur_));
        rPos = LerpV(blendStartRPos_, rPos, k);
        rRot = LerpV(blendStartRRot_, rRot, k);
        lPos = LerpV(blendStartLPos_, lPos, k);
        lRot = LerpV(blendStartLRot_, lRot, k);
    }

    // Critically-damped physical blade whip-lag (smoothed velocity -> critically-damped spring = ZERO twitch!)
    Vec3 whipTarget{};
    if (hasPrevR_ && armed) {
        float invDt = 1.0f / std::max(dt, 0.008f);
        Vec3 rawVelP = (rPos - prevRPos_) * invDt;
        Vec3 dRot = rRot - prevRRot_;
        if (dRot.LengthSq() > 2.25f) dRot = {}; // Guard against Euler-branch PI alias wrap in whip derivative
        Vec3 rawVelR = dRot * invDt;
        float vAlpha = 1.0f - std::exp(-dt * 16.0f);
        velPSmooth_ += (rawVelP - velPSmooth_) * vAlpha;
        velRSmooth_ += (rawVelR - velRSmooth_) * vAlpha;

        float whipScale = 0.014f * massFactor;
        whipTarget = {
            std::clamp(-velRSmooth_.x * whipScale + velPSmooth_.y * 0.035f, -0.22f, 0.22f),
            std::clamp(-velRSmooth_.y * whipScale - velPSmooth_.x * 0.035f, -0.22f, 0.22f),
            std::clamp(-velRSmooth_.z * whipScale * 0.7f,                   -0.18f, 0.18f)
        };
    } else {
        velPSmooth_ = {};
        velRSmooth_ = {};
    }
    prevRPos_ = rPos;
    prevRRot_ = rRot;
    hasPrevR_ = true;
    whipSpring_.Update(whipTarget, 10.5f, 1.05f, dt);
    Vec3 smoothWhip = whipSpring_.Value();

    // Integrate full-body kinematics springs (critically-smooth damping prevents any joint buzz!)
    rPoleSpring_.Update(targetRPole, 12.5f, 0.92f, dt);
    lPoleSpring_.Update(targetLPole, 12.5f, 0.92f, dt);
    torsoSpring_.Update(targetTorso, 11.5f, 0.90f, dt);
    rClavElevSpring_.Update(targetRClavE, 13.0f, 0.92f, dt);
    rClavProSpring_.Update(targetRClavP, 13.0f, 0.92f, dt);
    lClavElevSpring_.Update(targetLClavE, 13.0f, 0.92f, dt);
    lClavProSpring_.Update(targetLClavP, 13.0f, 0.92f, dt);

    // Save pre-offset base poses for seamless next-action entry blending (never double-applies globalOff/recP!)
    lastFinalRPos_ = rPos;
    lastFinalRRot_ = rRot;
    lastFinalLPos_ = lPos;
    lastFinalLRot_ = lRot;

    // Apply physical springs (steadied cleanly while aiming down crossbow sights/scopes & Stock/Optic mods!)
    float modSway = std::isfinite(swayMult) ? std::clamp(swayMult, 0.20f, 1.80f) : 1.0f;
    float adsSteadiness = isCrossbow ? ((1.0f - 0.70f * blockBlend_) * modSway) : 1.0f;
    rPos += globalOff * adsSteadiness + recP;
    lPos += globalOff * adsSteadiness + recP * ((twoHanded || isCrossbow) ? 0.78f : 0.35f);
    rRot += swayR * adsSteadiness + recR;
    lRot += swayR * (0.75f * adsSteadiness) + recR * ((twoHanded || isCrossbow) ? 0.65f : 0.25f);

    pose_.weaponStyle = weapon.style;
    pose_.crossbowModel = weapon.crossbowModel;
    pose_.meleeArchetype = meleeArch;
    pose_.leftHandOnWeaponWeight = isCrossbow ? 0.0f : std::clamp(smoothLeftWeaponWeight_, 0.0f, 1.0f);
    pose_.leftHandSlideY = isCrossbow ? 0.0f : smoothLeftSlideY_;
    pose_.useGuardGrip = !isCrossbow && useGuardGrip;
    pose_.useSprintGrip = !isCrossbow && useSprintGrip;
    pose_.crossbowSprintLeftOnForend = isCrossbow ? crossbowLeftOnForendOut : 1.0f;
    pose_.crossbowSprintPushScale    = isCrossbow ? crossbowPushScaleOut    : 1.0f;
    pose_.leftArmRobotic = weapon.leftArmRobotic;
    pose_.rightArmRobotic = weapon.rightArmRobotic;
    pose_.isHiver = weapon.isHiver;
    pose_.showWeapon = armed;
    pose_.showJumpKickLeg = showLeg;
    pose_.isLeftHandStrike = leftHandStrike;
    pose_.jumpSlamTuck = jumpSlamTuck;
    pose_.isBlocking = isBlocking;
    pose_.parryFlash = isParryWindow || (glowPulse_ > 0.2f);
    pose_.healMode = activeHealMode_;
    pose_.healBlend = healBlend_;
    pose_.bloodStain = bloodStain_;
    pose_.glowPulse = std::max(glowPulse_, isParryWindow ? 0.55f : 0.0f);
    int hitPhase = 0;
    if (IsActionActive()) {
        if (actionTime_ >= hitStart_ && actionTime_ <= hitEnd_) {
            hitPhase = 1;
        } else if (hit2Start_ >= 0.0f && hit2End_ > hit2Start_ &&
                   actionTime_ >= hit2Start_ && actionTime_ <= hit2End_) {
            hitPhase = 2;
        }
    }
    pose_.activeHitPhase = hitPhase;
    pose_.activeHitWindow = (hitPhase > 0);
    pose_.activeMoveName = (action_ != FPAnimAction::Idle && activeMoveName_) ? activeMoveName_ : "";

    pose_.rightArm = {rPos, rRot, {1, 1, 1}};
    pose_.leftArm  = {lPos, lRot, {1, 1, 1}};
    pose_.weapon   = {rPos, rRot + smoothWhip, {1, 1, 1}};
    pose_.kickLeg  = {legPos + globalOff * 0.35f, legRot, {1, 1, 1}};
    pose_.kickKneePole = (kickKneePole.LengthSq() > 0.01f) ? kickKneePole.Normalized() : Vec3{0.25f, 0.90f, 0.0f};

    // Export full-body anatomical kinematics state to FPViewmodel!
    Vec3 rPoleVal = rPoleSpring_.Value();
    Vec3 lPoleVal = lPoleSpring_.Value();
    pose_.rightElbowPole = (rPoleVal.IsFinite() && rPoleVal.LengthSq() > 1e-4f)
        ? rPoleVal.Normalized() : Vec3{0.82f, -0.68f, -0.25f}.Normalized();
    pose_.leftElbowPole  = (lPoleVal.IsFinite() && lPoleVal.LengthSq() > 1e-4f)
        ? lPoleVal.Normalized() : Vec3{-0.82f, -0.68f, -0.25f}.Normalized();
    Vec3 tVal = torsoSpring_.Value();
    pose_.torsoPitch = tVal.x;
    pose_.torsoYaw   = tVal.y;
    pose_.torsoRoll  = tVal.z;
    pose_.rightClavicleElev     = rClavElevSpring_.val;
    pose_.rightClavicleProtract = rClavProSpring_.val;
    pose_.leftClavicleElev      = lClavElevSpring_.val;
    pose_.leftClavicleProtract  = lClavProSpring_.val;
    pose_.weaponWhipEuler       = smoothWhip;

    // Subtle camera-coupled micro-weight (impact shake + spring weight + action torque!)
    Vec3 camKick = camWeightSpring_.Value() * 0.14f + actionCamKick;
    if (shakeTimer_ > 0.0f) {
        float s = (shakeTimer_ / 0.22f) * shakeAmp_;
        camKick.x += std::sin(shakeTimer_ * 88.0f) * s;
        camKick.y += std::cos(shakeTimer_ * 72.0f) * s;
        camKick.z += std::sin(shakeTimer_ * 64.0f) * s * 0.8f;
    }
    pose_.cameraShake = camKick;

    // Compute exact view-space attack endpoints
    if (showLeg) {
        Vec3 bootDir = RotateXYZ({0.0f, 0.0f, 1.0f}, pose_.kickLeg.rotEuler);
        pose_.attackOriginView = pose_.kickLeg.pos;
        pose_.attackTipView    = pose_.kickLeg.pos + bootDir * 0.55f;
    } else if (!armed) {
        bool isLeftPunch = leftHandStrike ||
                           (activeMove_ == MeleeMoveId::UnarmedLeftJab ||
                            activeMove_ == MeleeMoveId::UnarmedLeftHook ||
                            activeMove_ == MeleeMoveId::UnarmedPalmStrike ||
                            action_ == FPAnimAction::PunchLeftJab);
        const Transform3D& punchArm = isLeftPunch ? pose_.leftArm : pose_.rightArm;
        pose_.attackOriginView = punchArm.pos - Vec3{0.0f, 0.0f, 0.15f};
        pose_.attackTipView    = punchArm.pos + Vec3{0.0f, 0.02f, 0.35f};
    } else {
        float bladeVisualLen = isCrossbow ? 0.88f : mp.bladeVisualLen;
        Vec3 bladeUp = RotateXYZ({0.0f, 1.0f, 0.0f}, pose_.weapon.rotEuler);
        pose_.attackOriginView = pose_.weapon.pos + bladeUp * 0.06f;
        pose_.attackTipView    = pose_.weapon.pos + bladeUp * bladeVisualLen;
    }

    // Record slash arc trail samples during active swings/kicks
    for (auto& s : pose_.slashTrail) s.ageSec += dt;
    while (!pose_.slashTrail.empty() && (pose_.slashTrail.front().ageSec > 0.24f || pose_.slashTrail.size() > 28)) {
        pose_.slashTrail.pop_front();
    }
    if (pose_.activeHitWindow) {
        pose_.slashTrail.push_back({
            pose_.attackOriginView,
            pose_.attackTipView,
            0.0f,
            showLeg,
            pose_.parryFlash
        });
    }
}

bool FPAnimator::GetWorldAttackSegment(Vec3& outStart, Vec3& outEnd) const {
    auto& cam = GetFPCamera();
    if (!cam.IsEnabled()) return false;

    Vec3 eye = cam.IsUsingFirstPersonView() ? cam.GetEyePosition() : cam.GetPivotPosition();
    if (!eye.IsFinite()) eye = cam.GetEyePosition();
    Vec3 fwd = cam.GetForward();
    Vec3 right = cam.GetRight();
    Vec3 up = right.Cross(fwd).Normalized();
    if (up.y < 0.0f) up = -up;

    constexpr float VIEW_TO_KENSHI = 13.5f;
    auto toWorld = [&](const Vec3& vp) {
        return eye + right * (vp.x * VIEW_TO_KENSHI) + up * (vp.y * VIEW_TO_KENSHI) + fwd * (vp.z * VIEW_TO_KENSHI);
    };

    outStart = toWorld(pose_.attackOriginView);
    outEnd   = toWorld(pose_.attackTipView);
    return true;
}

} // namespace bfp
