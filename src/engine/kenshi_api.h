#pragma once
#include "core/math.h"
#include "engine/offsets.h"
#include "viewmodel/crossbow_profiles.h"
#include <vector>
#include <string>
#include <cstdint>
#include <mutex>
#include <atomic>

namespace bfp {

struct HealthPartInfo {
    void* partPtr = nullptr;       // MedicalSystem::HealthPartStatus*
    void* gameDataPtr = nullptr;   // GameData*
    PartTypeEnum partType = PART_TORSO;
    LeftRightEnum side = SIDE_LEFT;
    float flesh = 100.0f;
    float stun = 0.0f;
    float maxHealth = 100.0f;
    const char* label = "Part";
};

enum class HealAnimMode : uint8_t {
    None = 0,
    MedicSelf,
    MedicOther,
    RepairSelf,
    RepairOther
};

enum WeaponStyle : int {
    WSTYLE_UNARMED  = 0,
    WSTYLE_KATANA   = 1,
    WSTYLE_SABRE    = 2,
    WSTYLE_BLUNT    = 3,
    WSTYLE_HEAVY    = 4,
    WSTYLE_HACKER   = 5,
    WSTYLE_POLEARM  = 6,
    WSTYLE_CROSSBOW = 7
};

enum SkillStatId : int {
    SKILL_STRENGTH = 0,
    SKILL_DEXTERITY,
    SKILL_PERCEPTION,
    SKILL_TOUGHNESS,
    SKILL_ATHLETICS,
    SKILL_MEDIC,
    SKILL_STEALTH,
    SKILL_THIEVING,
    SKILL_LOCKPICKING,
    SKILL_ASSASSINATION,
    SKILL_SCIENCE,
    SKILL_WEAPON_SMITH,
    SKILL_ARMOUR_SMITH,
    SKILL_ROBOTICS,
    SKILL_DODGE,
    SKILL_KATANAS,
    SKILL_SABRES,
    SKILL_HACKERS,
    SKILL_BLUNT,
    SKILL_HEAVY,
    SKILL_MARTIAL_ARTS,
    SKILL_CROSSBOWS,
    SKILL_POLEARMS,
    SKILL_MELEE_ATTACK,
    SKILL_MELEE_DEFENCE,
    SKILL_PRECISION_SHOOTING,
    SKILL_STAT_COUNT
};

struct WeaponInfo {
    void* weaponPtr = nullptr;
    void* gunPtr = nullptr;
    WeaponStyle style = WSTYLE_UNARMED;
    CrossbowModelId crossbowModel = XBOW_JUNKBOW;
    std::string weaponName;
    int   rawCategory = 5; // SKILL_UNARMED
    float cutDamage = 0.0f;
    float bluntDamage = 0.0f;
    float estimatedLength = 12.0f; // Kenshi units (~1.2m default katana/sword)
    float skillLevel = 0.0f;       // Live CharStats weapon/Martial Arts skill level (0..100+ with gear bonus)
    int   ammoLoaded = 0;
    bool  isCrossbow = false;
    bool  isDrawn = false;
    bool  leftArmRobotic = false;
    bool  rightArmRobotic = false;
    bool  isHiver = false;
};

struct CharRpgState {
    bool inBed          = false; // inSomething == 1
    bool inCage         = false; // inSomething == 2
    bool isBeingCarried = false; // _isBeingCarried (kidnapped/over shoulder)
    bool isCarrying     = false; // isCarryingSomething
    bool carryingLeft   = false; // isCarryingLeftSide
    bool isChained      = false; // shackled
    bool isUsingTurret  = false; // isUsingTurret.IsValid()
    bool isGettingEaten = false; // eaten alive by Fogmen/Cannibals/Beak Things
    int  slaveState     = 0;     // 0=NOT_SLAVE, 1=IS_SLAVE, 2=ESCAPING_SLAVE, 3=EX_SLAVE
    bool jobsEnabled    = false; // StandingOrder 15 (JOBS)
    bool holdEnabled    = false; // StandingOrder 12 (HOLD)
    bool passiveEnabled = false; // StandingOrder 13 (PASSIVE)
    int  permajobCount  = 0;
    Hand inWhat{};
    Hand carryingObj{};

