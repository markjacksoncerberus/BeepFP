#pragma once
#include "core/math.h"
#include "engine/offsets.h"
#include "combat/limb_hitboxes.h"
#include "combat/blade_sweep.h"
#include "viewmodel/fp_animator.h"
#include "viewmodel/crossbow_profiles.h"
#include "rpg/weapon_mods.h"
#include <vector>
#include <deque>
#include <string>
#include <mutex>

namespace bfp {

struct CombatFeedEntry {
    std::string text;
    uint32_t colorRGBA = 0xFFFFFFFF;
    float ageSec = 0.0f;
};

struct AimedLimbInfo {
    bool valid = false;
    std::string charName;
    std::string limbName;
    PartTypeEnum partType = PART_TORSO;
    float health = 0.0f;
    float maxHealth = 100.0f;
    float distance = 0.0f;
    Vec3 hitWorldPos{};
    void* character = nullptr;
    void* healthPart = nullptr;
};

struct TargetLimbBar {
    const char* shortLabel = "";
    float health = 100.0f;
    float maxHealth = 100.0f;
    bool present = false;
    bool severed = false;
};

struct TargetCardInfo {
    static constexpr int kLimbSlots = 7; // 0=Head, 1=Chest, 2=Stomach, 3=L Arm, 4=R Arm, 5=L Leg, 6=R Leg
    bool valid = false;
    void* character = nullptr;
    std::string charName;
    float distance = 0.0f;
    Vec3 anchorWorldPos{};
    bool isUnconscious = false;
    bool isDead = false;
    int aimedLimbIdx = -1; // -1 if aiming near target body without hovering one specific limb
    TargetLimbBar limbs[kLimbSlots]{};
};

struct CombatRenderSnapshot {
    Mat4 viewProj{};
    bool viewProjValid = false;
    Vec3 camPos{};
    Vec3 camFwd{0, 0, 1};
    Vec3 camRight{-1, 0, 0};
    Vec3 camUp{0, 1, 0};
    float camFovYRad = 85.0f * DEG2RAD;
    bool camBasisValid = false;
    bool fpEnabled = false;
    bool hideFpHudForUi = false;
    bool swingActive = false;
    bool blocking = false;
    bool parryReady = false;
    bool parryOnCooldown = false;
    bool playerStumbling = false;
    float stumbleAlpha = 0.0f;
    bool playerUnconscious = false;
    bool playerPlayingDead = false;
    float playerKoTimerSec = 0.0f;
    bool crossbowEquipped = false;
    bool crossbowLoaded = false;
    bool crossbowReloading = false;
    bool crossbowHasAmmo = false;
    float crossbowReloadFrac = 0.0f;
    float crossbowAdsBlend = 0.0f;
    float crossbowBloomRad = 0.0f;
    float aimSwayPitchRad = 0.0f;
    float aimSwayYawRad = 0.0f;
    float camFovDeg = 85.0f;
    float hitMarkerTimer = 0.0f;
    bool  hitMarkerHeadshot = false;
    float hitMarkerDamage = 0.0f;
    std::string hitMarkerLimb;
    float heavyChargeFrac = 0.0f;
    bool heavyChargeReady = false;
    int  activeComboStep = 0;
    int  activeComboMax = 0;
    std::string activeComboMoveName;
    bool thermalHighlight = false;
    std::string activeWeaponName;
    CutDirection swingDir = CUT_RIGHT;
    std::string playerName;
    std::vector<CharacterHitboxSet> hitboxes;
    std::deque<BladeTrailSample> bladeTrail;
    AimedLimbInfo aimedLimb;
    TargetCardInfo targetCard;
    std::vector<CombatFeedEntry> feed;
    FPViewmodelPose vmPose;
};

class ManualCombat {
public:
    void Update(float dt);

    // Called from Character::hitByMeleeAttack hook:
    // Returns true if we handled/suppressed the hit (skip original engine call).
    bool OnVanillaMeleeHit(void* victim, CutDirection dir, KenshiDamages* dmg, void* attacker, int& outHitMaterial);

    // Called from Character::hitByHarpoon hook (RVA 0x439C90):
    // Arms KenshiAPI::CustomHitContext with the exact physical limb struck by the flying bolt!
    bool BeginPhysicsHarpoonHit(void* victim, void* shooter, void* harpoon);
    void EndPhysicsHarpoonHit(void* victim, void* shooter, bool engineHitResult, float rawAppliedDamage);
    void TriggerHitMarker(bool headshot, float damage, const char* limbName);

