#pragma once
#include "core/math.h"
#include "engine/offsets.h"
#include <atomic>

namespace bfp {

class FirstPersonCamera {
public:
    void Toggle();
    void SetEnabled(bool enabled);
    // Drop cached character/camera pointers safely without dereferencing dead world objects on reload/New Game
    void ResetOnWorldUnload();
    // Thread-safe deferred toggle for ImGui / D3D11 Present thread (drained on MainLoop!)
    void QueueSetEnabled(bool enabled) { pendingToggle_.store(enabled ? 1 : 0, std::memory_order_release); }
    void DrainPendingToggle();
    bool IsEnabled() const { return enabled_.load(std::memory_order_acquire); }
    bool IsEyeValid() const { return eyeValid_; }

    // Seamless 1st-Person <-> 3rd-Person Action-RPG Camera state (Schmitt hysteresis prevents wall flutter!)
    static constexpr float kThirdPersonThreshold      = 4.5f;
    static constexpr float kThirdPersonEnterThreshold = 5.0f;
    static constexpr float kThirdPersonExitThreshold  = 3.8f;
    bool  IsThirdPersonAction() const { return IsEnabled() && thirdPersonActive_.load(std::memory_order_acquire); }
    bool  IsUsingFirstPersonView() const { return IsEnabled() && !thirdPersonActive_.load(std::memory_order_acquire); }
    float GetTargetZoomDist() const { return targetZoomDist_; }
    float GetActualZoomDist() const { return actualZoomAtomic_.load(std::memory_order_relaxed); }
    void  SetTargetZoomDist(float dist);

    // Called from mainLoop (input + HUD + viewmodel target sync) and CameraClass::update hook
    void UpdateInput(float dt);
    void ApplyToCamera(void* cameraClass);

    // Called by FPViewmodel right after Ogre updates animations, BEFORE bones are collapsed,
    // so we always capture the true un-collapsed animated head bone world position & live proportions!
    void SetTrueHeadWorldPos(const Vec3& pos);
    void SetCharacterProportions(float heightScale, float bodyBulk);

    // Visceral camera recoil when player takes an unblocked hit or stumbles
    void TriggerStumbleJolt(float strength = 1.0f);

    // FPS Crossbow Iron-Sights & Optical Scope ADS zoom + recoil FOV kick
    void  SetCrossbowAdsTarget(bool aiming) { crossbowAdsTarget_ = aiming; }
    void  SetCrossbowAdsParams(float fovScale, float adsSpeedMult = 1.0f) {
        crossbowAdsFovScale_  = std::clamp(fovScale, 0.12f, 0.95f);
        crossbowAdsSpeedMult_ = std::clamp(adsSpeedMult, 0.50f, 2.25f);
    }
    float GetCrossbowAdsBlend() const { return crossbowAdsBlend_; }
    void  TriggerCrossbowFovKick(float kickDeg = 3.2f) { crossbowFovKick_ = kickDeg; }
    float GetCurrentFovDeg() const { return currentFovDeg_; }

    // Current look orientation & live screen-accurate camera vectors
    float GetYaw() const { return smoothYawAtomic_.load(std::memory_order_relaxed); }
    float GetPitch() const { return smoothPitch_; }
    void  SetYawPitch(float yaw, float pitch);
    Vec3  GetEyePosition() const { return eyePos_; }       // Actual world camera position (eye in 1P, spring-arm in 3P)
    Vec3  GetPivotPosition() const { return pivotPos_; }   // Character eye-level head anchor
    Vec3  GetForward() const { return camFwd_; }
    Vec3  GetRight() const { return camRight_; }
    Vec3  GetFlatForward() const;
    Vec3  GetFlatRight() const;

    // Last mouse delta (used by directional combat swings!)
    float GetLastMouseDx() const { return lastDx_; }
    float GetLastMouseDy() const { return lastDy_; }

private:
    std::atomic<bool>  enabled_{false};
    std::atomic<bool>  thirdPersonActive_{false};
    std::atomic<int>   pendingToggle_{-1}; // -1 = none, 0 = disable, 1 = enable
    std::atomic<float> smoothYawAtomic_{0.0f};
    std::atomic<float> actualZoomAtomic_{0.0f};
    void* lastChar_ = nullptr;
    uint32_t lastCharSerial_ = 0;
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float savedThirdPersonPitch_ = 0.45f;
    float savedThirdPersonDist_ = 95.0f;
    float smoothYaw_ = 0.0f;
    float smoothPitch_ = 0.0f;
    float lastDt_ = 1.0f / 60.0f;
    float lastDx_ = 0.0f;
    float lastDy_ = 0.0f;

    // Seamless 1st <-> 3rd person Action-RPG zoom & spring-arm collision state
    float targetZoomDist_ = 0.0f;
    float smoothZoomDist_ = 0.0f;
    float collidedArmLen_ = 0.0f;
    float actualZoomDist_ = 0.0f;
    bool  prevThirdPerson_ = false;
    bool  prevTargetThirdPerson_ = false;

    // Clean Left-Alt solo tap vs hold detection (quick tap toggles World Cam, hold frees cursor!)
    bool  lAltDown_ = false;
    bool  lAltTainted_ = false;
    float lAltHoldSec_ = 0.0f;

    Vec3  pivotPos_{};
    Vec3  eyePos_{};
    bool  eyeValid_ = false;

    Vec3  trueHeadPos_{};
    Vec3  lastHeadOffset_{0.0f, 17.1f, 0.0f};
    float lastHeadLocalFwd_ = 0.85f;
    float charHeightScale_ = 1.0f;
    float charBodyBulk_ = 1.0f;
    float airCamClearance_ = 0.0f;
    bool  trueHeadValid_ = false;
    float stumbleRoll_ = 0.0f;
    float stumblePitchKick_ = 0.0f;
    float stumbleSign_ = 1.0f;
    float downedRoll_ = 0.0f;
    bool  wasDowned_ = false;
    float downedAnchorYaw_ = 0.0f;
    float downedAnchorPitch_ = 0.0f;

    // Crossbow Iron-Sights & Scope ADS zoom & recoil FOV kick
    bool  crossbowAdsTarget_ = false;
    float crossbowAdsBlend_ = 0.0f;
    float crossbowAdsFovScale_ = 0.56f;
    float crossbowAdsSpeedMult_ = 1.0f;
    float crossbowFovKick_ = 0.0f;
    float currentFovDeg_ = 85.0f;

    // Live camera basis vectors read directly from Ogre::Camera (100% immune to axis/sign inversion!)
    Vec3  camFwd_{0.0f, 0.0f, 1.0f};
    Vec3  camRight_{-1.0f, 0.0f, 0.0f};
};

FirstPersonCamera& GetFPCamera();

} // namespace bfp