    bool IsRestrained() const { return inBed || inCage || isBeingCarried || isGettingEaten; }
    bool IsMovementBlockedByState() const { return IsRestrained() || isUsingTurret; }
};

class KenshiAPI {
public:
    EngineRVAs rva;
    void* gameWorld = nullptr;

    bool Init();

    // Global engine singletons
    void* GetCameraClass() const;
    void* GetOgreCamera() const;
    void* GetPlayerInterface() const;
    void* GetForgottenGUI() const;
    bool  IsGamePaused() const;
    float GetFrameSpeedMult() const;
    bool  IsAnyNativeUiModalOpen() const;

    // Controlled character & squad switching
    void* GetControlledCharacter() const;
    bool  IsPlayerCharacter(void* ch) const;
    bool  SelectPlayerCharacterIndex(int index) const;
    bool  CyclePlayerCharacter(int delta) const;
    void  FollowCharacter(void* ch) const;

    // World spatial query (1.0.68 GameWorld::getObjectsWithinSphere @ 0x7861A0)
    // itemType: 0=BUILDING, 1=CHARACTER, 4=ITEM
    std::vector<void*> GetObjectsWithinSphere(const Vec3& center, float radius, int itemType, void* skip = nullptr) const;
    void* ResolveHandleObject(const Hand& h) const;

    // RPG state, Jobs, Standing Orders & Inventory Sharing
    CharRpgState GetCharRpgState(void* ch) const;
    bool GetStandingOrder(void* ch, int order) const;
    void SetStandingOrder(void* ch, int order, bool on) const;
    bool AddJob(void* ch, int taskType, void* targetObj, bool shift, bool addDontClear, const Vec3& pos) const;
    int  GetPermajobCount(void* ch) const;
    bool OpenShareInventory(void* charA, void* charB) const;
    bool ShowContextMenu(void* rootObj) const;

    // Wwise 3D audio listener + RTPC + indoor/outdoor reverb update (CameraClass::updateAudio @ 0x6B0140)
    void UpdateCameraAudio(void* camClass) const;

    // Active character registry (populated safely every frame via MedicalSystem::medicalUpdate hook)
    void  RegisterActiveCharacter(void* ch);
    void  PruneActiveCharacters();
    void  ClearActiveCharacters();
    std::vector<void*> GetNearbyCharacters(const Vec3& center, float maxDist, void* excludeChar = nullptr) const;

    // Character inspection
    const char* GetCharacterName(void* ch) const;
    void* GetCharacterFaction(void* ch) const;
    bool  AreSameFaction(void* a, void* b) const;
    bool  IsCharacterHuman(void* ch) const;
    bool  IsCharacterDead(void* ch) const;
    Vec3  GetCharacterPosition(void* ch) const;
    bool  GetBoneWorldPosition(void* ch, const char* boneName, Vec3& outPos) const;
    void* GetAnimationClass(void* ch) const;
    void* GetMovementClass(void* ch) const;
    void* GetCombatClass(void* ch) const;
    void* GetMedicalSystem(void* ch) const;
    bool  IsCharacterUnconsciousOrDead(void* ch) const;
    bool  IsCharacterRagdolled(void* ch) const;
    bool  IsCharacterStumbling(void* ch) const;
    void  ClearCombatMovementLock(void* ch) const;
    WeaponInfo GetWeaponInfo(void* ch) const;
    float GetRangedSkillMult(void* ch) const;
    float GetWeaponSkillLevel(void* ch, WeaponStyle style) const;
    bool  IsWeaponInHands(void* ch) const;
    bool  HasWeaponInSlot(void* ch, const char* slotName) const;
    const char* GetDrawnWeaponSlot(void* ch) const;
    bool  DrawWeapon(void* ch) const;
    bool  DrawWeaponFromSlot(void* ch, const char* preferredSlot, const char** outSlotUsed = nullptr, const char** outName = nullptr) const;
    void  SheatheWeapon(void* ch) const;

