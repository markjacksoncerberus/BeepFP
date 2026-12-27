#include "movement/wasd_move.h"
#include "camera/fp_camera.h"
#include "combat/manual_combat.h"
#include "viewmodel/fp_animator.h"
#include "rpg/fp_interact.h"
#include "rpg/fp_inventory.h"
#include "rpg/weapon_mods.h"
#include "rpg/quest_engine.h"
#include "core/config.h"
#include "core/log.h"
#include "engine/kenshi_api.h"
#include "engine/ogre_bridge.h"
#include "input/input_manager.h"
#include <algorithm>
#include <cmath>

namespace bfp {

namespace {

// Combine Kenshi's terrain+building+interior mask (0x88204) AND rock/mesa/cliff/bridge static mask (0x79E04)
// so plateaus (like The Hub), rock formations, bridges, stairs, and rooftops are ALL detected cleanly!
constexpr uint32_t kSolidTerrainMask = 0xFFE04u;

// Snap the character's Ogre SceneNode directly to the live airborne jumpPos_ so AnimationClass's
// internal smoothing NEVER leaves the rendered chest lagging 1-2 frames above the descending 1P camera!
void SyncAirborneSceneNode(void* ch, const Vec3& pos) {
    if (!IsValidPtr(ch) || !pos.IsFinite()) return;
    void* anim = GetKenshi().GetAnimationClass(ch);
    if (!IsValidPtr(anim)) return;
    void* sn = ReadField<void*>(anim, 0xB0, nullptr);
    if (!IsValidPtr(sn)) return;
    auto& ogre = GetOgre();
    Vec3 curDerived = ogre.NodeGetDerivedPosition(sn);
    if (curDerived.IsFinite() && (curDerived - pos).LengthSq() < 225.0f) {
        ogre.NodeSetPosition(sn, pos);
    }
}

// Sample exact ground height AND finite-difference surface normal.y (1.0 = flat, 0.0 = vertical cliff)
// Ceiling-aware probe prevents indoor roof-teleporting while preserving outdoor hillside floor detection!
bool SampleGroundAndSlope(
    const KenshiAPI& kenshi,
    float x, float z, float refY,
    float& outFloorY, float& outNormalY, Vec3* outDownhillDir = nullptr)
{
    bool hasCeil = false;
    float ceilY = refY + 260.0f;
    float probeStartY = refY + 12.0f;
    {
        Vec3 hitCeil{};
        if (kenshi.RaycastWorld({x, refY + 2.0f, z}, {0.0f, 1.0f, 0.0f}, hitCeil, kSolidTerrainMask)) {
            if (hitCeil.IsFinite() && hitCeil.y > refY + 2.5f) {
                hasCeil = true;
                ceilY = hitCeil.y;
                probeStartY = std::min(probeStartY, ceilY - 1.0f);
            }
        }
    }
    probeStartY = std::max(probeStartY, refY + 1.5f);

    Vec3 hitC{};
    bool gotC = kenshi.RaycastWorld({x, probeStartY, z}, {0.0f, -1.0f, 0.0f}, hitC, kSolidTerrainMask);
    if (!gotC || hitC.y < refY - 250.0f) {
        // Sky fallback: prevents falling through outdoor slopes without snapping up onto indoor roofs!
        Vec3 hitSky{};
        if (kenshi.RaycastWorld({x, refY + 260.0f, z}, {0.0f, -1.0f, 0.0f}, hitSky, kSolidTerrainMask)) {
            if (hitSky.IsFinite() && hitSky.y <= refY + 8.0f) {
                hitC = hitSky;
                gotC = true;
            }
        }
    }
    if (!gotC || !hitC.IsFinite()) return false;

    outFloorY = hitC.y;
    outNormalY = 1.0f;
    if (outDownhillDir) *outDownhillDir = {0.0f, 0.0f, 0.0f};

    // 4-point cross finite-difference slope probe (radius 2.4u around feet)
    constexpr float kStep = 2.4f;
    float slopeProbeY = outFloorY + 12.0f;
    if (hasCeil) {
        slopeProbeY = std::min(slopeProbeY, ceilY - 1.0f);
    }
    slopeProbeY = std::max(slopeProbeY, outFloorY + 1.5f);
    auto probe = [&](float px, float pz, float& outY) -> bool {
        Vec3 h{};
        if (kenshi.RaycastWorld({px, slopeProbeY, pz}, {0.0f, -1.0f, 0.0f}, h, kSolidTerrainMask)) {
            if (std::fabs(h.y - outFloorY) < 24.0f) {
                outY = h.y;
                return true;
            }
        }
        return false;
    };

    float yXp = outFloorY, yXm = outFloorY, yZp = outFloorY, yZm = outFloorY;
    bool okXp = probe(x + kStep, z, yXp);
    bool okXm = probe(x - kStep, z, yXm);
    bool okZp = probe(x, z + kStep, yZp);
    bool okZm = probe(x, z - kStep, yZm);

    float dHdx = 0.0f;
    if (okXp && okXm)      dHdx = (yXp - yXm) / (2.0f * kStep);
    else if (okXp)         dHdx = (yXp - outFloorY) / kStep;
    else if (okXm)         dHdx = (outFloorY - yXm) / kStep;

    float dHdz = 0.0f;
    if (okZp && okZm)      dHdz = (yZp - yZm) / (2.0f * kStep);
    else if (okZp)         dHdz = (yZp - outFloorY) / kStep;
    else if (okZm)         dHdz = (outFloorY - yZm) / kStep;

    float slopeSq = dHdx * dHdx + dHdz * dHdz;
    outNormalY = 1.0f / std::sqrt(1.0f + slopeSq);
    if (outDownhillDir && slopeSq > 1e-4f) {
        Vec3 down{-dHdx, 0.0f, -dHdz};
        *outDownhillDir = down.Normalized();
    }
    return true;
}

// Compute authentic Kenshi Athletics-scaled movement speed directly from CharMovement::maxSpeed (+0xB4),
// which Kenshi already computes live from Athletics skill, Race, Encumbrance, Injured/Robotic Legs, & Stealth!
// IMPORTANT: Apply moveSpeedScale ONCE via mov+0xBC (scaledMax = realMax * scale) and keep wishDir magnitude
// strictly in [0.15, 1.0] (stanceFrac) so moveSpeedScale > 1.0f is NEVER double-scaled by HavokCharProxy!
struct AuthenticSpeed {
    float realMax      = 48.0f; // Character's true 100% Kenshi Athletics max speed (mov+0xB4)
    float scaledMax    = 48.0f; // realMax * moveSpeedScale (written once to mov+0xBC)
    float desiredSpeed = 40.0f; // Actual target speed in Kenshi units/sec (for jump momentum)
    float dirScale     = 0.82f; // Single stanceFrac multiplier on wishDir for HavokCharProxy (0x147CE4)
};

AuthenticSpeed ComputeAuthenticSpeed(void* charMove, int speedMode, bool isSprinting, float moveSpeedScale) {
    float realMax = IsValidPtr(charMove) ? ReadField<float>(charMove, 0xB4, 48.0f) : 48.0f;
    if (!std::isfinite(realMax) || realMax < 4.0f || realMax > 200.0f) {
        realMax = 48.0f;
    }

    // Shift-Sprint = 100% of your REAL Kenshi Athletics run speed (exact match to default Kenshi!),
    // Normal WASD = 82% brisk run, Jog = 60%, Walk = 35%.
    float stanceFrac = 0.82f;
    if      (isSprinting)    stanceFrac = 1.00f;
    else if (speedMode == 0) stanceFrac = 0.35f;
    else if (speedMode == 1) stanceFrac = 0.60f;
    else                     stanceFrac = 0.82f;

    float scale = std::clamp(moveSpeedScale, 0.25f, 2.0f);
    float dirScale = std::clamp(stanceFrac, 0.15f, 1.0f);
    float scaledMax = std::clamp(realMax * scale, 4.0f, 300.0f);

    AuthenticSpeed out{};
    out.realMax      = realMax;
    out.scaledMax    = scaledMax;
    out.dirScale     = dirScale;
    out.desiredSpeed = std::clamp(scaledMax * dirScale, 4.0f, scaledMax);
    return out;
}

} // namespace

static WasdMovement g_wasd;
WasdMovement& GetWasdMovement() { return g_wasd; }

void WasdMovement::QueueJump() {
    jumpRequestFrames_ = 6;
}

void WasdMovement::SetAutoRun(bool enabled) {
    if (autoRun_ == enabled) return;
    autoRun_ = enabled;
    LogInfo("[MOVE] Auto-Run -> %s", autoRun_ ? "ON" : "OFF");
    GetManualCombat().PushFeed(autoRun_ ? "AUTO-RUN ON" : "AUTO-RUN OFF", autoRun_ ? 0xFF88EE99 : 0xFFCCCCCC);
}

void WasdMovement::TriggerCombatFaceTurn(float durationSec) {
    if (std::isfinite(durationSec) && durationSec > combatFaceTimer_) {
        combatFaceTimer_ = durationSec;
    }
}

void WasdMovement::ResetOnWorldUnload() {
    lastChar_ = nullptr;
    airborneChar_ = nullptr;
    isMoving_ = false;
    wasMoving_ = false;
    isSprinting_ = false;
    autoRun_ = false;
    sprintFactor_ = 0.0f;
    groundIntentActive_ = false;
    groundHasMove_ = false;
    combatFaceTimer_ = 0.0f;
    hasSmoothFacing_ = false;
    airborne_ = false;
    jumpRequestFrames_ = 0;
    jumpVy_ = 0.0f;
    airTime_ = 0.0f;
    hasSafeGroundY_ = false;
    lastSafeGroundY_ = 0.0f;
}

void WasdMovement::ForceLandAirborne(void* ch) {
    if (!airborne_) return;
    auto& kenshi = GetKenshi();
    if (IsValidPtr(ch) && ch == airborneChar_ && kenshi.IsPlayerCharacter(ch)) {
        Vec3 hit{};
        if (kenshi.RaycastWorld({jumpPos_.x, jumpPos_.y + 3.0f, jumpPos_.z}, {0.0f, -1.0f, 0.0f}, hit, kSolidTerrainMask)) {
            if (hit.y <= jumpPos_.y + 3.0f && (jumpPos_.y - hit.y) < 120.0f) {
                jumpPos_.y = hit.y;
            }
        }
        float faceYaw = std::atan2(airFaceDir_.x, airFaceDir_.z);
        kenshi.TeleportCharacter(ch, jumpPos_, Quat::FromAxisAngle({0, 1, 0}, faceYaw));
    }
    airborne_ = false;
    airborneChar_ = nullptr;
    jumpVy_ = 0.0f;
    airTime_ = 0.0f;
}

void WasdMovement::OnPreCharMoveUpdate(void* charMove) {
    if (!groundIntentActive_ || airborne_ || !IsValidPtr(charMove)) return;
    auto& kenshi = GetKenshi();
    auto& cam = GetFPCamera();
    auto& cfg = GetConfig();
    if (!cam.IsEnabled() || !cfg.wasdEnabled || kenshi.IsGamePaused()) return;

    void* ch = kenshi.GetControlledCharacter();
    if (!IsValidPtr(ch) || ch != lastChar_ || kenshi.GetMovementClass(ch) != charMove) return;
    if (kenshi.IsCharacterUnconsciousOrDead(ch) || kenshi.IsCharacterRagdolled(ch) || kenshi.IsCharacterStumbling(ch)) {
        return;
    }
    // Never fight Kenshi while caged, in bed, kidnapped/carried, being eaten, or manning a turret!
    if (kenshi.GetCharRpgState(ch).IsMovementBlockedByState()) {
        return;
    }

    int curMode = ReadField<int>(charMove, 0x378, 0);
    uint8_t curLocked = ReadField<uint8_t>(charMove, 0x37C, 0);

    if (groundHasMove_) {
        // Player is actively steering with WASD: clear any combat/AI movement lock and re-assert direct WASD!
        kenshi.ClearCombatMovementLock(ch);
        if (curMode != 2 || curLocked != 0) {
            static ULONGLONG s_lastLog = 0;
            ULONGLONG now = GetTickCount64();
            if (now - s_lastLog > 2000) {
                s_lastLog = now;
                LogInfo("[MOVE] Re-asserted direct WASD before CharMovement::update (engine had mode=%d locked=%u)",
                        curMode, (unsigned)curLocked);
            }
        }
        kenshi.SetDirectMovement(ch, groundWishDir_, groundSpeedLimit_);
        // Apply moveSpeedScale ONCE via mov+0xBC (groundWishDir_ carries only stanceFrac in [0.15, 1.0]!)
        WriteField<float>(charMove, 0xBC, groundSpeedLimit_);
        kenshi.FaceDirection(ch, groundFaceDir_);
    } else {
        // Player is NOT pressing WASD:
        // - If engine tried to force MOVE_COMBAT (1) auto-chase, cancel it so you aren't dragged toward enemies.
        // - If engine is in MOVE_NORMAL (0) (Jobs AI, Obedient Slave labour/follow, Talk/Loot/Medic/Interact walk!),
        //   YIELD CLEANLY so AI pathfinding & work animations run completely unobstructed!
        if (curMode == 1) {
            kenshi.ClearCombatMovementLock(ch);
            Vec3 zero{0.0f, 0.0f, 0.0f};
            kenshi.SetDirectMovement(ch, zero, 0.0f);
            kenshi.SetMovementMode(ch, 0 /* MOVE_NORMAL */);
        } else if (cfg.turnInPlace && cam.IsUsingFirstPersonView()) {
            bool aiMoving = (ReadField<uint8_t>(charMove, 0x24, 0) != 0) ||
                            (ReadField<float>(charMove, 0xB8, 0.0f) > 1.5f);
            if (!aiMoving && curMode != 0) {
                kenshi.FaceDirection(ch, groundFaceDir_);
            } else if (!aiMoving && !kenshi.GetCharRpgState(ch).jobsEnabled &&
                       kenshi.GetCharRpgState(ch).slaveState != 1) {
                kenshi.FaceDirection(ch, groundFaceDir_);
            }
        }
    }
}

void WasdMovement::OnPostCharMoveUpdate(void* charMove) {
    if (!IsValidPtr(charMove)) return;
    auto& kenshi = GetKenshi();
    auto& cam = GetFPCamera();
    auto& cfg = GetConfig();
    if (!cam.IsEnabled() || !cfg.wasdEnabled || kenshi.IsGamePaused()) return;
    void* ch = kenshi.GetControlledCharacter();
    if (!IsValidPtr(ch) || kenshi.GetMovementClass(ch) != charMove) return;

    if (airborne_) {
        if (ch != airborneChar_) return;
        // Overwrite CharMovement::pos (+0xC4) and AnimationClass rendered position AFTER
        // Kenshi's ground-clamping physics mover runs so the character truly soars through the air!
        WriteField<Vec3>(charMove, 0xC4, jumpPos_);
        WriteField<Vec3>(charMove, 0xD0, airFaceDir_);
        kenshi.SetAnimPosAndDir(ch, jumpPos_, airFaceDir_);
        SyncAirborneSceneNode(ch, jumpPos_);
        return;
    }

    // --- GROUNDED COMBAT STRAFE-GUARD & ATTACK-TURN FACING OVERRIDE ---
    // CharMovement::update overwrites mov->dir (+0xD0) with movement velocity (wishDir) and
    // syncs AnimationClass::setPositionAndDirection right before returning.
    // Overriding mov->dir & AnimationClass facing HERE keeps Havok position/collision 100% intact while:
    //   1) 1st-Person: body always faces camera cleanly while backpedaling/strafing.
    //   2) 3rd-Person Blocking / Crossbow ADS: character stays squared up to camera while backpedaling/sidestepping!
    //   3) 3rd-Person Attacking / Shooting: even if running one way and attacking behind you, character rapidly
    //      pivots around to face where you're looking so your swing lands straight ahead!
    //   4) 3rd-Person Free-Roam: untouched — character naturally faces your WASD run direction!
    if (!groundIntentActive_ || ch != lastChar_) return;
    if (kenshi.IsCharacterUnconsciousOrDead(ch) || kenshi.IsCharacterRagdolled(ch) || kenshi.IsCharacterStumbling(ch)) {
        hasSmoothFacing_ = false;
        return;
    }
    if (kenshi.GetCharRpgState(ch).IsMovementBlockedByState()) {
        hasSmoothFacing_ = false;
        return;
    }

    Vec3 curMovDir = ReadField<Vec3>(charMove, 0xD0, groundFaceDir_);
    float curMovYaw = (curMovDir.x * curMovDir.x + curMovDir.z * curMovDir.z > 1e-4f)
        ? std::atan2(curMovDir.x, curMovDir.z)
        : std::atan2(groundFaceDir_.x, groundFaceDir_.z);

    auto& combat = GetManualCombat();
    bool isBlocking = combat.IsBlocking();
    bool isAttacking = combat.IsSwingInProgress() || combat.IsSwingActive() ||
                       combat.IsChargingHeavy() ||
                       GetFPAnimator().IsActionActive() || (combatFaceTimer_ > 0.0f);
    bool lockFaceToCam = cam.IsUsingFirstPersonView() || isBlocking || isAttacking;

    if (!lockFaceToCam) {
        // Free-roaming in 3rd-Person: track Kenshi's natural movement facing so entering Block/Attack has ZERO pop!
        smoothFacingYaw_ = curMovYaw;
        hasSmoothFacing_ = true;
        return;
    }

    Vec3 targetDir = cam.GetFlatForward();
    if (targetDir.LengthSq() < 1e-4f) return;
    float targetYaw = std::atan2(targetDir.x, targetDir.z);

    if (!hasSmoothFacing_ || cam.IsUsingFirstPersonView()) {
        smoothFacingYaw_ = targetYaw;
        hasSmoothFacing_ = true;
    } else {
        float diff = targetYaw - smoothFacingYaw_;
        while (diff >  PI) diff -= 2.0f * PI;
        while (diff < -PI) diff += 2.0f * PI;
        // Rapid martial pivot on attack (turns 180 deg in ~0.13s during windup!), crisp guard track while blocking!
        float maxRate = isAttacking ? 24.0f : 16.0f;
        float maxStep = maxRate * std::clamp(lastFrameDt_, 0.002f, 0.05f);
        if (std::fabs(diff) <= maxStep) {
            smoothFacingYaw_ = targetYaw;
        } else {
            smoothFacingYaw_ += (diff > 0.0f ? maxStep : -maxStep);
        }
        while (smoothFacingYaw_ >  PI) smoothFacingYaw_ -= 2.0f * PI;
        while (smoothFacingYaw_ < -PI) smoothFacingYaw_ += 2.0f * PI;
    }

    Vec3 finalDir{std::sin(smoothFacingYaw_), 0.0f, std::cos(smoothFacingYaw_)};
    Vec3 movPos = ReadField<Vec3>(charMove, 0xC4, Vec3{});
    WriteField<Vec3>(charMove, 0xD0, finalDir);
    if (movPos.IsFinite()) {
        kenshi.SetAnimPosAndDir(ch, movPos, finalDir);
    }
}

void WasdMovement::Update(float dt) {
    auto& cfg = GetConfig();
    auto& cam = GetFPCamera();
    auto& input = GetInput();
    auto& kenshi = GetKenshi();

    if (!std::isfinite(dt) || dt <= 0.0f) return;

    void* ch = kenshi.GetControlledCharacter();

    // Detect squad character switch cleanly: stop old char, restore MOVE_NORMAL (0) so their Jobs/AI run!
    if (ch != lastChar_) {
        if (IsValidPtr(lastChar_) && kenshi.IsPlayerCharacter(lastChar_)) {
            if (airborne_ && airborneChar_ == lastChar_) {
                ForceLandAirborne(lastChar_);
            } else {
                Vec3 zero{0.0f, 0.0f, 0.0f};
                kenshi.SetDirectMovement(lastChar_, zero, 0.0f);
                kenshi.SetMovementMode(lastChar_, 0 /* MOVE_NORMAL */);
            }
        }
        airborne_ = false;
        airborneChar_ = nullptr;
        wasMoving_ = false;
        isMoving_ = false;
        isSprinting_ = false;
        autoRun_ = false;
        groundIntentActive_ = false;
        groundHasMove_ = false;
        combatFaceTimer_ = 0.0f;
        hasSmoothFacing_ = false;
        jumpRequestFrames_ = 0;
        hasSafeGroundY_ = false;
        lastSafeGroundY_ = 0.0f;
        jumpCooldown_ = 0.0f;
        sprintFactor_ = 0.0f;
        lastChar_ = ch;
    }

    bool fpActive = cam.IsEnabled() && cfg.wasdEnabled;
    bool uiBlocked = cfg.showOverlayMenu || kenshi.IsGamePaused() ||
                     GetFPInteract().IsInDialogue() || GetFPInventory().IsOpen() ||
                     GetFPInventory().IsNativeInventoryOpen() ||
                     GetWeaponMods().IsWorkbenchOpen() ||
                     GetQuestEngine().IsDialogueOpen() || GetQuestEngine().IsJournalOpen() ||
                     kenshi.IsAnyNativeUiModalOpen();

    if (!fpActive || uiBlocked) {
        if (!fpActive && airborne_) {
            ForceLandAirborne(airborneChar_);
        }
        if (IsValidPtr(ch) && !kenshi.IsGamePaused() && !airborne_) {
            CharRpgState uiRpg = kenshi.GetCharRpgState(ch);
            // CRITICAL ANTI-AUTOWALK FIX:
            // When still in FP/3P Action Cam and opening Inventory [I], Weapon Workbench [F7], or F10 Menu
            // during combat, HOLD the player planted at zero velocity (MOVE_MANUAL) instead of releasing
            // MOVE_NORMAL to Kenshi's combat-chase AI (unless Jobs/Slave/Dialogue walk is active)!
            bool holdPlantedForUi = fpActive && uiBlocked && !GetFPInteract().IsInDialogue() &&
                                    !uiRpg.jobsEnabled && uiRpg.slaveState != 1 && !uiRpg.IsMovementBlockedByState();
            Vec3 zero{0.0f, 0.0f, 0.0f};
            if (holdPlantedForUi) {
                kenshi.ClearCombatMovementLock(ch);
                kenshi.SetDirectMovement(ch, zero, 0.0f);
            } else if (wasMoving_) {
                kenshi.SetDirectMovement(ch, zero, 0.0f);
                kenshi.SetMovementMode(ch, 0 /* MOVE_NORMAL */);
            }
        }
        isMoving_ = false;
        wasMoving_ = false;
        isSprinting_ = false;
        groundIntentActive_ = false;
        groundHasMove_ = false;
        jumpRequestFrames_ = 0;
        if (!fpActive || !kenshi.IsGamePaused()) {
            // Cancel auto-run when opening menus/dialogue/inventory or exiting FP (keep intact on quick Pause!)
            if (!fpActive || cfg.showOverlayMenu || GetFPInteract().IsInDialogue() ||
                GetFPInventory().IsOpen() || GetFPInventory().IsNativeInventoryOpen() ||
                GetWeaponMods().IsWorkbenchOpen() ||
                GetQuestEngine().IsDialogueOpen() || GetQuestEngine().IsJournalOpen() ||
                kenshi.IsAnyNativeUiModalOpen()) {
                autoRun_ = false;
            }
        }
        sprintFactor_ = std::max(0.0f, sprintFactor_ - dt * 5.0f);
        return;
    }

    if (!IsValidPtr(ch) || kenshi.IsCharacterUnconsciousOrDead(ch) || kenshi.IsCharacterRagdolled(ch)) {
        // PLAYING DEAD / RECOVERED PRONE STAND-UP IN FP/3P MODE:
        // When awake (!unconscious && !dead) but lying prone / Playing Dead (ProneState == 3 or ragdolled),
        // pressing Space or W/A/S/D triggers Kenshi's native stand-up (playerWantsMeToGetUp = 1 + setProneState(0)),
        // awarding native Toughness XP when getting up around enemies!
        if (IsValidPtr(ch) && !kenshi.IsCharacterUnconsciousOrDead(ch)) {
            int proneState = ReadField<int>(ch, Off::CHAR_PRONE_STATE, 0);
            bool pressedGetUp = input.WasKeyPressed(VK_SPACE) ||
                                input.IsKeyDown('W') || input.IsKeyDown('A') ||
                                input.IsKeyDown('S') || input.IsKeyDown('D');
            if (pressedGetUp && (proneState == 3 /* PS_PLAYING_DEAD */ || kenshi.IsCharacterRagdolled(ch))) {
                WriteField<uint8_t>(ch, Off::CHAR_WANTS_GETUP, 1);
                // If Playing Dead (3) and not crippled, call Character::setProneState(0 = PS_NORMAL) directly!
                void* medCheck = kenshi.GetMedicalSystem(ch);
                bool crippledNow = IsValidPtr(medCheck) && (ReadField<uint8_t>(medCheck, Off::MED_CRIPPLED, 0) != 0);
                if (proneState == 3 && !crippledNow) {
                    void** vtbl = ReadField<void**>(ch, 0, nullptr);
                    if (IsValidPtr(vtbl)) {
                        using FnSetProne = void (*)(void*, int);
                        auto fnSetProne = reinterpret_cast<FnSetProne>(vtbl[0x370 / sizeof(void*)]);
                        if (IsValidPtr(reinterpret_cast<void*>(fnSetProne))) {
                            fnSetProne(ch, 0 /* PS_NORMAL */);
                        }
                    }
                }
                kenshi.SetMovementMode(ch, 0 /* MOVE_NORMAL */);
                static ULONGLONG s_lastStandMsg = 0;
                ULONGLONG nowMs = GetTickCount64();
                if (nowMs - s_lastStandMsg > 1200) {
                    s_lastStandMsg = nowMs;
                    GetManualCombat().PushFeed("STANDING UP!", 0xFF90FF98);
                    LogInfo("[MOVE] Stand-up requested from Playing Dead / Prone (prone=%d crippled=%d)",
                            proneState, crippledNow ? 1 : 0);
                }
            }
        }
        isMoving_ = false;
        wasMoving_ = false;
        isSprinting_ = false;
        groundIntentActive_ = false;
        groundHasMove_ = false;
        autoRun_ = false;
        airborne_ = false;
        airborneChar_ = nullptr;
        jumpRequestFrames_ = 0;
        return;
    }

    // RPG state guard: while in a cage, in bed, being carried/kidnapped, being eaten, or manning a turret,
    // yield movement & jump completely (prevents Spacebar teleporting out of locked cages/beds/shoulders!).
    CharRpgState rpg = kenshi.GetCharRpgState(ch);
    if (rpg.IsMovementBlockedByState()) {
        if (wasMoving_) {
            Vec3 zero{0.0f, 0.0f, 0.0f};
            kenshi.SetDirectMovement(ch, zero, 0.0f);
            kenshi.SetMovementMode(ch, 0 /* MOVE_NORMAL */);
        }
        isMoving_ = false;
        wasMoving_ = false;
        isSprinting_ = false;
        autoRun_ = false;
        groundIntentActive_ = false;
        groundHasMove_ = false;
        airborne_ = false;
        airborneChar_ = nullptr;
        jumpRequestFrames_ = 0;
        sprintFactor_ = std::max(0.0f, sprintFactor_ - dt * 5.0f);
        return;
    }

    float fdt = dt * kenshi.GetFrameSpeedMult();
    if (!std::isfinite(fdt) || fdt <= 0.0f) return;
    fdt = std::clamp(fdt, 0.0005f, 0.06f);
    lastFrameDt_ = fdt;
    if (jumpCooldown_ > 0.0f) jumpCooldown_ = std::max(0.0f, jumpCooldown_ - fdt);
    if (combatFaceTimer_ > 0.0f) combatFaceTimer_ = std::max(0.0f, combatFaceTimer_ - fdt);

    if (input.WasKeyPressed('X')) {
        speedMode_ = (speedMode_ + 1) % 3;
        LogInfo("[MOVE] Speed mode -> %s", speedMode_ == 0 ? "WALK" : speedMode_ == 1 ? "JOG" : "RUN");
    }

    if (input.WasKeyPressed('C')) {
        uint8_t sneak = ReadField<uint8_t>(ch, Off::CHAR_STEALTH_MODE, 0);
        WriteField<uint8_t>(ch, Off::CHAR_STEALTH_MODE, sneak ? 0 : 1);
        GetManualCombat().PushFeed(sneak ? "SNEAK OFF" : "SNEAK ON", sneak ? 0xFFCCCCCC : 0xFF88CCFF);
        LogInfo("[MOVE] Sneak -> %d", sneak ? 0 : 1);
    }

    // Toggle Jobs AI ('J'): toggles Kenshi's native JOBS standing order (M_SET_ORDER_CHASE = 15)
    // and restores MOVE_NORMAL so permajobs & obedient slave auto-work kick in immediately!
    if (input.WasKeyPressed('J')) {
        bool nextJobs = !rpg.jobsEnabled;
        kenshi.SetStandingOrder(ch, 15 /* JOBS */, nextJobs);
        if (nextJobs) {
            kenshi.SetMovementMode(ch, 0 /* MOVE_NORMAL */);
        }
        GetManualCombat().PushFeed(nextJobs ? "JOBS AI: ON" : "JOBS AI: OFF", nextJobs ? 0xFF88EE99 : 0xFFFFCC77);
        LogInfo("[JOBS] Toggled Jobs AI -> %s (permajobs=%d)", nextJobs ? "ON" : "OFF", rpg.permajobCount);
    }

    if (input.WasKeyPressed(VK_SPACE)) {
        jumpRequestFrames_ = 6;
    }

    // Auto-Run toggle (Z or Num Lock — tapping W or holding/tapping S cancels cleanly!)
    if (input.WasKeyPressed('Z') || input.WasKeyPressed(VK_NUMLOCK)) {
        SetAutoRun(!autoRun_);
    }
    if (autoRun_ && (input.IsKeyDown('S') || input.WasKeyPressed('W'))) {
        SetAutoRun(false);
    }

    float moveFwd = 0.0f;
    float moveRight = 0.0f;
    if (autoRun_ || input.IsKeyDown('W')) moveFwd += 1.0f;
    if (input.IsKeyDown('S')) moveFwd -= 1.0f;
    if (input.IsKeyDown('D')) moveRight += 1.0f;
    if (input.IsKeyDown('A')) moveRight -= 1.0f;

    Vec3 flatFwd = cam.GetFlatForward();
    Vec3 flatRight = cam.GetFlatRight();
    Vec3 wishDir = flatFwd * moveFwd + flatRight * moveRight;
    float len = wishDir.Length();
    if (len > 0.01f) wishDir = wishDir / len;

    bool isStumbling = kenshi.IsCharacterStumbling(ch);
    void* med = kenshi.GetMedicalSystem(ch);
    bool isCrippled = IsValidPtr(med) && (ReadField<uint8_t>(med, Off::MED_CRIPPLED, 0) != 0);
    bool isSneaking = (ReadField<uint8_t>(ch, Off::CHAR_STEALTH_MODE, 0) != 0);
    bool isBlockingNow = GetManualCombat().IsBlocking();
    bool isChargingNow = GetManualCombat().IsChargingHeavy();

    bool shiftHeld = input.IsKeyDown(VK_LSHIFT);
    isSprinting_ = (len > 0.01f) && shiftHeld && !isCrippled && !isSneaking && !isBlockingNow && !isChargingNow;
    float targetSprint = isSprinting_ ? 1.0f : 0.0f;
    sprintFactor_ += (targetSprint - sprintFactor_) * std::clamp(dt * 8.0f, 0.0f, 1.0f);

    void* movPtr = kenshi.GetMovementClass(ch);
    AuthenticSpeed authSpd = ComputeAuthenticSpeed(movPtr, speedMode_, isSprinting_, cfg.moveSpeedScale);
    float speedLimit = authSpd.desiredSpeed;
    Vec3 scaledWishDir = wishDir * authSpd.dirScale;

    // Track last known valid walkable ground height while grounded (extra anti-fall-through safety net!)
    if (!airborne_) {
        Vec3 curP = kenshi.GetCharacterPosition(ch);
        if (curP.IsFinite()) {
            lastSafeGroundY_ = curP.y;
            hasSafeGroundY_ = true;
        }
    }

    // --- RPG JUMP TRIGGER (WITH ANTI-CLIFF-CLIMB SLOPE CHECK & ANTI-SPAM COOLDOWN!) ---
    if (jumpRequestFrames_ > 0) {
        --jumpRequestFrames_;
        if (!airborne_ && !isStumbling && !isCrippled && jumpCooldown_ <= 0.0f) {
            Vec3 pos = kenshi.GetCharacterPosition(ch);
            float floorY = pos.y;
            float slopeNormalY = 1.0f;
            bool onGround = SampleGroundAndSlope(kenshi, pos.x, pos.z, pos.y, floorY, slopeNormalY);

            // Prevent cliff-climbing exploits: require grounded footing AND walkable slope (normal.y >= 0.72, <= ~44 deg)!
            // Also guard against exotic meshes missed by raycast: if Havok has kept our feet vertically stable
            // (|pos.y - lastSafeGroundY_| < 1.5) while raycast hit a much lower layer (dy > 12u), trust Havok footing!
            constexpr float kMaxJumpableNormalY = 0.72f;
            float dy = pos.y - floorY;
            bool havokStableOnElevatedMesh = hasSafeGroundY_ && (std::fabs(pos.y - lastSafeGroundY_) <= 1.5f) &&
                                             (!onGround || dy > 12.0f);
            bool canJumpHere = false;
            if (havokStableOnElevatedMesh) {
                canJumpHere = true;
                floorY = pos.y;
                slopeNormalY = 1.0f;
            } else if (onGround && std::fabs(dy) <= 5.5f && slopeNormalY >= kMaxJumpableNormalY) {
                canJumpHere = true;
                pos.y = floorY;
            }

            if (canJumpHere) {
                airborne_ = true;
                airborneChar_ = ch;
                airTime_ = 0.0f;
                jumpVy_ = std::clamp(cfg.jumpVelocity, 10.0f, 150.0f);
                startY_ = pos.y;
                peakY_ = pos.y;
                lastSafeGroundY_ = pos.y;
                hasSafeGroundY_ = true;
                jumpPos_ = pos;
                airFaceDir_ = flatFwd;
                // Carry real Athletics-scaled horizontal momentum cleanly into the jump!
                airHorizVel_ = (len > 0.01f) ? (wishDir * (speedLimit * 0.90f)) : Vec3{0, 0, 0};
                jumpRequestFrames_ = 0;
                WriteField<uint8_t>(ch, Off::CHAR_WANTS_GETUP, 1);
                GetFPAnimator().OnJumpTakeoff();
                kenshi.PlayCharacterSound(ch, "Footsteps", 0u);
                LogInfo("[JUMP] TAKEOFF pos=(%.1f,%.1f,%.1f) vy=%.1f speed=%.1f slopeNY=%.2f",
                        pos.x, pos.y, pos.z, jumpVy_, speedLimit, slopeNormalY);
            } else if (jumpRequestFrames_ == 0) {
                LogInfo("[JUMP] Blocked takeoff (onGround=%d dy=%.1f slopeNY=%.2f < %.2f)",
                        onGround ? 1 : 0, pos.y - floorY, slopeNormalY, kMaxJumpableNormalY);
            }
        }
    }

    // --- TRUE 3D AIRBORNE PARABOLIC JUMP INTEGRATOR (ANTI-CLIFF-CLIMB + ZERO TERRAIN FALL-THROUGH!) ---
    if (airborne_) {
        constexpr float kCharRadius = 5.0f;
        constexpr float kMaxWalkableNormalY = 0.68f; // ~47 deg cliff wall threshold

        airTime_ += fdt;
        float grav = std::clamp(cfg.jumpGravity, 20.0f, 400.0f);
        jumpVy_ = std::max(-220.0f, jumpVy_ - grav * fdt);
        airFaceDir_ = flatFwd;

        if (len > 0.01f) {
            Vec3 desiredAir = wishDir * (speedLimit * 0.82f);
            airHorizVel_.x += (desiredAir.x - airHorizVel_.x) * std::clamp(fdt * 3.8f, 0.0f, 1.0f);
            airHorizVel_.z += (desiredAir.z - airHorizVel_.z) * std::clamp(fdt * 3.8f, 0.0f, 1.0f);
        }

        // 1. Horizontal wall/building AND steep-cliff swept check!
        //    Prevents clipping through walls AND prevents penetrating inside rising cliff/hillside meshes!
        Vec3 hStep{airHorizVel_.x * fdt, 0.0f, airHorizVel_.z * fdt};
        float hDist = hStep.Length();
        if (hDist > 1e-4f) {
            Vec3 hDir = hStep / hDist;
            auto blockedAlong = [&](const Vec3& dir, float dist, float& outMaxAllowed) -> bool {
                outMaxAllowed = dist;
                bool hitWall = false;
                const float heights[3] = {4.5f, 10.5f, 16.0f};
                const float angles[3]  = {0.0f, 0.44f, -0.44f};
                for (float a : angles) {
                    float ca = std::cos(a), sa = std::sin(a);
                    Vec3 rDir{dir.x * ca - dir.z * sa, 0.0f, dir.x * sa + dir.z * ca};
                    float probeRadius = (a == 0.0f) ? kCharRadius : (kCharRadius * 0.85f);
                    for (float h : heights) {
                        Vec3 origin{jumpPos_.x, jumpPos_.y + h, jumpPos_.z};
                        Vec3 hit{};
                        if (kenshi.RaycastWorld(origin, rDir, hit, kSolidTerrainMask)) {
                            float d = (hit - origin).Length();
                            if (d < dist + probeRadius) {
                                hitWall = true;
                                float safe = std::max(0.0f, d - probeRadius);
                                if (safe < outMaxAllowed) outMaxAllowed = safe;
                            }
                        }
                    }
                }
                // Steep hillside / cliff check at destination (blocks tunneling inside slopes without hitting indoor roofs!)
                float nextX = jumpPos_.x + dir.x * (dist + 2.5f);
                float nextZ = jumpPos_.z + dir.z * (dist + 2.5f);
                float destFloorY = 0.0f, destNormY = 1.0f;
                if (SampleGroundAndSlope(kenshi, nextX, nextZ, jumpPos_.y, destFloorY, destNormY)) {
                    if (destFloorY > jumpPos_.y + 4.0f || (destNormY < kMaxWalkableNormalY && destFloorY > jumpPos_.y - 1.5f)) {
                        hitWall = true;
                        outMaxAllowed = 0.0f;
                    }
                }
                return hitWall;
            };

            float maxAllow = hDist;
            if (!blockedAlong(hDir, hDist, maxAllow)) {
                jumpPos_.x += hStep.x;
                jumpPos_.z += hStep.z;
            } else {
                jumpPos_.x += hDir.x * maxAllow;
                jumpPos_.z += hDir.z * maxAllow;

                Vec3 tangent{-hDir.z, 0.0f, hDir.x};
                float tangDot = wishDir.Dot(tangent);
                float slideSign = (tangDot >= 0.0f) ? 1.0f : -1.0f;
                Vec3 slideDir = tangent * slideSign;
                float slideDist = hDist * 0.45f;
                float slideAllow = 0.0f;
                const float slideSpeed = airHorizVel_.Length() * 0.55f;
                if (std::fabs(tangDot) > 0.1f && !blockedAlong(slideDir, slideDist, slideAllow)) {
                    jumpPos_.x += slideDir.x * slideDist;
                    jumpPos_.z += slideDir.z * slideDist;
                    airHorizVel_.x = slideDir.x * slideSpeed;
                    airHorizVel_.z = slideDir.z * slideSpeed;
                } else {
                    airHorizVel_.x = 0.0f;
                    airHorizVel_.z = 0.0f;
                }
            }
        }

        // 2. Ceiling / overhang raycast while rising so jumping indoors bonks cleanly off roofs/floors!
        float prevY = jumpPos_.y;
        float dy = jumpVy_ * fdt;
        if (dy > 0.0f) {
            Vec3 headOrigin{jumpPos_.x, jumpPos_.y + 14.0f, jumpPos_.z};
            Vec3 hitCeil{};
            if (kenshi.RaycastWorld(headOrigin, {0.0f, 1.0f, 0.0f}, hitCeil, kSolidTerrainMask)) {
                float clearance = (hitCeil.y - headOrigin.y) - 4.5f;
                if (clearance < dy) {
                    dy = std::max(0.0f, clearance);
                    jumpVy_ = -4.0f;
                }
            }
        }

        jumpPos_.y += dy;
        if (jumpPos_.y > peakY_) peakY_ = jumpPos_.y;

        // 3. CEILING-SAFE TERRAIN FLOOR & LANDING CHECK (EVERY AIRBORNE FRAME!)
        //    Ceiling-capped probe prevents indoor roof-teleports, while sky fallback (<= prevY + 8u)
        //    prevents falling through sloped outdoor terrain!
        float floorY = 0.0f;
        float floorNormY = 1.0f;
        Vec3  downhillDir{};
        bool gotFloor = SampleGroundAndSlope(
            kenshi, jumpPos_.x, jumpPos_.z, std::max(prevY, jumpPos_.y),
            floorY, floorNormY, &downhillDir);

        bool landedNow = false;
        if (gotFloor && floorY <= prevY + 6.0f) {
            // Hard terrain floor clamp: NEVER allow character to drop beneath the terrain surface
            // AND NEVER snap upward > +6.0f onto an overhead floor/roof!
            if (jumpPos_.y <= floorY + 0.5f) {
                jumpPos_.y = floorY;
                if (jumpVy_ <= 0.0f && airTime_ > 0.08f) {
                    // On steep cliffs, gently nudge outward downhill so you slide down instead of perching up the cliff!
                    if (floorNormY < kMaxWalkableNormalY && downhillDir.LengthSq() > 0.25f) {
                        jumpPos_.x += downhillDir.x * 2.5f;
                        jumpPos_.z += downhillDir.z * 2.5f;
                        float nudgeFloorY = floorY, nudgeNY = 1.0f;
                        if (SampleGroundAndSlope(kenshi, jumpPos_.x, jumpPos_.z, jumpPos_.y, nudgeFloorY, nudgeNY) &&
                            nudgeFloorY <= jumpPos_.y + 6.0f) {
                            jumpPos_.y = nudgeFloorY;
                        }
                    }
                    landedNow = true;
                } else if (jumpVy_ > 0.0f) {
                    // Rising into an uphill slope: keep feet above terrain, kill upward climb on steep cliffs
                    if (floorNormY < kMaxWalkableNormalY) {
                        jumpVy_ = 0.0f;
                    }
                }
            }
        } else if (!gotFloor && hasSafeGroundY_ && jumpPos_.y < lastSafeGroundY_ - 60.0f) {
            // Emergency anti-void safety net if Havok geometry is unloaded
            jumpPos_.y = lastSafeGroundY_;
            landedNow = true;
        }

        // Failsafe on very long falls / stuck-in-air (only fires when floor lost or stalled vertically!)
        if (!landedNow && airTime_ > 6.5f && (!gotFloor || std::fabs(jumpVy_) < 1.0f)) {
            if (gotFloor && floorY <= prevY + 6.0f && jumpPos_.y < floorY) jumpPos_.y = floorY;
            landedNow = true;
        }

        if (landedNow) {
            float impactVy = std::fabs(jumpVy_);
            // Sync Havok ground capsule position cleanly without twisting facing or killing sprint momentum!
            float faceYaw = std::atan2(flatFwd.x, flatFwd.z);
            Quat faceQ = Quat::FromAxisAngle({0, 1, 0}, faceYaw);
            kenshi.TeleportCharacter(ch, jumpPos_, faceQ);
            // Immediately restore exact visual facing & Athletics momentum on the SAME landing frame!
            if (IsValidPtr(movPtr)) {
                WriteField<Vec3>(movPtr, 0xC4, jumpPos_);
                WriteField<Vec3>(movPtr, 0xD0, flatFwd);
                if (len > 0.01f) {
                    WriteField<float>(movPtr, 0xB8, speedLimit);
                    WriteField<float>(movPtr, 0xBC, authSpd.scaledMax);
                }
            }
            kenshi.SetAnimPosAndDir(ch, jumpPos_, flatFwd);
            GetFPAnimator().OnJumpLand(impactVy);
            kenshi.PlayCharacterSound(ch, "Footsteps", 0u);
            LogInfo("[JUMP] LANDED pos=(%.1f,%.1f,%.1f) peakGain=+%.2f gndY=%.1f slopeNY=%.2f airTime=%.2fs",
                    jumpPos_.x, jumpPos_.y, jumpPos_.z, peakY_ - startY_, floorY, floorNormY, airTime_);
            airborne_ = false;
            airborneChar_ = nullptr;
            jumpVy_ = 0.0f;
            jumpCooldown_ = (floorNormY < kMaxWalkableNormalY) ? 0.55f : 0.38f;
            lastSafeGroundY_ = jumpPos_.y;
            hasSafeGroundY_ = true;
            // FALL THROUGH directly into Grounded WASD below so held WASD/Sprint keeps 100% momentum & direction!
        } else {
            // Still airborne: apply frame's exact airborne position to mover & skeleton
            if (IsValidPtr(movPtr)) {
                WriteField<Vec3>(movPtr, 0xC4, jumpPos_);
                WriteField<Vec3>(movPtr, 0xD0, airFaceDir_);
            }
            kenshi.SetAnimPosAndDir(ch, jumpPos_, airFaceDir_);
            SyncAirborneSceneNode(ch, jumpPos_);
            isMoving_ = true;
            wasMoving_ = true;
            groundIntentActive_ = false;
            groundHasMove_ = false;
            return;
        }
    }

    // --- GROUNDED WASD LOCOMOTION ---
    // If genuinely stumbling from taking an unblocked hit, let Kenshi's brief stumble recoil play cleanly.
    // Otherwise, clear any stale combat-technique movement lock AND cache ground intent so
    // OnPreCharMoveUpdate re-asserts it right before CharMovement::update (after CombatClass::update)!
    if (isStumbling) {
        isMoving_ = false;
        isSprinting_ = false;
        wasMoving_ = false;
        groundIntentActive_ = false;
        groundHasMove_ = false;
        return;
    }

    groundIntentActive_ = true;
    groundFaceDir_ = flatFwd;
    groundSpeedLimit_ = authSpd.scaledMax;

    if (len > 0.01f) {
        groundHasMove_ = true;
        groundWishDir_ = scaledWishDir;
        WriteField<uint8_t>(ch, Off::CHAR_WANTS_GETUP, 1);
        kenshi.ClearCombatMovementLock(ch);
        kenshi.SetDirectMovement(ch, scaledWishDir, authSpd.scaledMax);
        if (IsValidPtr(movPtr)) {
            WriteField<float>(movPtr, 0xBC, authSpd.scaledMax);
        }
        float actSpd = IsValidPtr(movPtr) ? ReadField<float>(movPtr, 0xB8, 0.0f) : 0.0f;
        if (std::isfinite(actSpd) && actSpd > 2.0f) {
            kenshi.AwardRunningXP(ch, fdt, std::min(actSpd, authSpd.realMax));
        }
        kenshi.FaceDirection(ch, flatFwd);
        isMoving_ = true;
    } else {
        groundHasMove_ = false;
        groundWishDir_ = {0.0f, 0.0f, 0.0f};
        if (wasMoving_) {
            // Stop velocity AND immediately restore MOVE_NORMAL (0) so Kenshi's AI pathfinder
            // (Jobs, Obedient Slave labour/follow, Talk, Loot, Medic, Rescue) can walk immediately!
            Vec3 zero{0.0f, 0.0f, 0.0f};
            kenshi.SetDirectMovement(ch, zero, 0.0f);
            kenshi.SetMovementMode(ch, 0 /* MOVE_NORMAL */);
        }
        void* mov = kenshi.GetMovementClass(ch);
        bool aiMoving = IsValidPtr(mov) &&
                        ((ReadField<uint8_t>(mov, 0x24, 0) != 0) ||
                         (ReadField<float>(mov, 0xB8, 0.0f) > 1.5f));
        if (cfg.turnInPlace && cam.IsUsingFirstPersonView() && !aiMoving && !rpg.jobsEnabled && rpg.slaveState != 1) {
            kenshi.FaceDirection(ch, flatFwd);
        }
        isMoving_ = false;
    }

    wasMoving_ = isMoving_;
}

} // namespace bfp
