#pragma once

#include "engine/kenshi_api.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

struct ImDrawList;

namespace bfp {

struct CombatRenderSnapshot;

// ============================================================================
// Weapon & Optics Modding System
// - Extensible data-driven mod registry for Ranged Crossbows (4 slots) &
//   Melee Weapons (3 slots), featuring 5 distinct optical Sights & Scopes.
// - Per-weapon persistent loadouts (BeepFP_weapon_mods.ini), thread-safe.
// - D3D11 ImDrawList optical scope renderer + Obsidian/Bronze Workbench UI.
// - Pure-C++ headless testable when compiled with -DBEEPFP_HEADLESS_TEST.
// ============================================================================

enum WeaponModSlot : int {
    // Ranged Crossbow Mod Slots (4)
    RSLOT_OPTIC    = 0, // Optic / Sight
    RSLOT_LIMBS    = 1, // Bow Limbs / Prod
    RSLOT_STOCK    = 2, // Stock / Frame
    RSLOT_TRIGGER  = 3, // Trigger & Rail
    RSLOT_COUNT    = 4,

    // Melee Weapon Mod Slots (3)
    MSLOT_EDGE     = 4, // Blade Edge / Striking Head
    MSLOT_GUARD    = 5, // Guard / Grip
    MSLOT_BALANCE  = 6, // Pommel / Haft
    MSLOT_FIRST    = 4,
    MSLOT_COUNT    = 3,

    MOD_SLOT_TOTAL = 7
};

enum OpticType : int {
    OPTIC_IRON         = 0, // Standard Iron Sights (1.0x, unobstructed 3D rail)
    OPTIC_REFLEX       = 1, // Wasteland Reflex Sight (open bronze-steel frame + glowing dot/ring)
    OPTIC_RECON_25X    = 2, // 2.5x Recon Scope (optical tube + mil-dot ballistic reticle)
    OPTIC_MARKSMAN_45X = 3, // 4.5x Skeleton Marksman Scope (stadia rangefinder + live lock readout)
    OPTIC_THERMAL_RF   = 4, // Skeleton Thermal Rangefinder (cyber-optic + thermal limb highlight)
    OPTIC_COUNT        = 5
};

struct WeaponModDef {
    std::string id;
    std::string name;
    std::string shortSummary;
    std::string description;
    WeaponModSlot slot = RSLOT_OPTIC;
    bool isRanged = true;
    OpticType opticType = OPTIC_IRON;
    bool setsThermalHighlight = false;

    // Multiplicative stat modifiers (1.0 = neutral)
    float cutDamageMult   = 1.0f;
    float bluntDamageMult = 1.0f;
    float bleedMult       = 1.0f;
    float severForceMult  = 1.0f;
    float swingSpeedMult  = 1.0f;
    float weaponReachMult = 1.0f;
    float parryWindowMult = 1.0f;
    float reloadSpeedMult = 1.0f;
    float adsFovMult      = 1.0f;
    float adsSpeedMult    = 1.0f;
    float swayMult            = 1.0f;
    float spreadMult          = 1.0f;
    float recoilMult          = 1.0f;
    float projectileSpeedMult = 1.0f;
    float rangeMult           = 1.0f;
    float targetOpticZoom     = 1.0f;

    // Additive stat bonuses (0.0 = neutral)
    float armourPenBonus  = 0.0f;
};

struct WeaponModLoadout {
    // Ranged slots
    std::string opticId   = "optic_iron";
    std::string limbsId   = "limbs_standard";
    std::string stockId   = "stock_standard";
    std::string triggerId = "trigger_standard";

    // Melee slots
    std::string edgeId    = "edge_standard";
    std::string guardId   = "guard_standard";
    std::string balanceId = "balance_standard";

