#pragma once
#include <cstdint>

namespace bfp {

struct Config {
    // Camera
    bool fpEnabled = false;
    float fovDeg = 85.0f;
    float nearClip = 0.55f;
    float mouseSensitivity = 0.0024f;
    bool invertY = false;
    float eyeForward = 0.80f;           // Forward from skull/neck to eyes
    float eyeUpOffset = 2.10f;          // Up from Bip01 Head (skull base) to true eye level
    bool hideHead = true;
    bool hideHeadgear = true;
    bool ragdollCamera = true;
    float lookSmooth = 0.20f;

    // Seamless Scroll-Wheel 1st <-> 3rd Person Action-RPG Camera
    float thirdPersonMaxDist = 65.0f;       // Max zoom-out distance in Kenshi units (~6.5m)
    float thirdPersonScrollStep = 6.5f;     // Zoom distance change per mouse wheel notch
    float thirdPersonShoulderOffset = 3.2f; // Subtle right-shoulder offset in 3rd-person for crisp aiming
    float thirdPersonUpOffset = 3.0f;       // Slight elevation above head in 3rd-person
    bool  leftAltTapTogglesWorldCam = true; // Quick solo tap of Left Alt (or Right Alt) exits to World Cam

    // First-Person Procedural Viewmodel Rig (dynamically uses live equipped armor/weapon/limbs!)
    bool fpViewmodelEnabled = true;     // Hide torso/body & reposition arms into FPS viewmodel
    bool fpHideLegs = true;             // Hide legs too (uncheck to look down and see feet)
    float vmForwardOffset = 1.60f;      // Push arms forward toward FPS framing
    float vmHeightOffset = -0.80f;      // Lower/raise FPS arms relative to eye line
    float vmSpread = 0.90f;             // Push shoulders slightly outward so chest never clips
    float vmPitchFollow = 0.85f;        // How strongly arms & weapon pitch with camera look up/down

    // Minimal & Custom First-Person RPG HUD
    bool useCustomFpHud = true;         // Render our custom 7-limb paperdoll, compass, squad strip & directional reticle
    bool minimalFpHud = true;           // Hide RTS clutter panels in FP
    bool hideAllVanillaHud = true;      // Hide vanilla bottom bars in FP so custom FP HUD shines cleanly!
    // DISABLED BY DEFAULT: Custom FP ImGui inventory clashes with Kenshi's native grid & cursor capture.
    // Code is preserved intact in src/rpg/fp_inventory.h/.cpp for future opt-in; stick to native inventories for now.
    bool enableCustomInventory = false;

    // Movement, Sprint & Jump
    bool wasdEnabled = true;
    bool turnInPlace = true;
    float moveSpeedScale = 1.0f;
    float sprintSpeedMult = 1.45f;      // Left Shift RPG sprint multiplier
    float sprintFovBoost = 7.0f;        // Dynamic FOV kick while sprinting
    float jumpVelocity = 46.0f;         // Initial upward velocity on Space jump
    float jumpGravity = 120.0f;         // Gravity acceleration while airborne
    bool verboseLogging = true;         // Detailed periodic [CAM]/[VM]/[HUD]/[JUMP] diagnostics

    // Custom Limb Combat
    bool customCombatEnabled = true;
    bool suppressVanillaAutoAttack = true;
    bool suppressVanillaAutoHit = true;
    bool allowFreeSwing = true;
    bool enableDirectionalSwings = true;
    float bladeRadius = 1.35f;          // Kenshi units (~13.5 cm blade sweep thickness)
    float bladeLengthScale = 1.0f;
    float damageMultiplier = 1.0f;
    float severForceScale = 35.0f;
    float parryWindowSec = 0.28f;       // Timed parry window on RMB press
    float blockDamageReduction = 0.80f; // Held RMB block mitigation
    float swingCooldownSec = 0.35f;
    float swingActiveStart = 0.14f;     // Active blade sweep window start (sec into swing)
    float swingActiveEnd = 0.58f;       // Active blade sweep window end
    int   debugSkillLevelOverride = -1; // -1 = live Kenshi character skill; 0..100 = preview unlocked movesets!

    // Debug & HUD Overlay
    bool skipIntroSplash = true;        // Skip Lo-Fi / Ogre / Havok intro splash screens on startup!
    bool showOverlayMenu = false;
    bool drawLimbHitboxes = true;
    bool drawBladeTrail = true;
    bool drawCrosshair = true;
    bool drawLimbHud = true;
    float hitboxDrawRange = 220.0f;     // Kenshi units (~22 m)

    // Hotkeys (Win32 VK codes)
    int vkToggleFP = 0xA5;              // VK_RMENU (Right Alt)
    int vkToggleMenu = 0x79;            // VK_F10
    int vkToggleHitboxes = 0x77;        // VK_F8 (avoids clashing with Kenshi native F9 Quickload!)
    int vkDodge = 0x51;                 // Q
};

Config& GetConfig();
void LoadConfig(const char* path);
void SaveConfig(const char* path);

} // namespace bfp
