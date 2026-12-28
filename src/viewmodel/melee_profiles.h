#pragma once
// ============================================================================
// Single Source of Truth for All Kenshi Melee Weapon Archetypes (9 Archetypes)
//
// Calibrated directly against real Kenshi binary Ogre `.mesh` files in
// `data/items/weapons/mesh/` and `male_skeleton.skeleton`, and visually
// verified in 1P Ready, 1P Sprint Carry, 1P Block/Guard, 1P Combo Hit 1,
// 1P Thrust/Specialty, and 3P Side Silhouette via `tools/render_melee_studio.py`.
//
// Binary-Verified Kenshi Melee Mesh Coordinate System (Bip01 Prop2 space):
//   +Y = Hilt -> Blade Tip (Y = 0 is right-hand primary grip origin)
//   -Y = Lower Tsuka / Handle / Pommel / Rear Shaft
//   +Z = Razor Cutting Edge & Knuckle Guard (aligned onto +fOrth via +90 deg Y weld)
//   -Z = Blunt Back Spine
//   +/-X = Flat Blade Sides
//
// Measured Real Kenshi .mesh Handle & Blade Extents (Kenshi units, 9.0u = 1.0m):
//   Katana          (katana05_bare.mesh)     Y:[-2.42, +10.26] (len 12.69u) tsuka:[-2.42,+0.60]
//   Nodachi         (nodachi_bare.mesh)      Y:[-3.80, +12.69] (len 16.49u) tsuka:[-3.80,+0.75]
//   Guardless Kat.  (katana06_bare.mesh)     Y:[-2.37, +10.28] (len 12.64u) tsuka:[-2.37,+1.00]
//   Topper          (blade01_bare.mesh)      Y:[-3.86, +12.71] (len 16.57u) tsuka:[-3.86,+1.40]
//   Wakizashi (0.8) (katana05_bare.mesh*0.8) Y:[-1.94,  +8.21] (len 10.15u) tsuka:[-1.94,+0.48]
//   Ninja Blade     (katana07_bare.mesh)     Y:[-2.33, +10.38] (len 12.71u) tsuka:[-2.33,+0.67]
//   Desert Sabre    (sabre01_bare.mesh)      Y:[-2.31, +10.69] (len 13.00u) grip :[-2.31,+0.69]
//   Foreign Sabre   (sabre02_bare.mesh)      Y:[-2.43,  +9.38] (len 11.81u) grip :[-2.43,+0.57]
//   Falling Sun     (heavy03.mesh)           Y:[-4.63, +12.70] (len 17.33u) grip :[-3.88,+0.62]
//   Plank           (flint02.mesh)           Y:[-4.92, +16.09] (len 21.01u) grip :[-4.17,+1.08]
//   Fragment Axe    (flint01.mesh)           Y:[-4.75, +16.36] (len 21.11u) grip :[-4.00,+1.25]
//   Paladin's Cross (hacker04_bare.mesh)     Y:[-3.14, +11.92] (len 15.05u) grip :[-2.40,+0.61]
//   Combat Cleaver  (hacker03_bare.mesh)     Y:[-2.83,  +9.98] (len 12.81u) grip :[-2.10,+0.17]
//   Moon Cleaver    (hacker06.mesh)          Y:[-3.71,  +7.29] (len 11.00u) grip :[-2.96,+0.04]
//   Short-Cleaver   (hacker03thin_bare.mesh) Y:[-2.79,  +9.89] (len 12.68u) grip :[-2.04,+0.96]
//   Naginata        (polearm05.mesh)         Y:[-6.01, +14.60] (len 20.61u) shaft:[-6.01,+6.00]
//   Naginata Katana (polearm04.mesh)         Y:[-4.36, +13.11] (len 17.47u) shaft:[-4.36,+3.14]
//   Polearm         (polearm02.mesh)         Y:[-5.94, +14.78] (len 20.72u) shaft:[-5.94,+6.00]
//   Heavy Polearm   (polearm03.mesh)         Y:[-4.63, +12.31] (len 16.94u) shaft:[-4.63,+3.62]
//   Staff           (polearm01.mesh)         Y:[-5.44, +14.56] (len 20.00u) shaft:[-5.44,+14.56]
//   Jitte           (jitte01_bare.mesh)      Y:[-3.78, +11.00] (len 14.77u) grip :[-2.30,+0.72]
//   Spiked Club     (club03.mesh)            Y:[-2.64,  +8.29] (len 10.93u) grip :[-1.89,+1.11]
//   Mercenary Club  (club04.mesh)            Y:[-2.47,  +8.59] (len 11.06u) grip :[-1.72,+0.53]
//   Iron Stick      (club05.mesh)            Y:[-2.30,  +8.78] (len 11.08u) grip :[-1.55,+0.70]
// ============================================================================

#include "core/math.h"
#include "engine/kenshi_api.h"
#include <cctype>
#include <cstddef>
#include <cstring>

namespace bfp {

enum MeleeArchetype : int {
    MARCH_UNARMED = 0,
    MARCH_KATANA,
    MARCH_SHORT_BLADE,
    MARCH_SABRE,
    MARCH_HEAVY,
    MARCH_HACKER_2H,
    MARCH_HACKER_1H,
    MARCH_POLEARM,
    MARCH_BLUNT,
    MARCH_COUNT
};

struct MeleeWeaponProfile {
    MeleeArchetype archetype = MARCH_UNARMED;
    const char*    displayName = "Unarmed";

    bool  isTwoHanded = false;
    bool  isLongShaft = false;

    // Physical weight, inertia whip, attack cadence, recovery & visual blade reach
    float massFactor      = 1.00f; // 0.65..1.65 (inertia lag & whip)
    float swingTimeScale  = 1.00f; // 0.78..1.42 (swing duration multiplier)
    float postRecoverySec = 0.12f; // 0.08..0.28 (follow-through recovery)
    float bladeVisualLen  = 0.90f; // 0.45..1.35 (view-space visual blade scale)

    // Ready stance (view-space meters; M2K = 9.0u/m, Euler pitch/yaw/roll in rad)
    Vec3  idleRPos{};
    Vec3  idleRRot{};
    Vec3  idleLPos{};
    Vec3  idleLRot{};
    Vec3  idleRPole{};
    Vec3  idleLPole{};
    float idleTorsoYaw   = 0.0f;
    float idleTorsoPitch = 0.0f;

    // Sprint / Run carry (weapon drawn!)
    Vec3  sprintRPos{};
    Vec3  sprintRRot{};
    Vec3  sprintLPos{};
    Vec3  sprintLRot{};
    Vec3  sprintRPole{};
    Vec3  sprintLPole{};
    float sprintTorsoPitch   = 0.12f;
    float sprintTorsoYaw     = 0.00f;
    float sprintBobAmp       = 0.030f;
    float sprintSwayAmp      = 0.040f;
    float sprintLeftOnWeapon = 0.0f; // 0 = free pumping off-hand, 1 = locked onto leftSprintGripLocal

