#include "combat/limb_hitboxes.h"
#include "camera/fp_viewmodel.h"
#include "engine/kenshi_api.h"
#include "engine/ogre_bridge.h"
#include <cmath>

namespace bfp {

namespace {

// Compute Kenshi's exact live effective limb health & max health matching MedicalSystem::applyDamage (0x64F433..0x64F4E8):
//   effectiveHealth = flesh (+0x40) - fleshStun (+0x44) + juryRigging (+0x4C)
//   effectiveMax    = _maxHealth (+0x54) * age (+0x58) * HPMult (+0x5C)
void ReadEffectiveLimbHealth(void* hp, float& outHealth, float& outMax) {
    outHealth = 100.0f;
    outMax = 100.0f;
    if (!IsValidPtr(hp)) return;

    float flesh  = ReadField<float>(hp, Off::HPS_FLESH, 100.0f);
    float stun   = ReadField<float>(hp, Off::HPS_FLESH_STUN, 0.0f);
    float rig    = ReadField<float>(hp, 0x4C, 0.0f); // HealthPartStatus::juryRigging
    float rawMax = ReadField<float>(hp, Off::HPS_MAX_HEALTH, 100.0f);
    float age    = ReadField<float>(hp, 0x58, 1.0f); // HealthPartStatus::age
    float hpMult = ReadField<float>(hp, 0x5C, 1.0f); // HealthPartStatus::HPMult

    if (!std::isfinite(flesh)) flesh = 100.0f;
    if (!std::isfinite(stun) || stun < 0.0f) stun = 0.0f;
    if (!std::isfinite(rig) || rig < 0.0f) rig = 0.0f;
    if (!std::isfinite(rawMax) || rawMax < 1.0f) rawMax = 100.0f;
    if (!std::isfinite(age) || age <= 0.01f || age > 20.0f) age = 1.0f;
    if (!std::isfinite(hpMult) || hpMult <= 0.01f || hpMult > 20.0f) hpMult = 1.0f;

    float effMax = rawMax * age * hpMult;
    if (!std::isfinite(effMax) || effMax < 1.0f) effMax = rawMax;
    outMax = effMax;
    outHealth = std::min(effMax, flesh - stun + rig);
}

bool TryMakeLimb(
    void* ch,
    const Vec3& rootPos,
    const char* boneA,
    const char* boneB,
    float radius,
    PartTypeEnum partType,
    LeftRightEnum side,
    bool preferUpperTorso,
    const char* label,
    std::vector<LimbCapsule>& out)
{
    auto& kenshi = GetKenshi();
    Vec3 a{}, b{};
    if (!kenshi.GetBoneWorldPosition(ch, boneA, a)) return false;
    if (boneB) {
        if (!kenshi.GetBoneWorldPosition(ch, boneB, b)) {
            b = a + Vec3{0.0f, 1.5f, 0.0f};
        }
    } else {
        b = a + Vec3{0.0f, 1.8f, 0.0f};
    }
    if (!a.IsFinite() || !b.IsFinite()) return false;
    if (rootPos.IsFinite() &&
        ((a - rootPos).LengthSq() >= 2500.0f || (b - rootPos).LengthSq() >= 2500.0f)) {
        return false;
    }

    void* hp = kenshi.FindHealthPart(ch, partType, side, preferUpperTorso);
    float effHp = 100.0f, effMax = 100.0f;
    ReadEffectiveLimbHealth(hp, effHp, effMax);

    LimbCapsule lc{};
    lc.capsule = {a, b, radius};
    lc.healthPartPtr = hp;
    lc.partType = partType;
    lc.side = side;
    lc.name = label;
    lc.health = effHp;
    lc.maxHealth = effMax;
    lc.severed = (partType == PART_ARM || partType == PART_LEG) && (effHp <= -effMax + 0.5f);
    out.push_back(lc);
    return true;
}

} // namespace

BladeSegment ComputeWeaponBladeSegment(void* ch, float lengthScale) {
    BladeSegment seg{};
    auto& kenshi = GetKenshi();
    if (!IsValidPtr(ch)) return seg;

    WeaponInfo wi = kenshi.GetWeaponInfo(ch);

    Vec3 rHand{}, rForearm{};
    if (!kenshi.GetBoneWorldPosition(ch, "Bip01 R Hand", rHand)) {
        return seg;
    }

    // Unarmed right punch: strictly close-quarters fist segment (NO invisible sword range!)
    if (wi.style == WSTYLE_UNARMED) {
        Vec3 dir{0.0f, 0.0f, 1.0f};
        if (kenshi.GetBoneWorldPosition(ch, "Bip01 R Forearm", rForearm)) {
            Vec3 d = rHand - rForearm;
            if (d.LengthSq() > 1e-4f) dir = d.Normalized();
            seg.hilt = rForearm;
        } else {
            seg.hilt = rHand - dir * 2.0f;
        }
        seg.valid = true;
        seg.tip = rHand + dir * 1.35f;
        return seg;
    }

    // Armed weapon: in First Person, use the EXACT IK-driven 3D Bip01 Prop1 hilt & blade axis!
    float bladeLen = wi.estimatedLength * lengthScale;
    Vec3 liveHilt{}, liveDir{};
    if (GetFPViewmodel().GetLiveWeaponPose(ch, liveHilt, liveDir)) {
        seg.valid = true;
        seg.hilt  = liveHilt;
        seg.tip   = liveHilt + liveDir * bladeLen;
        return seg;
    }

    // Fallback (NPCs & 3rd person): Bip01 Prop2 (Kenshi's actual weapon attachment bone) extended along forearm axis
    Vec3 hiltPos = rHand;
    Vec3 prop2{};
    if ((kenshi.GetBoneWorldPosition(ch, "Bip01 Prop2", prop2) ||
         kenshi.GetBoneWorldPosition(ch, "Bip01 Prop1", prop2)) &&
        (prop2 - rHand).LengthSq() < 36.0f) {
        hiltPos = prop2;
    }

    Vec3 bladeDir{0.0f, 1.0f, 0.0f};
    if (kenshi.GetBoneWorldPosition(ch, "Bip01 R Forearm", rForearm)) {
        Vec3 forearmDir = (rHand - rForearm);
        if (forearmDir.LengthSq() > 1e-4f) {
            bladeDir = forearmDir.Normalized();
        }
    }

    seg.valid = true;
    seg.hilt = hiltPos;
    seg.tip  = hiltPos + bladeDir * bladeLen;
    return seg;
}

bool BuildCharacterHitboxes(void* ch, void* playerChar, CharacterHitboxSet& out) {
    auto& kenshi = GetKenshi();
    if (!IsValidPtr(ch)) return false;

    out.character = ch;
    const char* nm = kenshi.GetCharacterName(ch);
    out.charName = nm ? nm : "";
    out.rootPos = kenshi.GetCharacterPosition(ch);
    out.isFriendly = kenshi.AreSameFaction(ch, playerChar);
    out.isDown = kenshi.IsCharacterUnconsciousOrDead(ch);
    out.isDead = kenshi.IsCharacterDead(ch);
    out.limbs.clear();
    out.limbs.reserve(12);

    // Humanoid skeleton capsules (Humans, Hivers/Beep, Shek, Skeletons all use Bip01)
    bool anyBip = false;
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 Head",       "Bip01 HeadNub",   1.55f, PART_HEAD,  SIDE_LEFT,  true,  "Head",      out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 Spine2",     "Bip01 Neck",      2.15f, PART_TORSO, SIDE_LEFT,  true,  "Chest",     out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 Pelvis",     "Bip01 Spine1",    2.05f, PART_TORSO, SIDE_LEFT,  false, "Stomach",   out.limbs);

    // Arms (upper + forearm map to Left Arm / Right Arm HealthPartStatus)
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 L UpperArm", "Bip01 L Forearm", 1.15f, PART_ARM,   SIDE_LEFT,  true,  "Left Arm",  out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 L Forearm",  "Bip01 L Hand",    1.05f, PART_ARM,   SIDE_LEFT,  true,  "Left Arm",  out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 R UpperArm", "Bip01 R Forearm", 1.15f, PART_ARM,   SIDE_RIGHT, true,  "Right Arm", out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 R Forearm",  "Bip01 R Hand",    1.05f, PART_ARM,   SIDE_RIGHT, true,  "Right Arm", out.limbs);

