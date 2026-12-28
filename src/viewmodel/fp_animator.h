#pragma once
#include "core/math.h"
#include "engine/offsets.h"
#include "engine/kenshi_api.h"
#include "viewmodel/melee_profiles.h"
#include "viewmodel/melee_choreography.h"
#include <deque>

namespace bfp {

enum class FPAnimAction : int {
    Idle = 0,
    SlashRight,       // Horizontal diagonal R -> L
    SlashLeft,        // Backhand diagonal L -> R
    OverheadCleave,   // Two-handed Elden Ring / Chivalry overhead slam
    ThrustLunge,      // Fast forward lunge stab
    JumpSlam,         // Airborne armed plunging cleave
    PunchLeftJab,     // Snappy martial arts left jab
    PunchRightCross,  // Heavy martial arts right cross
    PunchUppercut,    // Rising right uppercut
    JumpKick,         // Airborne Dying-Light style flying right-leg kick
    DodgeRoll,        // Evasive side-step tuck
    ParryDeflect,     // Crisp metallic parry recoil burst
    DrawWeapon,       // Fluid unsheathe sweep from hip/back into ready stance
    SheatheWeapon,    // Smooth weapon tuck back into sheath
    CrossbowFire,     // Crisp bolt-release recoil kick!
    CrossbowReload    // Subtle reloading dip while cranking next bolt
};

struct Transform3D {
    Vec3 pos{};
    Vec3 rotEuler{}; // pitch (X), yaw (Y), roll (Z) in radians
    Vec3 scale{1.0f, 1.0f, 1.0f};
};

struct ViewmodelSlashSample {
    Vec3 hiltView;
    Vec3 tipView;
    float ageSec = 0.0f;
    bool isKick = false;
    bool isParryGlow = false;
};

struct FPViewmodelPose {
    WeaponStyle weaponStyle = WSTYLE_UNARMED;
    CrossbowModelId crossbowModel = XBOW_JUNKBOW;
    MeleeArchetype meleeArchetype = MARCH_UNARMED;
    bool leftArmRobotic = false;
    bool rightArmRobotic = false;
    bool isHiver = false;
    bool showWeapon = false;
    bool showJumpKickLeg = false;
    bool isLeftHandStrike = false;
    bool activeHitWindow = false;
    int  activeHitPhase = 0;  // 0 = inactive, 1 = primary hit window, 2 = 2nd hit window (multi-hit moves!)
    const char* activeMoveName = "";
    bool isBlocking = false;
    bool parryFlash = false;
    HealAnimMode healMode = HealAnimMode::None;
    float healBlend = 0.0f;

    Transform3D leftArm;
    Transform3D rightArm;
    Transform3D weapon;       // Attached/driven with right hand (or two-handed)
    Transform3D kickLeg;      // Visible during Martial Arts kicks & Flying Knee
    Vec3        kickKneePole{0.25f, 0.90f, 0.0f};

    // Full-body anatomical kinematics drivers (view-space, consumed by FPViewmodel IK chain!)
    Vec3  rightElbowPole{0.82f, -0.68f, -0.25f};
    Vec3  leftElbowPole{-0.82f, -0.68f, -0.25f};
    float torsoYaw = 0.0f;    // Spine1+Spine2 combat coil (rad, + = twist left into right punch/slash)
    float torsoPitch = 0.0f;  // Spine1+Spine2 forward lean / windup arch (rad)
    float torsoRoll = 0.0f;   // Spine1+Spine2 strafe & swing banking (rad)
    float rightClavicleElev = 0.0f;     // Right shoulder shrug/lift (rad)
    float rightClavicleProtract = 0.0f; // Right shoulder forward reach / windup retract (rad)
    float leftClavicleElev = 0.0f;      // Left shoulder shrug/lift (rad)
    float leftClavicleProtract = 0.0f;  // Left shoulder forward reach / windup retract (rad)
    Vec3  weaponWhipEuler{};            // Critically-damped blade-tip whip-lag & recoil (rad)
    float jumpSlamTuck = 0.0f;          // 0..1 airborne leg tuck during armed Jump Slam (3P silhouette!)

    // Exact 3D Weapon-Locked Left-Hand Grip Contacts (consumed by FPViewmodel IK!)
    float leftHandOnWeaponWeight = 0.0f; // 0..1 lock onto real 3D handle/tsuka/shaft on Bip01 Prop2!
    float leftHandSlideY = 0.0f;         // Shaft slide delta along +Y in Kenshi units (Polearm thrusts/guard!)
    bool  useGuardGrip = false;
    bool  useSprintGrip = false;

    // Per-model Crossbow Sprint Carry Drivers (consumed by FPViewmodel!)
    float crossbowSprintLeftOnForend = 1.0f; // 0 = agile 1H sprint w/ free left arm, 1 = 2H locked on forend
    float crossbowSprintPushScale = 1.0f;    // Scales 1P forward push during sprint (e.g. 0.45 on Eagle's Cross)