    // Block / Guard stance
    Vec3  blockRPos{};
    Vec3  blockRRot{};
    Vec3  blockLPos{};
    Vec3  blockLRot{};
    Vec3  blockRPole{};
    Vec3  blockLPole{};
    float blockLeftOnWeapon = 0.0f; // 0 = independent guard hand, 1 = locked onto leftGuardGripLocal

    // Exact 3D Weapon-Locked Left-Hand Mesh-Local Grip Contacts
    // Expressed in Bip01 Prop2 mesh-local space (+Y = tip, +Z = cutting edge, +/-X = flat sides)
    Vec3  leftGripLocal{};       // Primary 2H tsuka/pommel/shaft contact during ready & swings
    Vec3  leftGuardGripLocal{};  // Left-hand grip contact during Block/Guard
    Vec3  leftSprintGripLocal{}; // Left-hand grip contact during Sprint Carry
    float leftHandPalmRoll = 0.0f; // Natural forearm/wrist roll so fingers curl around the haft (rad)
    float gripSlideMinY    = -1.80f; // Valid shaft slide range minimum Y (e.g. Polearm thrust)
    float gripSlideMaxY    = -1.20f; // Valid shaft slide range maximum Y

    // Bespoke Walk / Jog / Run & Sprint cadence and locomotion personality
    float walkStrideFreq     = 6.8f;   // Base stride angular speed (rad/s) at standard run (0.82)
    float sprintStrideFreq   = 11.2f;  // Sprint stride angular speed (rad/s) at full sprint (1.0)
    float walkBobAmp         = 0.018f; // Vertical 2x-harmonic walk/jog bounce (meters)
    float walkSwayAmp        = 0.020f; // Lateral 1x-harmonic walk/jog sway (meters)
    float walkPhaseLag       = 0.15f;  // Weight-induced phase lag on secondary weapon rock (rad)
    Vec3  walkRPos{};                  // Archetype-unique walk/jog/run right-hand posture
    Vec3  walkRRot{};                  // Archetype-unique walk/jog/run right-hand orientation
    Vec3  walkLPos{};                  // Archetype-unique walk/jog/run left-hand posture
    Vec3  walkLRot{};                  // Archetype-unique walk/jog/run left-hand orientation
    float walkTorsoPitch     = 0.04f;  // Walk/jog forward torso lean (rad, <= 0.18f)
    float walkTorsoYaw       = 0.00f;  // Walk/jog torso twist (rad)
    float sprintSlideY       = 0.0f;   // Polearm left-hand shaft slide during sprint (Kenshi units)
};

namespace melee_detail {

inline bool ContainsAsciiNoCase(const char* haystack, const char* needle) {
    if (!haystack || !needle || !*needle) return false;
    const size_t nlen = std::strlen(needle);
    for (const char* p = haystack; *p; ++p) {
        size_t i = 0;
        while (i < nlen && p[i] &&
               std::tolower(static_cast<unsigned char>(p[i])) ==
               std::tolower(static_cast<unsigned char>(needle[i]))) {
            ++i;
        }
        if (i == nlen) return true;
    }
    return false;
}

} // namespace melee_detail

// Accurately maps Kenshi WeaponStyle + weapon name into one of the 9 distinct melee archetypes.
// Separates 1H short blades (Wakizashi / Ninja Blade) from 2H Katanas, and Short-Cleaver (1H)
// from 2H executioner Hackers (Paladin's Cross, Combat/Moon/Long/Flesh Cleaver).
inline MeleeArchetype DetectMeleeArchetype(WeaponStyle style, const char* weaponName = nullptr) {
    using melee_detail::ContainsAsciiNoCase;

    if (style == WSTYLE_CROSSBOW) {
        return MARCH_UNARMED;
    }

    // Name-based precision overrides (handles sub-archetypes and edge cases cleanly)
    if (weaponName && *weaponName) {
        // Short 1H shinobi/sidearm blades
        if (ContainsAsciiNoCase(weaponName, "wakizashi") ||
            ContainsAsciiNoCase(weaponName, "ninja blade") ||
            ContainsAsciiNoCase(weaponName, "tanto") ||
            ContainsAsciiNoCase(weaponName, "dagger")) {
            return MARCH_SHORT_BLADE;
        }
        // Compact 1H sidearm cleaver (match BEFORE generic "cleaver"!)
        if (ContainsAsciiNoCase(weaponName, "short-cleaver") ||
            ContainsAsciiNoCase(weaponName, "short cleaver") ||
            ContainsAsciiNoCase(weaponName, "shortcleaver")) {
            return MARCH_HACKER_1H;
        }
        // Colossal 2H heavy weapons
        if (ContainsAsciiNoCase(weaponName, "falling sun") ||
            ContainsAsciiNoCase(weaponName, "plank") ||
            ContainsAsciiNoCase(weaponName, "fragment axe") ||
            ContainsAsciiNoCase(weaponName, "bull horn") ||
            ContainsAsciiNoCase(weaponName, "meitou heavy")) {
            return MARCH_HEAVY;
        }
        // Long-shaft polearms (match "naginata" BEFORE "katana" because "Naginata Katana" contains "katana"!)
        if (ContainsAsciiNoCase(weaponName, "naginata") ||
            ContainsAsciiNoCase(weaponName, "polearm") ||
            ContainsAsciiNoCase(weaponName, "staff") ||
            ContainsAsciiNoCase(weaponName, "halberd") ||
            ContainsAsciiNoCase(weaponName, "glaive") ||
            ContainsAsciiNoCase(weaponName, "spear")) {
            return MARCH_POLEARM;
        }
        // Heavy 2H executioner cleavers / hackers
        if (ContainsAsciiNoCase(weaponName, "paladin") ||
            ContainsAsciiNoCase(weaponName, "combat cleaver") ||
            ContainsAsciiNoCase(weaponName, "moon cleaver") ||
            ContainsAsciiNoCase(weaponName, "long cleaver") ||
            ContainsAsciiNoCase(weaponName, "flesh cleaver") ||
            ContainsAsciiNoCase(weaponName, "cleaver")) {
            return MARCH_HACKER_2H;
        }
        // 2H curved katanas
        if (ContainsAsciiNoCase(weaponName, "nodachi") ||
            ContainsAsciiNoCase(weaponName, "katana") ||
            ContainsAsciiNoCase(weaponName, "topper")) {
            return MARCH_KATANA;
        }
        // 1H sabres / duelist blades
        if (ContainsAsciiNoCase(weaponName, "sabre") ||
            ContainsAsciiNoCase(weaponName, "saber") ||
            ContainsAsciiNoCase(weaponName, "horse chopper") ||
            ContainsAsciiNoCase(weaponName, "longsword")) {
            return MARCH_SABRE;
        }
        // 1H blunt clubs / batons
        if (ContainsAsciiNoCase(weaponName, "jitte") ||
            ContainsAsciiNoCase(weaponName, "club") ||
            ContainsAsciiNoCase(weaponName, "iron stick") ||
            ContainsAsciiNoCase(weaponName, "mace") ||
            ContainsAsciiNoCase(weaponName, "baton")) {
            return MARCH_BLUNT;
        }
    }

    // Fallback directly from Kenshi WeaponStyle
    switch (style) {
        case WSTYLE_KATANA:  return MARCH_KATANA;
        case WSTYLE_SABRE:   return MARCH_SABRE;
        case WSTYLE_HEAVY:   return MARCH_HEAVY;
        case WSTYLE_HACKER:  return MARCH_HACKER_2H;
        case WSTYLE_POLEARM: return MARCH_POLEARM;
        case WSTYLE_BLUNT:   return MARCH_BLUNT;
        case WSTYLE_UNARMED:
        default:             return MARCH_UNARMED;
    }
}

inline const MeleeWeaponProfile& GetMeleeProfile(MeleeArchetype arch) {
    static const MeleeWeaponProfile kProfiles[MARCH_COUNT] = {
        // --------------------------------------------------------------------
        // 0: MARCH_UNARMED — Martial Arts / Fists (relaxed boxing/karate guard)
        // --------------------------------------------------------------------
        {
            MARCH_UNARMED,
            "Unarmed (Martial Arts)",
            /*isTwoHanded*/        false,
            /*isLongShaft*/        false,
            /*massFactor*/         0.70f,
            /*swingTimeScale*/     0.80f,
            /*postRecoverySec*/    0.08f,
            /*bladeVisualLen*/     0.45f,
            // Ready stance: natural relaxed low posture when weapon is put away (snaps up into guard on block/combo!)
            /*idleRPos*/           { 0.27f, -0.49f, 0.36f},
            /*idleRRot*/           { 0.10f, -0.14f, 0.08f},
            /*idleLPos*/           {-0.27f, -0.49f, 0.36f},
            /*idleLRot*/           { 0.10f,  0.14f,-0.08f},
            /*idleRPole*/          { 0.72f, -0.84f,-0.46f},
            /*idleLPole*/          {-0.72f, -0.84f,-0.46f},
            /*idleTorsoYaw*/        0.00f,
            /*idleTorsoPitch*/      0.00f,
            // Sprint carry: crisp athletic 90-deg-elbow sprinter pump
            /*sprintRPos*/         { 0.28f, -0.36f, 0.36f},
            /*sprintRRot*/         { 0.62f, -0.22f, 0.22f},
            /*sprintLPos*/         {-0.28f, -0.36f, 0.36f},
            /*sprintLRot*/         { 0.62f,  0.22f,-0.22f},
            /*sprintRPole*/        { 0.70f, -0.82f,-0.46f},
            /*sprintLPole*/        {-0.70f, -0.82f,-0.46f},
            /*sprintTorsoPitch*/    0.15f,
            /*sprintTorsoYaw*/      0.00f,
            /*sprintBobAmp*/        0.024f,
            /*sprintSwayAmp*/       0.018f,
            /*sprintLeftOnWeapon*/  0.00f,
            // Block / Guard: tight high-cheek boxing shell
            /*blockRPos*/          { 0.16f, -0.18f, 0.46f},
            /*blockRRot*/          { 0.68f, -0.34f, 0.24f},
            /*blockLPos*/          {-0.16f, -0.18f, 0.46f},
            /*blockLRot*/          { 0.68f,  0.34f,-0.24f},
            /*blockRPole*/         { 0.66f, -0.68f, 0.14f},
            /*blockLPole*/         {-0.66f, -0.68f, 0.14f},
            /*blockLeftOnWeapon*/   0.00f,
            // Mesh-local left-hand grips (unused for unarmed)
            /*leftGripLocal*/      { 0.00f,  0.00f, 0.00f},
            /*leftGuardGripLocal*/ { 0.00f,  0.00f, 0.00f},
            /*leftSprintGripLocal*/{ 0.00f,  0.00f, 0.00f},
            /*leftHandPalmRoll*/    0.00f,
            /*gripSlideMinY*/       0.00f,
            /*gripSlideMaxY*/       0.00f,
            // Walk / Jog / Run: relaxed low alternating stride walk
            /*walkStrideFreq*/      7.40f,
            /*sprintStrideFreq*/   12.40f,
            /*walkBobAmp*/          0.016f,
            /*walkSwayAmp*/         0.014f,
            /*walkPhaseLag*/        0.08f,
            /*walkRPos*/           { 0.27f, -0.42f, 0.36f},
            /*walkRRot*/           { 0.22f, -0.16f, 0.10f},
            /*walkLPos*/           {-0.27f, -0.42f, 0.36f},
            /*walkLRot*/           { 0.22f,  0.16f,-0.10f},
            /*walkTorsoPitch*/      0.05f,
            /*walkTorsoYaw*/        0.00f,
            /*sprintSlideY*/        0.00f
        },

        // --------------------------------------------------------------------
        // 1: MARCH_KATANA — 2H Curved Blades (Katana, Nodachi, Guardless Katana, Topper)
        //    Measured katana05_bare.mesh: Y:[-2.42,+10.26], tsuka:[-2.42,+0.60], curve Z~-0.13
        //    Measured nodachi_bare.mesh:  Y:[-3.80,+12.69], tsuka:[-3.80,+0.75]
        // --------------------------------------------------------------------
        {
            MARCH_KATANA,
            "Katana (2H Curved Blade)",
            /*isTwoHanded*/        true,
            /*isLongShaft*/        false,
            /*massFactor*/         0.92f,
            /*swingTimeScale*/     0.92f,
            /*postRecoverySec*/    0.11f,
            /*bladeVisualLen*/     1.04f,
            // Ready stance: Chudan-no-Kamae — poised two-handed samurai guard, blade angled forward-left
            /*idleRPos*/           { 0.18f, -0.22f, 0.34f},
            /*idleRRot*/           {-0.28f, -0.24f, 0.22f},
            /*idleLPos*/           { 0.06f, -0.38f, 0.30f},
            /*idleLRot*/           { 0.16f,  0.38f,-0.24f},
            /*idleRPole*/          { 0.52f, -0.94f,-0.26f},
            /*idleLPole*/          {-0.68f, -0.80f,-0.22f},
            /*idleTorsoYaw*/        0.10f,
            /*idleTorsoPitch*/      0.03f,
            // Sprint carry: sleek low-right Waki-gamae samurai dash (center screen 100% clear!)
            /*sprintRPos*/         { 0.24f, -0.32f, 0.32f},
            /*sprintRRot*/         {-0.38f, -0.58f,-0.80f},
            /*sprintLPos*/         { 0.07f, -0.40f, 0.29f},
            /*sprintLRot*/         { 0.18f,  0.52f,-0.32f},
            /*sprintRPole*/        { 0.94f, -0.54f,-0.42f},
            /*sprintLPole*/        {-0.62f, -0.82f,-0.28f},
            /*sprintTorsoPitch*/    0.15f,
            /*sprintTorsoYaw*/     -0.12f,
            /*sprintBobAmp*/        0.020f,
            /*sprintSwayAmp*/       0.024f,
            /*sprintLeftOnWeapon*/  1.00f,
            // Block / Guard: crisp diagonal samurai parry across upper-center line
            /*blockRPos*/          { 0.06f, -0.15f, 0.30f},
            /*blockRRot*/          { 0.06f, -0.22f, 1.06f},
            /*blockLPos*/          {-0.08f, -0.22f, 0.28f},
            /*blockLRot*/          { 0.22f,  0.48f,-0.34f},
            /*blockRPole*/         { 0.72f, -0.60f, 0.12f},
            /*blockLPole*/         {-0.64f, -0.68f, 0.10f},
            /*blockLeftOnWeapon*/   1.00f,
            // Exact 3D tsuka lower-wrap grip contacts (directly on real handle [-2.42..-0.80]!)
            /*leftGripLocal*/      { 0.00f, -1.65f, -0.14f},
            /*leftGuardGripLocal*/ { 0.00f, -1.72f, -0.14f},
            /*leftSprintGripLocal*/{ 0.00f, -1.60f, -0.12f},
            /*leftHandPalmRoll*/   -0.32f,
            /*gripSlideMinY*/      -2.15f,
            /*gripSlideMaxY*/      -0.32f,
            // Walk / Jog / Run: composed gliding Chudan samurai march
            /*walkStrideFreq*/      6.80f,
            /*sprintStrideFreq*/   11.40f,
            /*walkBobAmp*/          0.012f,
            /*walkSwayAmp*/         0.014f,
            /*walkPhaseLag*/        0.18f,
            /*walkRPos*/           { 0.25f, -0.25f, 0.34f},
            /*walkRRot*/           {-0.30f, -0.26f,-0.06f},
            /*walkLPos*/           { 0.06f, -0.38f, 0.30f},
            /*walkLRot*/           { 0.16f,  0.38f,-0.24f},
            /*walkTorsoPitch*/      0.04f,
            /*walkTorsoYaw*/        0.08f,
            /*sprintSlideY*/        0.00f
        },

        // --------------------------------------------------------------------
        // 2: MARCH_SHORT_BLADE — Fast 1H Shinobi Sidearms (Wakizashi, Ninja Blade)
        //    Measured katana05*0.8: Y:[-1.94,+8.21] | katana07_bare.mesh: Y:[-2.33,+10.38]
        // --------------------------------------------------------------------
        {
            MARCH_SHORT_BLADE,
            "Short Blade (1H Shinobi)",
            /*isTwoHanded*/        false,
            /*isLongShaft*/        false,
            /*massFactor*/         0.76f,
            /*swingTimeScale*/     0.82f,
            /*postRecoverySec*/    0.09f,
            /*bladeVisualLen*/     0.72f,
            // Ready stance: razor-fast 1H shinobi guard, off-hand poised left for athletic balance
            /*idleRPos*/           { 0.24f, -0.24f, 0.36f},
            /*idleRRot*/           {-0.38f, -0.28f, 0.18f},
            /*idleLPos*/           {-0.24f, -0.34f, 0.36f},
            /*idleLRot*/           { 0.24f,  0.30f,-0.16f},
            /*idleRPole*/          { 0.56f, -0.92f,-0.26f},
            /*idleLPole*/          {-0.78f, -0.76f,-0.32f},
            /*idleTorsoYaw*/       -0.08f,
            /*idleTorsoPitch*/      0.04f,
            // Sprint carry: explosive tight low-right flank ninja dash with sharp free left-arm counter-pump
            /*sprintRPos*/         { 0.31f, -0.36f, 0.31f},
            /*sprintRRot*/         {-0.52f, -0.72f,-0.66f},
            /*sprintLPos*/         {-0.25f, -0.36f, 0.36f},
            /*sprintLRot*/         { 0.54f,  0.24f,-0.20f},
            /*sprintRPole*/        { 0.95f, -0.52f,-0.48f},
            /*sprintLPole*/        {-0.88f, -0.62f,-0.46f},
            /*sprintTorsoPitch*/    0.16f,
            /*sprintTorsoYaw*/     -0.10f,
            /*sprintBobAmp*/        0.022f,
            /*sprintSwayAmp*/       0.022f,
            /*sprintLeftOnWeapon*/  0.00f,
            // Block / Guard: tight high-reflex diagonal short-blade parry
            /*blockRPos*/          { 0.14f, -0.14f, 0.38f},
            /*blockRRot*/          { 0.10f, -0.24f, 1.12f},
            /*blockLPos*/          {-0.20f, -0.26f, 0.36f},
            /*blockLRot*/          { 0.42f,  0.42f,-0.26f},
            /*blockRPole*/         { 0.72f, -0.62f, 0.14f},
            /*blockLPole*/         {-0.72f, -0.66f, 0.08f},
            /*blockLeftOnWeapon*/   0.00f,
            // Fallback local grip if temporarily braced
            /*leftGripLocal*/      { 0.00f, -1.40f, -0.06f},
            /*leftGuardGripLocal*/ { 0.00f, -1.45f, -0.06f},
            /*leftSprintGripLocal*/{ 0.00f, -1.40f, -0.06f},
            /*leftHandPalmRoll*/   -0.28f,
            /*gripSlideMinY*/      -1.70f,
            /*gripSlideMaxY*/      -1.15f,
            // Walk / Jog / Run: crouched prowling shinobi stalk
            /*walkStrideFreq*/      7.60f,
            /*sprintStrideFreq*/   12.60f,
            /*walkBobAmp*/          0.013f,
            /*walkSwayAmp*/         0.015f,
            /*walkPhaseLag*/        0.06f,
            /*walkRPos*/           { 0.26f, -0.28f, 0.34f},
            /*walkRRot*/           {-0.44f, -0.34f, 0.14f},
            /*walkLPos*/           {-0.24f, -0.34f, 0.36f},
            /*walkLRot*/           { 0.30f,  0.34f,-0.18f},
            /*walkTorsoPitch*/      0.09f,
            /*walkTorsoYaw*/       -0.10f,
            /*sprintSlideY*/        0.00f
        },

        // --------------------------------------------------------------------
        // 3: MARCH_SABRE — 1H Curved/Duelist Sabres (Desert/Foreign/Holed/Ringed Sabre, Horse Chopper, Longsword)
        //    Measured sabre01_bare.mesh: Y:[-2.31,+10.69] | sabre02_bare.mesh: Y:[-2.43,+9.38] (+Z knuckle guard!)
        // --------------------------------------------------------------------
        {
            MARCH_SABRE,
            "Sabre (1H Duelist Blade)",
            /*isTwoHanded*/        false,
            /*isLongShaft*/        false,
            /*massFactor*/         0.96f,
            /*swingTimeScale*/     0.96f,
            /*postRecoverySec*/    0.13f,
            /*bladeVisualLen*/     0.96f,
            // Ready stance: classic duelist/cavalry guard — knuckle-guard & edge (+Z) aimed cleanly forward!
            /*idleRPos*/           { 0.25f, -0.24f, 0.36f},
            /*idleRRot*/           {-0.32f, -0.26f, 0.16f},
            /*idleLPos*/           {-0.26f, -0.40f, 0.30f},
            /*idleLRot*/           { 0.18f,  0.24f,-0.14f},
            /*idleRPole*/          { 0.56f, -0.92f,-0.26f},
            /*idleLPole*/          {-0.82f, -0.78f,-0.38f},
            /*idleTorsoYaw*/       -0.14f,
            /*idleTorsoPitch*/      0.03f,
            // Sprint carry: sweeping cavalry trail-run with graceful off-hand counterbalance
            /*sprintRPos*/         { 0.31f, -0.35f, 0.32f},
            /*sprintRRot*/         {-0.46f, -0.78f,-0.72f},
            /*sprintLPos*/         {-0.27f, -0.37f, 0.34f},
            /*sprintLRot*/         { 0.48f,  0.24f,-0.22f},
            /*sprintRPole*/        { 0.94f, -0.54f,-0.46f},
            /*sprintLPole*/        {-0.90f, -0.60f,-0.46f},
            /*sprintTorsoPitch*/    0.14f,
            /*sprintTorsoYaw*/     -0.12f,
            /*sprintBobAmp*/        0.024f,
            /*sprintSwayAmp*/       0.030f,
            /*sprintLeftOnWeapon*/  0.00f,
            // Block / Guard: crisp slanted cavalry/fencing parry guarding face & torso
            /*blockRPos*/          { 0.14f, -0.14f, 0.38f},
            /*blockRRot*/          { 0.08f, -0.24f, 1.04f},
            /*blockLPos*/          {-0.22f, -0.32f, 0.36f},
            /*blockLRot*/          { 0.30f,  0.38f,-0.22f},
            /*blockRPole*/         { 0.72f, -0.60f, 0.14f},
            /*blockLPole*/         {-0.76f, -0.68f, 0.04f},
            /*blockLeftOnWeapon*/   0.00f,
            // Fallback pommel grip
            /*leftGripLocal*/      { 0.00f, -1.55f,  0.08f},
            /*leftGuardGripLocal*/ { 0.00f, -1.60f,  0.08f},
            /*leftSprintGripLocal*/{ 0.00f, -1.55f,  0.08f},
            /*leftHandPalmRoll*/   -0.25f,
            /*gripSlideMinY*/      -1.95f,
            /*gripSlideMaxY*/      -1.20f,
            // Walk / Jog / Run: upright swashbuckling duelist stride
            /*walkStrideFreq*/      6.90f,
            /*sprintStrideFreq*/   11.50f,
            /*walkBobAmp*/          0.017f,
            /*walkSwayAmp*/         0.020f,
            /*walkPhaseLag*/        0.16f,
            /*walkRPos*/           { 0.26f, -0.25f, 0.36f},
            /*walkRRot*/           {-0.34f, -0.28f, 0.12f},
            /*walkLPos*/           {-0.27f, -0.38f, 0.30f},
            /*walkLRot*/           { 0.20f,  0.24f,-0.16f},
            /*walkTorsoPitch*/      0.03f,
            /*walkTorsoYaw*/       -0.14f,
            /*sprintSlideY*/        0.00f
        },

        // --------------------------------------------------------------------
        // 4: MARCH_HEAVY — Colossal 2H Greatswords/Axes (Falling Sun, Plank, Fragment Axe)
        //    Measured heavy03.mesh (Falling Sun):  Y:[-4.63,+12.70], handle:[-3.88,+0.62]
        //    Measured flint02.mesh (Plank):        Y:[-4.92,+16.09], handle:[-4.17,+1.08]
        //    Measured flint01.mesh (Fragment Axe): Y:[-4.75,+16.36], handle:[-4.00,+1.25]
        // --------------------------------------------------------------------
        {
            MARCH_HEAVY,
            "Heavy (Colossal 2H Greatsword)",
            /*isTwoHanded*/        true,
            /*isLongShaft*/        false,
            /*massFactor*/         1.60f,
            /*swingTimeScale*/     1.38f,
            /*postRecoverySec*/    0.26f,
            /*bladeVisualLen*/     1.32f,
            // Ready stance: ICONIC VOM TAG / OVER-RIGHT-SHOULDER colossal greatsword guard!
            // Huge blade rests angled back-right over the shoulder, leaving center screen wide open!
            /*idleRPos*/           { 0.25f, -0.16f, 0.32f},
            /*idleRRot*/           { 0.14f, -0.28f,-0.66f},
            /*idleLPos*/           { 0.04f, -0.32f, 0.32f},
            /*idleLRot*/           { 0.14f,  0.46f,-0.32f},
            /*idleRPole*/          { 0.62f, -0.88f,-0.26f},
            /*idleLPole*/          {-0.68f, -0.78f,-0.18f},
            /*idleTorsoYaw*/       -0.16f,
            /*idleTorsoPitch*/      0.04f,
            // Sprint carry: thunderous low-right two-handed momentum haul (rPos.x >= 0.24, blade far right clear!)
            /*sprintRPos*/         { 0.28f, -0.32f, 0.32f},
            /*sprintRRot*/         {-0.26f, -0.54f,-0.92f},
            /*sprintLPos*/         { 0.04f, -0.40f, 0.30f},
            /*sprintLRot*/         { 0.16f,  0.54f,-0.34f},
            /*sprintRPole*/        { 0.96f, -0.52f,-0.40f},
            /*sprintLPole*/        {-0.62f, -0.82f,-0.24f},
            /*sprintTorsoPitch*/    0.16f,
            /*sprintTorsoYaw*/     -0.16f,
            /*sprintBobAmp*/        0.036f,
            /*sprintSwayAmp*/       0.032f,
            /*sprintLeftOnWeapon*/  1.00f,
            // Block / Guard: fortress diagonal two-handed cross-brace using the massive broad flat!
            /*blockRPos*/          { 0.06f, -0.16f, 0.28f},
            /*blockRRot*/          { 0.04f, -0.20f, 0.96f},
            /*blockLPos*/          {-0.12f, -0.26f, 0.26f},
            /*blockLRot*/          { 0.20f,  0.50f,-0.36f},
            /*blockRPole*/         { 0.78f, -0.58f, 0.10f},
            /*blockLPole*/         {-0.66f, -0.68f, 0.08f},
            /*blockLeftOnWeapon*/   1.00f,
            // Exact 3D massive lower-handle grip contacts (measured [-3.88..0] on Falling Sun/Plank/Frag Axe!)
            /*leftGripLocal*/      { 0.00f, -2.55f, -0.06f},
            /*leftGuardGripLocal*/ { 0.00f, -2.75f, -0.06f},
            /*leftSprintGripLocal*/{ 0.00f, -2.65f, -0.06f},
            /*leftHandPalmRoll*/   -0.38f,
            /*gripSlideMinY*/      -3.45f,
            /*gripSlideMaxY*/      -0.35f,
            // Walk / Jog / Run: iconic Vom Tag over-right-shoulder lumbering march (heavy delayed lag=0.52 rock!)
            /*walkStrideFreq*/      5.40f,
            /*sprintStrideFreq*/    9.40f,
            /*walkBobAmp*/          0.026f,
            /*walkSwayAmp*/         0.024f,
            /*walkPhaseLag*/        0.52f,
            /*walkRPos*/           { 0.26f, -0.18f, 0.32f},
            /*walkRRot*/           { 0.14f, -0.28f,-0.68f},
            /*walkLPos*/           { 0.04f, -0.33f, 0.32f},
            /*walkLRot*/           { 0.14f,  0.46f,-0.32f},
            /*walkTorsoPitch*/      0.06f,
            /*walkTorsoYaw*/       -0.14f,
            /*sprintSlideY*/        0.00f
        },

        // --------------------------------------------------------------------
        // 5: MARCH_HACKER_2H — Heavy 2H Executioner Cleavers (Paladin's Cross, Combat/Moon/Long/Flesh Cleaver)
        //    Measured hacker04_bare.mesh (Paladin's Cross): Y:[-3.14,+11.92], grip:[-2.40,+0.61]
        //    Measured hacker03_bare.mesh (Combat Cleaver):  Y:[-2.83, +9.98], grip:[-2.10,+0.17]
        //    Measured hacker06.mesh      (Moon Cleaver):    Y:[-3.71, +7.29], grip:[-2.96,+0.04]
        // --------------------------------------------------------------------
        {
            MARCH_HACKER_2H,
            "Hacker 2H (Executioner Cleaver)",
            /*isTwoHanded*/        true,
            /*isLongShaft*/        false,
            /*massFactor*/         1.28f,
            /*swingTimeScale*/     1.18f,
            /*postRecoverySec*/    0.20f,
            /*bladeVisualLen*/     1.12f,
            // Ready stance: aggressive mid-high executioner chopping guard!
            /*idleRPos*/           { 0.22f, -0.18f, 0.34f},
            /*idleRRot*/           { 0.04f, -0.26f,-0.22f},
            /*idleLPos*/           { 0.10f, -0.36f, 0.30f},
            /*idleLRot*/           { 0.16f,  0.42f,-0.28f},
            /*idleRPole*/          { 0.58f, -0.90f,-0.26f},
            /*idleLPole*/          {-0.68f, -0.78f,-0.22f},
            /*idleTorsoYaw*/       -0.08f,
            /*idleTorsoPitch*/      0.04f,
            // Sprint carry: fierce mid-right upright crusader cleaver charge (distinct from low-trailing Katana/Heavy!)
            /*sprintRPos*/         { 0.26f, -0.28f, 0.34f},
            /*sprintRRot*/         {-0.14f, -0.44f,-0.48f},
            /*sprintLPos*/         { 0.05f, -0.40f, 0.30f},
            /*sprintLRot*/         { 0.18f,  0.52f,-0.32f},
            /*sprintRPole*/        { 0.94f, -0.54f,-0.40f},
            /*sprintLPole*/        {-0.62f, -0.82f,-0.26f},
            /*sprintTorsoPitch*/    0.15f,
            /*sprintTorsoYaw*/     -0.14f,
            /*sprintBobAmp*/        0.030f,
            /*sprintSwayAmp*/       0.028f,
            /*sprintLeftOnWeapon*/  1.00f,
            // Block / Guard: heavy armored diagonal cross-parry
            /*blockRPos*/          { 0.06f, -0.15f, 0.30f},
            /*blockRRot*/          { 0.06f, -0.20f, 1.02f},
            /*blockLPos*/          {-0.10f, -0.25f, 0.28f},
            /*blockLRot*/          { 0.22f,  0.48f,-0.34f},
            /*blockRPole*/         { 0.76f, -0.58f, 0.12f},
            /*blockLPole*/         {-0.66f, -0.68f, 0.10f},
            /*blockLeftOnWeapon*/   1.00f,
            // Exact 3D lower-handle contacts (fits ALL 2H cleavers cleanly inside [-2.74..-0.80]!)
            /*leftGripLocal*/      { 0.00f, -1.85f, -0.06f},
            /*leftGuardGripLocal*/ { 0.00f, -2.02f, -0.06f},
            /*leftSprintGripLocal*/{ 0.00f, -1.85f, -0.06f},
            /*leftHandPalmRoll*/   -0.34f,
            /*gripSlideMinY*/      -2.30f,
            /*gripSlideMaxY*/      -0.35f,
            // Walk / Jog / Run: intimidating upright paladin march
            /*walkStrideFreq*/      5.90f,
            /*sprintStrideFreq*/   10.20f,
            /*walkBobAmp*/          0.022f,
            /*walkSwayAmp*/         0.022f,
            /*walkPhaseLag*/        0.38f,
            /*walkRPos*/           { 0.22f, -0.20f, 0.34f},
            /*walkRRot*/           { 0.02f, -0.26f,-0.26f},
            /*walkLPos*/           { 0.10f, -0.36f, 0.30f},
            /*walkLRot*/           { 0.16f,  0.42f,-0.28f},
            /*walkTorsoPitch*/      0.05f,
            /*walkTorsoYaw*/       -0.08f,
            /*sprintSlideY*/        0.00f
        },

        // --------------------------------------------------------------------
        // 6: MARCH_HACKER_1H — Compact 1H Sidearm Cleaver (Short-Cleaver)
        //    Measured hacker03thin_bare.mesh: Y:[-2.79,+9.89], grip:[-2.04,+0.96]
        // --------------------------------------------------------------------
        {
            MARCH_HACKER_1H,
            "Hacker 1H (Short-Cleaver)",
            /*isTwoHanded*/        false,
            /*isLongShaft*/        false,
            /*massFactor*/         0.98f,
            /*swingTimeScale*/     0.94f,
            /*postRecoverySec*/    0.13f,
            /*bladeVisualLen*/     0.85f,
            // Ready stance: vicious brutal 1H hatchet stance — forward-cocked cleaver!
            /*idleRPos*/           { 0.24f, -0.22f, 0.36f},
            /*idleRRot*/           {-0.12f, -0.26f, 0.08f},
            /*idleLPos*/           {-0.26f, -0.36f, 0.34f},
            /*idleLRot*/           { 0.22f,  0.28f,-0.16f},
            /*idleRPole*/          { 0.58f, -0.90f,-0.26f},
            /*idleLPole*/          {-0.80f, -0.76f,-0.34f},
            /*idleTorsoYaw*/       -0.10f,
            /*idleTorsoPitch*/      0.04f,
            // Sprint carry: vicious 1H raider sprint (-0.62 RIGHT, clear of crosshair!)
            /*sprintRPos*/         { 0.30f, -0.34f, 0.32f},
            /*sprintRRot*/         {-0.40f, -0.70f,-0.62f},
            /*sprintLPos*/         {-0.26f, -0.38f, 0.36f},
            /*sprintLRot*/         { 0.48f,  0.24f,-0.20f},
            /*sprintRPole*/        { 0.94f, -0.56f,-0.44f},
            /*sprintLPole*/        {-0.88f, -0.62f,-0.42f},
            /*sprintTorsoPitch*/    0.15f,
            /*sprintTorsoYaw*/     -0.10f,
            /*sprintBobAmp*/        0.026f,
            /*sprintSwayAmp*/       0.026f,
            /*sprintLeftOnWeapon*/  0.00f,
            // Block / Guard: stout 1H hatchet cross-parry
            /*blockRPos*/          { 0.14f, -0.14f, 0.38f},
            /*blockRRot*/          { 0.08f, -0.24f, 1.06f},
            /*blockLPos*/          {-0.20f, -0.28f, 0.36f},
            /*blockLRot*/          { 0.36f,  0.40f,-0.24f},
            /*blockRPole*/         { 0.72f, -0.60f, 0.14f},
            /*blockLPole*/         {-0.74f, -0.66f, 0.08f},
            /*blockLeftOnWeapon*/   0.00f,
            // Fallback pommel grip
            /*leftGripLocal*/      { 0.00f, -1.65f, -0.04f},
            /*leftGuardGripLocal*/ { 0.00f, -1.75f, -0.04f},
            /*leftSprintGripLocal*/{ 0.00f, -1.65f, -0.04f},
            /*leftHandPalmRoll*/   -0.28f,
            /*gripSlideMinY*/      -2.00f,
            /*gripSlideMaxY*/      -1.25f,
            // Walk / Jog / Run: choppy hatchet-brawler swagger
            /*walkStrideFreq*/      6.70f,
            /*sprintStrideFreq*/   11.30f,
            /*walkBobAmp*/          0.020f,
            /*walkSwayAmp*/         0.020f,
            /*walkPhaseLag*/        0.22f,
            /*walkRPos*/           { 0.25f, -0.24f, 0.35f},
            /*walkRRot*/           {-0.14f, -0.28f,-0.08f},
            /*walkLPos*/           {-0.26f, -0.36f, 0.34f},
            /*walkLRot*/           { 0.24f,  0.28f,-0.18f},
            /*walkTorsoPitch*/      0.05f,
            /*walkTorsoYaw*/       -0.08f,
            /*sprintSlideY*/        0.00f
        },

        // --------------------------------------------------------------------
        // 7: MARCH_POLEARM — Long 2H Shaft Weapons (Naginata, Naginata Katana, Polearm, Heavy Polearm, Staff)
        //    Measured polearm05.mesh (Naginata):        Y:[-6.01,+14.60], shaft:[-6.01,+6.00]
        //    Measured polearm04.mesh (Naginata Katana): Y:[-4.36,+13.11], shaft:[-4.36,+3.14]
        //    Measured polearm02.mesh (Polearm):         Y:[-5.94,+14.78], shaft:[-5.94,+6.00]
        //    Measured polearm03.mesh (Heavy Polearm):   Y:[-4.63,+12.31], shaft:[-4.63,+3.62]
        //    Measured polearm01.mesh (Staff):           Y:[-5.44,+14.56], shaft:[-5.44,+14.56]
        // --------------------------------------------------------------------
        {
            MARCH_POLEARM,
            "Polearm (2H Long Shaft)",
            /*isTwoHanded*/        true,
            /*isLongShaft*/        true,
            /*massFactor*/         1.34f,
            /*swingTimeScale*/     1.16f,
            /*postRecoverySec*/    0.18f,
            /*bladeVisualLen*/     1.34f,
            // Ready stance: iconic wide-spaced spear/naginata/staff forward guard (center crosshair 100% clear!)
            // Right hand anchors rear shaft at Y=0 near ribs; left hand grips FORWARD along shaft (+2.35u)!
            /*idleRPos*/           { 0.36f, -0.36f, 0.28f},
            /*idleRRot*/           {-0.46f, -0.24f, 0.12f},
            /*idleLPos*/           { 0.08f, -0.22f, 0.32f},
            /*idleLRot*/           { 0.14f,  0.40f,-0.22f},
            /*idleRPole*/          { 0.62f, -0.90f,-0.34f},
            /*idleLPole*/          {-0.76f, -0.74f,-0.16f},
            /*idleTorsoYaw*/       -0.14f,
            /*idleTorsoPitch*/      0.05f,
            // Sprint carry: couched low-right lancer charge (shaft 100% clear of crosshair & reachable 0.60x..2.25x!)
            /*sprintRPos*/         { 0.34f, -0.39f, 0.30f},
            /*sprintRRot*/         {-0.68f, -0.36f,-0.18f},
            /*sprintLPos*/         {-0.06f, -0.24f, 0.30f},
            /*sprintLRot*/         { 0.18f,  0.46f,-0.26f},
            /*sprintRPole*/        { 0.90f, -0.60f,-0.38f},
            /*sprintLPole*/        {-0.76f, -0.70f,-0.18f},
            /*sprintTorsoPitch*/    0.15f,
            /*sprintTorsoYaw*/      0.08f,
            /*sprintBobAmp*/        0.024f,
            /*sprintSwayAmp*/       0.022f,
            /*sprintLeftOnWeapon*/  1.00f,
            // Block / Guard: wide diagonal two-handed cross-shaft brace!
            /*blockRPos*/          { 0.20f, -0.32f, 0.19f},
            /*blockRRot*/          {-0.12f, -0.08f, 1.16f},
            /*blockLPos*/          {-0.12f, -0.16f, 0.30f},
            /*blockLRot*/          { 0.20f,  0.44f,-0.30f},
            /*blockRPole*/         { 0.78f, -0.64f, 0.04f},
            /*blockLPole*/         {-0.74f, -0.64f, 0.08f},
            /*blockLeftOnWeapon*/   1.00f,
            // Exact 3D forward-shaft grip contacts (lands directly on wooden shaft of ALL 5 polearms; never crosses Y=0!)
            /*leftGripLocal*/      { 0.00f,  2.35f, -0.06f},
            /*leftGuardGripLocal*/ { 0.00f,  2.45f, -0.06f},
            /*leftSprintGripLocal*/{ 0.00f,  2.30f, -0.06f},
            /*leftHandPalmRoll*/    0.42f,
            /*gripSlideMinY*/       1.35f,
            /*gripSlideMaxY*/       3.40f,
            // Walk / Jog / Run: sentinel spearman/monk march
            /*walkStrideFreq*/      6.20f,
            /*sprintStrideFreq*/   10.50f,
            /*walkBobAmp*/          0.018f,
            /*walkSwayAmp*/         0.016f,
            /*walkPhaseLag*/        0.30f,
            /*walkRPos*/           { 0.36f, -0.37f, 0.28f},
            /*walkRRot*/           {-0.46f, -0.28f, 0.02f},
            /*walkLPos*/           { 0.08f, -0.22f, 0.32f},
            /*walkLRot*/           { 0.14f,  0.40f,-0.22f},
            /*walkTorsoPitch*/      0.05f,
            /*walkTorsoYaw*/       -0.12f,
            /*sprintSlideY*/        0.15f
        },

        // --------------------------------------------------------------------
        // 8: MARCH_BLUNT — Clubs & Police Batons (Jitte, Heavy Jitte, Iron Stick, Spiked/Mercenary/Iron Club)
        //    Measured jitte01_bare.mesh: Y:[-3.78,+11.00], grip:[-2.30,+0.72], prong at +Z:[+0.68,+0.85]
        //    Measured club03.mesh:       Y:[-2.64, +8.29], grip:[-1.89,+1.11], spiked head:[+4.11,+8.29]
        //    Measured club04.mesh:       Y:[-2.47, +8.59] | club05.mesh: Y:[-2.30,+8.78]
        // --------------------------------------------------------------------
        {
            MARCH_BLUNT,
            "Blunt (Club / Jitte)",
            /*isTwoHanded*/        false,
            /*isLongShaft*/        false,
            /*massFactor*/         1.15f,
            /*swingTimeScale*/     1.08f,
            /*postRecoverySec*/    0.16f,
            /*bladeVisualLen*/     0.88f,
            // Ready stance: shoulder-cocked brawler/enforcer guard (jitte prong forward, club cocked!)
            /*idleRPos*/           { 0.25f, -0.18f, 0.34f},
            /*idleRRot*/           { 0.18f, -0.26f,-0.24f},
            /*idleLPos*/           {-0.24f, -0.32f, 0.34f},
            /*idleLRot*/           { 0.28f,  0.30f,-0.16f},
            /*idleRPole*/          { 0.90f, -0.52f,-0.26f},
            /*idleLPole*/          {-0.78f, -0.74f,-0.32f},
            /*idleTorsoYaw*/       -0.12f,
            /*idleTorsoPitch*/      0.04f,
            // Sprint carry: heavy bruiser brawler run with pumping left fist
            /*sprintRPos*/         { 0.30f, -0.33f, 0.31f},
            /*sprintRRot*/         {-0.32f, -0.66f,-0.60f},
            /*sprintLPos*/         {-0.26f, -0.36f, 0.36f},
            /*sprintLRot*/         { 0.52f,  0.24f,-0.20f},
            /*sprintRPole*/        { 0.94f, -0.54f,-0.44f},
            /*sprintLPole*/        {-0.88f, -0.60f,-0.42f},
            /*sprintTorsoPitch*/    0.15f,
            /*sprintTorsoYaw*/     -0.10f,
            /*sprintBobAmp*/        0.028f,
            /*sprintSwayAmp*/       0.028f,
            /*sprintLeftOnWeapon*/  0.00f,
            // Block / Guard: stout enforcer diagonal baton/jitte blade-catcher parry!
            /*blockRPos*/          { 0.14f, -0.14f, 0.38f},
            /*blockRRot*/          { 0.08f, -0.22f, 1.08f},
            /*blockLPos*/          {-0.20f, -0.28f, 0.36f},
            /*blockLRot*/          { 0.36f,  0.38f,-0.22f},
            /*blockRPole*/         { 0.74f, -0.58f, 0.12f},
            /*blockLPole*/         {-0.74f, -0.66f, 0.06f},
            /*blockLeftOnWeapon*/   0.00f,
            // Fallback lower grip
            /*leftGripLocal*/      { 0.00f, -1.60f,  0.00f},
            /*leftGuardGripLocal*/ { 0.00f, -1.70f,  0.00f},
            /*leftSprintGripLocal*/{ 0.00f, -1.60f,  0.00f},
            /*leftHandPalmRoll*/   -0.25f,
            /*gripSlideMinY*/      -2.00f,
            /*gripSlideMaxY*/      -1.20f,
            // Walk / Jog / Run: cocky street-enforcer shoulder-propped club swagger (rhythmic club bounce!)
            /*walkStrideFreq*/      6.40f,
            /*sprintStrideFreq*/   11.00f,
            /*walkBobAmp*/          0.024f,
            /*walkSwayAmp*/         0.022f,
            /*walkPhaseLag*/        0.32f,
            /*walkRPos*/           { 0.26f, -0.20f, 0.33f},
            /*walkRRot*/           { 0.22f, -0.24f,-0.34f},
            /*walkLPos*/           {-0.25f, -0.33f, 0.34f},
            /*walkLRot*/           { 0.28f,  0.30f,-0.16f},
            /*walkTorsoPitch*/      0.04f,
            /*walkTorsoYaw*/       -0.10f,
            /*sprintSlideY*/        0.00f
        }
    };

    const int idx = static_cast<int>(arch);
    if (idx < 0 || idx >= MARCH_COUNT) {
        return kProfiles[MARCH_UNARMED];
    }
    return kProfiles[idx];
}

} // namespace bfp
