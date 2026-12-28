#pragma once
#include "core/math.h"
#include "viewmodel/melee_profiles.h"
#include <vector>

namespace bfp {

// Real-Model First-Person 2-Bone IK Rig & Neck-Up Hider:
// Keeps the 100% REAL Kenshi character mesh, textures, armor, robotic limbs, clothes,
// and attached 3D weapons VISIBLE, while:
//   1. Making everything from the neck up (Head, Neck, Hair, Beard, Hats, Helmets, Eyes)
//      100% invisible via pre-skinning bone collapse + AppearanceHuman hide + character.hlsl clip.
//   2. Running an analytical 2-Bone IK solver directly on the REAL Ogre::OldSkeletonInstance
//      bones (L/R UpperArm -> Forearm -> Hand, and R Thigh -> Calf -> Foot for Flying Jump Kicks!)
//      RIGHT BEFORE Ogre::Skeleton::_getBoneMatrices uploads GPU skinning matrices!
class FirstPersonViewmodel {
public:
    // Called every frame from main loop to track active player skeleton & hide head-covering gear
    void UpdateFrame(void* ch);

    // Sync headgear visibility immediately on the exact frame 1P<->3P flips (zero 1-frame helmet flash!)
    void SyncHeadGearVisibility(void* ch);

    // Hook callback: runs RIGHT BEFORE Ogre::Skeleton::_getBoneMatrices bakes GPU skinning matrices!
    void OnPreGetBoneMatrices(void* skel);

    // Hook callback: runs RIGHT AFTER Ogre::Skeleton::_getBoneMatrices to rigidly flush crossbow
    // child SceneNodes (chambered bolt & bowstrings) onto the newly welded Bip01 Prop2!
    void OnPostGetBoneMatrices(void* skel);

    // Restore all hidden head gear & bone scales cleanly when exiting FP or switching characters
    void RestoreAll();

    // Drop all cached engine pointers WITHOUT dereferencing (called on save reload / scene teardown!)
    void ResetOnWorldUnload();

    // True once our real IK rig has updated this frame (1st-person OR active 3rd-person combat!)
    bool IsRealRigActive() const { return rigAppliedThisFrame_; }
    float GetThirdPersonBlend() const { return tpIkBlend_; }

    // Exact world-space hilt position & blade axis of the IK-driven 3D weapon (1P & 3P combat!)
    bool GetLiveWeaponPose(void* ch, Vec3& outHiltWorld, Vec3& outDirWorld) const;

private:
    struct BoneHandles {
        void* skel = nullptr;
        void* pelvis = nullptr;
        void* spine1 = nullptr;
        void* spine2 = nullptr;
        void* neck = nullptr;
        void* head = nullptr;
        void* headNub = nullptr;
        void* jaw = nullptr;
        void* jawNub = nullptr;
        void* lClavicle = nullptr;
        void* lUpperArm = nullptr;
        void* lForearm = nullptr;
        void* lHand = nullptr;
        void* rClavicle = nullptr;
        void* rUpperArm = nullptr;
        void* rForearm = nullptr;
        void* rHand = nullptr;
        void* prop1 = nullptr;
        void* prop2 = nullptr;
        void* rThigh = nullptr;
        void* rCalf = nullptr;
        void* rFoot = nullptr;
    };

    void ResolveBones(void* skel);
    void SolveTwoBoneIK(void* skel, void* bUpper, void* bMid, void* bEnd,
                        const Vec3& targetSkel, const Vec3& poleSkel, float weight = 1.0f);
    void HideHeadGearOnly(void* anim, bool hide);
    void RestoreHeadGear();
    bool IsTargetCharStillLive() const;

    void* targetChar_ = nullptr;
    uint32_t targetCharSerial_ = 0;
    void* targetSkel_ = nullptr;
    void* targetSceneNode_ = nullptr;
    void* handsMesh_ = nullptr;
    BoneHandles bones_{};
    bool  headBonesHidden_ = false;
    bool  gearLoggedOnce_ = false;
    bool  lastArmedState_ = false;
    bool  ikLoggedOnce_ = false;
    bool  rigAppliedThisFrame_ = false;
    bool  liveWeaponValid_ = false;
    Vec3  liveWeaponHiltWorld_{};
    Vec3  liveWeaponDirWorld_{0, 1, 0};
    bool  crossbowSyncPending_ = false;
    bool  crossbowSyncLogged_ = false;
    void* crossbowGunPtr_ = nullptr;
    Vec3  lastPropDerivedPos_{};
    Quat  lastPropDerivedOri_{};
    float tpIkBlend_ = 0.0f;
    bool  smoothHandsValid_ = false;
    Quat  smoothRHandOri_{};
    Quat  smoothRPropOri_{};
    Quat  smoothLHandOri_{};
    float smoothLocalGripY_ = 0.0f;
    bool  smoothLocalGripValid_ = false;
    MeleeArchetype smoothLocalGripArch_ = MARCH_UNARMED;
    Quat  savedSpine1BaseOri_{};
    Quat  savedSpine2BaseOri_{};
    bool  spineBaseValid_ = false;
    Vec3  savedPelvisBasePos_{};
    bool  pelvisBaseValid_ = false;
    bool  pelvisTuckedThisFrame_ = false;
    bool  propInheritScaleDisabled_ = false;
    bool  leftArmStump_ = false;
    bool  rightArmStump_ = false;
    float airChestTuckBlend_ = 0.0f;
    float sceneNodeYOffset_ = 0.0f;
    int64_t lastQpc_ = 0;
    uint64_t frameTick_ = 0;
    uint64_t lastIkTick_ = 0;
    std::vector<void*> hiddenHeadGearMeshes_;
};

FirstPersonViewmodel& GetFPViewmodel();

} // namespace bfp