    // Full skill-based crossbow dynamic bloom calculator (degrees, cone half-angle)
    static float ComputeCrossbowBloomDeg(
        void* ch,
        const CrossbowModelProfile& xbowProfile,
        const WeaponModStats& activeMods,
        float adsBlend,
        bool isMoving,
        bool isSprinting,
        bool isAirborne,
        float recoilBloomDeg,
        float armPenalty);

    // Split blunt damage multiplier companion for HookedMedApplyDmg (thread-local / per-hit safe)
    float ConsumePendingBluntDamageMult() {
        float m = pendingBluntDamageMult_;
        pendingBluntDamageMult_ = 1.0f;
        return m;
    }

    bool IsBlocking() const { return blocking_; }
    bool IsInParryWindow() const { return blocking_ && parryAttemptActive_ && blockHoldTime_ <= parryWindowLimit_; }
    bool IsChargingHeavy() const { return heavyChargeFrac_ > 0.02f; }
    bool IsSwingActive() const { return swingActive_; }
    bool IsSwingInProgress() const { return swingInProgress_; }
    bool ShouldSuppressPlayerAutoCombat(void* ch) const;
    bool ShouldKeepWeaponDrawn(void* ch) const;
    bool ShouldBlockAutoDrawWeapon(void* ch, void* requestedWeapon) const;
    bool ShouldBlockAutoCrossbowFire(void* shooter) const;
    void ToggleWeaponDraw(void* ch);
    void SetWeaponDrawn(void* ch, bool draw);
    void SwitchWeaponSlot(void* ch);
    void ResetOnWorldUnload();

    void PushFeed(const std::string& msg, uint32_t rgba = 0xFFFFFFFF);
    CombatRenderSnapshot CaptureRenderSnapshot() const;

    // Automation / debug triggers
    void TriggerTestSwing(CutDirection dir, bool forceAirborne = false);
    void SetDebugStyleOverride(int styleOverride) { debugStyleOverride_ = styleOverride; }
    void SetDebugCyberArms(bool on) { debugCyberArms_ = on; }
    void SetDebugBlockHold(bool on) { debugBlockHold_ = on; }

private:
    void CacheTechniquesIfNeeded();
    void* PickAttackTechnique(CutDirection dir);
    void* PickBlockTechnique();
    void* PickDodgeTechnique();
    void StartSwing(void* playerChar, CutDirection dir, bool isHeavy = false, float heavyChargeFrac = 0.0f);
    void StartDodge(void* playerChar);
    void CancelPendingChargeAndBuffer();
    CutDirection DetermineSwingDirection() const;
    AimedLimbInfo RaycastAimedLimb(const std::vector<CharacterHitboxSet>& sets, float maxRange = 160.0f) const;

    BladeSweepDetector sweep_;

    // Cached Kenshi CombatTechniqueData* pointers
    bool techsCached_ = false;
    std::vector<void*> atkDown_;
    std::vector<void*> atkLeft_;
    std::vector<void*> atkRight_;
    std::vector<void*> atkThrust_;
    std::vector<void*> atkAll_;
    std::vector<void*> defBlocks_;
    std::vector<void*> defDodges_;
    size_t comboIdx_ = 0;

    // Swing & Weapon-Class Combo Chain state
    uint64_t swingCounter_ = 0;
    bool  swingInProgress_ = false;
    bool  swingActive_ = false;
    float swingElapsed_ = 0.0f;
    float swingCooldown_ = 0.0f;
    float swingRecoveryAfterAnim_ = 0.18f;
    float swingBufferTimer_ = 0.0f;
    int   meleeComboStep_ = 0;
    float meleeComboResetTimer_ = 0.0f;
    float activeMoveDamageMult_ = 1.0f;
    float activeMoveHit2DamageMult_ = 1.0f;
    int   lastSwingHitPhase_ = 0;
    std::string activeMoveName_;
    bool  activeMoveIsSkillSpecial_ = false;
    bool  bufferedDirOverride_ = false;
    bool  lmbHoldActive_ = false;
    float lmbHoldSec_ = 0.0f;
    float heavyChargeFrac_ = 0.0f;
    bool  bufferedHeavyAttack_ = false;
    float bufferedHeavyCharge_ = 0.0f;
    bool  activeAttackIsHeavy_ = false;
    float activeHeavyChargeFrac_ = 0.0f;
    bool  activeAttackIsAirborne_ = false;
    CutDirection bufferedSwingDir_ = CUT_RIGHT;
    CutDirection currentCutDir_ = CUT_RIGHT;

