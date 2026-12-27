#pragma once
#include "core/math.h"
#include "combat/limb_hitboxes.h"
#include <vector>
#include <deque>
#include <string>
#include <cstdint>

namespace bfp {

struct BladeTrailSample {
    Vec3 hilt;
    Vec3 tip;
    bool activeSwing = false;
    float ageSec = 0.0f;
};

struct LimbHitEvent {
    void* victimChar = nullptr;
    std::string victimName;
    void* healthPartPtr = nullptr;
    const char* limbName = "";
    PartTypeEnum partType = PART_TORSO;
    bool blockedByWeapon = false;
    Vec3 hitPoint{};
    Vec3 swingVelocity{};
    float bladeTipFactor = 1.0f; // 0 = hilt, 1 = tip (sweet-spot multiplier!)
};

class BladeSweepDetector {
public:
    void BeginNewSwing(uint64_t swingId);
    void ResetHitDedup(uint64_t swingId);
    void EndSwing();

    // Update current blade transform, record visual trail, and if swingActive == true,
    // test continuous swept blade against all nearby characters' limb capsules!
    std::vector<LimbHitEvent> UpdateAndDetect(
        void* attackerChar,
        const std::vector<CharacterHitboxSet>& targets,
        bool swingActive,
        float dt);

    const std::deque<BladeTrailSample>& GetTrail() const { return trail_; }
    BladeSegment GetCurrentBlade() const { return currBlade_; }

private:
    struct HitKey {
        void* victimChar;
        void* healthPart;
        bool operator==(const HitKey& o) const {
            return victimChar == o.victimChar && healthPart == o.healthPart;
        }
    };

    uint64_t swingId_ = 0;
    BladeSegment prevBlade_{};
    BladeSegment currBlade_{};
    std::vector<HitKey> alreadyHit_;
    std::deque<BladeTrailSample> trail_;
};

} // namespace bfp
