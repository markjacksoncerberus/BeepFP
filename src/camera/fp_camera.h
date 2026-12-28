#pragma once
#include "core/math.h"
#include "engine/offsets.h"
#include <algorithm>
#include <atomic>
#include <cmath>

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
        crossbowAdsFovScale_  = std::clamp(fovScale, 0.08f, 0.98f);
        crossbowAdsSpeedMult_ = std::clamp(adsSpeedMult, 0.50f, 2.25f);
    }
    float GetCrossbowAdsBlend() const { return crossbowAdsBlend_; }
    void  TriggerCrossbowFovKick(float kickDeg = 3.2f) { crossbowFovKick_ = kickDeg; }
    float GetCurrentFovDeg() const { return currentFovDeg_; }

    // Crossbow physical recoil climb (smooth damped climb + gentle recovery) & breathing/walking aim sway
    void ApplyRecoilKick(float pitchUpRad, float yawRad) {
        if (!std::isfinite(pitchUpRad)) pitchUpRad = 0.0f;
        if (!std::isfinite(yawRad)) yawRad = 0.0f;
        pitchUpRad = std::clamp(pitchUpRad, -0.35f, 0.35f);
        yawRad     = std::clamp(yawRad, -0.25f, 0.25f);

        // Kenshi Ogre camera convention: negative X-pitch tilts UP, positive tilts DOWN.
        const float minP = IsThirdPersonAction() ? -1.18f : -1.42f;
        const float maxP = IsThirdPersonAction() ?  1.28f :  1.42f;
        const float immPitch = -pitchUpRad * 0.35f;
        const float immYaw   = yawRad * 0.35f;

        pitch_       = std::clamp(pitch_ + immPitch, minP, maxP);
        smoothPitch_ = std::clamp(smoothPitch_ + immPitch, minP, maxP);
        yaw_         = std::remainder(yaw_ + immYaw, 2.0f * PI);
        smoothYaw_   = std::remainder(smoothYaw_ + immYaw, 2.0f * PI);
        smoothYawAtomic_.store(smoothYaw_, std::memory_order_relaxed);

        recoilPendingPitch_ = std::clamp(recoilPendingPitch_ - pitchUpRad * 0.65f, -0.45f, 0.45f);
        recoilPendingYaw_   = std::clamp(recoilPendingYaw_ + yawRad * 0.65f, -0.35f, 0.35f);
        recoilRecoverPitch_ = std::clamp(recoilRecoverPitch_ - pitchUpRad * 0.55f, -0.30f, 0.30f);
        recoilRecoverYaw_   = std::clamp(recoilRecoverYaw_ + yawRad * 0.50f, -0.25f, 0.25f);
    }

    void UpdateAimSway(float dt, float swayMult, float skillFactor, float moveFactor, float adsBlend, bool holdingCrossbow) {
        if (!holdingCrossbow) {
            holdingCrossbowForSway_ = false;
            aimSwayPitch_ = 0.0f;
            aimSwayYaw_   = 0.0f;
            return;
        }
        holdingCrossbowForSway_ = true;
        const float dtSafe = (std::isfinite(dt) && dt > 0.0f) ? std::min(dt, 0.1f) : 0.0f;
        const float sMult  = std::isfinite(swayMult)    ? std::clamp(swayMult, 0.05f, 3.0f) : 1.0f;
        const float skill  = std::isfinite(skillFactor) ? std::clamp(skillFactor, 0.0f, 1.0f) : 0.0f;
        const float move   = std::isfinite(moveFactor)  ? std::clamp(moveFactor, 0.0f, 2.0f) : 0.0f;
        const float ads    = std::isfinite(adsBlend)    ? std::clamp(adsBlend, 0.0f, 1.0f) : 0.0f;

        aimSwayTime_ += dtSafe;
        if (aimSwayTime_ > 6000.0f) aimSwayTime_ = std::fmod(aimSwayTime_, 6000.0f);

        // Higher crossbow skill steadily quiets hand tremor (1.0x at skill 0 -> 0.25x at skill 100)
        const float skillScale = 1.0f - 0.75f * skill;

        // Low-frequency breathing Lissajous figure-8
        constexpr float kBreathFreq = 1.15f;
        const float breathYaw   = std::sin(aimSwayTime_ * kBreathFreq) * 0.70f
                                + std::sin(aimSwayTime_ * kBreathFreq * 0.57f + 1.1f) * 0.30f;
        const float breathPitch = std::sin(aimSwayTime_ * kBreathFreq * 2.0f + 0.35f) * 0.65f
                                + std::cos(aimSwayTime_ * kBreathFreq * 0.83f) * 0.35f;

        const float adsSteady = 1.0f - 0.22f * ads;
        const float breathAmpYaw   = 0.0042f * sMult * skillScale * adsSteady;
        const float breathAmpPitch = 0.0036f * sMult * skillScale * adsSteady;

        // Walking / strafing stride figure-8 sway
        constexpr float kWalkFreq = 4.6f;
        const float walkYaw   = std::sin(aimSwayTime_ * kWalkFreq) * 0.85f;
        const float walkPitch = std::sin(aimSwayTime_ * kWalkFreq * 2.0f) * 0.65f;
        const float walkAmp   = 0.0085f * move * sMult * (0.45f + 0.55f * skillScale) * (0.55f + 0.45f * ads);

        const float targetYaw   = breathYaw * breathAmpYaw + walkYaw * walkAmp;
        const float targetPitch = breathPitch * breathAmpPitch + walkPitch * walkAmp;
        const float swayAlpha   = (dtSafe > 1e-5f) ? std::clamp(1.0f - std::exp(-dtSafe * 14.0f), 0.10f, 1.0f) : 1.0f;

        aimSwayYaw_   = std::clamp(aimSwayYaw_   + (targetYaw   - aimSwayYaw_)   * swayAlpha, -0.06f, 0.06f);
        aimSwayPitch_ = std::clamp(aimSwayPitch_ + (targetPitch - aimSwayPitch_) * swayAlpha, -0.06f, 0.06f);
    }

    Vec3 GetAimRayForward() const {
        Vec3 f = camFwd_.Normalized();
        if (f.LengthSq() < 1e-5f) f = {0.0f, 0.0f, 1.0f};
        if (!holdingCrossbowForSway_ ||
            (std::fabs(aimSwayPitch_) < 1e-6f && std::fabs(aimSwayYaw_) < 1e-6f)) {
            return f;
        }
        Vec3 r = camRight_.Normalized();
        Vec3 u = r.Cross(f).Normalized();
        if (u.LengthSq() < 1e-4f) u = {0.0f, 1.0f, 0.0f};
        Quat qYaw   = Quat::FromAxisAngle(u, -aimSwayYaw_);
        Quat qPitch = Quat::FromAxisAngle(r,  aimSwayPitch_);
        return (qYaw * qPitch).Rotate(f).Normalized();
    }

    void GetAimSwayAngles(float& outPitchRad, float& outYawRad) const {
        if (holdingCrossbowForSway_) {
            outPitchRad = aimSwayPitch_;
            outYawRad   = aimSwayYaw_;
        } else {
            outPitchRad = 0.0f;
            outYawRad   = 0.0f;
        }
    }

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

    // Crossbow Iron-Sights & Scope ADS zoom, recoil climb/recovery, & breathing/walking aim sway
    bool  crossbowAdsTarget_ = false;
    float crossbowAdsBlend_ = 0.0f;
    float crossbowAdsFovScale_ = 0.56f;
    float crossbowAdsSpeedMult_ = 1.0f;
    float crossbowFovKick_ = 0.0f;
    float currentFovDeg_ = 85.0f;

    float recoilPendingPitch_ = 0.0f;
    float recoilPendingYaw_ = 0.0f;
    float recoilRecoverPitch_ = 0.0f;
    float recoilRecoverYaw_ = 0.0f;

    bool  holdingCrossbowForSway_ = false;
    float aimSwayTime_ = 0.0f;
    float aimSwayPitch_ = 0.0f;
    float aimSwayYaw_ = 0.0f;

    // Live camera basis vectors read directly from Ogre::Camera (100% immune to axis/sign inversion!)
    Vec3  camFwd_{0.0f, 0.0f, 1.0f};
    Vec3  camRight_{-1.0f, 0.0f, 0.0f};
};

FirstPersonCamera& GetFPCamera();

} // namespace bfp
