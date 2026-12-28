#include "combat/limb_hitboxes.h"
#include "camera/fp_viewmodel.h"
#include "engine/kenshi_api.h"
#include "engine/ogre_bridge.h"
#include <algorithm>
#include <cmath>

namespace bfp {

namespace {

float GetCharacterScale(void* ch) {
    if (!IsValidPtr(ch)) return 1.0f;
    void** vtbl = ReadField<void**>(ch, 0, nullptr);
    if (!IsValidPtr(vtbl)) return 1.0f;
    using FnGetScale = float (*)(void*);
    auto fn = reinterpret_cast<FnGetScale>(vtbl[0x390 / 8]);
    if (!IsValidPtr(reinterpret_cast<void*>(fn))) return 1.0f;
    float s = fn(ch);
    if (!std::isfinite(s) || s < 0.25f || s > 6.0f) return 1.0f;
    return std::clamp(s, 0.55f, 3.0f);
}

bool TryProbeBoneInRange(void* ch, const Vec3& rootPos, float maxBoneDistSq, const char* const* names, size_t count, Vec3& outPos) {
    auto& kenshi = GetKenshi();
    for (size_t i = 0; i < count; ++i) {
        Vec3 p{};
        if (kenshi.GetBoneWorldPosition(ch, names[i], p) && p.IsFinite()) {
            if (!rootPos.IsFinite() || (p - rootPos).LengthSq() < maxBoneDistSq) {
                outPos = p;
                return true;
            }
        }
    }
    return false;
}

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
    float maxBoneDistSq,
    float charScale,
    const char* boneA,
    const char* boneB,
    float radius,
    PartTypeEnum partType,
    LeftRightEnum side,
    bool preferUpperTorso,
    const char* label,
    std::vector<LimbCapsule>& out,
    bool requireBoneB = false)
{
    auto& kenshi = GetKenshi();
    Vec3 a{}, b{};
    if (!kenshi.GetBoneWorldPosition(ch, boneA, a)) return false;
    if (boneB) {
        if (!kenshi.GetBoneWorldPosition(ch, boneB, b)) {
            if (requireBoneB) return false;
            b = a + Vec3{0.0f, 1.5f * charScale, 0.0f};
        }
    } else {
        b = a + Vec3{0.0f, 1.8f * charScale, 0.0f};
    }
    if (!a.IsFinite() || !b.IsFinite()) return false;
    if (rootPos.IsFinite() &&
        ((a - rootPos).LengthSq() >= maxBoneDistSq || (b - rootPos).LengthSq() >= maxBoneDistSq)) {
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

    const float scale = GetCharacterScale(ch);
    const float maxBoneDistSq = (65.0f * scale) * (65.0f * scale);

    out.character = ch;
    const char* nm = kenshi.GetCharacterName(ch);
    out.charName = nm ? nm : "";
    out.rootPos = kenshi.GetCharacterPosition(ch);
    out.charScale = scale;
    out.isFriendly = kenshi.AreSameFaction(ch, playerChar);
    out.isDown = kenshi.IsCharacterUnconsciousOrDead(ch);
    out.isDead = kenshi.IsCharacterDead(ch);
    out.limbs.clear();
    out.limbs.reserve(14);

    // Measure live shoulder width for organic torso/limb bulk scaling (Shek, Scorchlanders, giant bosses, Hivers)
    float shBulk = scale;
    Vec3 lShoulder{}, rShoulder{};
    if (kenshi.GetBoneWorldPosition(ch, "Bip01 L UpperArm", lShoulder) &&
        kenshi.GetBoneWorldPosition(ch, "Bip01 R UpperArm", rShoulder) &&
        lShoulder.IsFinite() && rShoulder.IsFinite()) {
        float shDist = (lShoulder - rShoulder).Length();
        if (shDist > 0.5f && shDist < 30.0f * scale) {
            shBulk = shDist / 3.15f;
        }
    }
    const float bulk      = std::clamp(std::max(scale, shBulk), 0.55f, 2.5f);
    const float headScale = std::clamp(scale, 0.65f, 2.2f);
    const float limbScale = std::clamp(0.5f * (scale + bulk), 0.60f, 2.3f);

    // Humanoid skeleton capsules (Humans, Hivers/Beep, Shek, Skeletons all use Bip01)
    // Trim Chest top slightly below Bip01 Neck and Stomach bottom slightly above Bip01 Pelvis so torso
    // hemispherical endcaps NEVER engulf the Neck/Head from behind or steal upper-thigh leg shots,
    // while keeping Spine1->Spine2 & Neck->Head bridges for ZERO anatomical gaps!
    bool anyBip = false;
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 Head",       "Bip01 HeadNub",   1.55f * headScale, PART_HEAD,  SIDE_LEFT,  true,  "Head",      out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 Neck",       "Bip01 Head",      1.15f * headScale, PART_HEAD,  SIDE_LEFT,  true,  "Head",      out.limbs, true);
    {
        size_t pre = out.limbs.size();
        if (TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 Spine2", "Bip01 Neck", 1.78f * bulk, PART_TORSO, SIDE_LEFT, true, "Chest", out.limbs) &&
            out.limbs.size() > pre) {
            auto& cap = out.limbs.back().capsule;
            cap.b = cap.a + (cap.b - cap.a) * 0.56f;
            anyBip = true;
        }
    }
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 Spine1",     "Bip01 Spine2",    1.72f * bulk,      PART_TORSO, SIDE_LEFT,  false, "Stomach",   out.limbs, true);
    {
        size_t pre = out.limbs.size();
        if (TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 Pelvis", "Bip01 Spine1", 1.72f * bulk, PART_TORSO, SIDE_LEFT, false, "Stomach", out.limbs) &&
            out.limbs.size() > pre) {
            auto& cap = out.limbs.back().capsule;
            cap.a = cap.a + (cap.b - cap.a) * 0.28f;
            anyBip = true;
        }
    }

    // Arms (upper + forearm map to Left Arm / Right Arm HealthPartStatus)
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 L UpperArm", "Bip01 L Forearm", 1.15f * limbScale, PART_ARM,   SIDE_LEFT,  true,  "Left Arm",  out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 L Forearm",  "Bip01 L Hand",    1.05f * limbScale, PART_ARM,   SIDE_LEFT,  true,  "Left Arm",  out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 R UpperArm", "Bip01 R Forearm", 1.15f * limbScale, PART_ARM,   SIDE_RIGHT, true,  "Right Arm", out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 R Forearm",  "Bip01 R Hand",    1.05f * limbScale, PART_ARM,   SIDE_RIGHT, true,  "Right Arm", out.limbs);