    // Legs (thigh + calf map to Left Leg / Right Leg HealthPartStatus)
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 L Thigh",    "Bip01 L Calf",    1.30f, PART_LEG,   SIDE_LEFT,  true,  "Left Leg",  out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 L Calf",     "Bip01 L Foot",    1.10f, PART_LEG,   SIDE_LEFT,  true,  "Left Leg",  out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 R Thigh",    "Bip01 R Calf",    1.30f, PART_LEG,   SIDE_RIGHT, true,  "Right Leg", out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, "Bip01 R Calf",     "Bip01 R Foot",    1.10f, PART_LEG,   SIDE_RIGHT, true,  "Right Leg", out.limbs);

    // Fallback for animals (Beak Things, Bonedogs, Garru, etc. that lack Bip01 bones)
    if (!anyBip && out.rootPos.IsFinite()) {
        auto parts = kenshi.GetHealthParts(ch);
        Vec3 base = out.rootPos;
        Quat yawOri{};
        bool hasOri = false;
        void* anim = kenshi.GetAnimationClass(ch);
        void* sn = IsValidPtr(anim) ? ReadField<void*>(anim, 0xB0, nullptr) : nullptr;
        if (IsValidPtr(sn)) {
            Quat so = GetOgre().NodeGetDerivedOrientation(sn);
            if (std::isfinite(so.w) && std::isfinite(so.x) && std::isfinite(so.y) && std::isfinite(so.z) &&
                (so.w * so.w + so.x * so.x + so.y * so.y + so.z * so.z) > 0.25f) {
                Vec3 fwd = so.Normalized().Rotate({0.0f, 0.0f, 1.0f});
                fwd.y = 0.0f;
                if (fwd.IsFinite() && fwd.LengthSq() > 1e-4f) {
                    yawOri = Quat::FromAxisAngle({0.0f, 1.0f, 0.0f}, std::atan2(fwd.x, fwd.z));
                    hasOri = true;
                }
            }
        }
        int legIdx = 0;
        for (size_t i = 0; i < parts.size(); ++i) {
            const auto& hp = parts[i];
            float yOff = 6.0f;
            float xOff = 0.0f;
            float zOff = 0.0f;
            float rad = 2.8f;
            if (hp.partType == PART_HEAD) { yOff = 11.5f; zOff = 2.5f; rad = 2.4f; }
            else if (hp.partType == PART_LEG) {
                yOff = 3.0f;
                xOff = (legIdx % 2 == 0) ? -2.2f : 2.2f;
                zOff = (legIdx < 2) ? 2.0f : -2.0f;
                rad = 2.0f;
                ++legIdx;
            }
            else if (hp.partType == PART_TORSO) { yOff = 7.5f; rad = 3.5f; }
            if (out.isDown) {
                yOff = std::max(1.5f, yOff * 0.28f);
            }
            Vec3 horizOff{xOff, 0.0f, zOff};
            Vec3 rotHoriz = hasOri ? yawOri.Rotate(horizOff) : horizOff;
            if (!rotHoriz.IsFinite()) rotHoriz = horizOff;
            Vec3 center = base + Vec3{rotHoriz.x, yOff, rotHoriz.z};
            float halfH = out.isDown ? 0.75f : 1.5f;
            LimbCapsule lc{};
            lc.capsule = {center - Vec3{0.0f, halfH, 0.0f}, center + Vec3{0.0f, halfH, 0.0f}, rad};
            lc.healthPartPtr = hp.partPtr;
            lc.partType = hp.partType;
            lc.side = hp.side;
            lc.name = hp.label;
            float effHp = hp.flesh - std::max(0.0f, hp.stun);
            float effMax = hp.maxHealth > 1.0f ? hp.maxHealth : 100.0f;
            if (IsValidPtr(hp.partPtr)) {
                ReadEffectiveLimbHealth(hp.partPtr, effHp, effMax);
            }
            lc.health = effHp;
            lc.maxHealth = effMax;
            lc.severed = (hp.partType == PART_ARM || hp.partType == PART_LEG) && (effHp <= -effMax + 0.5f);
            out.limbs.push_back(lc);
        }
    }

    // Build enemy weapon capsule ONLY if the enemy actually has a melee weapon drawn in hand
    // (NEVER let unarmed or crossbow-wielding NPCs metallic-clash steel blades!).
    if (!out.isDown && kenshi.IsWeaponInHands(ch) && !kenshi.GetWeaponInfo(ch).isCrossbow) {
        BladeSegment wseg = ComputeWeaponBladeSegment(ch, 1.0f);
        if (wseg.valid) {
            out.hasWeaponCapsule = true;
            out.weaponCapsule = {wseg.hilt, wseg.tip, 1.25f};
        } else {
            out.hasWeaponCapsule = false;
        }
    } else {
        out.hasWeaponCapsule = false;
    }

    return !out.limbs.empty();
}

} // namespace bfp
