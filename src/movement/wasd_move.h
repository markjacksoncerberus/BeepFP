#pragma once
#include "core/math.h"

namespace bfp {

class WasdMovement {
public:
    void Update(float dt);

    // Called from CharMovement::update hook right BEFORE engine mover tick:
    // re-asserts direct WASD mode/unlock AFTER CombatClass::update (0x60D6A0) / AI / Tasks run
    // so vanilla combat stance (setMode(0)/setMode(1)) can NEVER freeze ground WASD movement!
    void OnPreCharMoveUpdate(void* charMove);

    // Called from CharMovement::update hook right AFTER engine mover tick:
    // enforces true 3D airborne jump arc via mv+0xC4 + AnimationClass::setPositionAndDirection!
    void OnPostCharMoveUpdate(void* charMove);

    bool IsMoving() const { return isMoving_; }
    bool IsSprinting() const { return isSprinting_; }
    bool IsAutoRunning() const { return autoRun_; }
    bool IsAirborne() const { return airborne_; }
    float GetSprintFactor() const { return sprintFactor_; }
    int GetSpeedMode() const { return speedMode_; }
    Vec3 GetAirbornePos() const { return jumpPos_; }

    // Called from MainListener::keyPressed hook when Space is pressed in FP
    void QueueJump();
    void SetAutoRun(bool enabled);
    void TriggerCombatFaceTurn(float durationSec = 0.55f);
    void ResetOnWorldUnload();

private:
    void ForceLandAirborne(void* ch);

    void* lastChar_ = nullptr;
    void* airborneChar_ = nullptr;
    bool  isMoving_ = false;
    bool  wasMoving_ = false;
    bool  isSprinting_ = false;
    bool  autoRun_ = false;
    float sprintFactor_ = 0.0f;
    int   speedMode_ = 2; // 0 = walk, 1 = jog, 2 = run

    // Cached ground-locomotion intent applied in OnPreCharMoveUpdate right before CharMovement::update
    bool  groundIntentActive_ = false;
    bool  groundHasMove_ = false;
    Vec3  groundWishDir_{0, 0, 0};
    Vec3  groundFaceDir_{0, 0, 1};
    float groundSpeedLimit_ = 0.0f;

    // 3rd-Person combat facing lock (strafe/backpedal while blocking/ADS, or pivot-turn into attacks!)
    float lastFrameDt_ = 1.0f / 60.0f;
    float combatFaceTimer_ = 0.0f;
    float smoothFacingYaw_ = 0.0f;
    bool  hasSmoothFacing_ = false;

    // RPG Jump physics state (bypasses engine ground-clamp while airborne!)
    bool  airborne_ = false;
    int   jumpRequestFrames_ = 0;
    float airTime_ = 0.0f;
    float jumpVy_ = 0.0f;
    float peakY_ = 0.0f;
    float startY_ = 0.0f;
    float lastSafeGroundY_ = 0.0f;
    bool  hasSafeGroundY_ = false;
    Vec3  jumpPos_{};
    Vec3  airFaceDir_{0, 0, 1};
    Vec3  airHorizVel_{};
    float jumpCooldown_ = 0.0f;
};

WasdMovement& GetWasdMovement();

} // namespace bfp