    // Legs (thigh + calf map to Left Leg / Right Leg HealthPartStatus)
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 L Thigh",    "Bip01 L Calf",    1.30f * limbScale, PART_LEG,   SIDE_LEFT,  true,  "Left Leg",  out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 L Calf",     "Bip01 L Foot",    1.10f * limbScale, PART_LEG,   SIDE_LEFT,  true,  "Left Leg",  out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 R Thigh",    "Bip01 R Calf",    1.30f * limbScale, PART_LEG,   SIDE_RIGHT, true,  "Right Leg", out.limbs);
    anyBip |= TryMakeLimb(ch, out.rootPos, maxBoneDistSq, scale, "Bip01 R Calf",     "Bip01 R Foot",    1.10f * limbScale, PART_LEG,   SIDE_RIGHT, true,  "Right Leg", out.limbs);

    // Fallback for animals (Bonedog Pups, Beak Things, Garru, Leviathans, etc. lacking standard Bip01 rigs):
    // Probe real animal skeleton bones first ("Bip01 Head", "Head", "Neck", "Spine", "Spine1"), then fall back to scaled offsets!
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

        static constexpr const char* kHeadNames[]   = {"Bip01 Head", "Head"};
        static constexpr const char* kNeckNames[]   = {"Neck", "Bip01 Neck"};
        static constexpr const char* kSpine0Names[] = {"Spine"};
        static constexpr const char* kSpine1Names[] = {"Spine1"};

        Vec3 animalHead{}, animalNeck{}, animalSpine0{}, animalSpine1{};
        bool hasAnimalHead   = TryProbeBoneInRange(ch, base, maxBoneDistSq, kHeadNames,   2, animalHead);
        bool hasAnimalNeck   = TryProbeBoneInRange(ch, base, maxBoneDistSq, kNeckNames,   2, animalNeck);
        bool hasAnimalSpine0 = TryProbeBoneInRange(ch, base, maxBoneDistSq, kSpine0Names, 1, animalSpine0);
        bool hasAnimalSpine1 = TryProbeBoneInRange(ch, base, maxBoneDistSq, kSpine1Names, 1, animalSpine1);