    // Dynamic shader/visual & camera-coupled micro-weight parameters
    float bloodStain = 0.0f;  // 0..1 blood coating on blade/fists
    float glowPulse = 0.0f;   // 0..1 parry/clash/heavy-charge sheen
    Vec3  cameraShake{};      // Subtle pitch(x), yaw(y), roll(z) weight kick coupled to camera!

    // View-space blade/fist/boot endpoints
    Vec3 attackOriginView{};
    Vec3 attackTipView{};

    std::deque<ViewmodelSlashSample> slashTrail;
};

// Critically/under-damped 2nd-order harmonic spring for ultra-fluid physical inertia
struct Spring1D {
    float val = 0.0f;
    float vel = 0.0f;
    void Update(float target, float omega, float zeta, float dt) {
        if (!std::isfinite(target) || !std::isfinite(omega) || !std::isfinite(zeta) || !std::isfinite(dt) || dt <= 0.0f) {
            return;
        }
        if (!std::isfinite(val) || !std::isfinite(vel)) { val = target; vel = 0.0f; }
        float f = 1.0f + 2.0f * dt * zeta * omega;
        float oo = omega * omega;
        float hoo = dt * oo;
        float hhoo = dt * hoo;
        float detInv = 1.0f / std::max(1e-6f, f + hhoo);
        float detX = f * val + dt * vel + hhoo * target;
        float detV = vel + hoo * (target - val);
        val = std::isfinite(detX * detInv) ? (detX * detInv) : target;
        vel = std::isfinite(detV * detInv) ? (detV * detInv) : 0.0f;
    }
    void Impulse(float dv) { if (std::isfinite(dv)) vel += dv; }
    void Reset(float v = 0.0f) { val = v; vel = 0.0f; }
};

struct Spring3D {
    Spring1D x, y, z;
    Vec3 Value() const { return {x.val, y.val, z.val}; }
    void Set(const Vec3& v) { x.val = v.x; y.val = v.y; z.val = v.z; x.vel = y.vel = z.vel = 0.0f; }
    void Update(const Vec3& t, float omega, float zeta, float dt) {
        x.Update(t.x, omega, zeta, dt);
        y.Update(t.y, omega, zeta, dt);
        z.Update(t.z, omega, zeta, dt);
    }
    void Impulse(const Vec3& dv) { x.Impulse(dv.x); y.Impulse(dv.y); z.Impulse(dv.z); }
};

class FPAnimator {
public:
    // Trigger animations from ManualCombat / WasdMovement
    MeleeMoveTiming TriggerComboAttack(
        MeleeArchetype arch,
        CutDirection dir,
        int comboStep,
        bool airborne,
        bool directionalOverride,
        float speedMult = 1.0f,
        float skillLevel = 60.0f);
    MeleeMoveTiming TriggerHeavyAttack(
        MeleeArchetype arch,
        float chargeFrac,
        float speedMult = 1.0f,
        float skillLevel = 60.0f);
    void TriggerAttack(CutDirection dir, WeaponStyle style, bool airborne, float speedMult = 1.0f);
    void TriggerDodge();
    void TriggerDrawWeapon(WeaponStyle style, MeleeArchetype arch = MARCH_KATANA);
    void TriggerSheatheWeapon();
    void TriggerCrossbowFire(CrossbowModelId model = XBOW_JUNKBOW, float recoilMult = 1.0f);
    void TriggerHitImpact(bool isParry, bool isClash, bool isLimbHit);
    void OnJumpTakeoff();
    void OnJumpLand(float impactSpeed);
    void CancelAction();
    void Reset();

    // Per-frame procedural animation integrator (runs at full framerate!)
    void Update(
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
        bool isCrossbowReloading = false,
        float crossbowReloadFrac = 0.0f,
        float adsSpeedMult = 1.0f,
        float swayMult = 1.0f,
        bool enclosedScopeActive = false,
        float heavyChargeFrac = 0.0f,
        HealAnimMode healMode = HealAnimMode::None,
        float locoSpeed = 0.82f);

    const FPViewmodelPose& GetPose() const { return pose_; }
    bool IsActionActive() const {
        return action_ != FPAnimAction::Idle &&
               action_ != FPAnimAction::DrawWeapon &&
               action_ != FPAnimAction::SheatheWeapon &&
               action_ != FPAnimAction::ParryDeflect;
    }
    bool IsInHitstop() const { return hitstopTimer_ > 0.0f; }
    bool IsAnyAnimPlaying() const { return action_ != FPAnimAction::Idle || reloadBlend_ > 0.02f || heavyChargeBlend_ > 0.02f || healBlend_ > 0.02f; }
    bool IsHealingActive() const { return healBlend_ > 0.02f; }
    HealAnimMode GetActiveHealMode() const { return activeHealMode_; }
    bool IsCombatPoseActive(bool isBlocking) const {
        return action_ != FPAnimAction::Idle || isBlocking || blockBlend_ > 0.03f || reloadBlend_ > 0.03f || heavyChargeBlend_ > 0.03f || healBlend_ > 0.03f;
    }
    float GetBlockBlend() const { return blockBlend_; }
    float GetReloadBlend() const { return reloadBlend_; }
    float GetReloadFrac() const { return reloadFrac_; }
    bool IsInHitWindow() const { return pose_.activeHitWindow; }
    int  GetActiveHitPhase() const { return pose_.activeHitPhase; }
    const char* GetActiveMoveName() const { return pose_.activeMoveName; }
    FPAnimAction GetCurrentAction() const { return action_; }

