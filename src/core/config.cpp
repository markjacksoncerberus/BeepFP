#include "core/config.h"
#include "core/log.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>

namespace bfp {

static Config g_cfg;

Config& GetConfig() { return g_cfg; }

namespace {
bool EqualsIgnoreCase(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (std::tolower(static_cast<unsigned char>(*a)) !=
            std::tolower(static_cast<unsigned char>(*b))) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

float SanitizeFloat(float v, float fallback, float lo, float hi) {
    return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}
} // namespace

void LoadConfig(const char* path) {
    FILE* f = std::fopen(path, "r");
    if (!f) {
        SaveConfig(path);
        return;
    }
    char line[256];
    while (std::fgets(line, sizeof(line), f)) {
        char key[128], val[128];
        if (std::sscanf(line, " %127[^= \t] = %127s", key, val) != 2) continue;
        if (key[0] == '#' || key[0] == ';' || key[0] == '[') continue;

        auto asFloat = [&]() { return std::strtof(val, nullptr); };
        auto asInt   = [&]() { return (int)std::strtol(val, nullptr, 0); };
        auto asBool  = [&]() {
            return (std::strcmp(val, "1") == 0 || EqualsIgnoreCase(val, "true") || EqualsIgnoreCase(val, "yes"));
        };

        if      (std::strcmp(key, "fovDeg") == 0) g_cfg.fovDeg = SanitizeFloat(asFloat(), 85.0f, 50.0f, 125.0f);
        else if (std::strcmp(key, "nearClip") == 0) g_cfg.nearClip = SanitizeFloat(asFloat(), 0.55f, 0.10f, 5.0f);
        else if (std::strcmp(key, "mouseSensitivity") == 0) g_cfg.mouseSensitivity = SanitizeFloat(asFloat(), 0.0024f, 0.0001f, 0.05f);
        else if (std::strcmp(key, "invertY") == 0) g_cfg.invertY = asBool();
        else if (std::strcmp(key, "eyeForward") == 0) g_cfg.eyeForward = SanitizeFloat(asFloat(), 0.80f, -5.0f, 5.0f);
        else if (std::strcmp(key, "eyeUpOffset") == 0) g_cfg.eyeUpOffset = SanitizeFloat(asFloat(), 2.10f, -5.0f, 8.0f);
        else if (std::strcmp(key, "hideHead") == 0) g_cfg.hideHead = asBool();
        else if (std::strcmp(key, "hideHeadgear") == 0) g_cfg.hideHeadgear = asBool();
        else if (std::strcmp(key, "ragdollCamera") == 0) g_cfg.ragdollCamera = asBool();
        else if (std::strcmp(key, "lookSmooth") == 0) g_cfg.lookSmooth = SanitizeFloat(asFloat(), 0.20f, 0.0f, 0.95f);
        else if (std::strcmp(key, "thirdPersonMaxDist") == 0) g_cfg.thirdPersonMaxDist = SanitizeFloat(asFloat(), 65.0f, 20.0f, 160.0f);
        else if (std::strcmp(key, "thirdPersonScrollStep") == 0) g_cfg.thirdPersonScrollStep = SanitizeFloat(asFloat(), 6.5f, 2.0f, 25.0f);
        else if (std::strcmp(key, "thirdPersonShoulderOffset") == 0) g_cfg.thirdPersonShoulderOffset = SanitizeFloat(asFloat(), 3.2f, -10.0f, 10.0f);
        else if (std::strcmp(key, "thirdPersonUpOffset") == 0) g_cfg.thirdPersonUpOffset = SanitizeFloat(asFloat(), 3.0f, -4.0f, 12.0f);
        else if (std::strcmp(key, "leftAltTapTogglesWorldCam") == 0) g_cfg.leftAltTapTogglesWorldCam = asBool();
        else if (std::strcmp(key, "fpViewmodelEnabled") == 0) g_cfg.fpViewmodelEnabled = asBool();
        else if (std::strcmp(key, "fpHideLegs") == 0) g_cfg.fpHideLegs = asBool();
        else if (std::strcmp(key, "vmForwardOffset") == 0) g_cfg.vmForwardOffset = SanitizeFloat(asFloat(), 1.60f, -5.0f, 8.0f);
        else if (std::strcmp(key, "vmHeightOffset") == 0) g_cfg.vmHeightOffset = SanitizeFloat(asFloat(), -0.80f, -5.0f, 5.0f);
        else if (std::strcmp(key, "vmSpread") == 0) g_cfg.vmSpread = SanitizeFloat(asFloat(), 0.90f, -3.0f, 5.0f);
        else if (std::strcmp(key, "vmPitchFollow") == 0) g_cfg.vmPitchFollow = SanitizeFloat(asFloat(), 0.85f, 0.0f, 1.5f);
        else if (std::strcmp(key, "useCustomFpHud") == 0) g_cfg.useCustomFpHud = asBool();
        else if (std::strcmp(key, "minimalFpHud") == 0) g_cfg.minimalFpHud = asBool();
        else if (std::strcmp(key, "hideAllVanillaHud") == 0) g_cfg.hideAllVanillaHud = asBool();
        else if (std::strcmp(key, "enableCustomInventory") == 0) g_cfg.enableCustomInventory = asBool();
        else if (std::strcmp(key, "wasdEnabled") == 0) g_cfg.wasdEnabled = asBool();
        else if (std::strcmp(key, "turnInPlace") == 0) g_cfg.turnInPlace = asBool();
        else if (std::strcmp(key, "moveSpeedScale") == 0) g_cfg.moveSpeedScale = SanitizeFloat(asFloat(), 1.0f, 0.2f, 3.0f);
        else if (std::strcmp(key, "sprintSpeedMult") == 0) g_cfg.sprintSpeedMult = SanitizeFloat(asFloat(), 1.45f, 0.5f, 3.0f);
        else if (std::strcmp(key, "sprintFovBoost") == 0) g_cfg.sprintFovBoost = SanitizeFloat(asFloat(), 7.0f, 0.0f, 25.0f);
        else if (std::strcmp(key, "jumpVelocity") == 0) g_cfg.jumpVelocity = SanitizeFloat(asFloat(), 46.0f, 10.0f, 150.0f);
        else if (std::strcmp(key, "jumpGravity") == 0) g_cfg.jumpGravity = SanitizeFloat(asFloat(), 120.0f, 20.0f, 400.0f);
        else if (std::strcmp(key, "verboseLogging") == 0) g_cfg.verboseLogging = asBool();
        else if (std::strcmp(key, "customCombatEnabled") == 0) g_cfg.customCombatEnabled = asBool();
        else if (std::strcmp(key, "suppressVanillaAutoAttack") == 0) g_cfg.suppressVanillaAutoAttack = asBool();
        else if (std::strcmp(key, "suppressVanillaAutoHit") == 0) g_cfg.suppressVanillaAutoHit = asBool();
        else if (std::strcmp(key, "allowFreeSwing") == 0) g_cfg.allowFreeSwing = asBool();
        else if (std::strcmp(key, "enableDirectionalSwings") == 0) g_cfg.enableDirectionalSwings = asBool();
        else if (std::strcmp(key, "bladeRadius") == 0) g_cfg.bladeRadius = SanitizeFloat(asFloat(), 1.35f, 0.2f, 5.0f);
        else if (std::strcmp(key, "bladeLengthScale") == 0) g_cfg.bladeLengthScale = SanitizeFloat(asFloat(), 1.0f, 0.4f, 2.5f);
        else if (std::strcmp(key, "damageMultiplier") == 0) g_cfg.damageMultiplier = SanitizeFloat(asFloat(), 1.0f, 0.1f, 10.0f);
        else if (std::strcmp(key, "severForceScale") == 0) g_cfg.severForceScale = SanitizeFloat(asFloat(), 35.0f, 1.0f, 200.0f);
        else if (std::strcmp(key, "parryWindowSec") == 0) g_cfg.parryWindowSec = SanitizeFloat(asFloat(), 0.28f, 0.05f, 1.0f);
        else if (std::strcmp(key, "blockDamageReduction") == 0) g_cfg.blockDamageReduction = SanitizeFloat(asFloat(), 0.80f, 0.0f, 0.99f);
        else if (std::strcmp(key, "swingCooldownSec") == 0) g_cfg.swingCooldownSec = SanitizeFloat(asFloat(), 0.35f, 0.05f, 2.0f);
        else if (std::strcmp(key, "drawLimbHitboxes") == 0) g_cfg.drawLimbHitboxes = asBool();
        else if (std::strcmp(key, "drawBladeTrail") == 0) g_cfg.drawBladeTrail = asBool();
        else if (std::strcmp(key, "drawCrosshair") == 0) g_cfg.drawCrosshair = asBool();
        else if (std::strcmp(key, "drawLimbHud") == 0) g_cfg.drawLimbHud = asBool();
        else if (std::strcmp(key, "hitboxDrawRange") == 0) g_cfg.hitboxDrawRange = SanitizeFloat(asFloat(), 220.0f, 30.0f, 600.0f);
        else if (std::strcmp(key, "skipIntroSplash") == 0) g_cfg.skipIntroSplash = asBool();
        else if (std::strcmp(key, "vkToggleFP") == 0) g_cfg.vkToggleFP = std::clamp(asInt(), 1, 254);
        else if (std::strcmp(key, "vkToggleMenu") == 0) g_cfg.vkToggleMenu = std::clamp(asInt(), 1, 254);
        else if (std::strcmp(key, "vkDodge") == 0) g_cfg.vkDodge = std::clamp(asInt(), 1, 254);
        else if (std::strcmp(key, "vkToggleHitboxes") == 0) {
            int v = std::clamp(asInt(), 1, 254);
            // Migrate legacy F9 (0x78) -> F8 (0x77) so Kenshi native F9 Quickload never clashes!
            g_cfg.vkToggleHitboxes = (v == 0x78) ? 0x77 : v;
        }
    }
    std::fclose(f);
    LogInfo("Loaded config from %s", path);
}

void SaveConfig(const char* path) {
    FILE* f = std::fopen(path, "w");
    if (!f) return;
    std::fprintf(f, "[BeepFP]\n");
    std::fprintf(f, "fovDeg = %.2f\n", g_cfg.fovDeg);
    std::fprintf(f, "nearClip = %.3f\n", g_cfg.nearClip);
    std::fprintf(f, "mouseSensitivity = %.6f\n", g_cfg.mouseSensitivity);
    std::fprintf(f, "invertY = %d\n", g_cfg.invertY ? 1 : 0);
    std::fprintf(f, "eyeForward = %.2f\n", g_cfg.eyeForward);
    std::fprintf(f, "eyeUpOffset = %.2f\n", g_cfg.eyeUpOffset);
    std::fprintf(f, "hideHead = %d\n", g_cfg.hideHead ? 1 : 0);
    std::fprintf(f, "hideHeadgear = %d\n", g_cfg.hideHeadgear ? 1 : 0);
    std::fprintf(f, "ragdollCamera = %d\n", g_cfg.ragdollCamera ? 1 : 0);
    std::fprintf(f, "lookSmooth = %.3f\n", g_cfg.lookSmooth);
    std::fprintf(f, "thirdPersonMaxDist = %.2f\n", g_cfg.thirdPersonMaxDist);
    std::fprintf(f, "thirdPersonScrollStep = %.2f\n", g_cfg.thirdPersonScrollStep);
    std::fprintf(f, "thirdPersonShoulderOffset = %.2f\n", g_cfg.thirdPersonShoulderOffset);
    std::fprintf(f, "thirdPersonUpOffset = %.2f\n", g_cfg.thirdPersonUpOffset);
    std::fprintf(f, "leftAltTapTogglesWorldCam = %d\n", g_cfg.leftAltTapTogglesWorldCam ? 1 : 0);
    std::fprintf(f, "fpViewmodelEnabled = %d\n", g_cfg.fpViewmodelEnabled ? 1 : 0);
    std::fprintf(f, "fpHideLegs = %d\n", g_cfg.fpHideLegs ? 1 : 0);
    std::fprintf(f, "vmForwardOffset = %.2f\n", g_cfg.vmForwardOffset);
    std::fprintf(f, "vmHeightOffset = %.2f\n", g_cfg.vmHeightOffset);
    std::fprintf(f, "vmSpread = %.2f\n", g_cfg.vmSpread);
    std::fprintf(f, "vmPitchFollow = %.2f\n", g_cfg.vmPitchFollow);
    std::fprintf(f, "useCustomFpHud = %d\n", g_cfg.useCustomFpHud ? 1 : 0);
    std::fprintf(f, "minimalFpHud = %d\n", g_cfg.minimalFpHud ? 1 : 0);
    std::fprintf(f, "hideAllVanillaHud = %d\n", g_cfg.hideAllVanillaHud ? 1 : 0);
    std::fprintf(f, "enableCustomInventory = %d\n", g_cfg.enableCustomInventory ? 1 : 0);
    std::fprintf(f, "wasdEnabled = %d\n", g_cfg.wasdEnabled ? 1 : 0);
    std::fprintf(f, "turnInPlace = %d\n", g_cfg.turnInPlace ? 1 : 0);
    std::fprintf(f, "moveSpeedScale = %.2f\n", g_cfg.moveSpeedScale);
    std::fprintf(f, "sprintSpeedMult = %.2f\n", g_cfg.sprintSpeedMult);
    std::fprintf(f, "sprintFovBoost = %.2f\n", g_cfg.sprintFovBoost);
    std::fprintf(f, "jumpVelocity = %.2f\n", g_cfg.jumpVelocity);
    std::fprintf(f, "jumpGravity = %.2f\n", g_cfg.jumpGravity);
    std::fprintf(f, "verboseLogging = %d\n", g_cfg.verboseLogging ? 1 : 0);
    std::fprintf(f, "customCombatEnabled = %d\n", g_cfg.customCombatEnabled ? 1 : 0);
    std::fprintf(f, "suppressVanillaAutoAttack = %d\n", g_cfg.suppressVanillaAutoAttack ? 1 : 0);
    std::fprintf(f, "suppressVanillaAutoHit = %d\n", g_cfg.suppressVanillaAutoHit ? 1 : 0);
    std::fprintf(f, "allowFreeSwing = %d\n", g_cfg.allowFreeSwing ? 1 : 0);
    std::fprintf(f, "enableDirectionalSwings = %d\n", g_cfg.enableDirectionalSwings ? 1 : 0);
    std::fprintf(f, "bladeRadius = %.2f\n", g_cfg.bladeRadius);
    std::fprintf(f, "bladeLengthScale = %.2f\n", g_cfg.bladeLengthScale);
    std::fprintf(f, "damageMultiplier = %.2f\n", g_cfg.damageMultiplier);
    std::fprintf(f, "severForceScale = %.2f\n", g_cfg.severForceScale);
    std::fprintf(f, "parryWindowSec = %.2f\n", g_cfg.parryWindowSec);
    std::fprintf(f, "blockDamageReduction = %.2f\n", g_cfg.blockDamageReduction);
    std::fprintf(f, "swingCooldownSec = %.2f\n", g_cfg.swingCooldownSec);
    std::fprintf(f, "drawLimbHitboxes = %d\n", g_cfg.drawLimbHitboxes ? 1 : 0);
    std::fprintf(f, "drawBladeTrail = %d\n", g_cfg.drawBladeTrail ? 1 : 0);
    std::fprintf(f, "drawCrosshair = %d\n", g_cfg.drawCrosshair ? 1 : 0);
    std::fprintf(f, "drawLimbHud = %d\n", g_cfg.drawLimbHud ? 1 : 0);
    std::fprintf(f, "hitboxDrawRange = %.1f\n", g_cfg.hitboxDrawRange);
    std::fprintf(f, "skipIntroSplash = %d\n", g_cfg.skipIntroSplash ? 1 : 0);
    std::fprintf(f, "vkToggleFP = 0x%X\n", g_cfg.vkToggleFP);
    std::fprintf(f, "vkToggleMenu = 0x%X\n", g_cfg.vkToggleMenu);
    std::fprintf(f, "vkToggleHitboxes = 0x%X\n", g_cfg.vkToggleHitboxes);
    std::fprintf(f, "vkDodge = 0x%X\n", g_cfg.vkDodge);
    std::fclose(f);
}

} // namespace bfp
