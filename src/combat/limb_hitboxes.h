#pragma once
#include "core/math.h"
#include "engine/offsets.h"
#include <string>
#include <vector>

namespace bfp {

struct LimbCapsule {
    Capsule capsule;
    void* healthPartPtr = nullptr; // MedicalSystem::HealthPartStatus*
    PartTypeEnum partType = PART_TORSO;
    LeftRightEnum side = SIDE_LEFT;
    const char* name = "Torso";
    float health = 100.0f;
    float maxHealth = 100.0f;
    bool severed = false;
};

struct CharacterHitboxSet {
    void* character = nullptr;
    std::string charName;
    Vec3 rootPos{};
    float charScale = 1.0f;
    bool isFriendly = false;
    bool isDown = false;
    bool isDead = false;
    bool hasWeaponCapsule = false;
    Capsule weaponCapsule;
    std::vector<LimbCapsule> limbs;
};

struct BladeSegment {
    bool valid = false;
    Vec3 hilt;
    Vec3 tip;
};

// Builds anatomical world-space capsules mapped directly to MedicalSystem::HealthPartStatus*
bool BuildCharacterHitboxes(void* ch, void* playerChar, CharacterHitboxSet& out);

// Computes live world-space hilt -> tip blade segment from the character's right hand & weapon length
BladeSegment ComputeWeaponBladeSegment(void* ch, float lengthScale = 1.0f);

} // namespace bfp
