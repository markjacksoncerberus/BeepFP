#include "engine/ogre_bridge.h"
#include "engine/kenshi_api.h"
#include "core/log.h"
#include <windows.h>

namespace bfp {

namespace {
using FnNodeSetPos3f       = void (*)(void*, float, float, float);
using FnNodeSetOri4f       = void (*)(void*, float, float, float, float);
using FnNodeSetScale3f     = void (*)(void*, float, float, float);
using FnNodeGetDerPos      = Vec3* (*)(void*, Vec3*);
using FnNodeGetDerOri      = Quat* (*)(void*, Quat*);
using FnNodeGetDerScale    = Vec3* (*)(void*, Vec3*);
using FnNodeGetFullXform   = const Mat4* (*)(void*);
using FnCamGetViewMat      = const Mat4* (*)(void*);
using FnCamGetDerVec       = Vec3* (*)(void*, Vec3*);
using FnFrustGetProjMat    = const Mat4* (*)(void*);
using FnFrustSetFOVy       = void (*)(void*, const float*);
using FnFrustSetNearClip   = void (*)(void*, float);
using FnEntGetSkel         = void* (*)(void*);
using FnEntUpdateAnim      = void (*)(void*);
using FnSkelGetBoneMats    = void (*)(void*, void*);
using FnSkelUpdateXforms   = void (*)(void*);
using FnSkelGetNumBones    = uint16_t (*)(void*);
using FnSkelGetBoneIdx     = void* (*)(void*, uint16_t);
using FnOldNodeGetName     = const MsvcString* (*)(void*);
using FnOldBoneSetManual   = void (*)(void*, bool);
using FnOldNodeSetScale3f  = void (*)(void*, float, float, float);
using FnOldNodeSetBool     = void (*)(void*, bool);
using FnOldNodeGetPos      = const Vec3* (*)(void*);
using FnOldNodeGetParent   = void* (*)(void*);
using FnOldNodeSetPos3f    = void (*)(void*, float, float, float);
using FnOldNodeGetOri      = const Quat* (*)(void*);
using FnOldNodeSetOri4f    = void (*)(void*, float, float, float, float);
using FnOldNodeTranslate   = void (*)(void*, const Vec3*, int);
using FnOldNodePitch       = void (*)(void*, const float*, int);
using FnOldNodeRotateQ     = void (*)(void*, const Quat*, int);
using FnOldNodeNeedUpd     = void (*)(void*, bool);
using FnOldNodeResetInit   = void (*)(void*);
using FnMovSetVisible      = void (*)(void*, bool);
using FnMovIsVisible       = bool (*)(void*);
struct OgreAabb {
    Vec3 center;
    Vec3 halfSize;
};
using FnMovGetParentNode   = void* (*)(void*);
using FnMovGetParentSN     = void* (*)(void*);
using FnMovSetLocalAabb    = void (*)(void*, const OgreAabb*);
using FnMovGetWorldAabbUpd = OgreAabb* (*)(void*, OgreAabb*);
using FnSceneNodeSetVis    = void (*)(void*, bool, bool);

struct OgreFns {
    FnNodeSetPos3f       nodeSetPos = nullptr;
    FnNodeSetOri4f       nodeSetOri = nullptr;
    FnNodeSetScale3f     nodeSetScale = nullptr;
    FnNodeGetDerPos      nodeGetDerPos = nullptr;
    FnNodeGetDerOri      nodeGetDerOri = nullptr;
    FnNodeGetDerScale    nodeGetDerScale = nullptr;
    FnNodeGetFullXform   nodeGetFullXformUpd = nullptr;
    FnCamGetViewMat      camGetViewMat = nullptr;
    FnCamGetDerVec       camGetDerDir = nullptr;
    FnCamGetDerVec       camGetDerRight = nullptr;
    FnCamGetDerVec       camGetDerUp = nullptr;
    FnFrustGetProjMat    frustGetProjMat = nullptr;
    FnFrustSetFOVy       frustSetFOVy = nullptr;
    FnFrustSetNearClip   frustSetNearClip = nullptr;
    FnEntGetSkel         entGetSkel = nullptr;
    FnEntUpdateAnim      entUpdateAnim = nullptr;
    FnSkelGetBoneMats    skelGetBoneMats = nullptr;
    FnSkelUpdateXforms   skelUpdateXforms = nullptr;
    FnSkelGetNumBones    skelGetNumBones = nullptr;
    FnSkelGetBoneIdx     skelGetBoneIdx = nullptr;
    FnOldNodeGetName     oldNodeGetName = nullptr;
    FnOldBoneSetManual   oldBoneSetManual = nullptr;
    FnOldNodeSetScale3f  oldNodeSetScale = nullptr;
    FnOldNodeSetBool     oldNodeSetInheritScale = nullptr;
    FnOldNodeSetBool     oldNodeSetInheritOri = nullptr;
    FnOldNodeGetPos      oldNodeGetPos = nullptr;
    FnOldNodeSetPos3f    oldNodeSetPos = nullptr;
    FnOldNodeGetOri      oldNodeGetOri = nullptr;
    FnOldNodeSetOri4f    oldNodeSetOri = nullptr;
    FnOldNodeGetPos      oldNodeGetDerPos = nullptr;
    FnOldNodeGetOri      oldNodeGetDerOri = nullptr;
    FnOldNodeGetPos      oldNodeGetDerScale = nullptr;
    FnOldNodeGetParent   oldNodeGetParent = nullptr;
    FnOldNodeGetPos      oldBoneGetPosSize = nullptr;
    FnOldNodeGetPos      oldBoneGetSize = nullptr;
    FnOldNodeRotateQ     oldNodeRotateQ = nullptr;
    FnOldNodeNeedUpd     oldNodeNeedUpd = nullptr;
    FnOldNodeResetInit   oldNodeResetInit = nullptr;
    FnOldNodeTranslate   oldNodeTranslate = nullptr;
    FnOldNodePitch       oldNodePitch = nullptr;
    FnMovSetVisible      movSetVisible = nullptr;
    FnMovIsVisible       movIsVisible = nullptr;
    FnMovGetParentNode   movGetParentNode = nullptr;
    FnMovGetParentSN     movGetParentSN = nullptr;
    FnMovSetLocalAabb    movSetLocalAabb = nullptr;
    FnMovGetWorldAabbUpd movGetWorldAabbUpd = nullptr;
    FnSceneNodeSetVis    sceneNodeSetVis = nullptr;
};

OgreFns g_fn;
OgreBridge g_ogre;

template <typename T>
void Resolve(HMODULE mod, T& out, const char* sym) {
    out = reinterpret_cast<T>(GetProcAddress(mod, sym));
    if (!out) {
        LogWarn("OgreBridge: missing symbol %s", sym);
    }
}
} // namespace

OgreBridge& GetOgre() { return g_ogre; }

bool OgreBridge::Init() {
    if (initialized) return true;
    HMODULE mod = GetModuleHandleA("OgreMain_x64.dll");
    if (!mod) {
        LogError("OgreBridge: OgreMain_x64.dll not loaded");
        return false;
    }

    Resolve(mod, g_fn.nodeSetPos,              "?setPosition@Node@Ogre@@QEAAXMMM@Z");
    Resolve(mod, g_fn.nodeSetOri,              "?setOrientation@Node@Ogre@@QEAAXMMMM@Z");
    Resolve(mod, g_fn.nodeSetScale,            "?setScale@Node@Ogre@@QEAAXMMM@Z");
    Resolve(mod, g_fn.nodeGetDerPos,           "?_getDerivedPositionUpdated@Node@Ogre@@QEAA?AVVector3@2@XZ");
    if (!g_fn.nodeGetDerPos)
        Resolve(mod, g_fn.nodeGetDerPos,       "?_getDerivedPosition@Node@Ogre@@QEBA?AVVector3@2@XZ");
    Resolve(mod, g_fn.nodeGetDerOri,           "?_getDerivedOrientationUpdated@Node@Ogre@@QEAA?AVQuaternion@2@XZ");
    if (!g_fn.nodeGetDerOri)
        Resolve(mod, g_fn.nodeGetDerOri,       "?_getDerivedOrientation@Node@Ogre@@QEBA?AVQuaternion@2@XZ");
    Resolve(mod, g_fn.nodeGetDerScale,         "?_getDerivedScaleUpdated@Node@Ogre@@QEAA?AVVector3@2@XZ");
    if (!g_fn.nodeGetDerScale)
        Resolve(mod, g_fn.nodeGetDerScale,     "?_getDerivedScale@Node@Ogre@@QEBA?AVVector3@2@XZ");
    Resolve(mod, g_fn.nodeGetFullXformUpd,     "?_getFullTransformUpdated@Node@Ogre@@QEAAAEBVMatrix4@2@XZ");
    Resolve(mod, g_fn.camGetViewMat,           "?getViewMatrix@Camera@Ogre@@UEBAAEBVMatrix4@2@XZ");
    Resolve(mod, g_fn.camGetDerDir,            "?getDerivedDirection@Camera@Ogre@@QEBA?AVVector3@2@XZ");
    Resolve(mod, g_fn.camGetDerRight,          "?getDerivedRight@Camera@Ogre@@QEBA?AVVector3@2@XZ");
    Resolve(mod, g_fn.camGetDerUp,             "?getDerivedUp@Camera@Ogre@@QEBA?AVVector3@2@XZ");
    Resolve(mod, g_fn.frustGetProjMat,         "?getProjectionMatrix@Frustum@Ogre@@UEBAAEBVMatrix4@2@XZ");
    Resolve(mod, g_fn.frustSetFOVy,            "?setFOVy@Frustum@Ogre@@UEAAXAEBVRadian@2@@Z");
    Resolve(mod, g_fn.frustSetNearClip,        "?setNearClipDistance@Frustum@Ogre@@UEAAXM@Z");
    Resolve(mod, g_fn.entGetSkel,              "?getSkeleton@Entity@Ogre@@QEBAPEAVOldSkeletonInstance@2@XZ");
    Resolve(mod, g_fn.entUpdateAnim,           "?_updateAnimation@Entity@Ogre@@QEAAXXZ");
    Resolve(mod, g_fn.skelGetBoneMats,         "?_getBoneMatrices@Skeleton@Ogre@@UEAAXPEAVMatrix4@2@@Z");
    Resolve(mod, g_fn.skelUpdateXforms,        "?_updateTransforms@Skeleton@Ogre@@UEAAXXZ");
    Resolve(mod, g_fn.skelGetNumBones,         "?getNumBones@Skeleton@Ogre@@UEBAGXZ");
    Resolve(mod, g_fn.skelGetBoneIdx,          "?getBone@Skeleton@Ogre@@UEBAPEAVOldBone@2@G@Z");
    Resolve(mod, g_fn.oldNodeGetName,          "?getName@OldNode@Ogre@@QEBAAEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@XZ");
    Resolve(mod, g_fn.oldBoneSetManual,        "?setManuallyControlled@OldBone@Ogre@@QEAAX_N@Z");
    Resolve(mod, g_fn.oldNodeSetScale,         "?setScale@OldNode@Ogre@@UEAAXMMM@Z");
    Resolve(mod, g_fn.oldNodeSetInheritScale,  "?setInheritScale@OldNode@Ogre@@UEAAX_N@Z");
    Resolve(mod, g_fn.oldNodeSetInheritOri,    "?setInheritOrientation@OldNode@Ogre@@UEAAX_N@Z");
    Resolve(mod, g_fn.oldNodeGetPos,           "?getPosition@OldNode@Ogre@@UEBAAEBVVector3@2@XZ");
    Resolve(mod, g_fn.oldNodeSetPos,           "?setPosition@OldNode@Ogre@@UEAAXMMM@Z");
    Resolve(mod, g_fn.oldNodeGetOri,           "?getOrientation@OldNode@Ogre@@UEBAAEBVQuaternion@2@XZ");
    Resolve(mod, g_fn.oldNodeSetOri,           "?setOrientation@OldNode@Ogre@@UEAAXMMMM@Z");
    Resolve(mod, g_fn.oldNodeGetDerPos,        "?_getDerivedPosition@OldNode@Ogre@@UEBAAEBVVector3@2@XZ");
    Resolve(mod, g_fn.oldNodeGetDerOri,        "?_getDerivedOrientation@OldNode@Ogre@@UEBAAEBVQuaternion@2@XZ");
    Resolve(mod, g_fn.oldNodeGetDerScale,      "?_getDerivedScale@OldNode@Ogre@@UEBAAEBVVector3@2@XZ");
    Resolve(mod, g_fn.oldNodeGetParent,        "?getParent@OldNode@Ogre@@UEBAPEAV12@XZ");
    Resolve(mod, g_fn.oldBoneGetPosSize,       "?getBonePositionalSize@OldBone@Ogre@@QEBAAEBVVector3@2@XZ");
    Resolve(mod, g_fn.oldBoneGetSize,          "?getBoneSize@OldBone@Ogre@@QEBAAEBVVector3@2@XZ");
    Resolve(mod, g_fn.oldNodeRotateQ,          "?rotate@OldNode@Ogre@@UEAAXAEBVQuaternion@2@W4TransformSpace@12@@Z");
    Resolve(mod, g_fn.oldNodeNeedUpd,          "?needUpdate@OldNode@Ogre@@UEAAX_N@Z");
    Resolve(mod, g_fn.oldNodeResetInit,        "?resetToInitialState@OldNode@Ogre@@UEAAXXZ");
    Resolve(mod, g_fn.oldNodeTranslate,        "?translate@OldNode@Ogre@@UEAAXAEBVVector3@2@W4TransformSpace@12@@Z");
    Resolve(mod, g_fn.oldNodePitch,            "?pitch@OldNode@Ogre@@UEAAXAEBVRadian@2@W4TransformSpace@12@@Z");
    Resolve(mod, g_fn.movSetVisible,           "?setVisible@MovableObject@Ogre@@QEAAX_N@Z");
    Resolve(mod, g_fn.movIsVisible,            "?isVisible@MovableObject@Ogre@@QEBA_NXZ");
    Resolve(mod, g_fn.movGetParentNode,        "?getParentNode@MovableObject@Ogre@@QEBAPEAVNode@2@XZ");
    Resolve(mod, g_fn.movGetParentSN,          "?getParentSceneNode@MovableObject@Ogre@@QEBAPEAVSceneNode@2@XZ");
    Resolve(mod, g_fn.movSetLocalAabb,         "?setLocalAabb@MovableObject@Ogre@@QEAAXUAabb@2@@Z");
    Resolve(mod, g_fn.movGetWorldAabbUpd,      "?getWorldAabbUpdated@MovableObject@Ogre@@QEAA?AUAabb@2@XZ");
    Resolve(mod, g_fn.sceneNodeSetVis,         "?setVisible@SceneNode@Ogre@@UEAAX_N0@Z");

    initialized = (g_fn.nodeSetPos && g_fn.nodeSetOri && g_fn.camGetViewMat && g_fn.frustGetProjMat);
    LogInfo("OgreBridge initialized: %s", initialized ? "OK" : "PARTIAL/FAILED");
    return initialized;
}

void* OgreBridge::GetEntityUpdateAnimAddress() const {
    return reinterpret_cast<void*>(g_fn.entUpdateAnim);
}

void* OgreBridge::GetSkeletonGetBoneMatricesAddress() const {
    return reinterpret_cast<void*>(g_fn.skelGetBoneMats);
}

void OgreBridge::SkeletonUpdateTransforms(void* skel) const {
    if (IsValidPtr(skel) && g_fn.skelUpdateXforms) g_fn.skelUpdateXforms(skel);
}

void OgreBridge::NodeSetPosition(void* node, const Vec3& pos) const {
    if (IsValidPtr(node) && g_fn.nodeSetPos) g_fn.nodeSetPos(node, pos.x, pos.y, pos.z);
}

void OgreBridge::NodeSetOrientation(void* node, const Quat& q) const {
    if (IsValidPtr(node) && g_fn.nodeSetOri) g_fn.nodeSetOri(node, q.w, q.x, q.y, q.z);
}

void OgreBridge::NodeSetScale(void* node, const Vec3& s) const {
    if (IsValidPtr(node) && g_fn.nodeSetScale) g_fn.nodeSetScale(node, s.x, s.y, s.z);
}

Vec3 OgreBridge::NodeGetDerivedPosition(void* node) const {
    Vec3 out{};
    if (IsValidPtr(node) && g_fn.nodeGetDerPos) g_fn.nodeGetDerPos(node, &out);
    return out;
}

Quat OgreBridge::NodeGetDerivedOrientation(void* node) const {
    Quat out{};
    if (IsValidPtr(node) && g_fn.nodeGetDerOri) g_fn.nodeGetDerOri(node, &out);
    return out;
}

Vec3 OgreBridge::NodeGetDerivedScale(void* node) const {
    Vec3 out{1.0f, 1.0f, 1.0f};
    if (IsValidPtr(node) && g_fn.nodeGetDerScale) g_fn.nodeGetDerScale(node, &out);
    return out;
}

void OgreBridge::NodeGetFullTransformUpdated(void* node) const {
    if (IsValidPtr(node) && g_fn.nodeGetFullXformUpd) g_fn.nodeGetFullXformUpd(node);
}

void OgreBridge::CameraSetFOVy(void* camera, float radians) const {
    if (IsValidPtr(camera) && g_fn.frustSetFOVy) g_fn.frustSetFOVy(camera, &radians);
}

void OgreBridge::CameraSetNearClip(void* camera, float nearDist) const {
    if (IsValidPtr(camera) && g_fn.frustSetNearClip) g_fn.frustSetNearClip(camera, nearDist);
}

bool OgreBridge::CameraGetViewProj(void* camera, Mat4& outViewProj) const {
    if (!IsValidPtr(camera) || !g_fn.camGetViewMat || !g_fn.frustGetProjMat) return false;
    const Mat4* view = g_fn.camGetViewMat(camera);
    const Mat4* proj = g_fn.frustGetProjMat(camera);
    if (!IsValidPtr(view) || !IsValidPtr(proj)) return false;
    outViewProj = (*proj) * (*view);
    return true;
}

Vec3 OgreBridge::CameraGetDerivedDirection(void* camera) const {
    Vec3 out{0, 0, -1};
    if (IsValidPtr(camera) && g_fn.camGetDerDir) g_fn.camGetDerDir(camera, &out);
    return out;
}

Vec3 OgreBridge::CameraGetDerivedRight(void* camera) const {
    Vec3 out{1, 0, 0};
    if (IsValidPtr(camera) && g_fn.camGetDerRight) g_fn.camGetDerRight(camera, &out);
    return out;
}

Vec3 OgreBridge::CameraGetDerivedUp(void* camera) const {
    Vec3 out{0, 1, 0};
    if (IsValidPtr(camera) && g_fn.camGetDerUp) g_fn.camGetDerUp(camera, &out);
    return out;
}

void* OgreBridge::EntityGetSkeleton(void* entity) const {
    return (IsValidPtr(entity) && g_fn.entGetSkel) ? g_fn.entGetSkel(entity) : nullptr;
}

void OgreBridge::EntityUpdateAnimation(void* entity) const {
    if (IsValidPtr(entity) && g_fn.entUpdateAnim) g_fn.entUpdateAnim(entity);
}

void OgreBridge::MovableSetVisible(void* movable, bool visible) const {
    if (IsValidPtr(movable) && g_fn.movSetVisible) g_fn.movSetVisible(movable, visible);
}

bool OgreBridge::MovableIsVisible(void* movable) const {
    return (IsValidPtr(movable) && g_fn.movIsVisible) ? g_fn.movIsVisible(movable) : false;
}

void* OgreBridge::MovableGetParentNode(void* movable) const {
    return (IsValidPtr(movable) && g_fn.movGetParentNode) ? g_fn.movGetParentNode(movable) : nullptr;
}

void* OgreBridge::MovableGetParentSceneNode(void* movable) const {
    return (IsValidPtr(movable) && g_fn.movGetParentSN) ? g_fn.movGetParentSN(movable) : nullptr;
}

void OgreBridge::MovableSetLocalAabb(void* movable, const Vec3& center, const Vec3& halfSize) const {
    if (!IsValidPtr(movable) || !g_fn.movSetLocalAabb) return;
    // Verified @ OgreMain_x64.dll+0x1D75B0: writes SOA mLocalAabb (+0x50) and mLocalRadius (+0x60)
    if (!IsValidPtr(ReadField<void*>(movable, 0x50, nullptr)) ||
        !IsValidPtr(ReadField<void*>(movable, 0x60, nullptr))) {
        return;
    }
    OgreAabb box{center, halfSize};
    g_fn.movSetLocalAabb(movable, &box);
}

void OgreBridge::MovableUpdateWorldAabb(void* movable) const {
    if (!IsValidPtr(movable) || !g_fn.movGetWorldAabbUpd) return;
    // Verified @ OgreMain_x64.dll+0x1D76EF: getWorldAabbUpdated dereferences mParentNode ([rcx+0x28]) unconditionally!
    if (!IsValidPtr(MovableGetParentNode(movable))) return;
    OgreAabb tmp{};
    g_fn.movGetWorldAabbUpd(movable, &tmp);
}

void OgreBridge::SceneNodeSetVisible(void* sceneNode, bool visible, bool cascade) const {
    if (IsValidPtr(sceneNode) && g_fn.sceneNodeSetVis) g_fn.sceneNodeSetVis(sceneNode, visible, cascade);
}

uint16_t OgreBridge::SkeletonGetNumBones(void* skel) const {
    return (IsValidPtr(skel) && g_fn.skelGetNumBones) ? g_fn.skelGetNumBones(skel) : 0;
}

void* OgreBridge::SkeletonGetBoneByIndex(void* skel, uint16_t idx) const {
    return (IsValidPtr(skel) && g_fn.skelGetBoneIdx) ? g_fn.skelGetBoneIdx(skel, idx) : nullptr;
}

const char* OgreBridge::OldNodeGetName(void* oldNode) const {
    if (!IsValidPtr(oldNode) || !g_fn.oldNodeGetName) return "";
    const MsvcString* s = g_fn.oldNodeGetName(oldNode);
    return IsValidPtr(s) ? s->c_str() : "";
}

void OgreBridge::OldBoneSetManual(void* oldBone, bool manual) const {
    if (IsValidPtr(oldBone) && g_fn.oldBoneSetManual) g_fn.oldBoneSetManual(oldBone, manual);
}

void OgreBridge::OldNodeSetScale(void* oldNode, const Vec3& s) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeSetScale) g_fn.oldNodeSetScale(oldNode, s.x, s.y, s.z);
}

