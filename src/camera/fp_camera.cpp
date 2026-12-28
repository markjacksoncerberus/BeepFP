#include "camera/fp_camera.h"
#include "camera/fp_viewmodel.h"
#include "combat/manual_combat.h"
#include "viewmodel/fp_animator.h"
#include "movement/wasd_move.h"
#include "rpg/fp_interact.h"
#include "rpg/fp_inventory.h"
#include "rpg/weapon_mods.h"
#include "rpg/quest_engine.h"
#include "core/config.h"
#include "core/log.h"
#include "engine/kenshi_api.h"
#include "engine/ogre_bridge.h"
#include "engine/mygui_bridge.h"
#include "input/input_manager.h"
#include <algorithm>
#include <cmath>

namespace bfp {

static FirstPersonCamera g_fpCam;
FirstPersonCamera& GetFPCamera() { return g_fpCam; }

namespace {
float WrapAngleRad(float a) {
    if (!std::isfinite(a)) return 0.0f;
    return std::remainder(a, 2.0f * PI);
}
} // namespace

void FirstPersonCamera::Toggle() {
    SetEnabled(!IsEnabled());
}

void FirstPersonCamera::DrainPendingToggle() {
    int req = pendingToggle_.exchange(-1, std::memory_order_acq_rel);
    if (req == 0) SetEnabled(false);
    else if (req == 1) SetEnabled(true);
}

void FirstPersonCamera::SetTargetZoomDist(float dist) {
    float maxD = std::clamp(GetConfig().thirdPersonMaxDist, 20.0f, 160.0f);
    if (!std::isfinite(dist) || dist < 11.5f) {
        targetZoomDist_ = 0.0f;
    } else {
        targetZoomDist_ = std::clamp(dist, 12.0f, maxD);
    }
}

void FirstPersonCamera::SetYawPitch(float yaw, float pitch) {
    yaw_ = smoothYaw_ = WrapAngleRad(yaw);
    pitch_ = smoothPitch_ = std::isfinite(pitch) ? std::clamp(pitch, -1.42f, 1.42f) : 0.0f;
    smoothYawAtomic_.store(smoothYaw_, std::memory_order_relaxed);
}

void FirstPersonCamera::TriggerStumbleJolt(float strength) {
    if (!std::isfinite(strength)) return;
    stumbleSign_ = -stumbleSign_;
    stumbleRoll_      = std::clamp(stumbleSign_ * 0.16f * strength, -0.26f, 0.26f);
    stumblePitchKick_ = std::clamp(-0.11f * strength, -0.22f, 0.22f);
}

void FirstPersonCamera::SetTrueHeadWorldPos(const Vec3& pos) {
    if (!pos.IsFinite() || pos.LengthSq() < 1e-4f) return;
    void* ch = GetKenshi().GetControlledCharacter();
    if (IsValidPtr(ch)) {
        bool isDowned = GetKenshi().IsCharacterRagdolled(ch) || GetKenshi().IsCharacterUnconsciousOrDead(ch);
        bool isStumb  = GetKenshi().IsCharacterStumbling(ch);
        Vec3 baseRoot = GetWasdMovement().IsAirborne()
            ? GetWasdMovement().GetAirbornePos()
            : GetKenshi().GetCharacterPosition(ch);
        Vec3 off = pos - baseRoot;
        float maxRangeSq = isDowned ? 2500.0f : 1600.0f;
        if (off.LengthSq() > maxRangeSq) {
            trueHeadValid_ = false; // Invalidate stale pre-teleport head pos immediately!
            return;
        }
        // Record standing/running vertical head height AND forward spine lean along character facing
        // (supports tiny/crouched Hivers down to ~6u through max-height/long-leg giants up to ~52u!)
        if (!isDowned && !isStumb && !GetWasdMovement().IsAirborne() && off.y >= 6.0f && off.y <= 52.0f) {
            lastHeadOffset_ = {0.0f, off.y, 0.0f};
            float fwdLean = off.Dot(GetFlatForward());
            if (std::isfinite(fwdLean)) {
                lastHeadLocalFwd_ = std::clamp(fwdLean, -0.50f, 5.50f);
            }
        }
    }
    trueHeadPos_ = pos;
    trueHeadValid_ = true;
}

void FirstPersonCamera::SetCharacterProportions(float heightScale, float bodyBulk) {
    if (std::isfinite(heightScale)) {
        charHeightScale_ = std::clamp(heightScale, 0.55f, 2.25f);
    }
    if (std::isfinite(bodyBulk)) {
        charBodyBulk_ = std::clamp(bodyBulk, 0.60f, 2.25f);
    }
}

void FirstPersonCamera::SetEnabled(bool enabled) {
    auto& kenshi = GetKenshi();
    auto& ogre = GetOgre();
    auto& input = GetInput();
    auto& mygui = GetMyGui();

    // Never enable FP mode or lock cursor while on Main Menu, during Load/New Game transition, or in Character Creator!
    if (enabled && (kenshi.IsWorldTransitioning() || kenshi.IsInCharacterEditor() || !IsValidPtr(kenshi.GetControlledCharacter()))) {
        return;
    }
    if (IsEnabled() == enabled) return;
    enabled_.store(enabled, std::memory_order_release);
    GetConfig().fpEnabled = enabled;

    if (enabled) {
        void* cam = kenshi.GetCameraClass();
        if (IsValidPtr(cam)) {
            float rawYaw = ReadField<float>(cam, Off::CAM_YAW, 0.0f);
            yaw_ = WrapAngleRad(rawYaw);
            float prevPitch = ReadField<float>(cam, Off::CAM_PITCH, 0.45f);
            if (std::isfinite(prevPitch) && prevPitch > 0.15f && prevPitch < 1.35f) savedThirdPersonPitch_ = prevPitch;
            void* cNode = ReadField<void*>(cam, Off::CAM_CENTER_NODE, nullptr);
            void* nNode = ReadField<void*>(cam, Off::CAM_NODE, nullptr);
            if (IsValidPtr(cNode) && IsValidPtr(nNode)) {
                float d = (ogre.NodeGetDerivedPosition(nNode) - ogre.NodeGetDerivedPosition(cNode)).Length();
                if (std::isfinite(d) && d > 20.0f && d < 600.0f) savedThirdPersonDist_ = d;
            }
            pitch_ = 0.0f; // Start looking cleanly level at the horizon
            smoothYaw_ = yaw_;
            smoothPitch_ = pitch_;
            smoothYawAtomic_.store(smoothYaw_, std::memory_order_relaxed);
        }
        stumbleRoll_ = 0.0f;
        stumblePitchKick_ = 0.0f;
        downedRoll_ = 0.0f;
        wasDowned_ = false;
        crossbowAdsTarget_ = false;
        crossbowAdsBlend_ = 0.0f;
        crossbowFovKick_ = 0.0f;
        recoilPendingPitch_ = 0.0f;
        recoilPendingYaw_ = 0.0f;
        recoilRecoverPitch_ = 0.0f;
        recoilRecoverYaw_ = 0.0f;
        holdingCrossbowForSway_ = false;
        aimSwayPitch_ = 0.0f;
        aimSwayYaw_ = 0.0f;
        trueHeadValid_ = false;
        eyeValid_ = false;

        // Pre-seed eye & basis cleanly on frame 0 so nothing reads stale coords from a prior session!
        void* ch = kenshi.GetControlledCharacter();
        if (IsValidPtr(ch)) {
            lastChar_ = ch;
            lastCharSerial_ = ReadField<Hand>(ch, Off::CHAR_HANDLE).serial;
            Quat q0 = Quat::FromYawPitch(smoothYaw_, smoothPitch_);
            camFwd_   = q0.Rotate({0.0f, 0.0f, 1.0f}).Normalized();
            camRight_ = q0.Rotate({-1.0f, 0.0f, 0.0f}).Normalized();
            pivotPos_ = kenshi.GetCharacterPosition(ch) + lastHeadOffset_ + Vec3{0.0f, GetConfig().eyeUpOffset, 0.0f};
            eyePos_   = pivotPos_;
        }
        // Preserve player's chosen 1st/3rd zoom distance when returning from World Cam!
        float maxD = std::clamp(GetConfig().thirdPersonMaxDist, 20.0f, 160.0f);
        targetZoomDist_ = (targetZoomDist_ < 11.5f) ? 0.0f : std::clamp(targetZoomDist_, 12.0f, maxD);
        smoothZoomDist_ = targetZoomDist_;
        collidedArmLen_ = smoothZoomDist_;
        actualZoomDist_ = smoothZoomDist_;
        bool in3p = (actualZoomDist_ >= kThirdPersonEnterThreshold);
        prevThirdPerson_ = in3p;
        prevTargetThirdPerson_ = (targetZoomDist_ >= kThirdPersonEnterThreshold);
        thirdPersonActive_.store(in3p, std::memory_order_release);
        actualZoomAtomic_.store(actualZoomDist_, std::memory_order_relaxed);
        GetFPAnimator().Reset();

        float dummyX, dummyY;
        input.ConsumeMouseDelta(dummyX, dummyY);
        (void)input.ConsumeMouseWheelNotches();
        bool freeCur = GetConfig().showOverlayMenu || kenshi.IsGamePaused();
        input.SetCursorCaptured(!freeCur);
        mygui.SetCursorVisible(freeCur && !input.IsAnyOverlayModalOpen());
        mygui.ApplyMinimalFpHud(GetConfig().minimalFpHud, GetConfig().hideAllVanillaHud || GetConfig().useCustomFpHud);
        GetManualCombat().PushFeed(in3p ? "3RD PERSON ACTION CAM" : "1ST PERSON CAM", 0xFF88E8FF);
        LogInfo("Action Camera ENABLED (zoomDist=%.1f, mode=%s)", targetZoomDist_, in3p ? "3P" : "1P");
    } else {
        thirdPersonActive_.store(false, std::memory_order_release);
        actualZoomAtomic_.store(0.0f, std::memory_order_relaxed);
        GetFPViewmodel().RestoreAll();
        GetFPAnimator().Reset();
        input.SetCursorCaptured(false);
        mygui.SetCursorVisible(true);
        mygui.ApplyMinimalFpHud(false, false);

        // Restore comfortable RTS World Cam distance & pitch (never leaving RTS camera inside character!)
        void* cam = kenshi.GetCameraClass();
        if (IsValidPtr(cam)) {
            void* cNode = ReadField<void*>(cam, Off::CAM_CENTER_NODE, nullptr);
            void* nNode = ReadField<void*>(cam, Off::CAM_NODE, nullptr);
            void* ch = kenshi.GetControlledCharacter();
            if (IsValidPtr(cNode) && IsValidPtr(ch)) {
                ogre.NodeSetPosition(cNode, kenshi.GetCharacterPosition(ch) + Vec3{0.0f, 12.0f, 0.0f});
                ogre.NodeSetOrientation(cNode, Quat::FromYawPitch(yaw_, savedThirdPersonPitch_));
            }
            if (IsValidPtr(nNode)) {
                float restoreDist = std::max(savedThirdPersonDist_, 95.0f);
                ogre.NodeSetPosition(nNode, {0.0f, 0.0f, -restoreDist});
                ogre.NodeSetOrientation(nNode, Quat{});
            }
            WriteField<float>(cam, Off::CAM_PITCH, savedThirdPersonPitch_);
        }

        void* ogreCam = kenshi.GetOgreCamera();
        if (IsValidPtr(ogreCam)) {
            ogre.CameraSetFOVy(ogreCam, 45.0f * DEG2RAD);
            ogre.CameraSetNearClip(ogreCam, 5.0f);
        }
        GetManualCombat().PushFeed("WORLD CAM (RTS)", 0xFFE8C87A);
        LogInfo("Action Camera DISABLED -> World Cam (saved zoom=%.1f)", targetZoomDist_);
    }
}

void FirstPersonCamera::ResetOnWorldUnload() {
    enabled_.store(false, std::memory_order_release);
    thirdPersonActive_.store(false, std::memory_order_release);
    pendingToggle_.store(-1, std::memory_order_release);
    actualZoomAtomic_.store(0.0f, std::memory_order_relaxed);
    GetConfig().fpEnabled = false;
    lastChar_ = nullptr;
    lastCharSerial_ = 0;
    trueHeadValid_ = false;
    eyeValid_ = false;
    lastHeadOffset_ = {0.0f, 17.1f, 0.0f};
    lastHeadLocalFwd_ = 0.85f;
    charHeightScale_ = 1.0f;
    charBodyBulk_ = 1.0f;
    airCamClearance_ = 0.0f;
    prevThirdPerson_ = false;
    prevTargetThirdPerson_ = false;
    stumbleRoll_ = 0.0f;
    stumblePitchKick_ = 0.0f;
    downedRoll_ = 0.0f;
    wasDowned_ = false;
    crossbowAdsTarget_ = false;
    crossbowAdsBlend_ = 0.0f;
    crossbowFovKick_ = 0.0f;
    recoilPendingPitch_ = 0.0f;
    recoilPendingYaw_ = 0.0f;
    recoilRecoverPitch_ = 0.0f;
    recoilRecoverYaw_ = 0.0f;
    holdingCrossbowForSway_ = false;
    aimSwayPitch_ = 0.0f;
    aimSwayYaw_ = 0.0f;
    lAltDown_ = false;
    lAltTainted_ = false;
    lAltHoldSec_ = 0.0f;
    GetInput().SetCursorCaptured(false);
    GetMyGui().SetCursorVisible(true);
    GetFPAnimator().Reset();
}

Vec3 FirstPersonCamera::GetFlatForward() const {
    Vec3 f{camFwd_.x, 0.0f, camFwd_.z};
    if (f.LengthSq() < 1e-5f) return {0.0f, 0.0f, 1.0f};
    return f.Normalized();
}

Vec3 FirstPersonCamera::GetFlatRight() const {
    Vec3 r{camRight_.x, 0.0f, camRight_.z};
    if (r.LengthSq() < 1e-5f) return {-1.0f, 0.0f, 0.0f};
    return r.Normalized();
}

void FirstPersonCamera::UpdateInput(float dt) {
    DrainPendingToggle();

    auto& cfg = GetConfig();
    auto& input = GetInput();
    auto& kenshi = GetKenshi();
    auto& mygui = GetMyGui();

    if (!std::isfinite(dt) || dt < 0.0f) dt = 0.0f;
    dt = std::min(dt, 0.1f);
    lastDt_ = dt;

    void* ch = kenshi.GetControlledCharacter();

    // Clean Left-Alt quick-tap detection (< 0.24s, no Alt+Tab / Alt+F4 / Right-Alt double-toggle / click / focus-loss):
    // Lets the player tap EITHER Left Alt or Right Alt from ANY 1st/3rd zoom distance to jump to/from World Cam,
    // while HOLDING Left Alt still frees the cursor / highlights loot without leaving Action Cam!
    static float s_rAltCooldownSec = 0.0f;
    if (s_rAltCooldownSec > 0.0f) s_rAltCooldownSec = std::max(0.0f, s_rAltCooldownSec - dt);
    if (input.IsKeyDown(cfg.vkToggleFP) || input.WasKeyPressed(cfg.vkToggleFP)) {
        s_rAltCooldownSec = 0.35f;
        lAltTainted_ = true; // Pressing both Alts together toggles ONCE, never double-toggles back on!
    }

    bool uiBlocksHotkeys = cfg.showOverlayMenu ||
                           GetFPInteract().IsInDialogue() ||
                           GetFPInventory().IsOpen() ||
                           GetFPInventory().IsNativeInventoryOpen() ||
                           GetWeaponMods().IsWorkbenchOpen() ||
                           GetQuestEngine().IsDialogueOpen() ||
                           GetQuestEngine().IsJournalOpen() ||
                           kenshi.IsAnyNativeUiModalOpen() ||
                           input.DoesOverlayWantTextInput();

    if (cfg.leftAltTapTogglesWorldCam && !uiBlocksHotkeys) {
        bool lAlt = input.IsKeyDown(VK_LMENU);
        if (!input.IsWindowFocused()) {
            lAltDown_ = false;
            lAltTainted_ = true;
            lAltHoldSec_ = 0.0f;
        } else if (lAlt && !lAltDown_) {
            lAltDown_ = true;
            lAltTainted_ = (s_rAltCooldownSec > 0.0f);
            lAltHoldSec_ = 0.0f;
        } else if (lAlt && lAltDown_) {
            lAltHoldSec_ += dt;
            if (input.IsKeyDown(VK_TAB) || input.IsKeyDown(VK_F4) || input.IsKeyDown(VK_RETURN) ||
                input.IsKeyDown(cfg.vkToggleFP) ||
                input.IsMouseLeftDown() || input.IsMouseRightDown() || input.IsKeyDown('E') ||
                lAltHoldSec_ >= 0.24f) {
                lAltTainted_ = true;
            }
        } else if (!lAlt && lAltDown_) {
            lAltDown_ = false;
            if (!lAltTainted_ && s_rAltCooldownSec <= 0.0f && lAltHoldSec_ < 0.24f && (IsEnabled() || IsValidPtr(ch))) {
                Toggle();
            }
            lAltHoldSec_ = 0.0f;
            lAltTainted_ = false;
        }
    } else {
        lAltDown_ = false;
        lAltTainted_ = false;
        lAltHoldSec_ = 0.0f;
    }

    GetFPViewmodel().UpdateFrame(ch);

    static bool s_hidMyGuiForModalInWorldCam = false;
    if (!IsEnabled()) {
        // Drain wheel so stale RTS scroll never snaps Action Cam when re-entering!
        (void)input.ConsumeMouseWheelNotches();
        if (input.IsAnyOverlayModalOpen()) {
            mygui.SetCursorVisible(false);
            s_hidMyGuiForModalInWorldCam = true;
        } else if (s_hidMyGuiForModalInWorldCam) {
            mygui.SetCursorVisible(true);
            s_hidMyGuiForModalInWorldCam = false;
        }
        return;
    }
    s_hidMyGuiForModalInWorldCam = false;

    // Reset per-character camera state on squad switch or respawn!
    uint32_t curSerial = IsValidPtr(ch) ? ReadField<Hand>(ch, Off::CHAR_HANDLE).serial : 0;
    if (ch != lastChar_ || curSerial != lastCharSerial_) {
        lastChar_ = ch;
        lastCharSerial_ = curSerial;
        trueHeadValid_ = false;
        eyeValid_ = false;
        lastHeadOffset_ = {0.0f, 17.1f, 0.0f};
        lastHeadLocalFwd_ = 0.85f;
        charHeightScale_ = 1.0f;
        charBodyBulk_ = 1.0f;
        airCamClearance_ = 0.0f;
        stumbleRoll_ = 0.0f;
        stumblePitchKick_ = 0.0f;
        downedRoll_ = 0.0f;
        wasDowned_ = false;
        crossbowAdsTarget_ = false;
        crossbowAdsBlend_ = 0.0f;
        crossbowFovKick_ = 0.0f;
        recoilPendingPitch_ = 0.0f;
        recoilPendingYaw_ = 0.0f;
        recoilRecoverPitch_ = 0.0f;
        recoilRecoverYaw_ = 0.0f;
        holdingCrossbowForSway_ = false;
        aimSwayPitch_ = 0.0f;
        aimSwayYaw_ = 0.0f;
        GetFPAnimator().Reset();
        if (IsValidPtr(ch)) {
            // Sync Kenshi's floor, interior culling, and audio tracking to the newly controlled squadmate!
            kenshi.FollowCharacter(ch);
            void* mov = kenshi.GetMovementClass(ch);
            if (IsValidPtr(mov)) {
                Vec3 dir = ReadField<Vec3>(mov, 0xD0, {0.0f, 0.0f, 1.0f});
                if (dir.IsFinite() && (dir.x * dir.x + dir.z * dir.z) > 0.01f) {
                    yaw_ = WrapAngleRad(std::atan2(dir.x, dir.z));
                    smoothYaw_ = yaw_;
                    pitch_ = 0.0f;
                    smoothPitch_ = 0.0f;
                    smoothYawAtomic_.store(smoothYaw_, std::memory_order_relaxed);
                }
            }
            LogInfo("[CAM] Switched FP character -> \"%s\" (serial=%u)", kenshi.GetCharacterName(ch), curSerial);
        }
    }

    // Hold Left Alt, open F10 menu, open FP Inventory/Shop, native modal/inventory, or enter Dialogue to release cursor cleanly
    bool holdingAlt = input.IsKeyDown(VK_LMENU);
    bool nativeModal = kenshi.IsAnyNativeUiModalOpen() || GetFPInventory().IsNativeInventoryOpen();
    bool uiActive = cfg.showOverlayMenu || holdingAlt || kenshi.IsGamePaused() ||
                    GetFPInteract().IsInDialogue() || GetFPInventory().IsOpen() ||
                    GetWeaponMods().IsWorkbenchOpen() ||
                    GetQuestEngine().IsDialogueOpen() || GetQuestEngine().IsJournalOpen() ||
                    nativeModal;
    bool wantFreeCursor = uiActive;

    // Quick Squad Cycling in First Person via '[' and ']' (when not typing/in dialogue/in any UI modal)
    if (!uiBlocksHotkeys && input.IsWindowFocused()) {
        if (input.WasKeyPressed(VK_OEM_4 /* '[' */)) {
            if (kenshi.CyclePlayerCharacter(-1)) {
                void* nextCh = kenshi.GetControlledCharacter();
                char buf[96];
                std::snprintf(buf, sizeof(buf), "SQUAD -> %s", nextCh ? kenshi.GetCharacterName(nextCh) : "?");
                GetManualCombat().PushFeed(buf, 0xFFE8C87A);
            }
        } else if (input.WasKeyPressed(VK_OEM_6 /* ']' */)) {
            if (kenshi.CyclePlayerCharacter(+1)) {
                void* nextCh = kenshi.GetControlledCharacter();
                char buf[96];
                std::snprintf(buf, sizeof(buf), "SQUAD -> %s", nextCh ? kenshi.GetCharacterName(nextCh) : "?");
                GetManualCombat().PushFeed(buf, 0xFFE8C87A);
            }
        }
    }

    input.SetCursorCaptured(!wantFreeCursor);
    mygui.SetCursorVisible(wantFreeCursor && !input.IsAnyOverlayModalOpen());
    // When native inventory/shop is open, temporarily reveal vanilla SquadPanel so dragging items onto squadmates works!
    bool hideVanillaAll = (cfg.hideAllVanillaHud || cfg.useCustomFpHud) && !nativeModal;
    mygui.ApplyMinimalFpHud(cfg.minimalFpHud && !holdingAlt, hideVanillaAll);

    float dx = 0.0f, dy = 0.0f;
    input.ConsumeMouseDelta(dx, dy);
    float wheelNotches = input.ConsumeMouseWheelNotches();
    if (!std::isfinite(dx)) dx = 0.0f;
    if (!std::isfinite(dy)) dy = 0.0f;
    if (!std::isfinite(wheelNotches)) wheelNotches = 0.0f;

    bool isDownedNow = IsValidPtr(ch) && (kenshi.IsCharacterUnconsciousOrDead(ch) || kenshi.IsCharacterRagdolled(ch));
    if (isDownedNow && !wasDowned_) {
        downedAnchorYaw_ = yaw_;
        downedAnchorPitch_ = std::clamp(pitch_, -0.35f, 0.25f);
    }
    wasDowned_ = isDownedNow;

    // Smooth FPS Iron-Sights & Optical Scope ADS zoom blend & recoil FOV kick decay
    {
        float adsRate = (crossbowAdsTarget_ ? 14.0f : 11.0f) * crossbowAdsSpeedMult_;
        float adsAlpha = (dt > 1e-5f) ? std::clamp(1.0f - std::exp(-dt * adsRate), 0.05f, 1.0f) : 0.25f;
        crossbowAdsBlend_ += ((crossbowAdsTarget_ ? 1.0f : 0.0f) - crossbowAdsBlend_) * adsAlpha;
        if (!crossbowAdsTarget_ && crossbowAdsBlend_ < 0.004f) crossbowAdsBlend_ = 0.0f;
        if (crossbowAdsTarget_  && crossbowAdsBlend_ > 0.996f) crossbowAdsBlend_ = 1.0f;
        crossbowFovKick_ *= std::exp(-dt * 15.0f);
        if (std::fabs(crossbowFovKick_) < 0.01f) crossbowFovKick_ = 0.0f;
    }

    if (!wantFreeCursor && input.IsWindowFocused()) {
        lastDx_ = dx;
        lastDy_ = dy;
        // True focal-length ADS mouse sensitivity scaling (exact 1:1 monitor-distance match across 1x..4.5x!)
        float baseTan = std::tan(std::clamp(cfg.fovDeg, 35.0f, 120.0f) * 0.5f * DEG2RAD);
        float currTan = std::tan(std::clamp(currentFovDeg_, 8.0f, 120.0f) * 0.5f * DEG2RAD);
        float effSens = cfg.mouseSensitivity * std::clamp(currTan / std::max(0.05f, baseTan), 0.04f, 1.0f);
        yaw_ = WrapAngleRad(yaw_ - dx * effSens);

        // Kenshi's Ogre camera has a +Z local view axis (180 deg Y relative to centerNode),
        // so positive X-pitch tilts the view DOWN; therefore dy > 0 (mouse down) -> +pitch,
        // and dy < 0 (mouse up) -> -pitch! (Flipped cleanly if cfg.invertY is enabled.)
        float ySign = cfg.invertY ? -1.0f : 1.0f;
        float minP = IsThirdPersonAction() ? -1.18f : -1.42f;
        float maxP = IsThirdPersonAction() ?  1.28f :  1.42f;
        float deltaPitch = ySign * dy * effSens;
        pitch_ = std::clamp(pitch_ + deltaPitch, minP, maxP);
        if (deltaPitch > 0.0f && recoilRecoverPitch_ < 0.0f) {
            recoilRecoverPitch_ = std::min(0.0f, recoilRecoverPitch_ + deltaPitch);
        }

        // Smooth Mouse Wheel Zoom: 1st-Person (0) <-> 3rd-Person Action Cam (14..thirdPersonMaxDist)!
        if (std::fabs(wheelNotches) > 1e-3f) {
            float maxD = std::clamp(cfg.thirdPersonMaxDist, 20.0f, 160.0f);
            float step = std::clamp(cfg.thirdPersonScrollStep, 2.0f, 25.0f);
            if (wheelNotches < 0.0f) {
                // Scroll DOWN -> zoom OUT into 3rd Person Action Cam
                if (targetZoomDist_ <= 0.01f) {
                    // First notch clears the back of the head cleanly instead of stopping inside the skull!
                    targetZoomDist_ = std::clamp(std::max(14.0f, step * 2.0f), 12.0f, maxD);
                    float extra = std::max(0.0f, (-wheelNotches) - 1.0f);
                    if (extra > 0.01f) {
                        targetZoomDist_ = std::clamp(targetZoomDist_ + extra * step, 12.0f, maxD);
                    }
                } else {
                    targetZoomDist_ = std::clamp(targetZoomDist_ + (-wheelNotches) * step, 12.0f, maxD);
                }
            } else {
                // Scroll UP -> zoom IN toward 1st Person
                targetZoomDist_ -= wheelNotches * step;
                if (targetZoomDist_ < 11.5f) {
                    targetZoomDist_ = 0.0f; // Snap smoothly right back into full 1st Person!
                }
            }
        }
    } else {
        lastDx_ = 0.0f;
        lastDy_ = 0.0f;
    }

    // Smooth damped crossbow recoil climb & gentle partial recovery
    if (!kenshi.IsGamePaused()) {
        float minP = IsThirdPersonAction() ? -1.18f : -1.42f;
        float maxP = IsThirdPersonAction() ?  1.28f :  1.42f;
        if (std::fabs(recoilPendingPitch_) > 1e-5f || std::fabs(recoilPendingYaw_) > 1e-5f) {
            float climbAlpha = (dt > 1e-5f) ? std::clamp(1.0f - std::exp(-dt * 28.0f), 0.10f, 1.0f) : 0.35f;
            float dp = recoilPendingPitch_ * climbAlpha;
            float dyKick = recoilPendingYaw_ * climbAlpha;
            recoilPendingPitch_ -= dp;
            recoilPendingYaw_   -= dyKick;
            if (std::fabs(recoilPendingPitch_) < 1e-5f) recoilPendingPitch_ = 0.0f;
            if (std::fabs(recoilPendingYaw_)   < 1e-5f) recoilPendingYaw_   = 0.0f;
            pitch_       = std::clamp(pitch_ + dp, minP, maxP);
            smoothPitch_ = std::clamp(smoothPitch_ + dp * 0.65f, minP, maxP);
            yaw_         = WrapAngleRad(yaw_ + dyKick);
            smoothYaw_   = WrapAngleRad(smoothYaw_ + dyKick * 0.65f);
        } else if (std::fabs(recoilRecoverPitch_) > 1e-5f || std::fabs(recoilRecoverYaw_) > 1e-5f) {
            float recAlpha = (dt > 1e-5f) ? std::clamp(1.0f - std::exp(-dt * 5.5f), 0.0f, 1.0f) : 0.0f;
            float rp = recoilRecoverPitch_ * recAlpha;
            float ry = recoilRecoverYaw_   * recAlpha;
            recoilRecoverPitch_ -= rp;
            recoilRecoverYaw_   -= ry;
            if (std::fabs(recoilRecoverPitch_) < 1e-5f) recoilRecoverPitch_ = 0.0f;
            if (std::fabs(recoilRecoverYaw_)   < 1e-5f) recoilRecoverYaw_   = 0.0f;
            pitch_ = std::clamp(pitch_ - rp, minP, maxP);
            yaw_   = WrapAngleRad(yaw_ - ry);
        }
    }

    // Always enforce 3P pitch bounds unconditionally whenever in 3rd-Person Action Cam
    if (IsThirdPersonAction()) {
        pitch_ = std::clamp(pitch_, -1.18f, 1.28f);
    }

    // Immersive unconscious/ragdoll 1st-Person pan limit: restrict yaw/pitch to a realistic
    // lying-down head-turn cone (±41 deg yaw, -39..+22 deg pitch). Scrolling out to 3rd-Person
    // unlocks full 360-degree camera orbit so the player can still survey the battlefield!
    if (isDownedNow && IsUsingFirstPersonView()) {
        constexpr float kDownedMaxYawOffset = 0.72f; // ~41 deg left/right head turn
        float relYaw = WrapAngleRad(yaw_ - downedAnchorYaw_);
        yaw_   = WrapAngleRad(downedAnchorYaw_ + std::clamp(relYaw, -kDownedMaxYawOffset, kDownedMaxYawOffset));
        pitch_ = std::clamp(pitch_, -0.68f, 0.38f);
    }

    // Smooth framerate-independent zoom interpolation (glides smoothly between 1P and 3P!)
    float zoomAlpha = (dt > 1e-5f) ? std::clamp(1.0f - std::exp(-dt * 14.0f), 0.05f, 1.0f) : 0.25f;
    smoothZoomDist_ += (targetZoomDist_ - smoothZoomDist_) * zoomAlpha;
    if (targetZoomDist_ <= 0.01f && smoothZoomDist_ < 0.15f) {
        smoothZoomDist_ = 0.0f;
    }

    // Framerate-independent exponential smoothing (consistent feel from 30 FPS to 240 FPS!)
    float baseAlpha = 1.0f - std::clamp(cfg.lookSmooth, 0.0f, 0.85f);
    float alpha = (dt > 1e-5f) ? (1.0f - std::pow(1.0f - baseAlpha, dt * 60.0f)) : baseAlpha;
    alpha = std::clamp(alpha, 0.05f, 1.0f);

    float diffYaw = WrapAngleRad(yaw_ - smoothYaw_);
    smoothYaw_ = WrapAngleRad(smoothYaw_ + diffYaw * alpha);
    smoothPitch_ = std::clamp(smoothPitch_ + (pitch_ - smoothPitch_) * alpha, -1.42f, 1.42f);
    smoothYawAtomic_.store(smoothYaw_, std::memory_order_relaxed);

    // Decay stumble camera recoil smoothly; gently tilt head to the side when unconscious/downed!
    if (!kenshi.IsGamePaused()) {
        float decay = std::exp(-dt * 7.5f);
        stumbleRoll_ *= decay;
        stumblePitchKick_ *= decay;
        bool isDowned = IsValidPtr(ch) && (kenshi.IsCharacterUnconsciousOrDead(ch) || kenshi.IsCharacterRagdolled(ch));
        float targetDownRoll = (isDowned && IsUsingFirstPersonView()) ? 0.30f : 0.0f;
        downedRoll_ += (targetDownRoll - downedRoll_) * std::clamp(dt * 4.5f, 0.0f, 1.0f);
    }
}

void FirstPersonCamera::ApplyToCamera(void* cameraClass) {
    if (!IsEnabled() || !IsValidPtr(cameraClass)) return;

    auto& cfg = GetConfig();
    auto& kenshi = GetKenshi();
    auto& ogre = GetOgre();

    void* ch = kenshi.GetControlledCharacter();
    if (!IsValidPtr(ch)) return;

    void* centerNode = ReadField<void*>(cameraClass, Off::CAM_CENTER_NODE, nullptr);
    void* camNode    = ReadField<void*>(cameraClass, Off::CAM_NODE, nullptr);
    void* ogreCam    = ReadField<void*>(cameraClass, Off::CAM_OGRE_CAMERA, nullptr);

    CharRpgState rpg = kenshi.GetCharRpgState(ch);
    bool isDowned     = kenshi.IsCharacterUnconsciousOrDead(ch) || kenshi.IsCharacterRagdolled(ch);
    bool isRestrained = rpg.IsRestrained();
    bool isStumbling  = kenshi.IsCharacterStumbling(ch);

    // 1. Apply look orientation (+ subtle swing/impact camera weight, stumble recoil, & downed roll)
    const Vec3& animKick = GetFPAnimator().GetPose().cameraShake;
    float effYaw   = smoothYaw_ + animKick.y;
    float effPitch = std::clamp(smoothPitch_ + stumblePitchKick_ + animKick.x, -1.45f, 1.45f);
    float effRoll  = stumbleRoll_ + downedRoll_ + animKick.z;
    Quat lookQ = Quat::FromYawPitch(effYaw, effPitch);
    if (std::fabs(effRoll) > 0.001f) {
        lookQ = lookQ * Quat::FromAxisAngle({0.0f, 0.0f, 1.0f}, effRoll);
    }
    if (IsValidPtr(centerNode)) {
        ogre.NodeSetOrientation(centerNode, lookQ);
    }
    if (IsValidPtr(camNode)) {
        ogre.NodeSetPosition(camNode, {0.0f, 0.0f, 0.0f});
        ogre.NodeSetOrientation(camNode, Quat{});
    }

    // 2. Query screen-exact forward & right directions directly from Ogre::Camera!
    if (IsValidPtr(ogreCam)) {
        Vec3 d = ogre.CameraGetDerivedDirection(ogreCam);
        Vec3 r = ogre.CameraGetDerivedRight(ogreCam);
        if (d.IsFinite() && d.LengthSq() > 0.01f) camFwd_ = d.Normalized();
        if (r.IsFinite() && r.LengthSq() > 0.01f) camRight_ = r.Normalized();
    } else {
        camFwd_   = lookQ.Rotate({0.0f, 0.0f, 1.0f}).Normalized();
        camRight_ = lookQ.Rotate({-1.0f, 0.0f, 0.0f}).Normalized();
    }

    // 3. Derive true eye position:
    //    - Unconscious / Ragdolled: follow the REAL Bip01 Head all the way down to the ground!
    //    - Stumbling: track the live reeling Bip01 Head tightly so you genuinely feel the stagger!
    //    - Airborne: anchor to GetAirbornePos() + preserved head forward lean + smooth 1P chest clearance
    //      so the chest/collar NEVER floats up into the camera on takeoff, apex, or descent!
    bool isAirborneNow = GetWasdMovement().IsAirborne();
    if (!kenshi.IsGamePaused()) {
        float dtSafe = std::clamp(lastDt_, 0.001f, 0.05f);
        float airTarget = (isAirborneNow && IsUsingFirstPersonView()) ? 1.0f : 0.0f;
        float airRate   = (airTarget > airCamClearance_) ? 24.0f : 10.0f;
        airCamClearance_ += (airTarget - airCamClearance_) * std::clamp(1.0f - std::exp(-dtSafe * airRate), 0.05f, 1.0f);
        if (airTarget <= 0.0f && airCamClearance_ < 0.004f) airCamClearance_ = 0.0f;
    }

    Vec3 rootPos = kenshi.GetCharacterPosition(ch);
    Vec3 headBase{};
    Vec3 desiredEye{};
    Vec3 flatF = GetFlatForward();
    // Scale eye clearance organically with character height & torso bulk (1.0x unchanged on normal humans;
    // supports tiny narrow Hivers down to 0.60x AND broad/bulky giants up to 2.25x cleanly!)
    float hScale = std::clamp(charHeightScale_, 0.60f, 1.90f);
    float bBulk  = std::clamp(charBodyBulk_, 0.60f, 2.15f);
    float effEyeUp  = cfg.eyeUpOffset * std::clamp(1.0f + (hScale - 1.0f) * 0.35f, 0.78f, 1.30f);
    float effEyeFwd = cfg.eyeForward  + std::clamp((bBulk - 1.0f) * 0.55f, -0.22f, 0.65f);
    float airExtraFwd = (1.15f + std::max(0.0f, bBulk - 1.0f) * 0.40f) * airCamClearance_;
    float airExtraUp  = (0.80f + std::max(0.0f, hScale - 1.0f) * 0.40f) * airCamClearance_;
    if (isDowned || isRestrained) {
        Vec3 liveHead{};
        if (kenshi.GetBoneWorldPosition(ch, "Bip01 Head", liveHead) &&
            (liveHead - rootPos).LengthSq() < 2500.0f) {
            headBase = liveHead;
        } else if (trueHeadValid_ && (trueHeadPos_ - rootPos).LengthSq() < 2500.0f) {
            headBase = trueHeadPos_;
        } else {
            headBase = rootPos + Vec3{0.0f, isDowned ? 2.2f : 11.0f, 0.0f};
        }
        // Keep clean eye clearance whether lying on ground, in a bed/cage, or slung over a kidnapper's shoulder!
        float upClear = isDowned ? 0.95f : (rpg.inBed ? 1.15f : effEyeUp);
        float fwdPush = isDowned ? 0.35f : effEyeFwd;
        desiredEye = headBase + Vec3{0.0f, upClear, 0.0f} + camFwd_ * fwdPush;
    } else if (isAirborneNow) {
        headBase = GetWasdMovement().GetAirbornePos()
                 + flatF * (lastHeadLocalFwd_ + airExtraFwd)
                 + Vec3{0.0f, lastHeadOffset_.y + airExtraUp, 0.0f};
        desiredEye = headBase + Vec3{0.0f, effEyeUp, 0.0f} + camFwd_ * effEyeFwd;
    } else if (trueHeadValid_ && (trueHeadPos_ - rootPos).LengthSq() < 1600.0f) {
        headBase = trueHeadPos_ + flatF * airExtraFwd + Vec3{0.0f, airExtraUp, 0.0f};
        desiredEye = headBase + Vec3{0.0f, effEyeUp, 0.0f} + camFwd_ * effEyeFwd;
    } else if (!cfg.fpViewmodelEnabled && kenshi.GetBoneWorldPosition(ch, "Bip01 Head", headBase)) {
        desiredEye = headBase + Vec3{0.0f, effEyeUp, 0.0f} + camFwd_ * effEyeFwd;
    } else {
        headBase = rootPos + flatF * (lastHeadLocalFwd_ + airExtraFwd) + Vec3{0.0f, lastHeadOffset_.y + airExtraUp, 0.0f};
        desiredEye = headBase + Vec3{0.0f, effEyeUp, 0.0f} + camFwd_ * effEyeFwd;
    }

    if (!eyeValid_ || GetWasdMovement().IsAirborne() || (desiredEye - pivotPos_).LengthSq() > 400.0f) {
        pivotPos_ = desiredEye;
        eyeValid_ = true;
    } else if (!kenshi.IsGamePaused()) {
        float baseRate = isDowned ? 0.35f : (isStumbling ? 0.92f : 0.78f);
        float trackRate = std::clamp(1.0f - std::pow(1.0f - baseRate, std::max(lastDt_, 1e-4f) * 60.0f), 0.1f, 1.0f);
        pivotPos_ = pivotPos_ + (desiredEye - pivotPos_) * trackRate;
    }

    // 4. Seamless 1st-Person <-> 3rd-Person Spring-Arm Camera with Solid Wall & Floor Collision!
    float t3p = 0.0f;
    if (smoothZoomDist_ > 0.05f) {
        float rawT = std::clamp((smoothZoomDist_ - 3.5f) / 10.5f, 0.0f, 1.0f);
        t3p = rawT * rawT * (3.0f - 2.0f * rawT); // Cubic smoothstep for organic shoulder blend!

        // Over-the-right-shoulder tactical pull-in when aiming a crossbow in 3rd-Person!
        float adsZoomTarget = std::min(smoothZoomDist_, 20.0f);
        float effZoomDist   = smoothZoomDist_ + (adsZoomTarget - smoothZoomDist_) * crossbowAdsBlend_;
        float shoulderOff   = cfg.thirdPersonShoulderOffset + 1.8f * crossbowAdsBlend_;

        Vec3 armVec = (-camFwd_) * effZoomDist
                    + camRight_ * (shoulderOff * t3p)
                    + Vec3{0.0f, cfg.thirdPersonUpOffset * t3p, 0.0f};
        float wantLen = armVec.Length();
        Vec3 armDir = (wantLen > 1e-4f) ? (armVec / wantLen) : (-camFwd_);

        // Solid wall / roof / rock / cliff / terrain collision raycast (0xFFE04 = all solid world geometry, excludes characters!)
        constexpr uint32_t kSolidMask = 0xFFE04u;
        float targetArmLen = wantLen;
        Vec3 wallHit{};
        if (wantLen > 0.5f && kenshi.RaycastWorld(pivotPos_, armDir, wallHit, kSolidMask)) {
            float hitDist = (wallHit - pivotPos_).Length();
            if (hitDist < wantLen + 2.2f) {
                targetArmLen = std::max(0.0f, hitDist - 2.2f);
            }
        }

        // Fast pull-in when hitting a wall (zero clip!), gentle spring-out when clearing the wall!
        float dtSafe = std::max(lastDt_, 1e-4f);
        if (targetArmLen < collidedArmLen_) {
            float inAlpha = std::clamp(1.0f - std::exp(-dtSafe * 34.0f), 0.35f, 1.0f);
            collidedArmLen_ += (targetArmLen - collidedArmLen_) * inAlpha;
        } else {
            float outAlpha = std::clamp(1.0f - std::exp(-dtSafe * 12.0f), 0.08f, 1.0f);
            collidedArmLen_ += (targetArmLen - collidedArmLen_) * outAlpha;
        }

        Vec3 finalCamPos = pivotPos_ + armDir * collidedArmLen_;

        // Floor clearance guard: looking steeply up in 3rd person never dips the camera underground!
        Vec3 gndHit{};
        if (kenshi.RaycastWorld(finalCamPos + Vec3{0.0f, 8.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, gndHit, kSolidMask)) {
            if (gndHit.y <= finalCamPos.y + 8.0f && finalCamPos.y < gndHit.y + 1.5f) {
                finalCamPos.y = gndHit.y + 1.5f;
            }
        }

        eyePos_ = finalCamPos;
        actualZoomDist_ = (finalCamPos - pivotPos_).Length();
    } else {
        collidedArmLen_ = 0.0f;
        actualZoomDist_ = 0.0f;
        eyePos_ = pivotPos_;
    }

    // Schmitt hysteresis (enter 3P >= 5.0u, exit back to 1P <= 3.8u) prevents tight-wall 1P<->3P flutter!
    bool now3p = prevThirdPerson_
        ? (actualZoomDist_ > kThirdPersonExitThreshold)
        : (actualZoomDist_ >= kThirdPersonEnterThreshold);
    thirdPersonActive_.store(now3p, std::memory_order_release);
    actualZoomAtomic_.store(actualZoomDist_, std::memory_order_relaxed);
    if (now3p != prevThirdPerson_) {
        prevThirdPerson_ = now3p;
        GetFPViewmodel().SyncHeadGearVisibility(ch);
        LogInfo("[CAM] Seamless zoom transition -> %s (dist=%.1f target=%.1f)",
                now3p ? "3RD PERSON" : "1ST PERSON", actualZoomDist_, targetZoomDist_);
    }
    bool target3p = (targetZoomDist_ >= kThirdPersonEnterThreshold);
    if (target3p != prevTargetThirdPerson_) {
        prevTargetThirdPerson_ = target3p;
        GetManualCombat().PushFeed(target3p ? "3RD PERSON VIEW" : "1ST PERSON VIEW", 0xFF90E4FF);
    }

    if (IsValidPtr(centerNode)) {
        ogre.NodeSetPosition(centerNode, eyePos_);
    }

    // Keep CameraClass fields synchronized for Kenshi audio, foliage, & interior culling
    WriteField<float>(cameraClass, Off::CAM_YAW, smoothYaw_);
    WriteField<float>(cameraClass, Off::CAM_PITCH, smoothPitch_);

    if (IsValidPtr(ogreCam)) {
        float sprintBoost = GetWasdMovement().GetSprintFactor() * cfg.sprintFovBoost;
        float adsFov = std::clamp(cfg.fovDeg * crossbowAdsFovScale_, 8.5f, std::max(75.0f, cfg.fovDeg));
        float baseFov = cfg.fovDeg + (adsFov - cfg.fovDeg) * crossbowAdsBlend_;
        float finalFov = std::clamp(baseFov + sprintBoost * (1.0f - crossbowAdsBlend_) + crossbowFovKick_, 8.5f, 125.0f);
        currentFovDeg_ = finalFov;
        ogre.CameraSetFOVy(ogreCam, finalFov * DEG2RAD);
        float effNearClip = std::clamp(cfg.nearClip, 0.05f, 3.0f) * (1.0f - t3p) + 1.25f * t3p;
        ogre.CameraSetNearClip(ogreCam, effNearClip);
    }

    // CRITICAL AUDIO FIX: Because HookedCamUpdate skips g_origCamUpdate in FP, explicitly call
    // Kenshi's CameraClass::updateAudio (0x6B0140) every frame so AK::SoundEngine::SetListenerPosition,
    // Camera_Height & Time_of_Day RTPCs, biome music/ambience, and indoor/outdoor reverb stay 100% live!
    kenshi.UpdateCameraAudio(cameraClass);

    // Periodic verbose diagnostic telemetry (every 2 seconds while in FP)
    if (cfg.verboseLogging) {
        static ULONGLONG s_lastCamLog = 0;
        ULONGLONG now = GetTickCount64();
        if (now - s_lastCamLog >= 2000) {
            s_lastCamLog = now;
            Vec3 rootPos = kenshi.GetCharacterPosition(ch);
            LogInfo("[CAM] char=\"%s\" root=(%.1f,%.1f,%.1f) head=(%.1f,%.1f,%.1f)[valid=%d] eye=(%.1f,%.1f,%.1f) fwd=(%.2f,%.2f,%.2f) right=(%.2f,%.2f,%.2f) yaw=%.2f pitch=%.2f hudHidden=%zu curVis=%d sprint=%.2f air=%d",
                    kenshi.GetCharacterName(ch),
                    rootPos.x, rootPos.y, rootPos.z,
                    headBase.x, headBase.y, headBase.z, trueHeadValid_ ? 1 : 0,
                    eyePos_.x, eyePos_.y, eyePos_.z,
                    camFwd_.x, camFwd_.y, camFwd_.z,
                    camRight_.x, camRight_.y, camRight_.z,
                    smoothYaw_, smoothPitch_,
                    GetMyGui().GetHiddenPanelCount(),
                    GetMyGui().IsCursorVisible() ? 1 : 0,
                    GetWasdMovement().GetSprintFactor(),
                    GetWasdMovement().IsAirborne() ? 1 : 0);
        }
    }
}

} // namespace bfp