    bool GetWorldAttackSegment(Vec3& outStart, Vec3& outEnd) const;

private:
    void CaptureBlendOrigin();

    FPAnimAction action_ = FPAnimAction::Idle;
    MeleeMoveId  activeMove_ = MeleeMoveId::None;
    MeleeArchetype activeMoveArch_ = MARCH_UNARMED;
    MeleeArchetype lastMeleeArch_  = MARCH_UNARMED;
    float smoothLeftWeaponWeight_ = 0.0f;
    float smoothLeftSlideY_ = 0.0f;
    float actionTime_ = 0.0f;
    float actionDuration_ = 0.65f;
    float hitStart_ = 0.16f;
    float hitEnd_ = 0.40f;
    float hit2Start_ = -1.0f;
    float hit2End_ = -1.0f;
    const char* activeMoveName_ = "";
    int   unarmedCombo_ = 0;

    // Smooth entry-blend from previous pose (eliminates any pop when chaining combos or guards!)
    float entryBlendTimer_ = 0.0f;
    float entryBlendDur_ = 0.09f;
    Vec3  blendStartRPos_{0.34f, -0.32f, 0.68f};
    Vec3  blendStartRRot_{};
    Vec3  blendStartLPos_{-0.36f, -0.38f, 0.62f};
    Vec3  blendStartLRot_{};
    Vec3  lastFinalRPos_{0.34f, -0.32f, 0.68f};
    Vec3  lastFinalRRot_{};
    Vec3  lastFinalLPos_{-0.36f, -0.38f, 0.62f};
    Vec3  lastFinalLRot_{};

    // Hitstop (Elden Ring / Monster Hunter impact micro-freeze!)
    float hitstopTimer_ = 0.0f;

    // Continuous locomotion & breathing phase clocks
    float breathPhase_ = 0.0f;
    float walkPhase_ = 0.0f;
    float moveBlend_ = 0.0f;
    float sprintBlend_ = 0.0f;
    float locoSpeed_ = 0.82f;
    float blockBlend_ = 0.0f;
    float heavyChargeBlend_ = 0.0f;
    float reloadBlend_ = 0.0f;
    float reloadFrac_ = 0.0f;
    float healBlend_ = 0.0f;
    float healPhase_ = 0.0f;
    HealAnimMode activeHealMode_ = HealAnimMode::None;
    float airBlend_ = 0.0f;
    bool  reloadBoltImpulseFired_ = false;
    CrossbowModelId lastCrossbowModel_ = XBOW_JUNKBOW;
    float lastCrossbowRecoilMult_ = 1.0f;
    float prevWalkSin_ = 0.0f;

    // 2nd-order physical springs for butter-smooth organic motion!
    Spring1D landSpring_;          // Jump takeoff lift & weighty landing compression
    Spring1D stepImpulseSpring_;   // Subtle heel-strike micro-thump
    Spring3D swayPosSpring_;       // Mouse turn & pitch translational weapon inertia
    Spring3D swayRotSpring_;       // Mouse turn & pitch rotational weapon inertia (mass-weighted!)
    Spring3D whipSpring_;          // Critically-damped blade-tip whip lag (eliminates raw dt derivative jitter!)
    Spring3D recoilPosSpring_;     // Impact/parry/clash physical kickback
    Spring3D recoilRotSpring_;     // Impact/parry/clash wrist torque & blade whip!
    Spring3D rPoleSpring_;         // Smooth right elbow pole vector
    Spring3D lPoleSpring_;         // Smooth left elbow pole vector
    Spring3D torsoSpring_;         // Spine1+Spine2 (pitch, yaw, roll) torque transfer
    Spring3D camWeightSpring_;     // Camera micro-weight kick (pitch, yaw, roll)
    Spring1D rClavElevSpring_;
    Spring1D rClavProSpring_;
    Spring1D lClavElevSpring_;
    Spring1D lClavProSpring_;
    bool     springsInited_ = false;

    float smoothMouseDx_ = 0.0f;
    float smoothMouseDy_ = 0.0f;
    Vec3  velPSmooth_{};
    Vec3  velRSmooth_{};
    Vec3  prevRPos_{};
    Vec3  prevRRot_{};
    bool  hasPrevR_ = false;

    float shakeTimer_ = 0.0f;
    float shakeAmp_ = 0.0f;
    float bloodStain_ = 0.0f;
    float glowPulse_ = 0.0f;

    FPViewmodelPose pose_{};
};

FPAnimator& GetFPAnimator();

} // namespace bfp