void OgreBridge::OldNodeSetInheritScale(void* oldNode, bool inherit) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeSetInheritScale) g_fn.oldNodeSetInheritScale(oldNode, inherit);
}

void OgreBridge::OldNodeSetInheritOrientation(void* oldNode, bool inherit) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeSetInheritOri) g_fn.oldNodeSetInheritOri(oldNode, inherit);
}

Vec3 OgreBridge::OldNodeGetPosition(void* oldNode) const {
    if (!IsValidPtr(oldNode) || !g_fn.oldNodeGetPos) return {};
    const Vec3* p = g_fn.oldNodeGetPos(oldNode);
    return IsValidPtr(p) ? *p : Vec3{};
}

void OgreBridge::OldNodeSetPosition(void* oldNode, const Vec3& pos) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeSetPos) g_fn.oldNodeSetPos(oldNode, pos.x, pos.y, pos.z);
}

Quat OgreBridge::OldNodeGetOrientation(void* oldNode) const {
    if (!IsValidPtr(oldNode) || !g_fn.oldNodeGetOri) return {};
    const Quat* q = g_fn.oldNodeGetOri(oldNode);
    return IsValidPtr(q) ? *q : Quat{};
}

void OgreBridge::OldNodeSetOrientation(void* oldNode, const Quat& q) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeSetOri) g_fn.oldNodeSetOri(oldNode, q.w, q.x, q.y, q.z);
}