    const std::string& GetSlotModId(WeaponModSlot slot) const;
    void SetSlotModId(WeaponModSlot slot, const std::string& modId);
    void ResetToStock(bool isCrossbow);
    void ResetAllToStock();
    bool IsStockForClass(bool isCrossbow) const;
    bool IsAllStock() const;
};

struct WeaponModStats {
    OpticType optic = OPTIC_IRON;
    const char* opticName = "Standard Iron Sights";
    bool thermalHighlight = false;

    float cutDamageMult   = 1.0f;
    float bluntDamageMult = 1.0f;
    float bleedMult       = 1.0f;
    float severForceMult  = 1.0f;
    float armourPenBonus  = 0.0f;

    float swingSpeedMult  = 1.0f;
    float weaponReachMult = 1.0f;
    float parryWindowMult = 1.0f;

    float reloadSpeedMult     = 1.0f;
    float adsFovMult          = 1.0f;
    float adsSpeedMult        = 1.0f;
    float swayMult            = 1.0f;
    float spreadMult          = 1.0f;
    float recoilMult          = 1.0f;
    float projectileSpeedMult = 1.0f;
    float rangeMult           = 1.0f;
    float targetOpticZoom     = 1.0f;

    // Effective optical magnification (uses true focal-length targetOpticZoom when > 1.01x!)
    float EffectiveZoom() const {
        return (targetOpticZoom > 1.01f) ? targetOpticZoom : (1.0f / std::max(0.15f, adsFovMult));
    }

    bool IsStock() const;
};

class WeaponModSystem {
public:
    WeaponModSystem();

    // ------------------------------------------------------------------------
    // Extensible Data-Driven Mod Registry
    // ------------------------------------------------------------------------
    void RegisterMod(const WeaponModDef& def);
    std::vector<WeaponModDef> GetModsForSlot(WeaponModSlot slot) const;
    const WeaponModDef* FindModById(const std::string& id) const;
    const WeaponModDef* GetDefaultModForSlot(WeaponModSlot slot) const;

    static const char* GetSlotName(WeaponModSlot slot);
    static const char* GetSlotIniKey(WeaponModSlot slot);
    static const char* GetOpticName(OpticType optic);
    static bool IsRangedSlot(WeaponModSlot slot);
    static std::string SanitizeWeaponKey(const std::string& rawKey, bool isCrossbowFallback = false);
    static std::string NormalizeWeaponLookupKey(const std::string& rawKey);

    // ------------------------------------------------------------------------
    // Per-Weapon Loadouts & Stat Computation (thread-safe)
    // ------------------------------------------------------------------------
    WeaponModLoadout GetLoadout(const std::string& weaponKey) const;
    bool SetSlotMod(const std::string& weaponKey, WeaponModSlot slot, const std::string& modId);
    void ResetWeaponToStock(const std::string& weaponKey, bool isCrossbow);
    void ResetAllLoadouts();

    WeaponModStats ComputeStats(const std::string& weaponKey, bool isCrossbow) const;

    // Cycles through all 5 ranged optics (Iron -> Reflex -> 2.5x -> 4.5x -> Thermal)
    // and returns the display name of the newly equipped optic.
    std::string CycleRangedOptic(const std::string& weaponKey);

    // Cycles any mod slot forward/backward and returns the newly equipped mod display name.
    std::string CycleSlotMod(const std::string& weaponKey, WeaponModSlot slot, int delta = 1);

    std::vector<std::string> GetSavedWeaponKeys() const;

    // ------------------------------------------------------------------------
    // Active Equipped Weapon Bridge (main thread -> overlay / combat / camera)
    // ------------------------------------------------------------------------
    void SetActiveWeapon(const std::string& weaponKey, bool isCrossbow, WeaponStyle style = WSTYLE_UNARMED);
    std::string GetActiveWeaponKey() const;
    bool IsActiveWeaponCrossbow() const;
    WeaponStyle GetActiveWeaponStyle() const;
    WeaponModStats GetActiveWeaponStats() const;

