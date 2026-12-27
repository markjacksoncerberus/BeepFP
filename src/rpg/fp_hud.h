#pragma once
#include "engine/kenshi_api.h"
#include "combat/manual_combat.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

struct ImDrawList;

namespace bfp {

enum HudLimbId : int {
    LIMB_HEAD      = 0,
    LIMB_CHEST     = 1,
    LIMB_STOMACH   = 2,
    LIMB_LEFT_ARM  = 3,
    LIMB_RIGHT_ARM = 4,
    LIMB_LEFT_LEG  = 5,
    LIMB_RIGHT_LEG = 6,
    LIMB_COUNT     = 7
};

enum class MovementStance : int {
    Walk = 0,
    Jog,
    Run,
    AutoRun,
    Sprint,
    Sneak,
    Airborne
};

struct HudLimbSnapshot {
    bool present   = false;
    bool robotic   = false;
    bool severed   = false;
    float flesh    = 100.0f;
    float stun     = 0.0f;
    float wear     = 0.0f;
    float maxHealth = 100.0f;
    const char* label = "Limb";
};

struct HudSquadMember {
    std::string name;
    float hpPercent   = 1.0f;   // 0.0 .. 1.0 overall anatomy health
    bool unconscious  = false;
    bool dead         = false;
    bool isControlled = false;
    int  slotNumber   = 1;      // 1-based hotkey slot [1]..[16]
};

struct HudSnapshot {
    bool valid = false;

    // Controlled character vitals
    std::string charName;
    float blood      = 50.0f;
    float maxBlood   = 50.0f;
    float hunger     = 300.0f;
    float maxHunger  = 300.0f;
    bool unconscious = false;
    bool dead        = false;
    bool crippled    = false;

    // 7-limb anatomy
    std::array<HudLimbSnapshot, LIMB_COUNT> limbs{};

    // Equipped weapon & live RPG skill tier
    WeaponStyle weaponStyle = WSTYLE_UNARMED;
    const char* weaponStyleName = "Unarmed Martial Arts";
    float weaponCutDamage   = 0.0f;
    float weaponBluntDamage = 0.0f;
    float weaponSkillLevel  = 0.0f;
    const char* skillUnlockTag = "Basic";
    bool  weaponDrawn       = false;

    // Movement stance
    MovementStance stance = MovementStance::Run;
    const char* stanceName = "RUN";
    float sprintFactor = 0.0f;
    bool  isMoving     = false;

    // RPG states (Cage, Bed, Kidnapped/Carried, Slave, Shackled, Turret, Jobs)
    CharRpgState rpgState{};
    HealAnimMode activeHealMode = HealAnimMode::None;

    // Player squad (up to 16 members)
    std::vector<HudSquadMember> squad;
};

class FPHud {
public:
    static constexpr int kMaxSquadMembers = 16;

    // Called on game main thread: safely samples Kenshi memory into an internal
    // mutex-protected snapshot for lock-minimal rendering on the D3D11 thread.
    void CaptureSnapshot();

    // Returns a thread-safe copy of the latest captured HUD snapshot.
    HudSnapshot GetSnapshot() const;

    // Called on D3D11 Present thread when First-Person mode is active.
    // Draws:
    //  - Top-center Skyrim/Elden Ring style compass strip
    //  - Chivalry 2 / Mount & Blade directional melee crosshair + interact prompt + target limb bar
    //  - Bottom-left 7-limb paperdoll, vitals, weapon badge & stance pill (when custom FP HUD is active)
    //  - Bottom-center compact dark-bronze squad bar (when custom FP HUD is active)
    void DrawOverlay(
        ImDrawList* dl,
        float sw,
        float sh,
        const CombatRenderSnapshot& combatSnap,
        const char* interactPrompt = nullptr,
        const char* secondaryHint = nullptr);

    // Optional runtime override to force-show/hide the bottom-left vitals & squad bar
    // (-1 = follow Config::hideAllVanillaHud / Config::useCustomFpHud, 0 = off, 1 = on)
    void SetCustomHudOverride(int mode) { customHudOverride_ = mode; }

    // Drop cached Character* pointer & clear published HUD snapshot on world unload / New Game
    void ResetOnWorldUnload();

    static const char* WeaponStyleToName(WeaponStyle style);
    static const char* StanceToName(MovementStance stance);

private:
    void DrawCompassStrip(ImDrawList* dl, float sw, float yawRad) const;
    void DrawDirectionalCrosshair(
        ImDrawList* dl,
        float sw,
        float sh,
        const CombatRenderSnapshot& combatSnap,
        const char* interactPrompt,
        const char* secondaryHint = nullptr) const;
    void DrawVitalsAndPaperdoll(
        ImDrawList* dl,
        float sw,
        float sh,
        const HudSnapshot& snap,
        const CombatRenderSnapshot& combatSnap) const;
    void DrawSquadBar(
        ImDrawList* dl,
        float sw,
        float sh,
        const HudSnapshot& snap) const;

    mutable std::mutex snapMutex_;
    HudSnapshot snapshot_{};

    // Main-thread tracking state for smooth speed/peak-blood inference
    void* lastCharPtr_ = nullptr;
    float peakBlood_ = 50.0f;
    Vec3  lastCharPos_{};
    bool  hasLastPos_ = false;
    uint64_t lastSampleTickMs_ = 0;
    MovementStance lastGroundStance_ = MovementStance::Run;

    int customHudOverride_ = -1;
    mutable std::atomic<int> pendingSquadSelectIdx_{-1};
};

FPHud& GetFPHud();

} // namespace bfp