    // Block, Parry & Stumble state
    void* lastPlayerChar_ = nullptr;
    bool  blocking_ = false;
    bool  parryAttemptActive_ = false;
    bool  justParried_ = false;
    bool  wasStumbling_ = false;
    bool  wantWeaponDrawn_ = false;
    bool  explicitlySheathed_ = false;
    bool  allowNextSheathe_ = false;
    bool  allowNextDraw_ = false;
    bool  allowNextCrossbowFire_ = false;
    std::string preferredSlot_ = "back";
    float blockHoldTime_ = 0.0f;
    float parryWindowLimit_ = 0.28f;
    float parryCooldown_ = 0.0f;
    float blockReleaseCooldown_ = 0.0f;
    float stumbleFlashTimer_ = 0.0f;
    float dodgeCooldown_ = 0.0f;

    // Crossbow state
    bool  crossbowLoaded_ = false;
    bool  crossbowReloading_ = false;
    bool  prevCrossbowReloading_ = false;
    bool  crossbowHasAmmo_ = false;
    float crossbowReloadFrac_ = 0.0f;
    float crossbowFireCooldown_ = 0.0f;
    float crossbowMsgCooldown_ = 0.0f;
    float recoilBloomDeg_ = 0.0f;
    float currentCrossbowBloomRad_ = 0.0f;
    float currentAimSwayPitchRad_ = 0.0f;
    float currentAimSwayYawRad_ = 0.0f;
    uint32_t recoilRngState_ = 0x9E3779B9u;

    struct FiredBoltContext {
        bool valid = false;
        void* shooter = nullptr;
        void* expectedTarget = nullptr;
        Vec3 muzzlePos{};
        Vec3 aimWorldPos{};
        Vec3 shotDir{};
        WeaponModStats mods{};
        float ageSec = 0.0f;
    };
    static constexpr size_t kRecentBoltCapacity = 16;
    FiredBoltContext recentBolts_[kRecentBoltCapacity]{};
    size_t recentBoltHead_ = 0;

    // Pending harpoon impact state between BeginPhysicsHarpoonHit and EndPhysicsHarpoonHit
    struct PendingHarpoonImpact {
        bool active = false;
        bool isPlayerShot = false;
        void* victim = nullptr;
        void* struckPart = nullptr;
        PartTypeEnum partType = PART_TORSO;
        std::string victimName;
        std::string limbName;
        Vec3 impactWorldPos{};
        float preHitLimbHp = 0.0f;
    };
    PendingHarpoonImpact pendingHarpoonImpact_{};
    float pendingBluntDamageMult_ = 1.0f;

    // HUD Hit Marker state
    float hitMarkerTimer_ = 0.0f;
    bool  hitMarkerHeadshot_ = false;
    float hitMarkerDamage_ = 0.0f;
    std::string hitMarkerLimb_;

    // Non-flashing unified target limb card hysteresis state
    void* stickyTargetChar_ = nullptr;
    float stickyTargetGraceSec_ = 0.0f;
    int   stickyAimedLimbIdx_ = -1;
    TargetCardInfo lastTargetCard_{};

    // Action-Cam anti-auto-chase standing-order guard (saves & restores original HOLD/PASSIVE on squad switch / World Cam!)
    void* aiGuardedChar_ = nullptr;
    bool  savedHoldOrder_ = false;
    bool  savedPassiveOrder_ = false;
    bool  prevHoldingCrossbow_ = false;

    // Debug / preview overrides
    int   debugStyleOverride_ = -1; // -1 = live equipped weapon
    bool  debugCyberArms_ = false;
    bool  debugBlockHold_ = false;

    // Snapshot for D3D11 overlay thread
    mutable std::mutex snapMutex_;
    CombatRenderSnapshot latestSnap_;
    mutable std::mutex feedMutex_;
    std::deque<CombatFeedEntry> feed_;
};

ManualCombat& GetManualCombat();

} // namespace bfp
