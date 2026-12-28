#pragma once
#include "core/math.h"
#include "combat/manual_combat.h"
#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

struct ImDrawList;

namespace bfp {

struct DevRangeMarker {
    Vec3 worldPos{};
    Vec3 headAnchorPos{};  // Dynamic Bip01 HeadNub + (0, 3.5, 0) anchor (fallback worldPos + (0, 21.5, 0))
    bool hasHeadAnchor = false;
    std::string label;     // e.g. "15m Hiver", "30m Human", "55m Shek", "85m Boss"
    std::string name;      // e.g. "Range Dummy 30m (Human)"
    float hpFrac = 1.0f;   // 0.0 .. 1.0 average limb health
    float distanceM = 0.0f;
    bool unconscious = false;
    bool fightingBack = false;
    std::string lastHitCallout; // 5.0s per-dummy hit readout, e.g. "HEAD -74hp (d3.1cm)"
    float lastHitAlpha = 0.0f;  // 0..1 opacity for smooth fade-out
    bool lastHitLimbMatch = false;
    bool lastHitHeadshot = false;
};

struct BallisticSessionStats {
    int   totalShots = 0;
    int   totalHits = 0;
    int   totalMisses = 0;
    int   limbMatches = 0;
    float meanErrCm = 0.0f;
    float lastErrCm = 0.0f;
    float lastErrMrad = 0.0f;
};

class DevRangeController {
public:
    // Exact verified coordinates of the BeepFP_DevRoom Sinkuun Plateau Firing Range
    // (must stay in sync with tools/build_dev_room.py).
    static inline const Vec3 kDevRoomOrigin{25920.0f, 1485.0f, -118872.0f};
    static constexpr float kAutoDetectEnterRadius = 350.0f;  // Auto-activates within 350u (35m) of firing line
    static constexpr float kAutoDetectExitRadius  = 1300.0f; // Stays active when walking downrange past 85m dummies
    static constexpr float kManualSearchRadius    = 250.0f;  // Radius for generic NPCs when toggled outside Dev Room
    static constexpr float kDevRoomSearchRadius   = 1150.0f; // Covers all lanes out to 85m+ (115m)
    static constexpr float kAnchorDriftThreshold  = 2.0f;    // Snap/nudge back if dummy drifts > 2.0u from post
    static constexpr float kImmortalAutoHealDelaySec = 1.5f; // Delay before auto-healing damaged immortal dummy
    static constexpr float kHitCalloutDurationSec    = 5.0f; // Per-dummy last-hit callout lifetime
    static constexpr size_t kMaxTelemetryShots       = 24;   // Ring buffer capacity for ballistic telemetry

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

    // Immortal / auto-reset target dummy mode (default true in Dev Room):
    // Prevents KO/bleedout/death and automatically heals limbs back to 100% 1.5s after taking damage.
    bool IsImmortalDummies() const { return immortalDummies_.load(std::memory_order_acquire); }
    void SetImmortalDummies(bool v);

    // Sparring toggle: when true, disables PASSIVE/HOLD so dummies draw weapons and fight back!
    bool IsDummiesFightBack() const { return dummiesFightBack_.load(std::memory_order_acquire); }
    void SetDummiesFightBack(bool on);
    void ToggleDummiesFightBack() { SetDummiesFightBack(!IsDummiesFightBack()); }

    // Ballistic POA-vs-POI telemetry & 3D tracer debug overlay
    void RecordShotFired(const Vec3& muzzlePos, const Vec3& aimWorldPos, const Vec3& eyePos,
                         const Vec3& aimDir, const Vec3& camRight, const Vec3& camUp,
                         void* aimedChar, int aimedLimbPart, const char* weaponName,
                         const char* opticName, bool isAds, float spreadDeg, float targetDistM);
    void RecordShotImpact(void* victimChar, int struckPart, const char* limbName,
                          const Vec3& impactWorldPos, float damageDealt);
    void DrawBallisticDebug3D(ImDrawList* dl, const float viewProj[16], float screenW, float screenH);
    bool IsBallisticDebugEnabled() const { return ballisticDebugEnabled_.load(std::memory_order_acquire); }
    void SetBallisticDebugEnabled(bool v);