Vec3 OgreBridge::OldNodeGetDerivedPosition(void* oldNode) const {
    if (!IsValidPtr(oldNode) || !g_fn.oldNodeGetDerPos) return {};
    const Vec3* p = g_fn.oldNodeGetDerPos(oldNode);
    return IsValidPtr(p) ? *p : Vec3{};
}

Quat OgreBridge::OldNodeGetDerivedOrientation(void* oldNode) const {
    if (!IsValidPtr(oldNode) || !g_fn.oldNodeGetDerOri) return {};
    const Quat* q = g_fn.oldNodeGetDerOri(oldNode);
    return IsValidPtr(q) ? *q : Quat{};
}

Vec3 OgreBridge::OldNodeGetDerivedScale(void* oldNode) const {
    if (!IsValidPtr(oldNode) || !g_fn.oldNodeGetDerScale) return {1.0f, 1.0f, 1.0f};
    const Vec3* s = g_fn.oldNodeGetDerScale(oldNode);
    return (IsValidPtr(s) && s->IsFinite()) ? *s : Vec3{1.0f, 1.0f, 1.0f};
}

void* OgreBridge::OldNodeGetParent(void* oldNode) const {
    return (IsValidPtr(oldNode) && g_fn.oldNodeGetParent) ? g_fn.oldNodeGetParent(oldNode) : nullptr;
}