    // Manual Crossbow Reload & Bolt Firing (native RangedCombatClass @ 0x437CE0 + GunClass::fire @ 0x43A730)
    bool  HasCrossbowAmmo(void* ch, void* gunPtr) const;
    void  UpdateCrossbowTransform(void* ch, void* gunPtr) const;
    bool  TickCrossbowReload(void* ch, void* gunPtr, bool& outReloading, float& outReloadFrac, bool& outHasAmmo,
                             float reloadSpeedMult = 1.0f, float dt = 0.0f) const;
    bool  FireCrossbowAt(void* ch, void* gunPtr, void* targetChar, const Vec3& muzzleWorldPos, const Vec3& aimWorldPos,
                         bool isAds, float spreadMult = 1.0f,
                         float overrideInaccDeg = -1.0f, float projSpeedMult = 1.0f, float rangeMult = 1.0f) const;
    bool  FireCrossbowAt(void* ch, const Vec3& muzzleWorldPos, const Vec3& aimWorldPos,
                         void* targetChar, bool isAds, float spreadMult = 1.0f,
                         float overrideInaccDeg = -1.0f, float projSpeedMult = 1.0f, float rangeMult = 1.0f) const;

    // MedicalSystem & Limb Targeting
    std::vector<HealthPartInfo> GetHealthParts(void* ch) const;
    void* FindHealthPart(void* ch, PartTypeEnum type, LeftRightEnum side, bool preferUpperTorso = true) const;

    // Apply targeted damage to a SPECIFIC HealthPartStatus* through Kenshi's native pipeline
    // (preserves armor mitigation, bleeding, blood VFX, stagger, XP, and directional dismemberment!)
    bool ApplyTargetedLimbDamage(
        void* victimChar,
        void* targetHealthPart,
        void* attackerChar,
        const KenshiDamages& dmg,
        CutDirection cutDir,
        const Vec3& swingForce,
        bool triggerStumble = true);

    // Movement, Jumping & Facing
    void SetDirectMovement(void* ch, const Vec3& worldDir, float speedLimit) const;
    void SetMovementMode(void* ch, int mode) const;
    void ManualMove(void* ch, const Vec3& worldDelta) const;
    void SetAnimPosAndDir(void* ch, const Vec3& worldPos, const Vec3& faceDir) const;
    void TeleportCharacter(void* ch, const Vec3& worldPos, const Quat& faceRot) const;
    bool RaycastWorld(const Vec3& origin, const Vec3& dir, Vec3& outHit, uint32_t mask = 0x88204u) const;
    void FaceDirection(void* ch, const Vec3& worldDir) const;
    void AwardRunningXP(void* ch, float dt, float speed) const;

    // Animation & Combat Techniques
    std::vector<void*> GetAllAttackTechniques() const;
    std::vector<void*> GetAllDefenseTechniques() const;
    bool PlayCombatTechnique(void* ch, void* techData, float speed = 1.0f) const;
    void TriggerStumble(void* victimChar, CutDirection dir, const KenshiDamages& dmg, void* bodyPartGameData, void* attackerChar) const;

    // Native Kenshi Wwise Combat & Foley SoundFX (Character::setSoundSwitch @ 0x5C9980, Character::playSound @ 0x5C9A70)
    void SetSoundSwitch(void* ch, const char* switchGroup, const char* switchState) const;
    bool PlayCharacterSound(void* ch, const char* eventName, uint32_t maxDistSq = 1000000u) const;
    void PlayWeaponSwingSound(void* ch, const WeaponInfo& wi, bool isKick = false) const;
    void PlayCombatImpactSound(void* victim, void* attacker, const WeaponInfo& wi,
                               bool heavyHit, bool isBlock, bool isParry, bool isClash) const;
    void PlayWeaponDrawSheatheSound(void* ch, const WeaponInfo& wi, bool drawing) const;

    // Live RPG Quest & World-State Mutation Primitives (100% verified 1.0.68!)
    int         GetPlayerMoney() const;
    bool        AddPlayerMoney(int delta) const;
    float       GetCharacterSkill(void* ch, SkillStatId stat) const;
    bool        AddCharacterSkill(void* ch, SkillStatId stat, float delta) const;
    static const char* GetSkillStatName(SkillStatId stat);
    int         CountSquadItemsByName(const char* nameSubstr) const;
    bool        ConsumeSquadItemsByName(const char* nameSubstr, int count) const;
    bool        RecruitCharacterToSquad(void* npc) const;
    bool        TransferNearestBuildingToPlayer(const Vec3& center, float radius, std::string& outBuildingName) const;
    std::string GetCharacterTownName(void* ch) const;
    bool        FreeNpcFromSlavery(void* npc) const;
    void        SetNpcDuelMode(void* npc, bool fighting) const;
    bool        UpgradeEquippedWeaponStats(void* ch, float cutBonus, float bluntBonus, std::string& outWeapName) const;
    void        HealCharacterFull(void* ch) const;
    void        PlayQuestChime(bool major) const;

