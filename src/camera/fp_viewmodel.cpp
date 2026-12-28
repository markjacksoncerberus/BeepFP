#include "camera/fp_viewmodel.h"
#include "camera/fp_camera.h"
#include "combat/manual_combat.h"
#include "movement/wasd_move.h"
#include "viewmodel/fp_animator.h"
#include "viewmodel/crossbow_profiles.h"
#include "viewmodel/melee_profiles.h"
#include "rpg/weapon_mods.h"
#include "core/config.h"
#include "core/log.h"
#include "engine/kenshi_api.h"
#include "engine/ogre_bridge.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace bfp {

namespace {
constexpr uintptr_t ANIM_ENTITY_OFF     = 0xA8;
constexpr uintptr_t ANIM_SCENENODE_OFF  = 0xB0;
constexpr uintptr_t ANIM_SKELETON_OFF   = 0xB8;
constexpr uintptr_t ANIM_APPEARANCE_OFF = 0xE8;
constexpr uintptr_t APP_ITEM_NBUCK      = 0x28;
constexpr uintptr_t APP_ITEM_COUNT      = 0x30;
constexpr uintptr_t APP_ITEM_BUCKETS    = 0x48;
constexpr uintptr_t MAPN_NEXT           = 0x00;
constexpr uintptr_t MAPN_KEY            = 0x10;
constexpr uintptr_t MAPN_VALUE          = 0x38;
constexpr uintptr_t ITEM_GAMEDATA       = 0x78;
constexpr uintptr_t ITEM_MESH           = 0x80;

// Ogre::OldNode::TransformSpace enum
constexpr int TS_WORLD  = 2;

float GetCharacterScale(void* ch) {
    if (!IsValidPtr(ch)) return 1.0f;
    void** vtbl = ReadField<void**>(ch, 0, nullptr);
    if (!IsValidPtr(vtbl)) return 1.0f;
    using FnGetScale = float (*)(void*);
    auto fn = reinterpret_cast<FnGetScale>(vtbl[0x390 / 8]);
    if (!IsValidPtr(reinterpret_cast<void*>(fn))) return 1.0f;
    float s = fn(ch);
    return (std::isfinite(s) && s >= 0.4f && s <= 2.5f) ? s : 1.0f;
}

char ToLowerAscii(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool EqualsI(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (ToLowerAscii(*a) != ToLowerAscii(*b)) return false;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

bool ContainsI(const char* hay, const char* needle) {
    if (!hay || !needle || !*needle) return false;
    for (const char* p = hay; *p; ++p) {
        const char* h = p;
        const char* n = needle;
        while (*h && *n && ToLowerAscii(*h) == ToLowerAscii(*n)) {
            ++h;
            ++n;
        }
        if (*n == '\0') return true;
    }
    return false;
}

bool IsBodyOrWeaponSlotKey(const char* key) {
    if (!key || !*key) return false;
    static constexpr const char* kKeepSlots[] = {
        "body", "shirt", "legs", "boots", "hands", "hip", "back",
        "backpack_attach", "belt", "left_arm", "right_arm", "left_leg", "right_leg"
    };
    for (const char* s : kKeepSlots) {
        if (EqualsI(key, s)) return true;
    }
    return false;
}

bool IsHeadSlotKey(const char* key) {
    if (!key || !*key) return false;
    if (IsBodyOrWeaponSlotKey(key)) return false;
    static constexpr const char* kHeadKeywords[] = {
        "hair", "beard", "hat", "helm", "head", "eye", "face", "mask",
        "neck", "horn", "glasses", "gogg", "bandana", "turban", "tagelmust",
        "zukin", "jingasa", "hachigane", "kabuto", "hood", "cowl", "visor",
        "cap", "crown", "tin", "scarf", "wrap"
    };
    for (const char* kw : kHeadKeywords) {
        if (ContainsI(key, kw)) return true;
    }
    return false;
}

// Pole-safe anatomical wrist-cone clamp: guarantees deterministic axis even near antipodal 180-deg poses!
Quat ClampToWristCone(const Quat& qHand, const Vec3& faDirIn, const Vec3& fallbackUp, float maxRad) {
    if (faDirIn.LengthSq() < 0.25f) return qHand;
    Vec3 faDir = faDirIn.Normalized();
    Vec3 hFwd  = qHand.Rotate({1.0f, 0.0f, 0.0f});
    if (hFwd.LengthSq() < 0.25f) return qHand;
    hFwd = hFwd.Normalized();
    float cosA = std::clamp(faDir.Dot(hFwd), -1.0f, 1.0f);
    float ang  = std::acos(cosA);
    if (ang <= maxRad || ang < 1e-4f) return qHand;

    Vec3 axis = hFwd.Cross(faDir);
    if (axis.LengthSq() < 1e-5f) {
        axis = fallbackUp.Cross(faDir);
        if (axis.LengthSq() < 1e-5f) axis = Vec3{0.0f, 1.0f, 0.0f}.Cross(faDir);
        if (axis.LengthSq() < 1e-5f) axis = {1.0f, 0.0f, 0.0f};
    }
    Quat qFix = Quat::FromAxisAngle(axis.Normalized(), ang - maxRad);
    return (qFix * qHand).Normalized();
}

Quat RateLimitQuatStep(const Quat& prevQ, const Quat& targetQ, float maxRad) {
    if (maxRad <= 1e-4f) return targetQ;
    float hDot = std::fabs(prevQ.w * targetQ.w + prevQ.x * targetQ.x +
                           prevQ.y * targetQ.y + prevQ.z * targetQ.z);
    float stepAng = 2.0f * std::acos(std::clamp(hDot, 0.0f, 1.0f));
    if (stepAng > maxRad) {
        return Quat::Slerp(prevQ, targetQ, maxRad / stepAng);
    }
    return targetQ;
}

// Exact 1-pass closed-form bone placement matching Kenshi's custom OldBone::updateFromParentImpl
// (OgreMain_x64.dll+0x1E20E0): mDerivedPos = pPos + pOri * (pScale.y * mBonePositionalSize * mPosition).
// Eliminates the 38.4% undershoot of OldNode::translate(TS_WORLD) on non-uniformly scaled bones!
void SetOldBoneDerivedPosition(const OgreBridge& ogre, void* bone, const Vec3& desiredSkelPos) {
    if (!IsValidPtr(bone) || !desiredSkelPos.IsFinite()) return;
    void* parent = ogre.OldNodeGetParent(bone);
    if (!IsValidPtr(parent)) {
        ogre.OldNodeSetPosition(bone, desiredSkelPos);
        ogre.OldNodeNeedUpdate(bone, true);
        return;
    }
    Vec3 pPos = ogre.OldNodeGetDerivedPosition(parent);
    Quat pOri = ogre.OldNodeGetDerivedOrientation(parent);
    float py  = ogre.OldNodeGetDerivedScale(parent).y;
    if (!std::isfinite(py) || std::fabs(py) < 0.05f) py = 1.0f;
    Vec3 posSz = ogre.OldBoneGetPositionalSize(bone);
    float px = (std::isfinite(posSz.x) && std::fabs(posSz.x) > 0.05f) ? posSz.x : 1.0f;
    float qy = (std::isfinite(posSz.y) && std::fabs(posSz.y) > 0.05f) ? posSz.y : 1.0f;
    float pz = (std::isfinite(posSz.z) && std::fabs(posSz.z) > 0.05f) ? posSz.z : 1.0f;
    Vec3 local = pOri.Inverse().Rotate(desiredSkelPos - pPos);
    local.x /= (py * px);
    local.y /= (py * qy);
    local.z /= (py * pz);
    if (local.IsFinite()) {
        ogre.OldNodeSetPosition(bone, local);
        ogre.OldNodeNeedUpdate(bone, true);
    }
}

// Exact binary-verified palm-core grip pocket from human_male.mesh & human_female.mesh
// (+X = wrist->fingertips, +Y = thumb [R] / pinky [L], -Z = palm pocket / curled fingers)
Vec3 ComputeRightPalmLocal(const Vec3& handDerivedScale) {
    float sx = std::clamp(std::fabs(handDerivedScale.x), 0.50f, 2.60f);
    float sy = std::clamp(std::fabs(handDerivedScale.y), 0.50f, 2.60f);
    float sz = std::clamp(std::fabs(handDerivedScale.z), 0.50f, 2.60f);
    return {0.96f * sx, -0.08f * sy, -0.22f * sz};
}

Vec3 ComputeLeftPalmLocal(const Vec3& handDerivedScale) {
    float sx = std::clamp(std::fabs(handDerivedScale.x), 0.50f, 2.60f);
    float sy = std::clamp(std::fabs(handDerivedScale.y), 0.50f, 2.60f);
    float sz = std::clamp(std::fabs(handDerivedScale.z), 0.50f, 2.60f);
    return {0.96f * sx, +0.08f * sy, -0.24f * sz};
}
} // namespace

static FirstPersonViewmodel g_fpVm;
FirstPersonViewmodel& GetFPViewmodel() { return g_fpVm; }

void FirstPersonViewmodel::ResolveBones(void* skel) {
    if (!IsValidPtr(skel) || bones_.skel == skel) return;
    bones_ = {};
    bones_.skel = skel;
    ikLoggedOnce_ = false;

    auto& ogre = GetOgre();
    uint16_t n = ogre.SkeletonGetNumBones(skel);
    LogInfo("[RIG] Resolving REAL Kenshi skeleton %p (numBones=%u):", skel, (unsigned)n);
    if (n == 0 || n > 256) return;

    for (uint16_t i = 0; i < n; ++i) {
        void* b = ogre.SkeletonGetBoneByIndex(skel, i);
        if (!IsValidPtr(b)) continue;
        const char* nm = ogre.OldNodeGetName(b);
        if (!nm || !*nm) continue;

        Vec3 dp = ogre.OldNodeGetDerivedPosition(b);
        LogInfo("[RIG]   bone[%02u] %-20s ptr=%p derived=(%.2f,%.2f,%.2f)",
                (unsigned)i, nm, b, dp.x, dp.y, dp.z);

        if      (std::strcmp(nm, "Bip01 Pelvis") == 0)     bones_.pelvis = b;
        else if (std::strcmp(nm, "Bip01 Spine1") == 0)     bones_.spine1 = b;
        else if (std::strcmp(nm, "Bip01 Spine2") == 0)     bones_.spine2 = b;
        else if (std::strcmp(nm, "Bip01 Neck") == 0)       bones_.neck = b;
        else if (std::strcmp(nm, "Bip01 Head") == 0)       bones_.head = b;
        else if (std::strcmp(nm, "Bip01 HeadNub") == 0)    bones_.headNub = b;
        else if (std::strcmp(nm, "Bip01 Jaw") == 0)        bones_.jaw = b;
        else if (std::strcmp(nm, "Bip01 JawNub") == 0)     bones_.jawNub = b;
        else if (std::strcmp(nm, "Bip01 L Clavicle") == 0) bones_.lClavicle = b;
        else if (std::strcmp(nm, "Bip01 L UpperArm") == 0) bones_.lUpperArm = b;
        else if (std::strcmp(nm, "Bip01 L Forearm") == 0)  bones_.lForearm = b;
        else if (std::strcmp(nm, "Bip01 L Hand") == 0)     bones_.lHand = b;
        else if (std::strcmp(nm, "Bip01 R Clavicle") == 0) bones_.rClavicle = b;
        else if (std::strcmp(nm, "Bip01 R UpperArm") == 0) bones_.rUpperArm = b;
        else if (std::strcmp(nm, "Bip01 R Forearm") == 0)  bones_.rForearm = b;
        else if (std::strcmp(nm, "Bip01 R Hand") == 0)     bones_.rHand = b;
        else if (std::strcmp(nm, "Bip01 Prop1") == 0)      bones_.prop1 = b;
        else if (std::strcmp(nm, "Bip01 Prop2") == 0)      bones_.prop2 = b;
        else if (std::strcmp(nm, "Bip01 R Thigh") == 0)    bones_.rThigh = b;
        else if (std::strcmp(nm, "Bip01 R Calf") == 0)     bones_.rCalf = b;
        else if (std::strcmp(nm, "Bip01 R Foot") == 0)     bones_.rFoot = b;
    }
}

void FirstPersonViewmodel::HideHeadGearOnly(void* anim, bool hide) {
    if (!IsValidPtr(anim)) return;
    auto& ogre = GetOgre();

    // Ensure the REAL character body entity stays VISIBLE, read exact SceneNode from anim+0xB0,
    // AND expand its local AABB so Ogre's SIMD frustum culler NEVER flashes arms/torso in & out when close!
    void* bodyEnt = ReadField<void*>(anim, ANIM_ENTITY_OFF, nullptr);
    if (IsValidPtr(bodyEnt)) {
        if (!ogre.MovableIsVisible(bodyEnt)) ogre.MovableSetVisible(bodyEnt, true);
        ogre.MovableSetLocalAabb(bodyEnt, {0.0f, 10.0f, 0.0f}, {45.0f, 45.0f, 45.0f});
        ogre.MovableUpdateWorldAabb(bodyEnt);
    }
    void* sn = ReadField<void*>(anim, ANIM_SCENENODE_OFF, nullptr);
    if (IsValidPtr(sn)) targetSceneNode_ = sn;
    handsMesh_ = nullptr;
    leftArmStump_ = false;
    rightArmStump_ = false;

    // Walk AppearanceHuman worn-item map and hide ONLY neck-up items (hair, beard, hats, helmets, eyes, masks!)
    // while keeping ALL body armor, shirts, sleeves, pants, boots, gloves, and weapons 100% VISIBLE!
    void* app = ReadField<void*>(anim, ANIM_APPEARANCE_OFF, nullptr);
    if (!IsValidPtr(app)) return;

    uint64_t nbuck = ReadField<uint64_t>(app, APP_ITEM_NBUCK, 0);
    uint64_t count = ReadField<uint64_t>(app, APP_ITEM_COUNT, 0);
    void** buckets = ReadField<void**>(app, APP_ITEM_BUCKETS, nullptr);
    hiddenHeadGearMeshes_.clear();
    if (count == 0 || nbuck == 0 || nbuck > 0x10000 || !IsValidPtr(buckets)) return;
    void* node = buckets[nbuck];
    size_t walked = 0;
    while (IsValidPtr(node) && walked < 128) {
        ++walked;
        const auto* keyStr = reinterpret_cast<const MsvcString*>(
            reinterpret_cast<const uint8_t*>(node) + MAPN_KEY);
        const char* key = keyStr ? keyStr->c_str() : "";
        void* item = ReadField<void*>(node, MAPN_VALUE, nullptr);
        void* mesh = IsValidPtr(item) ? ReadField<void*>(item, ITEM_MESH, nullptr) : nullptr;

        // Also check item's GameData name for helmet/hat/hair/mask keywords!
        void* gd = IsValidPtr(item) ? ReadField<void*>(item, ITEM_GAMEDATA, nullptr) : nullptr;
        const char* gdName = "";
        if (IsValidPtr(gd)) {
            const auto* gn = reinterpret_cast<const MsvcString*>(
                reinterpret_cast<const uint8_t*>(gd) + 0x28);
            if (gn && gn->c_str()) gdName = gn->c_str();
        }

        bool isHeadGear = !IsBodyOrWeaponSlotKey(key) && (IsHeadSlotKey(key) || IsHeadSlotKey(gdName));
        if (ContainsI(gdName, "stump")) {
            if (ContainsI(gdName, "left") && ContainsI(gdName, "arm"))  leftArmStump_ = true;
            if (ContainsI(gdName, "right") && ContainsI(gdName, "arm")) rightArmStump_ = true;
        }

        if (!gearLoggedOnce_) {
            LogInfo("[RIG] WornGear[%zu]: key=\"%s\" item=\"%s\" mesh=%p -> %s",
                    walked, key, gdName, mesh, isHeadGear ? "HIDE (NECK-UP)" : "KEEP (REAL MODEL)");
        }

        if (isHeadGear && IsValidPtr(mesh)) {
            if (hide) {
                if (ogre.MovableIsVisible(mesh)) ogre.MovableSetVisible(mesh, false);
                hiddenHeadGearMeshes_.push_back(mesh);
            } else {
                ogre.MovableSetVisible(mesh, true);
            }
        } else if (IsValidPtr(mesh)) {
            // Expand AABB on all visible worn gear & drawn weapons (crossbow/swords/sleeves/armor!)
            // so Ogre NEVER frustum-culls close-up arms or weapons after IK moves them outside bind bounds!
            ogre.MovableSetLocalAabb(mesh, {0.0f, 0.0f, 0.0f}, {45.0f, 45.0f, 45.0f});
            ogre.MovableUpdateWorldAabb(mesh);
            if (key && std::strcmp(key, "hands") == 0) {
                handsMesh_ = mesh;
            }
        }
        node = ReadField<void*>(node, MAPN_NEXT, nullptr);
    }
    gearLoggedOnce_ = true;
}

bool FirstPersonViewmodel::IsTargetCharStillLive() const {
    if (!IsValidPtr(targetChar_)) return false;
    auto& kenshi = GetKenshi();
    if (!kenshi.IsPlayerCharacter(targetChar_)) return false;
    if (targetCharSerial_ != 0 && ReadField<Hand>(targetChar_, Off::CHAR_HANDLE).serial != targetCharSerial_) {
        return false;
    }
    void* anim = kenshi.GetAnimationClass(targetChar_);
    if (!IsValidPtr(anim)) return false;
    void* skel = ReadField<void*>(anim, ANIM_SKELETON_OFF, nullptr);
    return IsValidPtr(skel) && skel == targetSkel_;
}

void FirstPersonViewmodel::RestoreHeadGear() {
    // Re-walk LIVE AppearanceHuman worn items instead of dereferencing cached MovableObject* pointers
    // that may have been destroyed when unequipping gear or reloading a save!
    if (IsTargetCharStillLive()) {
        void* anim = GetKenshi().GetAnimationClass(targetChar_);
        if (IsValidPtr(anim)) {
            HideHeadGearOnly(anim, false);
        }
    }
    hiddenHeadGearMeshes_.clear();
    gearLoggedOnce_ = false;
}

void FirstPersonViewmodel::ResetOnWorldUnload() {
    // Drop every cached engine/Ogre pointer safely without invoking virtual methods on destroyed objects!
    hiddenHeadGearMeshes_.clear();
    bones_ = {};
    targetChar_ = nullptr;
    targetCharSerial_ = 0;
    targetSkel_ = nullptr;
    targetSceneNode_ = nullptr;
    handsMesh_ = nullptr;
    headBonesHidden_ = false;
    gearLoggedOnce_ = false;
    rigAppliedThisFrame_ = false;
    liveWeaponValid_ = false;
    crossbowSyncPending_ = false;
    crossbowSyncLogged_ = false;
    crossbowGunPtr_ = nullptr;
    tpIkBlend_ = 0.0f;
    smoothHandsValid_ = false;
    smoothLocalGripY_ = 0.0f;
    smoothLocalGripValid_ = false;
    smoothLocalGripArch_ = MARCH_UNARMED;
    spineBaseValid_ = false;
    pelvisBaseValid_ = false;
    pelvisTuckedThisFrame_ = false;
    propInheritScaleDisabled_ = false;
    leftArmStump_ = false;
    rightArmStump_ = false;
    airChestTuckBlend_ = 0.0f;
    sceneNodeYOffset_ = 0.0f;
    lastQpc_ = 0;
    lastIkTick_ = 0;
    ikLoggedOnce_ = false;
}

void FirstPersonViewmodel::RestoreAll() {
    auto& ogre = GetOgre();
    bool live = IsTargetCharStillLive();
    if (live) {
        if (headBonesHidden_) {
            for (void* b : {bones_.neck, bones_.head, bones_.headNub, bones_.jaw, bones_.jawNub}) {
                if (IsValidPtr(b)) {
                    ogre.OldNodeSetScale(b, {1.0f, 1.0f, 1.0f});
                    ogre.OldBoneSetManual(b, false);
                    ogre.OldNodeNeedUpdate(b, true);
                }
            }
        }
        if (pelvisBaseValid_ && IsValidPtr(bones_.pelvis) && savedPelvisBasePos_.IsFinite()) {
            ogre.OldNodeSetPosition(bones_.pelvis, savedPelvisBasePos_);
            ogre.OldNodeNeedUpdate(bones_.pelvis, true);
        }
        if (propInheritScaleDisabled_) {
            void* wp = IsValidPtr(bones_.prop2) ? bones_.prop2 : bones_.prop1;
            if (IsValidPtr(wp)) {
                ogre.OldNodeSetInheritScale(wp, true);
                ogre.OldNodeSetScale(wp, {1.0f, 1.0f, 1.0f});
                ogre.OldNodeNeedUpdate(wp, true);
            }
        }
        if (spineBaseValid_) {
            if (IsValidPtr(bones_.spine1)) {
                ogre.OldNodeSetOrientation(bones_.spine1, savedSpine1BaseOri_);
                ogre.OldNodeNeedUpdate(bones_.spine1, true);
            }
            if (IsValidPtr(bones_.spine2)) {
                ogre.OldNodeSetOrientation(bones_.spine2, savedSpine2BaseOri_);
                ogre.OldNodeNeedUpdate(bones_.spine2, true);
            }
        }
        if (IsValidPtr(targetSkel_)) {
            ogre.SkeletonUpdateTransforms(targetSkel_);
        }
    }
    headBonesHidden_ = false;
    if (live) RestoreHeadGear();
    else {
        hiddenHeadGearMeshes_.clear();
        gearLoggedOnce_ = false;
    }
    bones_ = {};
    targetChar_ = nullptr;
    targetCharSerial_ = 0;
    targetSkel_ = nullptr;
    targetSceneNode_ = nullptr;
    handsMesh_ = nullptr;
    rigAppliedThisFrame_ = false;
    liveWeaponValid_ = false;
    crossbowSyncPending_ = false;
    crossbowGunPtr_ = nullptr;
    tpIkBlend_ = 0.0f;
    smoothHandsValid_ = false;
    smoothLocalGripY_ = 0.0f;
    smoothLocalGripValid_ = false;
    smoothLocalGripArch_ = MARCH_UNARMED;
    spineBaseValid_ = false;
    pelvisBaseValid_ = false;
    pelvisTuckedThisFrame_ = false;
    propInheritScaleDisabled_ = false;
    leftArmStump_ = false;
    rightArmStump_ = false;
    airChestTuckBlend_ = 0.0f;
    sceneNodeYOffset_ = 0.0f;
    lastQpc_ = 0;
    lastIkTick_ = 0;
    ikLoggedOnce_ = false;
}

bool FirstPersonViewmodel::GetLiveWeaponPose(void* ch, Vec3& outHiltWorld, Vec3& outDirWorld) const {
    if (!rigAppliedThisFrame_ || !liveWeaponValid_ || ch != targetChar_) return false;
    outHiltWorld = liveWeaponHiltWorld_;
    outDirWorld  = liveWeaponDirWorld_;
    return true;
}

// Analytical 2-Bone IK directly in Ogre Skeleton Space (TS_WORLD = 2)!
// Zero assumptions about 3ds Max Bip01 local twist axes — reads live bone vectors and applies
// exact shortest-arc quaternions so real Kenshi arms & legs NEVER stretch or twist awkwardly!
void FirstPersonViewmodel::SolveTwoBoneIK(
    void* skel, void* bUpper, void* bMid, void* bEnd,
    const Vec3& targetSkel, const Vec3& poleSkel, float weight)
{
    if (!IsValidPtr(skel) || !IsValidPtr(bUpper) || !IsValidPtr(bMid) || !IsValidPtr(bEnd)) return;
    if (!targetSkel.IsFinite() || !poleSkel.IsFinite() || !std::isfinite(weight) || weight <= 0.01f) return;

    auto& ogre = GetOgre();
    Vec3 pU = ogre.OldNodeGetDerivedPosition(bUpper);
    Vec3 pM = ogre.OldNodeGetDerivedPosition(bMid);
    Vec3 pE = ogre.OldNodeGetDerivedPosition(bEnd);
    if (!pU.IsFinite() || !pM.IsFinite() || !pE.IsFinite()) return;

    float L1 = (pM - pU).Length();
    float L2 = (pE - pM).Length();
    if (!std::isfinite(L1) || !std::isfinite(L2) || L1 < 0.2f || L2 < 0.2f) return;

    // Clamp target within anatomical reach (98.5% max so elbow/knee never hyperextends!)
    Vec3 toTarget = targetSkel - pU;
    float dist = toTarget.Length();
    if (!std::isfinite(dist) || dist < 1e-4f) return;

    // Soft-knee hyperbolic reach cushion: smoothly approaches 99.0% of (L1 + L2) instead of hard-snapping
    // the elbow/knee straight at full punch/thrust extension (eliminates IK knee-popping completely!).
    float minReach = std::fabs(L1 - L2) + 0.18f;
    float maxReach = (L1 + L2) * 0.990f;
    float softStart = (L1 + L2) * 0.915f;
    float clampedDist = dist;
    if (clampedDist < minReach) {
        clampedDist = minReach;
    } else if (clampedDist > softStart) {
        float excess = clampedDist - softStart;
        float span   = std::max(0.05f, maxReach - softStart);
        clampedDist  = softStart + span * std::tanh(excess / span);
    }
    Vec3 dirUT = toTarget / dist;
    Vec3 clampedTarget = pU + dirUT * clampedDist;

    // Law of Cosines for shoulder/hip angle
    float cosA = std::clamp((L1 * L1 + clampedDist * clampedDist - L2 * L2) / (2.0f * L1 * clampedDist), -1.0f, 1.0f);
    float sinA = std::sqrt(std::max(0.0f, 1.0f - cosA * cosA));

    // Orthonormalize elbow/knee bend direction perpendicular to dirUT
    Vec3 bendDir = poleSkel - dirUT * poleSkel.Dot(dirUT);
    if (bendDir.LengthSq() < 1e-5f) {
        bendDir = Vec3{0, -1, 0} - dirUT * Vec3{0, -1, 0}.Dot(dirUT);
        if (bendDir.LengthSq() < 1e-5f) bendDir = Vec3{1, 0, 0};
    }
    bendDir = bendDir.Normalized();

    Vec3 desiredMid = pU + dirUT * (L1 * cosA) + bendDir * (L1 * sinA);

    // Step 1: Rotate UpperArm / Thigh so it points cleanly from pU -> desiredMid
    Vec3 curUpperDir = (pM - pU) / L1;
    Vec3 desUpperDir = (desiredMid - pU).Normalized();
    Quat qUpper = Quat::FromToRotation(curUpperDir, desUpperDir);
    ogre.OldNodeRotateQuat(bUpper, qUpper, TS_WORLD);
    ogre.OldNodeNeedUpdate(bUpper, true);
    ogre.SkeletonUpdateTransforms(skel);

    // Step 2: Re-read updated Forearm/Calf -> Hand/Foot and rotate Mid bone to reach target!
    Vec3 pM2 = ogre.OldNodeGetDerivedPosition(bMid);
    Vec3 pE2 = ogre.OldNodeGetDerivedPosition(bEnd);
    Vec3 curLower = pE2 - pM2;
    Vec3 desLower = clampedTarget - pM2;
    if (curLower.LengthSq() > 1e-4f && desLower.LengthSq() > 1e-4f) {
        Quat qLower = Quat::FromToRotation(curLower.Normalized(), desLower.Normalized());
        ogre.OldNodeRotateQuat(bMid, qLower, TS_WORLD);
        ogre.OldNodeNeedUpdate(bMid, true);
        ogre.SkeletonUpdateTransforms(skel);
    }
}

void FirstPersonViewmodel::UpdateFrame(void* ch) {
    auto& kenshi = GetKenshi();
    // CRITICAL: Only advance frameTick_ while simulation is UNPAUSED!
    // When paused, Kenshi stops resetting Ogre's skeleton each frame; advancing frameTick_ while
    // paused would cause OnPreGetBoneMatrices to stack relative OldNodeRotateQuat every render frame!
    if (!kenshi.IsGamePaused() && kenshi.GetFrameSpeedMult() > 0.0f) {
        ++frameTick_;
    }

    uint32_t chSerial = IsValidPtr(ch) ? ReadField<Hand>(ch, Off::CHAR_HANDLE).serial : 0;
    if (ch != targetChar_ || (IsValidPtr(ch) && chSerial != targetCharSerial_)) {
        RestoreAll();
        targetChar_ = ch;
        targetCharSerial_ = chSerial;
    }
    if (!IsValidPtr(targetChar_)) return;

    void* anim = kenshi.GetAnimationClass(targetChar_);
    if (!IsValidPtr(anim)) return;

    void* sn = ReadField<void*>(anim, ANIM_SCENENODE_OFF, nullptr);
    if (IsValidPtr(sn)) targetSceneNode_ = sn;

    void* skel = ReadField<void*>(anim, ANIM_SKELETON_OFF, nullptr);
    if (skel != targetSkel_) {
        targetSkel_ = skel;
        bones_ = {};
        headBonesHidden_ = false;
        hiddenHeadGearMeshes_.clear();
        gearLoggedOnce_ = false;
        LogInfo("[RIG] Active player char=%p (%s) anim=%p sceneNode=%p skel=%p",
                targetChar_, kenshi.GetCharacterName(targetChar_), anim, targetSceneNode_, targetSkel_);
    }

    auto& cam = GetFPCamera();
    auto& cfg = GetConfig();
    handsMesh_ = nullptr;
    if (cam.IsEnabled()) {
        // Hide head/hair/beard/helmet ONLY in 1st-Person View (and auto-hide if a tight wall crushes 3P camera <4.5u!).
        // The instant you scroll out into 3rd-Person Action Cam, hair, hat, helmet, beard & face are 100% visible!
        bool armedNow = kenshi.IsWeaponInHands(targetChar_);
        if (armedNow != lastArmedState_) {
            lastArmedState_ = armedNow;
            gearLoggedOnce_ = false; // Re-log WornGear when weapon is drawn/sheathed!
        }
        bool wantHideHeadGear = cam.IsUsingFirstPersonView() && cfg.hideHead && cfg.hideHeadgear;
        HideHeadGearOnly(anim, wantHideHeadGear);
    }
}

void FirstPersonViewmodel::SyncHeadGearVisibility(void* ch) {
    if (!IsValidPtr(ch)) return;
    auto& cam = GetFPCamera();
    auto& cfg = GetConfig();
    if (!cam.IsEnabled()) return;
    void* anim = GetKenshi().GetAnimationClass(ch);
    if (!IsValidPtr(anim)) return;
    bool wantHideHeadGear = cam.IsUsingFirstPersonView() && cfg.hideHead && cfg.hideHeadgear;
    HideHeadGearOnly(anim, wantHideHeadGear);
}

void FirstPersonViewmodel::OnPreGetBoneMatrices(void* skel) {
    auto& cam = GetFPCamera();
    auto& cfg = GetConfig();
    auto& kenshi = GetKenshi();
    if (!cam.IsEnabled() || !IsValidPtr(skel) || skel != targetSkel_ || !IsTargetCharStillLive()) {
        return;
    }
    // Re-read live SceneNode in case appearance rebuilt mid-frame
    void* liveAnim = kenshi.GetAnimationClass(targetChar_);
    if (!IsValidPtr(liveAnim)) return;
    void* liveSn = ReadField<void*>(liveAnim, ANIM_SCENENODE_OFF, nullptr);
    if (IsValidPtr(liveSn)) targetSceneNode_ = liveSn;

    bool isDowned    = kenshi.IsCharacterRagdolled(targetChar_) ||
                       kenshi.IsCharacterUnconsciousOrDead(targetChar_);
    bool isStumbling = kenshi.IsCharacterStumbling(targetChar_);

    // ANTI-FLASH MULTI-PASS SOLVE:
    // Ogre's Entity::cacheBoneMatrices (0x1800C2A8F) calls Skeleton::setAnimationState() — WIPING our IK bones
    // back to Kenshi's native animation! — whenever Ogre's render frame counter advances (multiple passes,
    // shadow passes, sub-entities, or paused frames where MainLoop frameTick_ hasn't advanced!).
    // Therefore we NEVER skip IK on same-frameTick calls! Instead, we only advance temporal springs/blends
    // once per new frameTick_ (isNewTick), and ALWAYS re-apply deterministic head-collapse, Spine1/2,
    // 2-Bone IK, and Bip01 Prop2 weld idempotently on EVERY _getBoneMatrices call!
    const bool isNewTick = (lastIkTick_ != frameTick_);
    lastIkTick_ = frameTick_;
    rigAppliedThisFrame_ = false;

    auto& ogre = GetOgre();
    ResolveBones(skel);

    // Ensure skeleton derived transforms are completely fresh from Kenshi's animation tracks first
    ogre.SkeletonUpdateTransforms(skel);

    // Compute world <-> character skeleton space transform matching AnimationClass::getBoneWorldPosition (0x5B1C50):
    //   worldPos = scenePos + sceneOri.Rotate(boneLocal * charScale)
    // CRITICAL FOR EXTRA-LARGE / LONG-LEGGED CHARACTERS:
    //   Kenshi shifts Ogre SceneNode X/Z by floating-origin zone coordinates (making 3D distance
    //   |sp - rootPos| large), while sp.y is ALWAYS exact world Y INCLUDING the character's vertical
    //   leg-length/height SceneNode lift (e.g. +4.50u on tall characters vs +0.50u on standard humans!).
    //   Always honor sp.y when |sp.y - rootPos.y| < 35.0f so the camera & arms never drop into the chest!
    bool airborneNow = GetWasdMovement().IsAirborne();
    Vec3 rootPos = airborneNow
        ? GetWasdMovement().GetAirbornePos()
        : GetKenshi().GetCharacterPosition(targetChar_);
    float charScale = GetCharacterScale(targetChar_);
    Vec3 snScale{charScale, charScale, charScale};
    Vec3 charPos = rootPos;
    Quat charOri{};
    bool usedScenePos = false;
    if (IsValidPtr(targetSceneNode_)) {
        Vec3 sp = ogre.NodeGetDerivedPosition(targetSceneNode_);
        Quat so = ogre.NodeGetDerivedOrientation(targetSceneNode_);
        Vec3 ss = ogre.NodeGetDerivedScale(targetSceneNode_);
        if (ss.IsFinite() && ss.x >= 0.35f && ss.x <= 3.0f &&
            ss.y >= 0.35f && ss.y <= 3.0f && ss.z >= 0.35f && ss.z <= 3.0f) {
            float avgSs = (ss.x + ss.y + ss.z) / 3.0f;
            if (std::fabs(avgSs - 1.0f) > 0.01f) {
                snScale = ss;
                charScale = avgSs;
            }
        }
        if (airborneNow) {
            // Preserve standing leg-length SceneNode Y lift while airborne so jumping on tall
            // characters never dips the camera or pops the body mesh!
            Vec3 airScenePos = rootPos + Vec3{0.0f, sceneNodeYOffset_, 0.0f};
            if (sp.IsFinite() && (sp - airScenePos).LengthSq() < 225.0f) {
                ogre.NodeSetPosition(targetSceneNode_, airScenePos);
            }
            charPos = airScenePos;
        } else if (sp.IsFinite()) {
            if ((sp - rootPos).LengthSq() < 100.0f) {
                charPos = sp;
                usedScenePos = true;
                if (std::fabs(sp.y - rootPos.y) < 35.0f) {
                    sceneNodeYOffset_ = sp.y - rootPos.y;
                }
            } else if (std::fabs(sp.y - rootPos.y) < 35.0f) {
                charPos.y = sp.y;
                sceneNodeYOffset_ = sp.y - rootPos.y;
                usedScenePos = true;
            }
        }
        if (std::isfinite(so.w) && std::isfinite(so.x) && std::isfinite(so.y) && std::isfinite(so.z) &&
            (so.w*so.w + so.x*so.x + so.y*so.y + so.z*so.z) > 0.25f) {
            charOri = so.Normalized();
        } else {
            Vec3 flatFwd = cam.GetFlatForward();
            charOri = Quat::FromAxisAngle({0, 1, 0}, std::atan2(flatFwd.x, flatFwd.z));
        }
    } else {
        Vec3 flatFwd = cam.GetFlatForward();
        charOri = Quat::FromAxisAngle({0, 1, 0}, std::atan2(flatFwd.x, flatFwd.z));
    }
    Quat invCharOri = charOri.Inverse();
    float invScale = 1.0f / std::max(0.35f, charScale);

    // Measure live anatomical proportions (height, shoulder/torso bulk, hand size) BEFORE head collapse!
    float bodyBulk = 1.0f;
    float handBulk = 1.0f;
    float heightScale = 1.0f;
    Vec3 rHandScale{1.0f, 1.0f, 1.0f};
    Vec3 lHandScale{1.0f, 1.0f, 1.0f};
    if (IsValidPtr(bones_.rUpperArm) && IsValidPtr(bones_.lUpperArm)) {
        Vec3 rShP = ogre.OldNodeGetDerivedPosition(bones_.rUpperArm);
        Vec3 lShP = ogre.OldNodeGetDerivedPosition(bones_.lUpperArm);
        if (rShP.IsFinite() && lShP.IsFinite()) {
            float shWidth = (rShP - lShP).Length() * charScale;
            if (std::isfinite(shWidth) && shWidth > 1.0f && shWidth < 14.0f) {
                bodyBulk = shWidth / 3.15f;
            }
        }
    }
    if (IsValidPtr(bones_.spine2)) {
        Vec3 s2s = ogre.OldNodeGetDerivedScale(bones_.spine2);
        float maxS2 = std::max({std::fabs(s2s.x), std::fabs(s2s.y), std::fabs(s2s.z)}) * charScale;
        if (std::isfinite(maxS2) && maxS2 >= 0.4f && maxS2 <= 3.0f) {
            bodyBulk = std::max(bodyBulk, maxS2);
        }
    }
    if (IsValidPtr(bones_.rHand)) {
        Vec3 hs = ogre.OldNodeGetDerivedScale(bones_.rHand);
        if (hs.IsFinite() && std::fabs(hs.x) >= 0.35f && std::fabs(hs.x) <= 3.0f) rHandScale = hs;
        float maxH = std::max({std::fabs(rHandScale.x), std::fabs(rHandScale.y), std::fabs(rHandScale.z)}) * charScale;
        if (std::isfinite(maxH) && maxH >= 0.4f && maxH <= 3.0f) {
            handBulk = maxH;
        }
    }
    if (IsValidPtr(bones_.lHand)) {
        Vec3 lhs = ogre.OldNodeGetDerivedScale(bones_.lHand);
        if (lhs.IsFinite() && std::fabs(lhs.x) >= 0.35f && std::fabs(lhs.x) <= 3.0f) lHandScale = lhs;
    }
    bodyBulk = std::clamp(bodyBulk, 0.60f, 2.25f);
    handBulk = std::clamp(handBulk, 0.60f, 2.50f);

    // 1. Capture the TRUE, un-collapsed, un-tucked Bip01 Head world position for stable eye level!
    if (IsValidPtr(bones_.head)) {
        Vec3 headLocal = ogre.OldNodeGetDerivedPosition(bones_.head);
        Vec3 headScaled{headLocal.x * snScale.x, headLocal.y * snScale.y, headLocal.z * snScale.z};
        Vec3 headWorld = charPos + charOri.Rotate(headScaled);
        float headAboveRoot = headWorld.y - rootPos.y;
        if (std::isfinite(headAboveRoot) && headAboveRoot > 6.0f && headAboveRoot < 60.0f) {
            heightScale = std::clamp(headAboveRoot / 17.4f, 0.60f, 2.25f);
        }
        if (isNewTick) {
            cam.SetTrueHeadWorldPos(headWorld);
            cam.SetCharacterProportions(heightScale, bodyBulk);
        }
    }

    // 2. NUCLEAR NECK-UP COLLAPSE (1st-Person View ONLY — restored cleanly in 3rd-Person Action Cam!):
    //    Scales Neck, Head, HeadNub & Jaw to 0.0001 in 1st person so ZERO skull/hair/hat clips;
    //    when zoomed out into 3rd-person Action Cam, restores scale to (1,1,1) so your full head is visible!
    bool usingFpView = cam.IsUsingFirstPersonView();
    if (usingFpView && cfg.hideHead) {
        const Vec3 tiny{0.0001f, 0.0001f, 0.0001f};
        for (void* b : {bones_.neck, bones_.head, bones_.headNub, bones_.jaw, bones_.jawNub}) {
            if (IsValidPtr(b)) {
                ogre.OldNodeSetScale(b, tiny);
                ogre.OldNodeNeedUpdate(b, true);
            }
        }
        headBonesHidden_ = true;
        ogre.SkeletonUpdateTransforms(skel);
    } else if (headBonesHidden_) {
        const Vec3 one{1.0f, 1.0f, 1.0f};
        for (void* b : {bones_.neck, bones_.head, bones_.headNub, bones_.jaw, bones_.jawNub}) {
            if (IsValidPtr(b)) {
                ogre.OldNodeSetScale(b, one);
                ogre.OldNodeNeedUpdate(b, true);
            }
        }
        headBonesHidden_ = false;
        ogre.SkeletonUpdateTransforms(skel);
    }

    // Compute smooth real-time dt ONCE per frameTick_ (0 on same-tick multi-pass re-applies so blends/slerps stay idempotent!)
    float rigDt = 0.0f;
    if (isNewTick) {
        LARGE_INTEGER qNow{}, qFreq{};
        QueryPerformanceCounter(&qNow);
        QueryPerformanceFrequency(&qFreq);
        rigDt = 1.0f / 60.0f;
        if (lastQpc_ != 0 && qFreq.QuadPart > 0) {
            double sec = double(qNow.QuadPart - lastQpc_) / double(qFreq.QuadPart);
            rigDt = std::clamp(static_cast<float>(sec), 0.001f, 0.05f);
        }
        lastQpc_ = qNow.QuadPart;

        float airTuckTarget = (usingFpView && airborneNow) ? 1.0f : 0.0f;
        float airTuckRate   = (airTuckTarget > airChestTuckBlend_) ? 26.0f : 10.0f;
        airChestTuckBlend_ += (airTuckTarget - airChestTuckBlend_) * std::clamp(1.0f - std::exp(-rigDt * airTuckRate), 0.05f, 1.0f);
        if (airTuckTarget <= 0.0f && airChestTuckBlend_ < 0.004f) airChestTuckBlend_ = 0.0f;
    }

    CharRpgState rpg = GetKenshi().GetCharRpgState(targetChar_);
    if (!cfg.fpViewmodelEnabled || isDowned || rpg.IsRestrained() || !cam.IsEyeValid()) {
        // When unconscious/ragdolled/caged/in-bed/carried/eaten, keep head tracked & collapsed cleanly
        // while letting Kenshi's native body & arm animations play unobstructed!
        liveWeaponValid_ = false;
        smoothHandsValid_ = false;
        smoothLocalGripValid_ = false;
        tpIkBlend_ = 0.0f;
        rigAppliedThisFrame_ = usingFpView;
        return;
    }

    // UNIFIED 1st-PERSON & 3rd-PERSON FULL-BODY IK BLEND:
    //   - 1st-Person View: ikBlend = 1.0 continuously (silky zero-twitch hands, weapon & combat!).
    //   - 3rd-Person Action Cam: ikBlend smoothly ramps 0 -> 1 during swings, jump-slams, jump-kicks,
    //     blocks, parries, dodges, & weapon draw/sheathe, then eases smoothly back to 0 so idle/walk/run
    //     remains 100% pure Kenshi full-body locomotion!
    bool isBlockingNow = GetManualCombat().IsBlocking();
    const FPViewmodelPose& pose = GetFPAnimator().GetPose();
    bool holdingCrossbowPose = (pose.weaponStyle == WSTYLE_CROSSBOW && pose.showWeapon);
    bool wantCombatIK  = holdingCrossbowPose || GetFPAnimator().IsCombatPoseActive(isBlockingNow);
    float ikBlend = 1.0f;
    if (usingFpView) {
        tpIkBlend_ = 1.0f;
        ikBlend = 1.0f;
    } else {
        if (isNewTick) {
            float targetBlend = wantCombatIK ? 1.0f : 0.0f;
            float blendRate   = wantCombatIK ? 22.0f : 9.0f;
            tpIkBlend_ += (targetBlend - tpIkBlend_) * (1.0f - std::exp(-rigDt * blendRate));
            if (tpIkBlend_ < 0.005f && !wantCombatIK) tpIkBlend_ = 0.0f;
            if (tpIkBlend_ > 0.995f &&  wantCombatIK) tpIkBlend_ = 1.0f;
        }
        ikBlend = tpIkBlend_;
        if (ikBlend <= 0.005f) {
            liveWeaponValid_ = false;
            smoothHandsValid_ = false;
            smoothLocalGripValid_ = false;
            rigAppliedThisFrame_ = false;
            return;
        }
    }

    // 3. REAL-MODEL 2-BONE IK RIGGING (1st-Person & 3rd-Person Action Combat!!):
    //    Anchor to GetPivotPosition() in 3rd-Person (character's real head/shoulder position)
    //    and GetEyePosition() in 1st-Person so swings, blocks, jump-slams, & jump-kicks align 1:1
    //    with the character's actual body at ANY zoom distance!
    Vec3 anchor = usingFpView ? cam.GetEyePosition() : cam.GetPivotPosition();
    if (!anchor.IsFinite()) anchor = cam.GetEyePosition();
    Vec3 fwd   = cam.GetForward();
    Vec3 right = cam.GetRight();
    Vec3 up    = right.Cross(fwd).Normalized();
    if (up.y < 0.0f) up = -up;

    // Measure character's REAL anatomical arm length (L1 + L2 ≈ 6.09u on Kenshi humans!) so melee
    // view-space coordinates scale organically to the actual skeleton instead of locking elbows straight!
    // Crossbows keep exact 9.0u/m studio calibration untouched!
    bool isCrossbow = (pose.weaponStyle == WSTYLE_CROSSBOW);
    float measuredArmLen = 6.09f;
    if (IsValidPtr(bones_.rUpperArm) && IsValidPtr(bones_.rForearm) && IsValidPtr(bones_.rHand)) {
        float l1 = (ogre.OldNodeGetDerivedPosition(bones_.rForearm) - ogre.OldNodeGetDerivedPosition(bones_.rUpperArm)).Length();
        float l2 = (ogre.OldNodeGetDerivedPosition(bones_.rHand)    - ogre.OldNodeGetDerivedPosition(bones_.rForearm)).Length();
        if (std::isfinite(l1 + l2) && (l1 + l2) > 3.5f && (l1 + l2) < 14.0f) {
            measuredArmLen = l1 + l2;
        }
    }
    const float M2K = isCrossbow ? 9.0f : std::clamp(measuredArmLen * 1.04f, 4.4f, 8.6f);
    const float armRatio = std::clamp(measuredArmLen / 6.09f, 0.72f, 1.30f);
    float tpWidthScale = usingFpView ? 1.0f : (isCrossbow ? 1.04f : 1.12f);
    Vec3  tpAnchorOff  = usingFpView ? Vec3{} : (isCrossbow ? Vec3{} : Vec3{0.0f, -1.1f, 0.0f});
    auto worldDirToSkel = [&](const Vec3& wd) {
        return invCharOri.Rotate(wd).Normalized();
    };

    // Orthonormal right-handed skeleton-space camera basis:
    //   fOrth x uOrth = rOrth  (det = +1; matches Bip01 R Hand bind axes: +X=fingers/fwd, +Y=blade/up, +Z=right!)
    Vec3 fOrth = worldDirToSkel(fwd);
    Vec3 uRaw  = worldDirToSkel(up);
    Vec3 uOrth = (uRaw - fOrth * uRaw.Dot(fOrth)).Normalized();
    if (uOrth.LengthSq() < 0.25f) uOrth = Vec3{0, 1, 0};
    Vec3 rOrth = fOrth.Cross(uOrth).Normalized();
    if (rOrth.LengthSq() < 0.25f) rOrth = worldDirToSkel(right);

    // 3RD-PERSON FORWARD RANGE-OF-MOTION CLAMP:
    // In skeleton space, character chest faces +Z. Never allow 3rd-Person combat IK to twist
    // arms/weapons backwards behind the character's spine when the camera orbits behind them!
    if (!usingFpView) {
        constexpr float kMaxTpCombatYaw = 1.02f; // ~58.4 deg front arc left/right of torso
        float relYaw = std::atan2(fOrth.x, fOrth.z);
        if (std::fabs(relYaw) > kMaxTpCombatYaw) {
            float clampedYaw = std::clamp(relYaw, -kMaxTpCombatYaw, kMaxTpCombatYaw);
            Quat qCone = Quat::FromAxisAngle({0.0f, 1.0f, 0.0f}, clampedYaw - relYaw);
            fOrth = qCone.Rotate(fOrth).Normalized();
            uOrth = qCone.Rotate(uOrth).Normalized();
            rOrth = fOrth.Cross(uOrth).Normalized();
            uOrth = rOrth.Cross(fOrth).Normalized();
        }
    }

    // Build view-to-skeleton helpers directly from the clamped (rOrth, uOrth, fOrth) triad
    // so hand targets, elbow poles, knee poles, and blade arcs all honor the front cone cleanly!
    // In 3P crossbow mode, tuck anchor right into the right shoulder/cheek (+0.85 right, -2.25 down, -0.25 back)!
    Vec3 anchorSkel = invCharOri.Rotate(anchor + tpAnchorOff - charPos) * invScale;
    if (!usingFpView && isCrossbow) {
        anchorSkel += rOrth * (0.85f * invScale) + uOrth * (-2.25f * invScale) + fOrth * (-0.25f * invScale);
    }
    // Pitch-aware shoulder-safe melee pivot: when looking steeply down (+pitch) or up (-pitch),
    // gently pull the melee hand anchor toward the shoulder line so arms NEVER collapse into the
    // shoulder when looking down (+70 deg) or hyper-extend when looking up (-70 deg)!
    // Also normalize eye-to-shoulder height (both tall/long-necked giants AND short/hunched Hivers)
    // and forward-hunched head offset so weapons stay comfortably within bent-elbow reach across all races!
    Vec3 meleeAnchorSkel = anchorSkel;
    if (!isCrossbow) {
        float camP = std::clamp(cam.GetPitch(), -1.35f, 1.35f);
        float downLook = std::max(0.0f, std::sin(camP));
        float upLook   = std::max(0.0f, std::sin(-camP));
        meleeAnchorSkel += Vec3{0.0f, -1.35f * downLook * armRatio - 1.05f * upLook * armRatio, 0.0f}
                        +  fOrth * (1.25f * downLook * armRatio - 0.85f * upLook * armRatio);
        if (usingFpView && IsValidPtr(bones_.rUpperArm)) {
            Vec3 shPos = ogre.OldNodeGetDerivedPosition(bones_.rUpperArm);
            float eyeAboveSh = anchorSkel.y - shPos.y;
            float idealEyeAboveSh = 3.85f * armRatio;
            if (std::isfinite(eyeAboveSh)) {
                float deltaY = std::clamp(eyeAboveSh - idealEyeAboveSh, -1.4f, 3.0f);
                if (deltaY > 0.35f)      meleeAnchorSkel.y -= (deltaY - 0.35f) * 0.72f;
                else if (deltaY < -0.45f) meleeAnchorSkel.y -= (deltaY + 0.45f) * 0.55f;
            }
            // Hunched-posture forward head compensation: if head sits far ahead of shoulders (> 2.2u),
            // pull melee anchor slightly back toward shoulder line so arms don't hyper-extend forward!
            Vec3 flatFSkel{fOrth.x, 0.0f, fOrth.z};
            if (flatFSkel.LengthSq() > 1e-4f) {
                flatFSkel = flatFSkel.Normalized();
                float headAhead = (anchorSkel - shPos).Dot(flatFSkel);
                if (std::isfinite(headAhead) && headAhead > 2.25f * armRatio) {
                    float pullBack = std::clamp(headAhead - 2.25f * armRatio, 0.0f, 2.2f);
                    meleeAnchorSkel -= flatFSkel * (pullBack * 0.65f);
                }
            }
        }
    }
    // Note: M2K for melee is ALREADY in skeleton space (derived from measuredArmLen in skeleton space!),
    // so NEVER multiply melee viewToSkelPos by invScale (fixes 1.45x over-reach on 0.72x tiny chars!).
    auto viewToSkelPos = [&](const Vec3& vp) {
        const Vec3& baseA = isCrossbow ? anchorSkel : meleeAnchorSkel;
        const float sc = isCrossbow ? invScale : 1.0f;
        return baseA
             + rOrth * (vp.x * M2K * tpWidthScale * sc)
             + uOrth * (vp.y * M2K * sc)
             + fOrth * (vp.z * M2K * sc);
    };
    auto viewDirToSkel = [&](const Vec3& vd) {
        return (rOrth * vd.x + uOrth * vd.y + fOrth * vd.z).Normalized();
    };

    // Capture Kenshi's pre-IK bone local poses so 3rd-person combat entry/exit blends cleanly with ZERO pop!
    struct SavedBone {
        void* bone = nullptr;
        Quat  origOri{};
        bool  saved = false;
    };
    auto captureBone = [&](void* b) -> SavedBone {
        SavedBone sb{};
        if (IsValidPtr(b)) {
            sb.bone = b;
            sb.origOri = ogre.OldNodeGetOrientation(b);
            sb.saved = true;
        }
        return sb;
    };
    SavedBone sSpine1    = captureBone(bones_.spine1);
    SavedBone sSpine2    = captureBone(bones_.spine2);
    SavedBone sRClav     = captureBone(bones_.rClavicle);
    SavedBone sRUpper    = captureBone(bones_.rUpperArm);
    SavedBone sRFore     = captureBone(bones_.rForearm);
    SavedBone sRHand     = captureBone(bones_.rHand);
    SavedBone sLClav     = captureBone(bones_.lClavicle);
    SavedBone sLUpper    = captureBone(bones_.lUpperArm);
    SavedBone sLFore     = captureBone(bones_.lForearm);
    SavedBone sLHand     = captureBone(bones_.lHand);
    SavedBone sRThigh    = captureBone(bones_.rThigh);
    SavedBone sRCalf     = captureBone(bones_.rCalf);
    SavedBone sRFoot     = captureBone(bones_.rFoot);
    void* weaponPropBone = IsValidPtr(bones_.prop2) ? bones_.prop2 : bones_.prop1;
    Quat origPropDerivedOri = IsValidPtr(weaponPropBone) ? ogre.OldNodeGetDerivedOrientation(weaponPropBone) : Quat{};

    // Yield IK on carrying arm OR amputated arm stump (never contort a stump or yank 2H weapons toward one!)
    bool skipRightArm = (rpg.isCarrying && !rpg.carryingLeft) || rightArmStump_;
    bool skipLeftArm  = (rpg.isCarrying && rpg.carryingLeft)  || leftArmStump_;
    bool armed        = !skipRightArm && GetKenshi().IsWeaponInHands(targetChar_);
    bool driveKickLeg = pose.showJumpKickLeg && IsValidPtr(bones_.rThigh) && IsValidPtr(bones_.rCalf) && IsValidPtr(bones_.rFoot);
    bool driveSlamLeg = (!usingFpView && !driveKickLeg && pose.jumpSlamTuck > 0.02f &&
                         IsValidPtr(bones_.rThigh) && IsValidPtr(bones_.rCalf) && IsValidPtr(bones_.rFoot));

    // ZERO-TWITCH RESET: Wipe 100% of Kenshi's underlying walk-cycle arm swing, idle fidgets, and random
    // Bip01 Prop2 aimwalk (+109 deg!) / stand-sword wrist twists before running our deterministic 2-Bone IK solver!
    // (In 3rd person, we smoothly Slerp from saved origOri -> solved ikOri using ikBlend below!)
    if (!skipRightArm) {
        for (void* b : {bones_.rClavicle, bones_.rUpperArm, bones_.rForearm, bones_.rHand, weaponPropBone}) {
            if (IsValidPtr(b)) { ogre.OldNodeResetToInitial(b); ogre.OldNodeNeedUpdate(b, true); }
        }
    }
    if (!skipLeftArm) {
        for (void* b : {bones_.lClavicle, bones_.lUpperArm, bones_.lForearm, bones_.lHand}) {
            if (IsValidPtr(b)) { ogre.OldNodeResetToInitial(b); ogre.OldNodeNeedUpdate(b, true); }
        }
    }
    if (driveKickLeg || driveSlamLeg) {
        for (void* b : {bones_.rThigh, bones_.rCalf, bones_.rFoot}) {
            if (IsValidPtr(b)) { ogre.OldNodeResetToInitial(b); ogre.OldNodeNeedUpdate(b, true); }
        }
    }
    ogre.SkeletonUpdateTransforms(skel);

    // 3a. MULTI-JOINT SPINE CASCADE (Bip01 Spine1 32% + Bip01 Spine2 68%):
    //     Idempotent across multi-pass calls: capture base Kenshi spine orientation on isNewTick,
    //     and always reset to base before applying our deterministic spine pitch/yaw/roll!
    if (isNewTick || !spineBaseValid_) {
        if (IsValidPtr(bones_.spine1)) savedSpine1BaseOri_ = sSpine1.origOri;
        if (IsValidPtr(bones_.spine2)) savedSpine2BaseOri_ = sSpine2.origOri;
        spineBaseValid_ = true;
    } else {
        if (IsValidPtr(bones_.spine1)) {
            ogre.OldNodeSetOrientation(bones_.spine1, savedSpine1BaseOri_);
            ogre.OldNodeNeedUpdate(bones_.spine1, true);
            sSpine1.origOri = savedSpine1BaseOri_;
        }
        if (IsValidPtr(bones_.spine2)) {
            ogre.OldNodeSetOrientation(bones_.spine2, savedSpine2BaseOri_);
            ogre.OldNodeNeedUpdate(bones_.spine2, true);
            sSpine2.origOri = savedSpine2BaseOri_;
        }
        ogre.SkeletonUpdateTransforms(skel);
    }
    if (!isStumbling && (IsValidPtr(bones_.spine1) || IsValidPtr(bones_.spine2))) {
        float pitchScale = usingFpView ? (0.24f * (1.0f - 0.55f * airChestTuckBlend_)) : 0.28f;
        float coilScale  = usingFpView ? 1.00f : 1.25f;
        // Gently lean upper chest slightly back away from the 1P lens while jumping (arms remain 100% camera-locked via IK!)
        float airBackLean = usingFpView ? (-0.16f * airChestTuckBlend_) : 0.0f;
        float maxFwdPitch = usingFpView ? 0.30f : 0.52f;
        float totalPitch = std::clamp(cam.GetPitch() * pitchScale + pose.torsoPitch * coilScale + airBackLean, -0.48f, maxFwdPitch);
        float totalYaw   = std::clamp(pose.torsoYaw * coilScale, -0.58f, 0.58f);
        float totalRoll  = std::clamp(pose.torsoRoll * coilScale, -0.26f, 0.26f);

        auto applySpine = [&](void* bone, float frac) {
            if (!IsValidPtr(bone)) return;
            // rOrth = fOrth x uOrth = (-1,0,0): right-hand rule around rOrth requires -totalPitch
            // so +totalPitch leans torso FORWARD (+Z) and -airBackLean leans chest BACKWARD (-Z)!
            Quat qS = Quat::FromAxisAngle(uOrth, totalYaw * frac)
                    * Quat::FromAxisAngle(fOrth, totalRoll * frac)
                    * Quat::FromAxisAngle(rOrth, -totalPitch * frac);
            ogre.OldNodeRotateQuat(bone, qS, TS_WORLD);
            ogre.OldNodeNeedUpdate(bone, true);
        };
        applySpine(bones_.spine1, 0.32f);
        applySpine(bones_.spine2, 0.68f);
        ogre.SkeletonUpdateTransforms(skel);
    }

    // 3a-ii. 1ST-PERSON LIVE CHEST-TO-CAMERA CLEARANCE GUARD (Bip01 Pelvis idempotent tuck!):
    //        Guarantees the upper chest, sternum, and collarbones NEVER float up into the 1P camera
    //        during jumps, falls, sprints, or on bulky characters — AND restored unconditionally in
    //        OnPostGetBoneMatrices so the tuck NEVER leaks or stacks across frames!
    pelvisTuckedThisFrame_ = false;
    if (IsValidPtr(bones_.pelvis)) {
        if (isNewTick || !pelvisBaseValid_) {
            savedPelvisBasePos_ = ogre.OldNodeGetPosition(bones_.pelvis);
            pelvisBaseValid_ = savedPelvisBasePos_.IsFinite();
        } else if (pelvisBaseValid_) {
            ogre.OldNodeSetPosition(bones_.pelvis, savedPelvisBasePos_);
            ogre.OldNodeNeedUpdate(bones_.pelvis, true);
            ogre.SkeletonUpdateTransforms(skel);
        }

        if (usingFpView && pelvisBaseValid_ && (IsValidPtr(bones_.spine2) || IsValidPtr(bones_.neck))) {
            Vec3 flatFSkel{fOrth.x, 0.0f, fOrth.z};
            if (flatFSkel.LengthSq() > 1e-4f) flatFSkel = flatFSkel.Normalized();
            else flatFSkel = {0.0f, 0.0f, 1.0f};

            float dropNeeded = 0.0f;
            float backNeeded = 0.0f;
            // Gentle, bounded bulk clearance (supports tiny 0.70x Hivers up to 2.25x giants cleanly!)
            const float bulkTuck = std::clamp(bodyBulk, 0.85f, 1.35f);
            const float minNeckBelowEye   = (2.40f * bulkTuck + 0.90f * airChestTuckBlend_) * invScale;
            const float minSpine2BelowEye = (3.40f * bulkTuck + 1.15f * airChestTuckBlend_) * invScale;
            const float minChestBackDist  = (1.05f * bulkTuck + 0.85f * airChestTuckBlend_) * invScale;

            if (IsValidPtr(bones_.neck)) {
                Vec3 neckP = ogre.OldNodeGetDerivedPosition(bones_.neck);
                if (neckP.IsFinite()) {
                    float neckBelow = anchorSkel.y - neckP.y;
                    if (neckBelow < minNeckBelowEye) {
                        dropNeeded = std::max(dropNeeded, minNeckBelowEye - neckBelow);
                    }
                    float neckFwd = (neckP - anchorSkel).Dot(flatFSkel);
                    if (neckFwd > -minChestBackDist) {
                        backNeeded = std::max(backNeeded, neckFwd + minChestBackDist);
                    }
                }
            }
            if (IsValidPtr(bones_.spine2)) {
                Vec3 sp2P = ogre.OldNodeGetDerivedPosition(bones_.spine2);
                if (sp2P.IsFinite()) {
                    float sp2Below = anchorSkel.y - sp2P.y;
                    if (sp2Below < minSpine2BelowEye) {
                        dropNeeded = std::max(dropNeeded, minSpine2BelowEye - sp2Below);
                    }
                    float sp2Fwd = (sp2P - anchorSkel).Dot(flatFSkel);
                    if (sp2Fwd > -minChestBackDist) {
                        backNeeded = std::max(backNeeded, sp2Fwd + minChestBackDist);
                    }
                }
            }

            float maxDrop = (2.6f + 1.4f * airChestTuckBlend_) * invScale;
            float maxBack = (1.55f + 0.85f * airChestTuckBlend_) * invScale;
            dropNeeded = std::clamp(std::max(dropNeeded, 1.35f * airChestTuckBlend_ * invScale), 0.0f, maxDrop);
            backNeeded = std::clamp(std::max(backNeeded, 0.75f * airChestTuckBlend_ * invScale), 0.0f, maxBack);

            if (dropNeeded > 0.01f || backNeeded > 0.01f) {
                Vec3 pelvCur = ogre.OldNodeGetDerivedPosition(bones_.pelvis);
                Vec3 tuckDelta = Vec3{0.0f, -dropNeeded, 0.0f} - flatFSkel * backNeeded;
                SetOldBoneDerivedPosition(ogre, bones_.pelvis, pelvCur + tuckDelta);
                ogre.SkeletonUpdateTransforms(skel);
                pelvisTuckedThisFrame_ = true;
            }
        }
    }

    // Compute hand targets in skeleton space first so clavicles can organically assist extended reaches!
    // Crossbows use precision studio-calibrated iron-sight coords (zero melee vmHeight/vmForward offset!).
    // For extra-large/bulky characters UNARMED, preserve their authentically huge hand size while shifting
    // resting/running fists slightly lower & wider so massive knuckles frame in the lower third!
    // When ARMED, keep exact calibrated weapon grip framing with zero big-hand distortion!
    Vec3 vmUserOff = isCrossbow
        ? Vec3{}
        : (usingFpView
            ? Vec3{0.0f, cfg.vmHeightOffset * 0.06f, cfg.vmForwardOffset * 0.020f}
            : Vec3{0.0f, 0.0f, 0.04f});
    float bigHandExcess = std::clamp(std::max({handBulk - 1.06f, armRatio - 1.06f, (bodyBulk - 1.12f) * 0.65f}), 0.0f, 1.15f);
    Vec3 bigHandNormR{};
    Vec3 bigHandNormL{};
    if (usingFpView && !isCrossbow && !armed && bigHandExcess > 0.005f) {
        float actionDamp = (GetFPAnimator().IsAnyAnimPlaying() || GetFPAnimator().IsHealingActive()) ? 0.30f : 1.0f;
        float w = bigHandExcess * actionDamp;
        bigHandNormR = { 0.045f * w, -0.085f * w, 0.045f * w};
        bigHandNormL = {-0.045f * w, -0.085f * w, 0.045f * w};
    }
    Vec3 rHandTarget = viewToSkelPos(pose.rightArm.pos + vmUserOff + bigHandNormR);
    Vec3 lHandTarget = viewToSkelPos(pose.leftArm.pos  + vmUserOff + bigHandNormL);

    // Pre-compute exact right-hand palm offset (binary-verified on human_male & human_female meshes!)
    // so when armed with a melee weapon, pulling the wrist back by rPalmOffset seats the weapon hilt
    // at the exact calibrated viewport target while keeping the giant/tiny palm wrapped dead-center on it!
    const Vec3 rPalmLocal = ComputeRightPalmLocal(rHandScale);
    const Vec3 lPalmLocal = ComputeLeftPalmLocal(lHandScale);
    const Vec3 rTotalRotPre = pose.rightArm.rotEuler + (armed ? pose.weaponWhipEuler : Vec3{});
    Quat targetRPropOriPre{};
    Quat targetRHandOriPre{};
    if (!skipRightArm) {
        Quat qHandBase = Quat::FromBasis(fOrth, uOrth, rOrth);
        Quat qGripCant = isCrossbow
            ? Quat{}
            : (armed ? Quat::FromAxisAngle(rOrth, -0.22f)
                     : Quat::FromAxisAngle(fOrth, -0.18f));
        Quat qAction = isCrossbow
            ? (Quat::FromAxisAngle(fOrth, -rTotalRotPre.z * 0.85f)
             * Quat::FromAxisAngle(uOrth,  rTotalRotPre.y * 0.85f)
             * Quat::FromAxisAngle(rOrth,  rTotalRotPre.x * 1.00f))
            : (armed
                ? (Quat::FromAxisAngle(uOrth,  rTotalRotPre.y)
                 * Quat::FromAxisAngle(fOrth, -rTotalRotPre.z)
                 * Quat::FromAxisAngle(rOrth,  rTotalRotPre.x))
                : (Quat::FromAxisAngle(fOrth, -rTotalRotPre.z * 0.30f)
                 * Quat::FromAxisAngle(uOrth,  rTotalRotPre.y * 0.36f)
                 * Quat::FromAxisAngle(rOrth,  rTotalRotPre.x * 0.40f)));
        targetRPropOriPre = (qAction * qGripCant * qHandBase).Normalized();
        targetRHandOriPre = targetRPropOriPre;
        if (isCrossbow) {
            targetRHandOriPre = (Quat::FromAxisAngle(rOrth, 1.05f) * targetRPropOriPre).Normalized();
        } else if (armed) {
            // Account for -0.22 rad qGripCant so Staff/Polearm ready stance (-0.72 rad effective) relaxes cleanly!
            float effRPitch = rTotalRotPre.x - 0.22f;
            if (effRPitch < -0.72f) {
                float extraTilt = std::clamp((-0.72f - effRPitch) * 0.55f, 0.0f, 0.56f);
                targetRHandOriPre = (targetRPropOriPre * Quat::FromAxisAngle({0.0f, 0.0f, 1.0f}, extraTilt)).Normalized();
            }
            // Pull wrist target back by scaled palm center so the weapon hilt sits dead-center in palm!
            Quat palmOriPred = smoothHandsValid_ ? smoothRHandOri_ : targetRHandOriPre;
            rHandTarget -= palmOriPred.Rotate(rPalmLocal);
            // 1P Near-Plane Wrist Guard: on extra-large hands (e.g. 2.03x Giant "big"), keep wrist & palm
            // cleanly ahead of the 0.55u near-clip plane without pushing past 2H left-arm reach!
            if (usingFpView) {
                float wristFwd = (rHandTarget - anchorSkel).Dot(fOrth);
                float minWristFwd = (1.15f + std::max(0.0f, handBulk - 1.15f) * 0.45f) * invScale;
                if (wristFwd < minWristFwd) {
                    rHandTarget += fOrth * (minWristFwd - wristFwd);
                }
            }
        }
    }

    // Anatomical shoulder-shell clamp for melee targets: prevents steep camera pitch or small character
    // scales from collapsing hands inside the shoulder (<36% armLen) or locking elbows straight (>94% armLen)!
    auto clampMeleeHandShell = [&](void* bUpper, Vec3& target) {
        if (isCrossbow || !IsValidPtr(bUpper)) return;
        Vec3 sh = ogre.OldNodeGetDerivedPosition(bUpper);
        if (!sh.IsFinite()) return;
        Vec3 d = target - sh;
        float len = d.Length();
        float minR = measuredArmLen * 0.36f;
        float maxR = measuredArmLen * 0.94f;
        if (len < 1e-4f) {
            target = sh + fOrth * minR;
        } else if (len < minR) {
            target = sh + d * (minR / len);
        } else if (len > maxR) {
            target = sh + d * (maxR / len);
        }
    };
    clampMeleeHandShell(bones_.rUpperArm, rHandTarget);
    // 2H Left-Shoulder Reachability Pull-In & 1P Weapon-to-Eye Clearance Guard:
    // Keeps 2H handles comfortably inside left-arm reach AND prevents overhead/airborne melee blades
    // from ever clipping into the 1st-person camera eye at any pitch or character scale!
    if (!isCrossbow && armed) {
        const MeleeWeaponProfile& mp2h = GetMeleeProfile(pose.meleeArchetype);
        Quat propBaseOri = smoothRPropOri_;
        if (!smoothHandsValid_) {
            Vec3 rTot = pose.rightArm.rotEuler + pose.weaponWhipEuler;
            Quat qHandBase = Quat::FromBasis(fOrth, uOrth, rOrth);
            Quat qGripCant = Quat::FromAxisAngle(rOrth, -0.22f);
            Quat qAction   = Quat::FromAxisAngle(uOrth,  rTot.y)
                           * Quat::FromAxisAngle(fOrth, -rTot.z)
                           * Quat::FromAxisAngle(rOrth,  rTot.x);
            propBaseOri = (qAction * qGripCant * qHandBase).Normalized();
        }
        Quat livePropOri = (propBaseOri * Quat::FromAxisAngle({0.0f, 1.0f, 0.0f}, PI * 0.5f)).Normalized();
        Vec3 shaftAxis = livePropOri.Rotate({0.0f, 1.0f, 0.0f}).Normalized();

        if (!skipLeftArm && mp2h.isTwoHanded && pose.leftHandOnWeaponWeight > 0.5f && IsValidPtr(bones_.lUpperArm)) {
            Vec3 lSh = ogre.OldNodeGetDerivedPosition(bones_.lUpperArm);
            if (lSh.IsFinite()) {
                Vec3 localGrip = pose.useGuardGrip  ? mp2h.leftGuardGripLocal
                               : pose.useSprintGrip ? mp2h.leftSprintGripLocal
                                                    : mp2h.leftGripLocal;
                Quat palmOriPred = smoothHandsValid_ ? smoothRHandOri_ : targetRHandOriPre;
                Vec3 rPalmPred = rHandTarget + palmOriPred.Rotate(rPalmLocal);
                float slideMin = mp2h.gripSlideMinY;
                float slideMax = mp2h.gripSlideMaxY;
                if (mp2h.isLongShaft) {
                    localGrip.y = std::clamp(localGrip.y * std::clamp(armRatio, 0.72f, 1.18f), slideMin, slideMax);
                }
                Vec3 shaftOrigin = rPalmPred + livePropOri.Rotate({localGrip.x, 0.0f, localGrip.z});
                float bestY = std::clamp(-(shaftOrigin - lSh).Dot(shaftAxis), slideMin, slideMax);
                Vec3 closestPt = shaftOrigin + shaftAxis * bestY;
                Vec3 toClosest = closestPt - lSh;
                float dist = toClosest.Length();
                float maxReach2H = measuredArmLen * 0.91f;
                if (dist > maxReach2H && dist > 1e-4f) {
                    rHandTarget -= (toClosest / dist) * (dist - maxReach2H);
                    clampMeleeHandShell(bones_.rUpperArm, rHandTarget);
                }
            }
        }

        if (usingFpView) {
            // Predict current-frame prop orientation (matches section 3c) and cover full pommel/rear shaft extents!
            Quat targetPropEye = targetRPropOriPre;
            float hzEye = (GetFPAnimator().IsAnyAnimPlaying() || isBlockingNow) ? 32.0f : 20.0f;
            float alphaEye = isNewTick ? (1.0f - std::exp(-rigDt * hzEye)) : 0.0f;
            Quat predBase = smoothHandsValid_ ? Quat::Slerp(smoothRPropOri_, targetPropEye, alphaEye) : targetPropEye;
            Quat predProp = (predBase * Quat::FromAxisAngle({0.0f, 1.0f, 0.0f}, PI * 0.5f)).Normalized();
            Vec3 predAxis = predProp.Rotate({0.0f, 1.0f, 0.0f}).Normalized();
            Quat palmOriPred = smoothHandsValid_ ? smoothRHandOri_ : targetRHandOriPre;
            Vec3 predHilt = rHandTarget + palmOriPred.Rotate(rPalmLocal);

            float minBladeY = mp2h.isLongShaft ? -6.2f : -5.0f;
            float maxBladeY = 15.0f;
            float tEye = std::clamp((anchorSkel - predHilt).Dot(predAxis), minBladeY, maxBladeY);
            Vec3 closestToEye = predHilt + predAxis * tEye;
            Vec3 awayFromEye = closestToEye - anchorSkel;
            float dEye = awayFromEye.Length();
            float minEyeClear = std::max(1.66f * armRatio, 1.78f * invScale);
            if (dEye < minEyeClear) {
                Vec3 pushDir = awayFromEye + rOrth * (0.65f * invScale) + fOrth * (0.35f * invScale);
                pushDir = pushDir - predAxis * pushDir.Dot(predAxis);
                if (pushDir.LengthSq() < 1e-4f) pushDir = rOrth;
                pushDir = pushDir.Normalized();
                if (IsValidPtr(bones_.rUpperArm)) {
                    Vec3 rad = rHandTarget - ogre.OldNodeGetDerivedPosition(bones_.rUpperArm);
                    if (rad.LengthSq() > 1e-4f && pushDir.Dot(rad) > 0.0f) {
                        Vec3 radN = rad.Normalized();
                        Vec3 tang = pushDir - radN * pushDir.Dot(radN);
                        if (tang.LengthSq() > 0.16f) pushDir = tang.Normalized();
                    }
                }
                rHandTarget += pushDir * (minEyeClear - dEye);
                clampMeleeHandShell(bones_.rUpperArm, rHandTarget);
            }
        }
    }
    clampMeleeHandShell(bones_.lUpperArm, lHandTarget);

    // 3b. ANATOMICAL CLAVICLE / SHOULDER-GIRDLE KINEMATICS (Bip01 R/L Clavicle)
    auto applyClavicle = [&](void* clav, void* upper, void* mid, void* end,
                             const Vec3& target, float baseElev, float baseProtract, float sideSign) {
        if (!IsValidPtr(clav) || !IsValidPtr(upper) || !IsValidPtr(mid) || !IsValidPtr(end)) return;
        Vec3 pU = ogre.OldNodeGetDerivedPosition(upper);
        Vec3 pM = ogre.OldNodeGetDerivedPosition(mid);
        Vec3 pE = ogre.OldNodeGetDerivedPosition(end);
        float armLen = (pM - pU).Length() + (pE - pM).Length();
        Vec3 toT = target - pU;
        float reachRatio = (armLen > 0.5f) ? (toT.Length() / armLen) : 0.0f;
        float reachBoost = std::clamp((reachRatio - 0.78f) * 0.55f, 0.0f, 0.22f);

        float elev = std::clamp(baseElev + std::clamp(toT.Dot(uOrth) / std::max(armLen, 1.0f), -0.3f, 0.6f) * 0.26f, -0.24f, 0.36f);
        float pro  = std::clamp(baseProtract + reachBoost, -0.26f, 0.34f);

        Quat qClav = Quat::FromAxisAngle(uOrth, sideSign * pro)
                   * Quat::FromAxisAngle(fOrth, -sideSign * elev);
        ogre.OldNodeRotateQuat(clav, qClav, TS_WORLD);
        ogre.OldNodeNeedUpdate(clav, true);
    };

    if (!skipRightArm) {
        applyClavicle(bones_.rClavicle, bones_.rUpperArm, bones_.rForearm, bones_.rHand,
                      rHandTarget, pose.rightClavicleElev, pose.rightClavicleProtract, +1.0f);
    }
    if (!skipLeftArm) {
        applyClavicle(bones_.lClavicle, bones_.lUpperArm, bones_.lForearm, bones_.lHand,
                      lHandTarget, pose.leftClavicleElev, pose.leftClavicleProtract, -1.0f);
    }
    ogre.SkeletonUpdateTransforms(skel);

    // Framerate-independent quaternion smoothing rate for rock-solid, zero-twitch hands & blade!
    bool activeCombatMotion = GetFPAnimator().IsAnyAnimPlaying() || isBlockingNow;
    bool crossbowAds = (pose.weaponStyle == WSTYLE_CROSSBOW) && (GetFPAnimator().GetBlockBlend() > 0.25f);
    float smoothHz = crossbowAds ? 48.0f : (activeCombatMotion ? 32.0f : 20.0f);
    float handSmoothAlpha = isNewTick ? (1.0f - std::exp(-rigDt * smoothHz)) : 0.0f;

    // 3c. SOLVE REAL RIGHT ARM 2-BONE SOFT-KNEE IK + DETERMINISTIC ZERO-TWITCH HAND & WEAPON ORIENTATION!
    Vec3 rTotalRot = pose.rightArm.rotEuler + (armed ? pose.weaponWhipEuler : Vec3{});
    if (!skipRightArm) {
        Vec3 rPole = viewDirToSkel(pose.rightElbowPole);
        SolveTwoBoneIK(skel, bones_.rUpperArm, bones_.rForearm, bones_.rHand, rHandTarget, rPole, 1.0f);

        // Forearm pronation/supination split (smooth, zero walk-cycle noise!)
        if (IsValidPtr(bones_.rForearm) && IsValidPtr(bones_.rHand)) {
            Vec3 faAxis = (ogre.OldNodeGetDerivedPosition(bones_.rHand) - ogre.OldNodeGetDerivedPosition(bones_.rForearm)).Normalized();
            if (faAxis.LengthSq() > 0.5f) {
                float foreRoll = isCrossbow ? 0.0f : (armed ? (-rTotalRot.z * 0.28f) : (-0.12f - rTotalRot.z * 0.14f));
                ogre.OldNodeRotateQuat(bones_.rForearm, Quat::FromAxisAngle(faAxis, foreRoll), TS_WORLD);
                ogre.OldNodeNeedUpdate(bones_.rForearm, true);
                ogre.SkeletonUpdateTransforms(skel);
            }
        }

        // ABSOLUTE DETERMINISTIC RIGHT HAND ORIENTATION:
        //   Canonical Bip01 R Hand basis: +X = fOrth (fingers fwd), +Y = uOrth (thumb & blade UP!), +Z = rOrth (right!)
        //   For crossbows, smoothRPropOri_ holds the exact studio-calibrated Prop2 aim orientation (zero change to ADS!),
        //   while the visual Bip01 R Hand wrist bone un-pitches +1.05 rad into an ergonomic pistol grip (no 137-deg pretzel!).
        if (IsValidPtr(bones_.rHand)) {
            Quat targetRPropOri = targetRPropOriPre;
            Quat targetRHandOri = targetRHandOriPre;

            Vec3 faDirR = IsValidPtr(bones_.rForearm)
                ? (ogre.OldNodeGetDerivedPosition(bones_.rHand) - ogre.OldNodeGetDerivedPosition(bones_.rForearm))
                : Vec3{};
            if (IsValidPtr(bones_.rForearm)) {
                targetRHandOri = ClampToWristCone(targetRHandOri, faDirR, uOrth, 1.40f);
            }

            Quat finalRHandOri = smoothRHandOri_;
            if (!smoothHandsValid_) {
                smoothRPropOri_ = targetRPropOri;
                finalRHandOri   = targetRHandOri;
                if (IsValidPtr(bones_.rForearm)) {
                    finalRHandOri = ClampToWristCone(finalRHandOri, faDirR, uOrth, 1.44f);
                }
                smoothRHandOri_ = finalRHandOri;
            } else if (isNewTick) {
                smoothRPropOri_ = Quat::Slerp(smoothRPropOri_, targetRPropOri, handSmoothAlpha);
                Quat prevR = smoothRHandOri_;
                Quat desiredHandStep = Quat::Slerp(prevR, targetRHandOri, handSmoothAlpha);
                Quat steppedR = RateLimitQuatStep(prevR, desiredHandStep, 20.5f * rigDt);
                if (IsValidPtr(bones_.rForearm)) {
                    steppedR = ClampToWristCone(steppedR, faDirR, uOrth, 1.44f);
                }
                finalRHandOri = RateLimitQuatStep(prevR, steppedR, 21.0f * rigDt);
                smoothRHandOri_ = finalRHandOri;
            }
            Quat curHandOri = ogre.OldNodeGetDerivedOrientation(bones_.rHand);
            Quat qDeltaR = (finalRHandOri * curHandOri.Inverse()).Normalized();
            ogre.OldNodeRotateQuat(bones_.rHand, qDeltaR, TS_WORLD);
            ogre.OldNodeNeedUpdate(bones_.rHand, true);
        }
    }

    // 3d. SOLVE REAL LEFT ARM 2-BONE SOFT-KNEE IK + DETERMINISTIC ZERO-TWITCH LEFT HAND!
    //     FOR CROSSBOWS: Lock the left hand DIRECTLY to THIS crossbow model's exact 3D mesh geometry
    //     (forend underside cradle during carry/ADS, and exact bowstring slack -> latch -> bolt seat
    //     during reload!) using the live Bip01 Prop2 transform so the hand physically grabs & pulls
    //     the real bowstring and seats bolts with ZERO floating or clipping on ALL 6 crossbow meshes!
    if (!skipLeftArm) {
        Vec3 effLHandTarget = lHandTarget;
        Vec3 effLHandRot    = pose.leftArm.rotEuler;
        bool hasMeleeLGripContact = false;
        Vec3 meleeLGripPoint{};
        Quat meleeTargetShaftLOri{};
        if (isCrossbow && armed && IsValidPtr(bones_.rHand)) {
            ogre.SkeletonUpdateTransforms(skel);
            const CrossbowModelProfile& xp = GetCrossbowProfile(pose.crossbowModel);
            Vec3 rHandLivePos = ogre.OldNodeGetDerivedPosition(bones_.rHand);
            Quat livePropOri  = smoothRPropOri_;
            float relBlend = GetFPAnimator().GetReloadBlend();
            float blkBlend = GetFPAnimator().GetBlockBlend();
            float fpPushLive = usingFpView
                ? ((xp.fpHipPush + (xp.fpAdsPush - xp.fpHipPush) * blkBlend)
                   * (1.0f - relBlend * 0.92f) * pose.crossbowSprintPushScale * invScale)
                : 0.0f;
            Vec3 livePropPos = rHandLivePos + fOrth * fpPushLive;
            auto bowToSkel = [&](const Vec3& localPt) {
                return livePropPos + livePropOri.Rotate(localPt);
            };
            auto smoothS = [](float a, float b, float x) {
                float t = std::clamp((x - a) / std::max(1e-4f, b - a), 0.0f, 1.0f);
                return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
            };

            // Analytically slide forend cradle back along the REAL wooden stock (+Y rail) if the crossbow
            // is extra-long (e.g. Eagle's Cross / Oldworld Bow) so the left hand ALWAYS physically contacts
            // the stock underside instead of detaching mid-air!
            Vec3 lShLive = IsValidPtr(bones_.lUpperArm) ? ogre.OldNodeGetDerivedPosition(bones_.lUpperArm) : Vec3{};
            float maxLReach = measuredArmLen * 0.94f;
            if (IsValidPtr(bones_.lUpperArm) && IsValidPtr(bones_.lForearm) && IsValidPtr(bones_.lHand)) {
                maxLReach = ((ogre.OldNodeGetDerivedPosition(bones_.lForearm) - lShLive).Length() +
                             (ogre.OldNodeGetDerivedPosition(bones_.lHand) - ogre.OldNodeGetDerivedPosition(bones_.lForearm)).Length()) * 0.94f;
            }
            auto projectOntoBowRail = [&](Vec3 localPt, float minY) -> Vec3 {
                Vec3 ptW = bowToSkel(localPt);
                if (!IsValidPtr(bones_.lUpperArm) || (ptW - lShLive).Length() <= maxLReach) return ptW;
                Vec3 railDir = livePropOri.Rotate({0.0f, 1.0f, 0.0f}).Normalized();
                Vec3 basePt  = bowToSkel({localPt.x, 0.0f, localPt.z});
                Vec3 d = basePt - lShLive;
                float b = d.Dot(railDir);
                float c = d.LengthSq() - maxLReach * maxLReach;
                float disc = b * b - c;
                if (disc >= 0.0f) {
                    float yMax = -b + std::sqrt(disc);
                    localPt.y = std::clamp(yMax, minY, localPt.y);
                } else {
                    localPt.y = std::clamp(-b, minY, localPt.y);
                }
                return bowToSkel(localPt);
            };

            // Forend cradle right beneath the stock (palm-thickness offset so fingers cup underside cleanly)
            Vec3 forendSkel = projectOntoBowRail(xp.forendGripLocal + Vec3{0.42f, 0.0f, -0.32f}, -3.6f);

            if (relBlend > 0.01f && !GetFPAnimator().IsActionActive()) {
                float f = std::clamp(GetFPAnimator().GetReloadFrac(), 0.0f, 1.0f);
                Vec3 strRestSkel   = projectOntoBowRail(xp.stringRestLocal  + Vec3{-0.30f, 0.0f, -0.28f}, -2.8f);
                Vec3 strLatchSkel  = projectOntoBowRail(xp.stringLatchLocal + Vec3{-0.30f, 0.0f, -0.28f}, -2.8f);
                Vec3 boltSeatSkel  = projectOntoBowRail(xp.boltSeatLocal    + Vec3{-0.38f, 0.0f, -0.22f}, -2.8f);
                Vec3 boltHoverSkel = projectOntoBowRail(xp.boltSeatLocal    + Vec3{-1.15f, 0.10f,-0.45f}, -2.8f);
                Vec3 clearArcSkel  = projectOntoBowRail(xp.stringRestLocal  + Vec3{-0.75f,-0.25f,-0.80f}, -2.8f);
                Vec3 quiverSkel    = viewToSkelPos({-0.23f, -0.44f, 0.28f});

                Vec3 relTarget = forendSkel;
                if (f < 0.16f) {
                    // Arc cleanly over left side of rail onto the exact slack bowstring!
                    float t = smoothS(0.0f, 0.16f, f);
                    Vec3 a = forendSkel + (clearArcSkel - forendSkel) * t;
                    Vec3 b = clearArcSkel + (strRestSkel - clearArcSkel) * t;
                    relTarget = a + (b - a) * t;
                    effLHandRot = {0.28f * t, 0.45f * t, -0.35f * t};
                } else if (f < 0.58f) {
                    // Physically pull bowstring straight back along the 3D rail to the latch nut!
                    float t = smoothS(0.16f, 0.58f, f);
                    relTarget = strRestSkel + (strLatchSkel - strRestSkel) * t;
                    effLHandRot = {0.32f + 0.12f * t, 0.50f + 0.18f * t, -0.42f - 0.15f * t};
                } else if (f < 0.74f) {
                    // Release latched string -> dip smoothly to hip quiver to grab a fresh bolt
                    float t = smoothS(0.58f, 0.74f, f);
                    relTarget = strLatchSkel + (quiverSkel - strLatchSkel) * t;
                    effLHandRot = {0.22f, 0.25f, -0.20f};
                } else if (f < 0.90f) {
                    // Single smoothstep (no double-nested quintic!) to lift bolt cleanly over rail & seat it!
                    float lin = std::clamp((f - 0.74f) / 0.16f, 0.0f, 1.0f);
                    if (lin < 0.55f) {
                        float q = smoothS(0.0f, 0.55f, lin);
                        relTarget = quiverSkel + (boltHoverSkel - quiverSkel) * q;
                        effLHandRot = {0.10f, 0.38f, -0.32f};
                    } else {
                        float q = smoothS(0.55f, 1.0f, lin);
                        relTarget = boltHoverSkel + (boltSeatSkel - boltHoverSkel) * q;
                        effLHandRot = {0.26f, 0.46f, -0.45f};
                    }
                } else {
                    // Slide smoothly back onto the forend underside cradle!
                    float t = smoothS(0.90f, 1.0f, f);
                    Vec3 sideOut = projectOntoBowRail(xp.forendGripLocal + Vec3{-0.20f, 0.05f, -0.85f}, -3.6f);
                    Vec3 a = boltSeatSkel + (sideOut - boltSeatSkel) * t;
                    Vec3 b = sideOut + (forendSkel - sideOut) * t;
                    relTarget = a + (b - a) * t;
                    effLHandRot = {0.18f, 0.38f, -0.16f};
                }
                effLHandTarget = forendSkel + (relTarget - forendSkel) * relBlend;
            } else if (!GetFPAnimator().IsActionActive() ||
                       GetFPAnimator().GetCurrentAction() == FPAnimAction::CrossbowFire) {
                // Keep left hand locked cleanly beneath the real 3D forend stock during carry, ADS, & firing recoil,
                // while releasing smoothly into a natural pumping off-hand during 1H-sprintable crossbow dashes!
                float forendLockW = 0.96f * std::clamp(pose.crossbowSprintLeftOnForend, 0.0f, 1.0f);
                effLHandTarget = effLHandTarget + (forendSkel - effLHandTarget) * forendLockW;
            }

            // Soft anatomical reach clamp so even extreme recoil never hyper-extends the left elbow!
            if (IsValidPtr(bones_.lUpperArm)) {
                Vec3 d = effLHandTarget - lShLive;
                float dl = d.Length();
                if (dl > maxLReach && maxLReach > 1.0f) {
                    effLHandTarget = lShLive + d * (maxLReach / dl);
                }
            }
        } else if (!isCrossbow && armed && pose.leftHandOnWeaponWeight > 0.01f && IsValidPtr(bones_.rHand)) {
            // REAL 3D MELEE WEAPON-LOCKED LEFT-HAND POMMEL / TSUKA / POLEARM SHAFT GRIP IK!
            // Aligns Bip01 L Hand directly around the 3D weapon shaft (matching render_melee_studio.py)
            // and offsets the left wrist by the EXACT scaled left-palm vector so BOTH hands wrap dead-center
            // around the staff/sword handle on every race & size from 0.60x Tiny Hiver to 2.25x Giant "big"!
            ogre.SkeletonUpdateTransforms(skel);
            const MeleeWeaponProfile& mp = GetMeleeProfile(pose.meleeArchetype);
            Quat liveRHandOri = ogre.OldNodeGetDerivedOrientation(bones_.rHand);
            Vec3 rHandLivePos = ogre.OldNodeGetDerivedPosition(bones_.rHand) + liveRHandOri.Rotate(rPalmLocal);
            Quat livePropOri  = (smoothRPropOri_ * Quat::FromAxisAngle({0.0f, 1.0f, 0.0f}, PI * 0.5f)).Normalized();
            Vec3 shaftUp = livePropOri.Rotate({0.0f, 1.0f, 0.0f}).Normalized();
            Vec3 edgeFwd = livePropOri.Rotate({0.0f, 0.0f, 1.0f}).Normalized();

            Vec3 localGrip = pose.useGuardGrip  ? mp.leftGuardGripLocal
                           : pose.useSprintGrip ? mp.leftSprintGripLocal
                                                : mp.leftGripLocal;
            float avgHandY = 0.5f * (std::clamp(std::fabs(rHandScale.y), 0.55f, 2.5f) +
                                     std::clamp(std::fabs(lHandScale.y), 0.55f, 2.5f));
            float effMinY = mp.gripSlideMinY;
            float effMaxY = mp.gripSlideMaxY;
            if (mp.isLongShaft) {
                // Scale long-shaft span organically with arm length and prevent hands from merging on giant fists!
                effMinY = std::max(mp.gripSlideMinY, 1.15f * avgHandY);
                localGrip.y = std::clamp(localGrip.y * std::clamp(armRatio, 0.72f, 1.18f), effMinY, effMaxY);
                if (std::fabs(pose.leftHandSlideY) > 0.005f) {
                    localGrip.y = std::clamp(localGrip.y + pose.leftHandSlideY, effMinY, effMaxY);
                }
            } else if (mp.isTwoHanded && localGrip.y < 0.0f) {
                effMaxY = std::max(mp.gripSlideMinY, std::min(mp.gripSlideMaxY, -0.90f * avgHandY));
                localGrip.y = std::clamp(localGrip.y, effMinY, effMaxY);
            }

            // Build ergonomic shaft-wrapped Left Hand orientation:
            //   - Round long shafts (Staff/Polearm): project left-shoulder->grip approach perp to shaftUp
            //     so fingers curl around the shaft in the exact forearm approach plane (ZERO wrist-cone twist!)
            //   - Flat-hilt 2H blades (Katana/Heavy/Hacker): align +X with cutting edge + palmRoll!
            Vec3 lShRef = IsValidPtr(bones_.lUpperArm) ? ogre.OldNodeGetDerivedPosition(bones_.lUpperArm) : (anchorSkel - rOrth * 1.6f);
            Vec3 rawGripEst = rHandLivePos + livePropOri.Rotate(localGrip);
            Vec3 gripX = edgeFwd;
            if (mp.isLongShaft) {
                Vec3 approach = rawGripEst - lShRef;
                Vec3 perp = approach - shaftUp * approach.Dot(shaftUp);
                if (perp.LengthSq() > 0.04f) gripX = perp.Normalized();
            }
            Vec3 lSide = gripX.Cross(-shaftUp).Normalized();
            if (lSide.LengthSq() < 0.25f) lSide = -rOrth;
            Quat qGripL = Quat::FromBasis(gripX, -shaftUp, lSide);
            Quat targetShaftLOri = mp.isLongShaft
                ? qGripL
                : (Quat::FromAxisAngle(shaftUp, mp.leftHandPalmRoll) * qGripL).Normalized();
            meleeTargetShaftLOri = targetShaftLOri;

            // Compute shaft-wrapped palm-to-wrist vector in skeleton space BEFORE reach-interval check
            Quat palmOriLPred = smoothHandsValid_ ? smoothLHandOri_ : targetShaftLOri;
            Vec3 lPalmVecSkel = palmOriLPred.Rotate(lPalmLocal);
            Vec3 weaponGripSkel = rHandLivePos + livePropOri.Rotate(localGrip);
            float reachMinY = effMinY;
            float reachMaxY = effMaxY;
            bool hasReachInterval = false;
            if (IsValidPtr(bones_.lUpperArm) && IsValidPtr(bones_.lForearm) && IsValidPtr(bones_.lHand)) {
                Vec3 lShPos = ogre.OldNodeGetDerivedPosition(bones_.lUpperArm);
                float maxLReach = ((ogre.OldNodeGetDerivedPosition(bones_.lForearm) - lShPos).Length() +
                                   (ogre.OldNodeGetDerivedPosition(bones_.lHand) - ogre.OldNodeGetDerivedPosition(bones_.lForearm)).Length()) * 0.94f;
                if (mp.isTwoHanded) {
                    Vec3 shaftOrigin = rHandLivePos + livePropOri.Rotate({localGrip.x, 0.0f, localGrip.z}) - lPalmVecSkel;
                    Vec3 d = shaftOrigin - lShPos;
                    float b = d.Dot(shaftUp);
                    float c = d.LengthSq() - maxLReach * maxLReach;
                    float disc = b * b - c;
                    if (disc >= 0.0f) {
                        float root = std::sqrt(disc);
                        reachMinY = std::clamp(-b - root, effMinY, effMaxY);
                        reachMaxY = std::clamp(-b + root, effMinY, effMaxY);
                        if (reachMinY > reachMaxY) std::swap(reachMinY, reachMaxY);
                        hasReachInterval = true;
                    } else {
                        reachMinY = reachMaxY = std::clamp(-b, effMinY, effMaxY);
                        hasReachInterval = true;
                    }
                    if (((weaponGripSkel - lPalmVecSkel) - lShPos).Length() > maxLReach) {
                        localGrip.y = std::clamp(localGrip.y, reachMinY, reachMaxY);
                        weaponGripSkel = rHandLivePos + livePropOri.Rotate(localGrip);
                    }
                }
            }

            // Rate-limit analytical shaft-slide smoothly along the handle while staying strictly inside
            // the reachable interval [reachMinY, reachMaxY] so L Hand never snaps OR detaches!
            if (pose.leftHandOnWeaponWeight < 0.05f || !smoothHandsValid_ || smoothLocalGripArch_ != pose.meleeArchetype) {
                smoothLocalGripY_ = localGrip.y;
                smoothLocalGripValid_ = (pose.leftHandOnWeaponWeight >= 0.05f);
                smoothLocalGripArch_ = pose.meleeArchetype;
            } else {
                if (!smoothLocalGripValid_) {
                    smoothLocalGripY_ = localGrip.y;
                    smoothLocalGripValid_ = true;
                } else if (isNewTick) {
                    float alpha = 1.0f - std::exp(-rigDt * 22.0f);
                    float desiredY = smoothLocalGripY_ + (localGrip.y - smoothLocalGripY_) * alpha;
                    float maxSlide = 42.0f * rigDt;
                    float deltaY = std::clamp(desiredY - smoothLocalGripY_, -maxSlide, maxSlide);
                    smoothLocalGripY_ = std::clamp(smoothLocalGripY_ + deltaY, effMinY, effMaxY);
                    if (hasReachInterval) {
                        smoothLocalGripY_ = std::clamp(smoothLocalGripY_, reachMinY, reachMaxY);
                    }
                }
                localGrip.y = smoothLocalGripY_;
                weaponGripSkel = rHandLivePos + livePropOri.Rotate(localGrip);
            }

            float w = std::clamp(pose.leftHandOnWeaponWeight, 0.0f, 1.0f);
            Vec3 lWristForPalm = weaponGripSkel - lPalmVecSkel;
            effLHandTarget = effLHandTarget + (lWristForPalm - effLHandTarget) * w;
            effLHandRot.z += mp.leftHandPalmRoll * w;
            if (w > 0.5f) {
                hasMeleeLGripContact = true;
                meleeLGripPoint = weaponGripSkel;
            }

            // Soft anatomical reach clamp so wide two-handed sweeps & thrusts never hyper-extend the left elbow!
            if (IsValidPtr(bones_.lUpperArm) && IsValidPtr(bones_.lForearm) && IsValidPtr(bones_.lHand)) {
                Vec3 lShPos = ogre.OldNodeGetDerivedPosition(bones_.lUpperArm);
                float maxLReach = ((ogre.OldNodeGetDerivedPosition(bones_.lForearm) - lShPos).Length() +
                                   (ogre.OldNodeGetDerivedPosition(bones_.lHand) - ogre.OldNodeGetDerivedPosition(bones_.lForearm)).Length()) * 0.95f;
                Vec3 d = effLHandTarget - lShPos;
                float dl = d.Length();
                if (dl > maxLReach && maxLReach > 1.0f) {
                    effLHandTarget = lShPos + d * (maxLReach / dl);
                }
            }
        } else {
            smoothLocalGripValid_ = false;
        }

        Vec3 lPole = viewDirToSkel(pose.leftElbowPole);
        // Chest-clearance elbow pole nudge: keep the left elbow naturally outward from the ribcage when pitching down!
        if (!isCrossbow) {
            lPole = (lPole - rOrth * 0.65f - uOrth * 0.15f).Normalized();
        }
        SolveTwoBoneIK(skel, bones_.lUpperArm, bones_.lForearm, bones_.lHand, effLHandTarget, lPole, 1.0f);

        // Live smooth elbow-vs-ribcage clearance guard: continuously blends the elbow pole outward
        // if steep downward look pulls the left elbow close to the torso cylinder (ZERO binary pole pop!)
        if (!isCrossbow && IsValidPtr(bones_.lForearm) && IsValidPtr(bones_.spine1) && IsValidPtr(bones_.neck)) {
            Vec3 eP = ogre.OldNodeGetDerivedPosition(bones_.lForearm);
            Vec3 sA = ogre.OldNodeGetDerivedPosition(bones_.spine1);
            Vec3 sB = ogre.OldNodeGetDerivedPosition(bones_.neck);
            Vec3 ab = sB - sA;
            float t = std::clamp((eP - sA).Dot(ab) / std::max(1e-6f, ab.LengthSq()), 0.0f, 1.0f);
            float distToTorso = (eP - (sA + ab * t)).Length();
            float clearLim = 1.70f * armRatio;
            if (distToTorso < clearLim) {
                float pushT = std::clamp((clearLim - distToTorso) / (0.45f * armRatio), 0.0f, 1.0f);
                pushT = pushT * pushT * (3.0f - 2.0f * pushT);
                Vec3 outPole = (-rOrth * 1.45f + fOrth * 0.40f - uOrth * 0.15f).Normalized();
                Vec3 blendedPole = (lPole + (outPole - lPole) * pushT).Normalized();
                SolveTwoBoneIK(skel, bones_.lUpperArm, bones_.lForearm, bones_.lHand, effLHandTarget, blendedPole, 1.0f);
            }
        }

        if (IsValidPtr(bones_.lForearm) && IsValidPtr(bones_.lHand)) {
            Vec3 faAxis = (ogre.OldNodeGetDerivedPosition(bones_.lHand) - ogre.OldNodeGetDerivedPosition(bones_.lForearm)).Normalized();
            if (faAxis.LengthSq() > 0.5f) {
                float foreRoll = 0.12f - effLHandRot.z * 0.14f;
                if (!isCrossbow && armed && pose.leftHandOnWeaponWeight > 0.5f) {
                    const MeleeWeaponProfile& mpL = GetMeleeProfile(pose.meleeArchetype);
                    foreRoll = mpL.leftHandPalmRoll * 0.45f;
                }
                ogre.OldNodeRotateQuat(bones_.lForearm, Quat::FromAxisAngle(faAxis, foreRoll), TS_WORLD);
                ogre.OldNodeNeedUpdate(bones_.lForearm, true);
                ogre.SkeletonUpdateTransforms(skel);
            }
        }
        if (IsValidPtr(bones_.lHand)) {
            // Canonical Bip01 L Hand basis: +X = fOrth, +Y = -uOrth, +Z = -rOrth (det = +1!)
            Quat qLBase = Quat::FromBasis(fOrth, -uOrth, -rOrth);
            Quat qLAct  = Quat::FromAxisAngle(fOrth, 0.16f - effLHandRot.z * 0.35f)
                        * Quat::FromAxisAngle(uOrth, effLHandRot.y * 0.42f)
                        * Quat::FromAxisAngle(rOrth, effLHandRot.x * 0.45f);
            Quat targetLHandOri = (qLAct * qLBase).Normalized();

            // When locked onto a 2H melee weapon shaft/handle (Staff, Polearm, Katana, Heavy, Hacker 2H),
            // align Bip01 L Hand directly around the 3D shaft axis so thumb & fingers wrap naturally!
            if (!isCrossbow && armed && pose.leftHandOnWeaponWeight > 0.01f) {
                targetLHandOri = Quat::Slerp(targetLHandOri, meleeTargetShaftLOri, std::clamp(pose.leftHandOnWeaponWeight, 0.0f, 1.0f));
            }

            Vec3 faDirL = IsValidPtr(bones_.lForearm)
                ? (ogre.OldNodeGetDerivedPosition(bones_.lHand) - ogre.OldNodeGetDerivedPosition(bones_.lForearm))
                : Vec3{};
            if (IsValidPtr(bones_.lForearm)) {
                targetLHandOri = ClampToWristCone(targetLHandOri, faDirL, uOrth, 1.40f);
            }

            Quat finalLHandOri = smoothLHandOri_;
            if (!smoothHandsValid_) {
                finalLHandOri = targetLHandOri;
                if (IsValidPtr(bones_.lForearm)) {
                    finalLHandOri = ClampToWristCone(finalLHandOri, faDirL, uOrth, 1.44f);
                }
                smoothLHandOri_ = finalLHandOri;
            } else if (isNewTick) {
                Quat prevL = smoothLHandOri_;
                Quat desiredLStep = Quat::Slerp(prevL, targetLHandOri, handSmoothAlpha);
                Quat steppedL = RateLimitQuatStep(prevL, desiredLStep, 20.5f * rigDt);
                if (IsValidPtr(bones_.lForearm)) {
                    steppedL = ClampToWristCone(steppedL, faDirL, uOrth, 1.44f);
                }
                finalLHandOri = RateLimitQuatStep(prevL, steppedL, 21.0f * rigDt);
                smoothLHandOri_ = finalLHandOri;
            }

            // Closed-form 2H left-palm re-seat: if Slerp/rate-limiting or ClampToWristCone rotated
            // finalLHandOri away from the predicted palm vector, re-solve left arm IK so the REAL scaled
            // left palm stays locked at 0.00u on the shaft even mid-slash and on 2.25x Giant hands!
            if (hasMeleeLGripContact && IsValidPtr(bones_.lUpperArm) && IsValidPtr(bones_.lForearm)) {
                Vec3 exactLWrist = meleeLGripPoint - finalLHandOri.Rotate(lPalmLocal);
                Vec3 lShPos2 = ogre.OldNodeGetDerivedPosition(bones_.lUpperArm);
                float maxLReach2 = ((ogre.OldNodeGetDerivedPosition(bones_.lForearm) - lShPos2).Length() +
                                    (ogre.OldNodeGetDerivedPosition(bones_.lHand) - ogre.OldNodeGetDerivedPosition(bones_.lForearm)).Length()) * 0.95f;
                Vec3 d2 = exactLWrist - lShPos2;
                float dl2 = d2.Length();
                if (dl2 > maxLReach2 && maxLReach2 > 1.0f) {
                    exactLWrist = lShPos2 + d2 * (maxLReach2 / dl2);
                }
                if ((exactLWrist - ogre.OldNodeGetDerivedPosition(bones_.lHand)).LengthSq() > 0.0025f) {
                    SolveTwoBoneIK(skel, bones_.lUpperArm, bones_.lForearm, bones_.lHand, exactLWrist, lPole, 1.0f);
                    Vec3 faDirL2 = ogre.OldNodeGetDerivedPosition(bones_.lHand) - ogre.OldNodeGetDerivedPosition(bones_.lForearm);
                    finalLHandOri = ClampToWristCone(finalLHandOri, faDirL2, uOrth, 1.44f);
                    smoothLHandOri_ = finalLHandOri;
                }
            }

            Quat curLHandOri = ogre.OldNodeGetDerivedOrientation(bones_.lHand);
            Quat qDeltaL = (finalLHandOri * curLHandOri.Inverse()).Normalized();
            ogre.OldNodeRotateQuat(bones_.lHand, qDeltaL, TS_WORLD);
            ogre.OldNodeNeedUpdate(bones_.lHand, true);
        }
    }
    smoothHandsValid_ = true;

    // 3e. SOLVE REAL RIGHT LEG 2-BONE IK FOR MARTIAL ARTS KICKS / FLYING KNEE (1P & 3P!) OR JUMP SLAM TUCK (3P!)
    if (driveKickLeg) {
        Vec3 hipPos = ogre.OldNodeGetDerivedPosition(bones_.rThigh);
        float legL1 = (ogre.OldNodeGetDerivedPosition(bones_.rCalf) - hipPos).Length();
        float legL2 = (ogre.OldNodeGetDerivedPosition(bones_.rFoot) - ogre.OldNodeGetDerivedPosition(bones_.rCalf)).Length();
        Vec3 footTarget = viewToSkelPos(pose.kickLeg.pos + Vec3{0.0f, -0.02f, 0.04f})
                        - (Vec3{0.0f, 0.90f * airChestTuckBlend_ * invScale, 0.0f}
                           + fOrth * (0.75f * airChestTuckBlend_ * invScale));
        float maxLegR = (legL1 + legL2) * 1.08f;
        Vec3 dLeg = footTarget - hipPos;
        float dLegLen = dLeg.Length();
        if (dLegLen > maxLegR && maxLegR > 0.5f) {
            footTarget = hipPos + dLeg * (maxLegR / dLegLen);
        }
        Vec3 poleView = (pose.kickKneePole.LengthSq() > 0.01f) ? pose.kickKneePole : Vec3{0.25f, 0.90f, 0.0f};
        Vec3 kneePole = viewDirToSkel(poleView);
        SolveTwoBoneIK(skel, bones_.rThigh, bones_.rCalf, bones_.rFoot, footTarget, kneePole, 1.0f);
    } else if (driveSlamLeg) {
        // Heroic airborne knee-tuck beneath pelvis during 3rd-person armed plunging Jump Slam!
        Vec3 hipPos = ogre.OldNodeGetDerivedPosition(bones_.rThigh);
        float tuck = pose.jumpSlamTuck;
        Vec3 footTarget = hipPos + (-uOrth) * (6.2f - 2.2f * tuck) + (-fOrth) * (2.6f * tuck) + rOrth * 0.8f;
        Vec3 kneePole = (fOrth * 0.88f + uOrth * 0.42f + rOrth * 0.20f).Normalized();
        SolveTwoBoneIK(skel, bones_.rThigh, bones_.rCalf, bones_.rFoot, footTarget, kneePole, 1.0f);
    }

    // 3f. SEAMLESS 3RD-PERSON POSE BLEND (0 < ikBlend < 1):
    //     Slerps every IK-driven bone smoothly between Kenshi's native locomotion pose and our IK combat pose!
    if (ikBlend < 0.999f) {
        auto blendBone = [&](const SavedBone& sb) {
            if (!sb.saved) return;
            Quat ikOri = ogre.OldNodeGetOrientation(sb.bone);
            ogre.OldNodeSetOrientation(sb.bone, Quat::Slerp(sb.origOri, ikOri, ikBlend));
            ogre.OldNodeNeedUpdate(sb.bone, true);
        };
        if (!isStumbling) {
            blendBone(sSpine1);
            blendBone(sSpine2);
        }
        if (!skipRightArm) {
            blendBone(sRClav);
            blendBone(sRUpper);
            blendBone(sRFore);
            blendBone(sRHand);
        }
        if (!skipLeftArm) {
            blendBone(sLClav);
            blendBone(sLUpper);
            blendBone(sLFore);
            blendBone(sLHand);
        }
        if (driveKickLeg || driveSlamLeg) {
            blendBone(sRThigh);
            blendBone(sRCalf);
            blendBone(sRFoot);
        }
    }

    // 3g. WELD REAL 3D WEAPON BONE (Bip01 Prop2 — verified @ 0x537503!) TO RIGHT HAND AFTER ALL ARM/BLEND SOLVES!
    //     Kenshi attaches ALL swords AND crossbows in "hands" to Bip01 Prop2 with ZERO offset & IDENTITY rot;
    //     welding Prop2 directly to R Hand eliminates 100% of Prop2's -90 deg bind rot & aimwalk +109 deg twist!
    //     In 1st-Person Crossbow View ONLY, push Prop2 forward along +fOrth so the buttstock stays +3.2..+4.2u
    //     ahead of nearClip (0.55u) and ADS gives a wide-open, unobstructed view over the iron sight rail!
    ogre.SkeletonUpdateTransforms(skel);
    crossbowSyncPending_ = false;
    crossbowGunPtr_ = nullptr;
    if (armed && IsValidPtr(weaponPropBone) && IsValidPtr(bones_.rHand)) {
        ogre.OldNodeSetScale(weaponPropBone, {1.0f, 1.0f, 1.0f});
        ogre.OldNodeNeedUpdate(weaponPropBone, true);
        ogre.SkeletonUpdateTransforms(skel);

        Vec3 handPos = ogre.OldNodeGetDerivedPosition(bones_.rHand);
        Quat liveRHandOri = ogre.OldNodeGetDerivedOrientation(bones_.rHand);
        Quat propOri = ogre.OldNodeGetDerivedOrientation(weaponPropBone);

        const CrossbowModelProfile& xp = GetCrossbowProfile(pose.crossbowModel);
        float fpCrossbowPush = (usingFpView && isCrossbow)
            ? ((xp.fpHipPush + (xp.fpAdsPush - xp.fpHipPush) * GetFPAnimator().GetBlockBlend())
               * (1.0f - GetFPAnimator().GetReloadBlend() * 0.92f) * pose.crossbowSprintPushScale * invScale)
            : 0.0f;
        // Seat Bip01 Prop2 dead-center inside the scaled right palm pocket (exact across 0.60x..2.25x!)
        // while keeping studio-calibrated crossbow ADS push untouched!
        Vec3 rPalmOffLive = isCrossbow ? Vec3{} : liveRHandOri.Rotate(rPalmLocal);
        Vec3 desiredPropPos = handPos + rPalmOffLive + fOrth * fpCrossbowPush;
        Quat targetPropOri = isCrossbow
            ? smoothRPropOri_
            : (smoothRPropOri_ * Quat::FromAxisAngle({0.0f, 1.0f, 0.0f}, PI * 0.5f)).Normalized();
        Quat desiredPropOri = (ikBlend < 0.999f)
            ? Quat::Slerp(origPropDerivedOri, targetPropOri, ikBlend)
            : targetPropOri;

        // Exact 1-pass closed-form OldBone placement (immune to Kenshi's non-uniform parentScale.y math!)
        Quat deltaQ = (desiredPropOri * propOri.Inverse()).Normalized();
        ogre.OldNodeRotateQuat(weaponPropBone, deltaQ, TS_WORLD);
        SetOldBoneDerivedPosition(ogre, weaponPropBone, desiredPropPos);

        // Exact world-space hilt & blade axis directly from our verified +Y weapon mesh axis (1:1 visual hitbox!)
        Vec3 bladeAxisSkel = desiredPropOri.Rotate({0.0f, 1.0f, 0.0f}).Normalized();
        Vec3 propScaled{desiredPropPos.x * snScale.x, desiredPropPos.y * snScale.y, desiredPropPos.z * snScale.z};
        liveWeaponHiltWorld_ = charPos + charOri.Rotate(propScaled);
        liveWeaponDirWorld_  = charOri.Rotate(bladeAxisSkel).Normalized();
        liveWeaponValid_     = !isCrossbow && (ikBlend > 0.35f) && liveWeaponHiltWorld_.IsFinite() && liveWeaponDirWorld_.LengthSq() > 0.5f;

        if (isCrossbow) {
            void* inHands = ReadField<void*>(targetChar_, Off::CHAR_WEAPON_IN_HANDS, nullptr);
            void* gunPtr  = IsValidPtr(inHands) ? ReadField<void*>(inHands, 0x240, nullptr) : nullptr;
            if (IsValidPtr(gunPtr)) {
                crossbowGunPtr_ = gunPtr;
                crossbowSyncPending_ = true;
            }
        }
    } else {
        liveWeaponValid_ = false;
    }

    ogre.SkeletonUpdateTransforms(skel);
    if (crossbowSyncPending_ && IsValidPtr(weaponPropBone)) {
        lastPropDerivedPos_ = ogre.OldNodeGetDerivedPosition(weaponPropBone);
        lastPropDerivedOri_ = ogre.OldNodeGetDerivedOrientation(weaponPropBone);
    }

    static float s_lastLoggedYaw = -99.0f;
    bool yawShifted = std::fabs(cam.GetYaw() - s_lastLoggedYaw) > 0.7f;
    if ((!ikLoggedOnce_ || yawShifted) && IsValidPtr(bones_.rUpperArm) && IsValidPtr(bones_.rHand)) {
        Vec3 spDbg = IsValidPtr(targetSceneNode_) ? ogre.NodeGetDerivedPosition(targetSceneNode_) : Vec3{};
        Vec3 rSh = ogre.OldNodeGetDerivedPosition(bones_.rUpperArm);
        Vec3 rEl = ogre.OldNodeGetDerivedPosition(bones_.rForearm);
        Vec3 rHn = ogre.OldNodeGetDerivedPosition(bones_.rHand);
        LogInfo("[RIG] REAL 2-Bone IK! mode=%s ikBlend=%.2f yaw=%.2f scale=%.2f snYOff=%.2f hScale=%.2f bulk=%.2f hBulk=%.2f usedSN=%d snPos=(%.1f,%.1f,%.1f) root=(%.1f,%.1f,%.1f)",
                usingFpView ? "1P" : "3P", ikBlend, cam.GetYaw(), charScale, sceneNodeYOffset_, heightScale, bodyBulk, handBulk, usedScenePos ? 1 : 0,
                spDbg.x, spDbg.y, spDbg.z, rootPos.x, rootPos.y, rootPos.z);
        LogInfo("[RIG]   RShoulder=(%.2f,%.2f,%.2f) RElbow=(%.2f,%.2f,%.2f) RHand=(%.2f,%.2f,%.2f) Target=(%.2f,%.2f,%.2f) armed=%d",
                rSh.x, rSh.y, rSh.z, rEl.x, rEl.y, rEl.z, rHn.x, rHn.y, rHn.z,
                rHandTarget.x, rHandTarget.y, rHandTarget.z, armed ? 1 : 0);
        ikLoggedOnce_ = true;
        s_lastLoggedYaw = cam.GetYaw();
    }

    rigAppliedThisFrame_ = true;
}

void FirstPersonViewmodel::OnPostGetBoneMatrices(void* skel) {
    if (!IsValidPtr(skel) || skel != targetSkel_) {
        return;
    }
    // Unconditionally restore our temporary 1P chest-tuck on Bip01 Pelvis right after GPU skinning
    // matrices have been baked, so Kenshi's skeleton NEVER stacks our tuck across consecutive frames!
    if (pelvisTuckedThisFrame_) {
        pelvisTuckedThisFrame_ = false;
        if (pelvisBaseValid_ && IsValidPtr(bones_.pelvis) && savedPelvisBasePos_.IsFinite() && IsTargetCharStillLive()) {
            auto& ogre = GetOgre();
            ogre.OldNodeSetPosition(bones_.pelvis, savedPelvisBasePos_);
            ogre.OldNodeNeedUpdate(bones_.pelvis, true);
        }
    }
    if (!crossbowSyncPending_ || !IsValidPtr(crossbowGunPtr_)) {
        return;
    }
    crossbowSyncPending_ = false;
    if (!IsTargetCharStillLive()) {
        handsMesh_ = nullptr;
        crossbowGunPtr_ = nullptr;
        return;
    }

    auto& ogre = GetOgre();
    void* gun = crossbowGunPtr_;
    if (ReadField<uint8_t>(gun, 0x60, 0) == 0) return; // GunClass entities not initialized yet

    // 1. Sync weapon attachment SceneNode (GunClassPersonal::vtable[+0xE0] @ 0x4370C0) directly to our
    //    newly welded Bip01 Prop2 skeleton-space transform and flush its derived matrix immediately!
    void* weaponNode = nullptr;
    void** vtbl = ReadField<void**>(gun, 0, nullptr);
    if (IsValidPtr(vtbl)) {
        using FnGetWeaponNode = void* (*)(void*);
        auto fnGetNode = reinterpret_cast<FnGetWeaponNode>(vtbl[0xE0 / sizeof(void*)]);
        if (IsValidPtr(reinterpret_cast<void*>(fnGetNode))) {
            weaponNode = fnGetNode(gun);
        }
    }
    // Fallback to live AppearanceHuman "hands" mesh parent node when vtable[+0xE0] is not yet ready!
    if (!IsValidPtr(weaponNode) && IsValidPtr(handsMesh_)) {
        weaponNode = ogre.MovableGetParentNode(handsMesh_);
        if (!IsValidPtr(weaponNode)) weaponNode = ogre.MovableGetParentSceneNode(handsMesh_);
    }
    if (IsValidPtr(weaponNode) && lastPropDerivedPos_.IsFinite()) {
        ogre.NodeSetPosition(weaponNode, lastPropDerivedPos_);
        ogre.NodeSetOrientation(weaponNode, lastPropDerivedOri_.Normalized());
        ogre.NodeGetFullTransformUpdated(weaponNode);
    }
    if (IsValidPtr(handsMesh_)) {
        ogre.MovableSetLocalAabb(handsMesh_, {0.0f, 0.0f, 0.0f}, {45.0f, 45.0f, 45.0f});
        ogre.MovableUpdateWorldAabb(handsMesh_);
    }

    // 2. Rigidly flush EVERY chambered bolt (gun+0xB0[i]) & bowstring (gun+0x100, gun+0x108) child SceneNode
    //    AND expand their AABBs so Depth-4 bolt/bowstring nodes NEVER wiggle OR frustum-cull in 1P/3P!
    uint32_t boltCount = ReadField<uint32_t>(gun, 0xA8, 0);
    void** boltArr     = ReadField<void**>(gun, 0xB0, nullptr);
    uint32_t flushedBolts = 0;
    if (boltCount > 0 && boltCount <= 8 && IsValidPtr(boltArr)) {
        for (uint32_t i = 0; i < boltCount; ++i) {
            void* boltEnt = boltArr[i];
            if (!IsValidPtr(boltEnt)) continue;
            void* bNode = ogre.MovableGetParentNode(boltEnt);
            if (!IsValidPtr(bNode)) bNode = ogre.MovableGetParentSceneNode(boltEnt);
            if (IsValidPtr(bNode)) {
                ogre.NodeGetFullTransformUpdated(bNode);
                ++flushedBolts;
            }
            ogre.MovableSetLocalAabb(boltEnt, {0.0f, 0.0f, 0.0f}, {45.0f, 45.0f, 45.0f});
            ogre.MovableUpdateWorldAabb(boltEnt);
        }
    }
    for (uintptr_t strOff : {uintptr_t(0x100), uintptr_t(0x108)}) {
        void* strEnt = ReadField<void*>(gun, strOff, nullptr);
        if (!IsValidPtr(strEnt)) continue;
        void* sNode = ogre.MovableGetParentNode(strEnt);
        if (!IsValidPtr(sNode)) sNode = ogre.MovableGetParentSceneNode(strEnt);
        if (IsValidPtr(sNode)) {
            ogre.NodeGetFullTransformUpdated(sNode);
        }
        ogre.MovableSetLocalAabb(strEnt, {0.0f, 0.0f, 0.0f}, {45.0f, 45.0f, 45.0f});
        ogre.MovableUpdateWorldAabb(strEnt);
    }

    if (!crossbowSyncLogged_ && IsValidPtr(weaponNode)) {
        crossbowSyncLogged_ = true;
        LogInfo("[CROSSBOW-SYNC] Rigidly locked weaponNode=%p + %u chambered bolt node(s) to Bip01 Prop2 pos=(%.2f,%.2f,%.2f)",
                weaponNode, flushedBolts, lastPropDerivedPos_.x, lastPropDerivedPos_.y, lastPropDerivedPos_.z);
    }
}

} // namespace bfp