Vec3 OgreBridge::OldBoneGetPositionalSize(void* oldBone) const {
    if (!IsValidPtr(oldBone) || !g_fn.oldBoneGetPosSize) return {1.0f, 1.0f, 1.0f};
    const Vec3* s = g_fn.oldBoneGetPosSize(oldBone);
    return (IsValidPtr(s) && s->IsFinite()) ? *s : Vec3{1.0f, 1.0f, 1.0f};
}

Vec3 OgreBridge::OldBoneGetSize(void* oldBone) const {
    if (!IsValidPtr(oldBone) || !g_fn.oldBoneGetSize) return {1.0f, 1.0f, 1.0f};
    const Vec3* s = g_fn.oldBoneGetSize(oldBone);
    return (IsValidPtr(s) && s->IsFinite()) ? *s : Vec3{1.0f, 1.0f, 1.0f};
}

void OgreBridge::OldNodeRotateQuat(void* oldNode, const Quat& q, int transformSpace) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeRotateQ) g_fn.oldNodeRotateQ(oldNode, &q, transformSpace);
}

void OgreBridge::OldNodeNeedUpdate(void* oldNode, bool forceParentUpdate) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeNeedUpd) g_fn.oldNodeNeedUpd(oldNode, forceParentUpdate);
}

void OgreBridge::OldNodeResetToInitial(void* oldNode) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeResetInit) g_fn.oldNodeResetInit(oldNode);
}

void OgreBridge::OldNodeTranslate(void* oldNode, const Vec3& delta, int transformSpace) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodeTranslate) g_fn.oldNodeTranslate(oldNode, &delta, transformSpace);
}

void OgreBridge::OldNodePitch(void* oldNode, float radians, int transformSpace) const {
    if (IsValidPtr(oldNode) && g_fn.oldNodePitch) g_fn.oldNodePitch(oldNode, &radians, transformSpace);
}

} // namespace bfp