    // Custom hit state (used by our MedicalSystem::applyDamage hook to enforce target limb, 3D sever force & weapon mods)
    struct CustomHitContext {
        bool     active = false;
        uint32_t armedTid = 0;
        void*    forcedMedical = nullptr;
        void*    forcedPart = nullptr;
        Vec3     forcedForce{};
        float    damageMult = 1.0f;
        float    bleedMult = 1.0f;
        float    apBonus = 0.0f;
    };
    CustomHitContext& GetCustomHitContext() { return customHitCtx_; }
    void ResetCustomHitContext() { customHitCtx_ = {}; }

    // Thread-safe world reload / New Game / Import lifecycle guard
    void     SetWorldTransitioning(bool transitioning) { worldTransitioning_.store(transitioning, std::memory_order_release); }
    bool     IsWorldTransitioning() const;
    uint64_t BumpWorldGeneration() { return worldGen_.fetch_add(1, std::memory_order_acq_rel) + 1; }
    uint64_t GetWorldGeneration() const { return worldGen_.load(std::memory_order_acquire); }
    bool     IsInCharacterEditor() const;
    void     SanitizeNativeStateBeforeWorldReset() const;

    // Live First Aid / Robotics Repair detection (driven by CharStats::xpFirstAid hook!)
    void         NotifyPlayerFirstAid(void* healer, void* patient, int medicStat);
    void         TickPlayerHealState(float dt);
    void         ResetPlayerHealState();
    HealAnimMode GetPlayerHealMode() const { return playerHealMode_.load(std::memory_order_acquire); }

private:
    struct ActiveCharEntry {
        void* ch;
        uint64_t lastSeenFrame;
    };
    mutable std::mutex activeCharsMutex_;
    mutable std::vector<ActiveCharEntry> activeChars_;
    uint64_t frameCounter_ = 0;
    CustomHitContext customHitCtx_;
    std::atomic<bool> worldTransitioning_{false};
    std::atomic<uint64_t> worldGen_{0};
    std::atomic<HealAnimMode> playerHealMode_{HealAnimMode::None};
    float playerHealHoldTimer_ = 0.0f;
    void* playerHealChar_ = nullptr;
};

KenshiAPI& GetKenshi();

// Safe pointer validation helper
inline bool IsValidPtr(const void* p) {
    uintptr_t v = reinterpret_cast<uintptr_t>(p);
    return v >= 0x10000ULL && v < 0x00007FFFFFFFFFFFULL;
}

template <typename T>
inline T ReadField(const void* base, uintptr_t offset, T fallback = T{}) {
    if (!IsValidPtr(base)) return fallback;
    return *reinterpret_cast<const T*>(reinterpret_cast<const uint8_t*>(base) + offset);
}

template <typename T>
inline void WriteField(void* base, uintptr_t offset, T val) {
    if (!IsValidPtr(base)) return;
    *reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(base) + offset) = val;
}

// Clear a Kenshi Hand field WITHOUT zeroing its +0x00 vftable pointer!
// Only resets itemType (+0x08 = NULL_ITEM) and container/index/serial (+0x0C..+0x18).
inline void ClearHandPreserveVtable(void* obj, uintptr_t handOff) {
    if (!IsValidPtr(obj)) return;
    WriteField<uint32_t>(obj, handOff + 0x08, 11u /* NULL_ITEM */);
    WriteField<uint32_t>(obj, handOff + 0x0C, 0u);
    WriteField<uint32_t>(obj, handOff + 0x10, 0u);
    WriteField<uint32_t>(obj, handOff + 0x14, 0u);
    WriteField<uint32_t>(obj, handOff + 0x18, 0u);
}

} // namespace bfp