    BallisticSessionStats GetBallisticStats() const;
    void ResetBallisticStats();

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
    // Renders sleek minimalist desert-bronze distance markers & last-hit callouts above range dummies.
    void DrawRangeMarkers(ImDrawList* dl, float sw, float sh, const CombatRenderSnapshot& snap) const;
#endif

    // Clears cached Character* anchor map, telemetry buffers & snapshots safely on reload / New Game / Import.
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
        std::string shortTag;      // Optional parenthetical tag, e.g. "Hiver", "Boss"
        float nominalRangeM = -1.0f; // >0 if parsed from "Range Dummy Xm"
        float snapCooldownSec = 0.0f;
        float autoHealTimerSec = 0.0f;
        float lastObservedHpSum = -1.0f;
        bool  damaged = false;
        bool  isTaggedDummy = false;
        uint64_t lastSeenFrame = 0;
    };

    enum class ShotStatus : uint8_t {
        InFlight = 0,
        Hit,
        Miss
    };

    struct BallisticShotRecord {
        uint64_t shotId = 0;
        ShotStatus status = ShotStatus::InFlight;
        float ageSec = 0.0f;
        float resolvedAgeSec = 0.0f;
        float timeoutSec = 1.5f;

        Vec3 muzzlePos{};
        Vec3 aimWorldPos{};
        Vec3 eyePos{};
        Vec3 aimDir{};
        Vec3 camRight{};
        Vec3 camUp{};
        void* aimedChar = nullptr;
        int aimedLimbPart = -1;
        std::string weaponName;
        std::string opticName;
        bool isAds = false;
        float spreadDeg = 0.0f;
        float targetDistM = 0.0f;

        void* victimChar = nullptr;
        int struckPart = -1;
        std::string limbName;
        Vec3 impactWorldPos{};
        Vec3 poaPlanePos{};
        float damageDealt = 0.0f;
        float horizErrCm = 0.0f;
        float vertErrCm = 0.0f;
        float radialErrCm = 0.0f;
        float angularErrMrad = 0.0f;
        bool limbMatch = false;
    };

    struct DummyHitCallout {
        std::string text;
        float remainingSec = 0.0f;
        bool limbMatch = false;
        bool headshot = false;
    };

    void UpdateActiveFlag();
    void ApplyDummyOrders(void* npc, bool passiveAndHold) const;
    bool HealCharacterInternal(void* ch, bool healHunger, const DummyAnchor* snapAnchor) const;
    void PreventDummyDeathOrKoInternal(void* ch) const;
    void TickBallisticTelemetry(float dt);
    void PublishMarkersSnapshot(const std::vector<DevRangeMarker>& markers);

    std::atomic<bool> enabled_{false};
    std::atomic<bool> hasManualOverride_{false};
    std::atomic<bool> inDevRoom_{false};
    std::atomic<bool> freezeDummies_{true};
    std::atomic<bool> immortalDummies_{true};
    std::atomic<bool> dummiesFightBack_{false};
    std::atomic<bool> ballisticDebugEnabled_{false};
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

    // Ballistic telemetry ring buffer, per-dummy callouts & rolling stats (thread-safe via telemetryMutex_)
    mutable std::mutex telemetryMutex_;
    std::deque<BallisticShotRecord> shots_;
    std::unordered_map<void*, DummyHitCallout> dummyHitCallouts_;
    std::vector<void*> recentlyStruckChars_;
    BallisticSessionStats ballisticStats_{};
    double errSumCm_ = 0.0;
    uint64_t nextShotId_ = 1;
};

DevRangeController& GetDevRange();

} // namespace bfp
