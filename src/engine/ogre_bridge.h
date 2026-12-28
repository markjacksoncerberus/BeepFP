#pragma once
#include "core/math.h"
#include "engine/offsets.h"
#include <cstdint>

namespace bfp {

struct OgreBridge {
    bool initialized = false;

    bool Init();

    // SceneNode / Node transforms
    void NodeSetPosition(void* node, const Vec3& pos) const;
    void NodeSetOrientation(void* node, const Quat& q) const;
    void NodeSetScale(void* node, const Vec3& s) const;
    Vec3 NodeGetDerivedPosition(void* node) const;
    Quat NodeGetDerivedOrientation(void* node) const;
    Vec3 NodeGetDerivedScale(void* node) const;
    void NodeGetFullTransformUpdated(void* node) const;

    // Camera / Frustum (live screen-accurate vectors!)
    void CameraSetFOVy(void* camera, float radians) const;
    void CameraSetNearClip(void* camera, float nearDist) const;
    bool CameraGetViewProj(void* camera, Mat4& outViewProj) const;
    Vec3 CameraGetDerivedDirection(void* camera) const;
    Vec3 CameraGetDerivedRight(void* camera) const;
    Vec3 CameraGetDerivedUp(void* camera) const;

    // Entity / Skeleton / OldBone / MovableObject / SceneNode
    void*    GetEntityUpdateAnimAddress() const;
    void*    GetSkeletonGetBoneMatricesAddress() const;
    void*    EntityGetSkeleton(void* entity) const;
    void     EntityUpdateAnimation(void* entity) const;
    void     SkeletonUpdateTransforms(void* skel) const;
    void     MovableSetVisible(void* movable, bool visible) const;
    bool     MovableIsVisible(void* movable) const;
    void*    MovableGetParentNode(void* movable) const;
    void*    MovableGetParentSceneNode(void* movable) const;
    void     MovableSetLocalAabb(void* movable, const Vec3& center, const Vec3& halfSize) const;
    void     MovableUpdateWorldAabb(void* movable) const;
    void     SceneNodeSetVisible(void* sceneNode, bool visible, bool cascade = true) const;
    uint16_t SkeletonGetNumBones(void* skel) const;
    void*    SkeletonGetBoneByIndex(void* skel, uint16_t idx) const;
    const char* OldNodeGetName(void* oldNode) const;
    void     OldBoneSetManual(void* oldBone, bool manual) const;
    void     OldNodeSetScale(void* oldNode, const Vec3& s) const;
    void     OldNodeSetInheritScale(void* oldNode, bool inherit) const;
    void     OldNodeSetInheritOrientation(void* oldNode, bool inherit) const;
    Vec3     OldNodeGetPosition(void* oldNode) const;
    void     OldNodeSetPosition(void* oldNode, const Vec3& pos) const;
    Quat     OldNodeGetOrientation(void* oldNode) const;
    void     OldNodeSetOrientation(void* oldNode, const Quat& q) const;
    Vec3     OldNodeGetDerivedPosition(void* oldNode) const;
    Quat     OldNodeGetDerivedOrientation(void* oldNode) const;
    Vec3     OldNodeGetDerivedScale(void* oldNode) const;
    void*    OldNodeGetParent(void* oldNode) const;
    Vec3     OldBoneGetPositionalSize(void* oldBone) const;
    Vec3     OldBoneGetSize(void* oldBone) const;
    void     OldNodeRotateQuat(void* oldNode, const Quat& q, int transformSpace) const;
    void     OldNodeNeedUpdate(void* oldNode, bool forceParentUpdate = true) const;
    void     OldNodeResetToInitial(void* oldNode) const;
    void     OldNodeTranslate(void* oldNode, const Vec3& delta, int transformSpace) const;
    void     OldNodePitch(void* oldNode, float radians, int transformSpace) const;
};

OgreBridge& GetOgre();

} // namespace bfp