    // ------------------------------------------------------------------------
    // INI Persistence (BeepFP_weapon_mods.ini)
    // ------------------------------------------------------------------------
    bool LoadFromFile(const char* path = "BeepFP_weapon_mods.ini");
    bool SaveToFile(const char* path = nullptr) const;
    void SetDefaultIniPath(const std::string& path);
    std::string GetDefaultIniPath() const;
    void SetAutoSave(bool enabled);
    bool IsAutoSaveEnabled() const;

    // ------------------------------------------------------------------------
    // In-Game Workbench Overlay State
    // ------------------------------------------------------------------------
    void ToggleWorkbench();
    void SetWorkbenchOpen(bool open);
    bool IsWorkbenchOpen() const;

    // ------------------------------------------------------------------------
    // Live Optical Scope & Workbench Renderers (D3D11 ImGui Thread)
    // Safe no-ops when compiled with -DBEEPFP_HEADLESS_TEST.
    // ------------------------------------------------------------------------
    void DrawScopeOverlay(
        ImDrawList* dl,
        float sw,
        float sh,
        const CombatRenderSnapshot& snap,
        const WeaponModStats& stats,
        float swayOffsetX = 0.0f,
        float swayOffsetY = 0.0f,
        float bloomRad = 0.0f,
        float camFovDeg = 0.0f) const;

    void DrawScopeOverlay(
        ImDrawList* dl,
        float sw,
        float sh,
        const CombatRenderSnapshot& snap,
        float swayOffsetX = 0.0f,
        float swayOffsetY = 0.0f,
        float bloomRad = 0.0f,
        float camFovDeg = 0.0f) const;

    void DrawScopeOverlay(
        ImDrawList* dl,
        float sw,
        float sh,
        float adsBlend,
        const WeaponModStats& stats,
        float rangeM,
        bool limbLocked,
        const char* aimedLimbName,
        bool isLoaded,
        float reloadFrac,
        float swayOffsetX = 0.0f,
        float swayOffsetY = 0.0f,
        float bloomRad = 0.0f,
        float camFovDeg = 60.0f) const;

    void DrawWorkbenchOverlay(
        const CombatRenderSnapshot& snap,
        const WeaponInfo* liveWeapon = nullptr,
        const char* liveWeaponName = nullptr);

private:
    void RegisterBuiltInMods();
    const WeaponModDef* FindModByIdUnlocked(const std::string& id) const;
    const WeaponModDef* GetDefaultModForSlotUnlocked(WeaponModSlot slot) const;
    std::string ResolveLoadoutKeyUnlocked(const std::string& sanitizedKey) const;
    WeaponModStats ComputeStatsUnlocked(const std::string& weaponKey, bool isCrossbow) const;
    void SaveIfAutoSaveUnlocked(const std::string& pathCopy,
                                const std::unordered_map<std::string, WeaponModLoadout>& loadoutsCopy) const;
    bool WriteLoadoutsToIni(const std::string& path,
                            const std::unordered_map<std::string, WeaponModLoadout>& loadoutsSnapshot) const;

    mutable std::mutex mutex_;
    mutable std::mutex fileMutex_;
    std::vector<WeaponModDef> registry_;
    std::unordered_map<std::string, size_t> idToIndex_;
    std::unordered_map<std::string, WeaponModLoadout> loadouts_;

    std::string activeWeaponKey_ = "Default Crossbow";
    bool activeIsCrossbow_ = false;
    WeaponStyle activeWeaponStyle_ = WSTYLE_UNARMED;

    std::string defaultIniPath_ = "BeepFP_weapon_mods.ini";
    bool iniPathLoaded_ = false;
    bool autoSave_ = false;

    std::atomic<bool> workbenchOpen_{false};

#ifndef BEEPFP_HEADLESS_TEST
    // Workbench UI state (only touched on D3D11 ImGui thread)
    std::string wbSelectedWeapon_;
    bool wbSelectedIsCrossbow_ = true;
    bool wbFollowEquipped_ = true;
    float wbSaveFeedbackTimer_ = 0.0f;
#endif
};

WeaponModSystem& GetWeaponMods();

} // namespace bfp