        int legIdx = 0;
        int torsoIdx = 0;
        for (size_t i = 0; i < parts.size(); ++i) {
            const auto& hp = parts[i];
            Vec3 capA{}, capB{};
            float rad = 2.8f * scale;
            bool usedBone = false;

            if (hp.partType == PART_HEAD) {
                rad = 2.4f * scale;
                if (hasAnimalHead) {
                    if (hasAnimalNeck && (animalHead - animalNeck).LengthSq() > 0.04f) {
                        capA = animalNeck;
                        capB = animalHead;
                    } else {
                        float halfH = (out.isDown ? 0.75f : 1.35f) * scale;
                        capA = animalHead - Vec3{0.0f, halfH, 0.0f};
                        capB = animalHead + Vec3{0.0f, halfH, 0.0f};
                    }
                    usedBone = true;
                } else if (hasAnimalNeck) {
                    float halfH = (out.isDown ? 0.75f : 1.35f) * scale;
                    Vec3 headEst = animalNeck + Vec3{0.0f, 1.4f * scale, 0.0f};
                    capA = headEst - Vec3{0.0f, halfH, 0.0f};
                    capB = headEst + Vec3{0.0f, halfH, 0.0f};
                    usedBone = true;
                }
            } else if (hp.partType == PART_TORSO) {
                rad = 3.5f * scale;
                if (torsoIdx == 0 && hasAnimalSpine0 && hasAnimalSpine1 &&
                    (animalSpine1 - animalSpine0).LengthSq() > 0.04f) {
                    capA = animalSpine0;
                    capB = animalSpine1;
                    usedBone = true;
                } else if (torsoIdx == 0 && hasAnimalSpine1) {
                    if (hasAnimalNeck && (animalNeck - animalSpine1).LengthSq() > 0.04f) {
                        capA = animalSpine1;
                        capB = animalNeck;
                    } else {
                        float halfH = (out.isDown ? 0.85f : 1.6f) * scale;
                        capA = animalSpine1 - Vec3{0.0f, halfH, 0.0f};
                        capB = animalSpine1 + Vec3{0.0f, halfH, 0.0f};
                    }
                    usedBone = true;
                } else if (hasAnimalSpine0) {
                    float halfH = (out.isDown ? 0.85f : 1.6f) * scale;
                    capA = animalSpine0 - Vec3{0.0f, halfH, 0.0f};
                    capB = animalSpine0 + Vec3{0.0f, halfH, 0.0f};
                    usedBone = true;
                }
                ++torsoIdx;
            }

            if (!usedBone) {
                float yOff = 6.0f * scale;
                float xOff = 0.0f;
                float zOff = 0.0f;
                if (hp.partType == PART_HEAD) {
                    yOff = 11.5f * scale;
                    zOff = 2.5f * scale;
                    rad  = 2.4f * scale;
                } else if (hp.partType == PART_LEG) {
                    yOff = 3.0f * scale;
                    xOff = ((legIdx % 2 == 0) ? -2.2f : 2.2f) * scale;
                    zOff = ((legIdx < 2) ? 2.0f : -2.0f) * scale;
                    rad  = 2.0f * scale;
                    ++legIdx;
                } else if (hp.partType == PART_TORSO) {
                    yOff = 7.5f * scale;
                    rad  = 3.5f * scale;
                }
                if (out.isDown) {
                    yOff = std::max(1.2f * scale, yOff * 0.28f);
                }
                Vec3 horizOff{xOff, 0.0f, zOff};
                Vec3 rotHoriz = hasOri ? yawOri.Rotate(horizOff) : horizOff;
                if (!rotHoriz.IsFinite()) rotHoriz = horizOff;
                Vec3 center = base + Vec3{rotHoriz.x, yOff, rotHoriz.z};
                float halfH = (out.isDown ? 0.75f : 1.5f) * scale;
                capA = center - Vec3{0.0f, halfH, 0.0f};
                capB = center + Vec3{0.0f, halfH, 0.0f};
            }

            LimbCapsule lc{};
            lc.capsule = {capA, capB, rad};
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
            out.weaponCapsule = {wseg.hilt, wseg.tip, 1.25f * std::clamp(scale, 0.70f, 2.0f)};
        } else {
            out.hasWeaponCapsule = false;
        }
    } else {
        out.hasWeaponCapsule = false;
    }

    return !out.limbs.empty();
}

} // namespace bfp
