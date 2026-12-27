#pragma once
#include "core/math.h"
#include "combat/manual_combat.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

struct ImDrawList;

namespace bfp {

struct DevRangeMarker {
    Vec3 worldPos{};
    std::string label;     // e.g. "8m", "18m", "35m", "60m"
    std::string name;      // e.g. "Range Dummy 35m"
    float hpFrac = 1.0f;   // 0.0 .. 1.0 average limb health
    float distanceM = 0.0f;
    bool unconscious = false;
    bool fightingBack = false;
};

class DevRangeController {
public:
    // Exact verified coordinates of the BeepFP_DevRoom Sinkuun Plateau Firing Range
    // (must stay in sync with tools/build_dev_room.py).
    static inline const Vec3 kDevRoomOrigin{25920.0f, 1485.0f, -118872.0f};
    static constexpr float kAutoDetectEnterRadius = 350.0f; // Auto-activates within 350u (35m) of firing line
    static constexpr float kAutoDetectExitRadius  = 900.0f; // Stays active when walking downrange past 60m dummy
    static constexpr float kManualSearchRadius    = 250.0f; // Radius for generic NPCs when toggled outside Dev Room
    static constexpr float kDevRoomSearchRadius   = 750.0f; // Covers all 4 lanes (8m, 18m, 35m, 60m = 80u..600u)
    static constexpr float kAnchorDriftThreshold  = 2.0f;   // Snap/nudge back if dummy drifts > 2.0u from post

    // Called once per game frame on the main thread.
    void Update(float dt);

    // Master enable / auto-detect state
    // - Auto-enables when the player is inside BeepFP_DevRoom (within 350u of kDevRoomOrigin).
    // - Calling SetEnabled(on) acts as a manual override (can force ON anywhere or force OFF in Dev Room).
    bool IsEnabled() const { return enabled_.load(std::memory_order_acquire); }
    void SetEnabled(bool on);
    void ClearManualOverride() { hasManualOverride_.store(false, std::memory_order_release); }

    bool IsInDevRoom() const { return inDevRoom_.load(std::memory_order_acquire); }
    bool IsActive() const { return activeAtomic_.load(std::memory_order_acquire); }

    // Freeze / passive target dummy controls
    bool IsFreezeDummies() const { return freezeDummies_.load(std::memory_order_acquire); }
    void SetFreezeDummies(bool on);

    // Sparring toggle: when true, disables PASSIVE/HOLD so dummies draw weapons and fight back!
    bool IsDummiesFightBack() const { return dummiesFightBack_.load(std::memory_order_acquire); }
    void SetDummiesFightBack(bool on);
    void ToggleDummiesFightBack() { SetDummiesFightBack(!IsDummiesFightBack()); }

    // Full heal + wake-up + reset to firing-lane anchors (bound to [F6] and F10 menu button).
    // Returns the number of dummies healed.
    int  HealAllDummies();
    // Full heal controlled player (all 7 limbs, blood, hunger, clears unconscious/crippled).
    bool HealPlayer();
    // Thread-safe deferred triggers for D3D11 Present thread (drained on MainLoop!)
    void QueueHealAllDummies() { pendingHealDummies_.store(true, std::memory_order_release); }
    void QueueHealPlayer()     { pendingHealPlayer_.store(true, std::memory_order_release); }

    // Thread-safe query for F10 menu diagnostics
    int  GetTrackedDummyCount() const { return trackedDummyCount_.load(std::memory_order_acquire); }
    std::vector<DevRangeMarker> GetMarkersSnapshot() const;

#ifndef BEEPFP_HEADLESS_TEST
    // Called on the D3D11 Present thread when First-Person / overlay is drawing.
    // Renders sleek minimalist desert-bronze distance markers ("8m", "18m", "35m", "60m") above range dummies.
    void DrawRangeMarkers(ImDrawList* dl, float sw, float sh, const CombatRenderSnapshot& snap) const;
#endif

    // Clears cached Character* anchor map & snapshots safely on reload / New Game / Import.
    void ResetOnWorldUnload();

    // Pure helpers (also usable in unit tests)
    static bool  IsPointNearDevRoom(const Vec3& pos, float radius = kAutoDetectEnterRadius);
    static bool  IsTaggedRangeDummyName(const char* name);
    static float ParseNominalRangeMeters(const char* name);

private:
    struct DummyAnchor {
        Vec3 pos{};
        Quat facing{0.0f, 0.0f, 1.0f, 0.0f};
        std::string name;
        float nominalRangeM = -1.0f; // >0 if parsed from "Range Dummy Xm"
        float snapCooldownSec = 0.0f;
        bool  isTaggedDummy = false;
        uint64_t lastSeenFrame = 0;
    };

    void UpdateActiveFlag();
    void ApplyDummyOrders(void* npc, bool passiveAndHold) const;
    bool HealCharacterInternal(void* ch, bool healHunger, const DummyAnchor* snapAnchor) const;
    void PublishMarkersSnapshot(const std::vector<DevRangeMarker>& markers);

    std::atomic<bool> enabled_{false};
    std::atomic<bool> hasManualOverride_{false};
    std::atomic<bool> inDevRoom_{false};
    std::atomic<bool> freezeDummies_{true};
    std::atomic<bool> dummiesFightBack_{false};
    bool prevFightBack_     = false;
    bool prevFreezeDummies_ = true;
    bool wasActive_         = false;

    uint64_t frameCounter_  = 0;
    float orderRefreshTimer_ = 0.0f;
    float healHotkeyCooldown_ = 0.0f;

    std::unordered_map<void*, DummyAnchor> anchors_;

    mutable std::mutex markersMutex_;
    std::vector<DevRangeMarker> markersSnapshot_;
    std::atomic<bool> activeAtomic_{false};
    std::atomic<int>  trackedDummyCount_{0};
    std::atomic<bool> pendingHealDummies_{false};
    std::atomic<bool> pendingHealPlayer_{false};
};

DevRangeController& GetDevRange();

} // namespace bfp
