#pragma once
// ============================================================================
// Single Source of Truth for All 7 Kenshi Crossbows (6 Distinct Ogre .mesh Models)
//
// Calibrated directly against real Kenshi binary Ogre `.mesh` & `male_skeleton.skeleton`
// geometry and visually verified in 1P Hip, 1P ADS, 1P Recoil, 1P Reload, and 3P ADS
// via `tools/render_crossbow_studio.py`.
//
// Verified Kenshi Crossbow Catalog (FCS gamedata.base / Newwworld / Dialogue / rebirth):
//   1. Junkbow          -> Tooth-Pick.mesh        (X:[-1.25,+0.76] Y:[-3.35,+6.24] Z:[-3.33,+3.34])
//   2. Toothpick        -> Tooth-Pick.mesh        (X:[-1.25,+0.76] Y:[-3.35,+6.24] Z:[-3.33,+3.34])
//   3. Ranger           -> Handheld Crossbow.mesh (X:[-1.11,+1.03] Y:[-3.16,+6.54] Z:[-0.46,+0.02], centerZ=-0.22!)
//   4. Oldworld Bow MkI -> Crossbow01.mesh        (X:[-1.90,+0.48] Y:[-3.56,+7.14] Z:[-2.11,+2.02])
//   5. Oldworld Bow MkII-> crossbow02.mesh        (X:[-1.90,+0.48] Y:[-3.56,+7.66] Z:[-2.11,+2.02])
//   6. Spring Bat       -> Spring-Bat.mesh        (X:[-1.27,+0.37] Y:[-3.48,+6.46] Z:[-1.38,+1.38])
//   7. Eagle's Cross    -> Eagle's_Cross.mesh     (X:[-2.39,+0.08] Y:[-4.29,+10.95] Z:[-0.39,+0.39])
// ============================================================================

#include "core/math.h"
#include <cctype>
#include <cstddef>
#include <cstring>

namespace bfp {

enum CrossbowModelId : int {
    XBOW_JUNKBOW = 0,
    XBOW_TOOTHPICK,
    XBOW_RANGER,
    XBOW_OLDWORLD_MK1,
    XBOW_OLDWORLD_MK2,
    XBOW_SPRING_BAT,
    XBOW_EAGLES_CROSS,
    XBOW_COUNT
};

struct CrossbowModelProfile {
    CrossbowModelId id = XBOW_JUNKBOW;
    const char*     displayName = "Junkbow";

    // 1P/3P Hip-Fire Ready hand targets (view-space meters; M2K = 9.0u/m) & Euler rotations (rad)
    Vec3  hipRPos{};
    Vec3  hipLPos{};
    Vec3  hipRRot{};
    Vec3  hipLRot{};

    // 1P/3P Iron-Sights ADS hand targets & Euler rotations (rad)
    Vec3  adsRPos{};
    Vec3  adsLPos{};
    Vec3  adsRRot{};
    Vec3  adsLRot{};

    // 1P Multi-Stage Reload base anchors (R = chest hold, L = bowstring draw start)
    Vec3  reloadRPos{};
    Vec3  reloadLPos{};

    // 1P Bip01 Prop2 forward push along +fOrth (Kenshi units) for zero nearClip (0.55u) buttstock clip
    float fpHipPush = 1.45f;
    float fpAdsPush = 3.90f;

    // ADS zoom FOV multiplier (effectiveAdsFov = baseFov * adsFovScale)
    float adsFovScale = 0.62f;

    // Per-weapon firing recoil feel (camera FOV kick deg, view-space Z kickback, muzzle pitch-up rad)
    float recoilKickDeg = 2.4f;
    float recoilBackZ   = -0.058f;
    float recoilPitchUp = 0.105f;

    // 1P bolt-spawn muzzle offsets relative to camera eye (Kenshi units)
    float muzzleFwdOffset   = 6.60f;
    float muzzleRightOffset = 1.15f;
    float muzzleDownOffset  = 0.18f;

    // Exact 3D mesh-local contact points (measured directly from real Ogre .mesh binaries; -X=UP, +Y=FWD, +Z=RIGHT)
    // Used by fp_viewmodel.cpp to lock the left hand 1:1 onto the REAL bowstring, latch, bolt rail & forend!
    Vec3  stringRestLocal {-1.02f,  4.42f,  0.01f};
    Vec3  stringLatchLocal{-1.02f,  1.07f,  0.01f};
    Vec3  boltSeatLocal   {-1.25f,  2.80f,  0.01f};
    Vec3  forendGripLocal {-0.15f,  2.35f,  0.01f};
    Vec3  muzzleTipLocal  {-0.96f,  6.24f,  0.01f};

    // Per-model physical weight & bespoke Walk / Jog / Run / Sprint locomotion parameters
    float massFactor           = 0.85f;
    float walkStrideFreq       = 7.0f;
    float sprintStrideFreq     = 11.4f;
    float walkBobAmp           = 0.016f;
    float walkSwayAmp          = 0.018f;
    float walkRotAmp           = 0.028f;
    float adsWalkDamp          = 0.22f;
    float sprintLeftOnForend   = 1.0f; // 0 = agile 1H sprint w/ free pumping left arm, 1 = 2H locked on forend
    float sprintPushScale      = 0.85f;
    Vec3  sprintRPos{};
    Vec3  sprintRRot{};
    Vec3  sprintLPos{};
    Vec3  sprintLRot{};
    Vec3  sprintRPole{0.84f, -0.72f, -0.36f};
    Vec3  sprintLPole{-0.82f, -0.72f, -0.36f};
    float sprintTorsoPitch     = 0.14f;
    float sprintTorsoYaw       = 0.00f;
};

namespace detail {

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

inline bool MatchCrossbowString(const char* s, CrossbowModelId& outId) {
    if (!s || !*s) return false;

    if (ContainsAsciiNoCase(s, "eagle")) {
        outId = XBOW_EAGLES_CROSS;
        return true;
    }
    if (ContainsAsciiNoCase(s, "spring")) {
        outId = XBOW_SPRING_BAT;
        return true;
    }
    // IMPORTANT: Match MkII / crossbow02 BEFORE MkI / crossbow01 ("mkii" contains "mki"!)
    if (ContainsAsciiNoCase(s, "mkii") ||
        ContainsAsciiNoCase(s, "mk ii") ||
        ContainsAsciiNoCase(s, "mk2") ||
        ContainsAsciiNoCase(s, "crossbow02")) {
        outId = XBOW_OLDWORLD_MK2;
        return true;
    }
    if (ContainsAsciiNoCase(s, "mki") ||
        ContainsAsciiNoCase(s, "mk i") ||
        ContainsAsciiNoCase(s, "mk1") ||
        ContainsAsciiNoCase(s, "crossbow01") ||
        ContainsAsciiNoCase(s, "oldworld")) {
        outId = XBOW_OLDWORLD_MK1;
        return true;
    }
    if (ContainsAsciiNoCase(s, "ranger") ||
        ContainsAsciiNoCase(s, "handheld")) {
        outId = XBOW_RANGER;
        return true;
    }
    if (ContainsAsciiNoCase(s, "junk")) {
        outId = XBOW_JUNKBOW;
        return true;
    }
    if (ContainsAsciiNoCase(s, "tooth")) {
        outId = XBOW_TOOTHPICK;
        return true;
    }
    return false;
}

} // namespace detail

inline CrossbowModelId DetectCrossbowModel(const char* weaponName, const char* meshHint = nullptr) {
    CrossbowModelId id = XBOW_JUNKBOW;
    if (detail::MatchCrossbowString(weaponName, id)) return id;
    if (detail::MatchCrossbowString(meshHint, id))   return id;
    return XBOW_JUNKBOW;
}

inline const CrossbowModelProfile& GetCrossbowProfile(CrossbowModelId id) {
    static const CrossbowModelProfile kProfiles[XBOW_COUNT] = {
        // 0: XBOW_JUNKBOW (Tooth-Pick.mesh) — snappy compact light scrap crossbow
        //    Studio ADS: ButtMinF=+4.15u, PeakU=-1.04u, RailR=+0.01u, IK=(0.00, 0.01)
        {
            XBOW_JUNKBOW,
            "Junkbow",
            /*hipRPos*/   { 0.185f, -0.225f, 0.360f},
            /*hipLPos*/   { 0.025f, -0.255f, 0.455f},
            /*hipRRot*/   {-1.540f, -0.060f, 0.060f},
            /*hipLRot*/   { 0.160f,  0.340f,-0.160f},
            /*adsRPos*/   { 0.000f, -0.255f, 0.400f},
            /*adsLPos*/   {-0.024f, -0.282f, 0.452f},
            /*adsRRot*/   {-1.5708f, 0.000f, 0.000f},
            /*adsLRot*/   { 0.180f,  0.400f,-0.140f},
            /*reloadRPos*/{ 0.085f, -0.255f, 0.325f},
            /*reloadLPos*/{ 0.035f, -0.155f, 0.445f},
            /*fpHipPush*/ 1.45f,
            /*fpAdsPush*/ 3.90f,
            /*adsFovScl*/ 0.62f,
            /*recKick*/   2.4f,
            /*recBackZ*/ -0.058f,
            /*recPitch*/  0.105f,
            /*muzFwd*/    6.60f,
            /*muzRight*/  1.15f,
            /*muzDown*/   0.18f,
            /*strRest*/  {-1.02f,  4.42f,  0.01f},
            /*strLatch*/ {-1.02f,  1.07f,  0.01f},
            /*boltSeat*/ {-1.25f,  2.80f,  0.01f},
            /*foreGrip*/ {-0.15f,  2.35f,  0.01f},
            /*muzTip*/   {-0.96f,  6.24f,  0.01f},
            /*mass*/      0.76f,
            /*walkFreq*/  7.40f,
            /*sprFreq*/  12.00f,
            /*walkBob*/   0.018f,
            /*walkSway*/  0.022f,
            /*walkRot*/   0.036f,
            /*adsDamp*/   0.28f,
            /*sprLFore*/  0.00f, // Agile 1H scrap-pistol sprint w/ free pumping left arm!
            /*sprPush*/   0.90f,
            /*sprRPos*/  { 0.255f, -0.340f, 0.345f},
            /*sprRRot*/  {-1.660f, -0.260f,-0.180f},
            /*sprLPos*/  {-0.305f, -0.415f, 0.360f},
            /*sprLRot*/  { 0.500f,  0.220f,-0.200f},
            /*sprRPole*/ { 0.90f,  -0.60f, -0.44f},
            /*sprLPole*/ {-0.86f,  -0.64f, -0.44f},
            /*sprTPit*/   0.15f,
            /*sprTYaw*/  -0.08f
        },
        // 1: XBOW_TOOTHPICK (Tooth-Pick.mesh) — snappy compact rapid-fire light crossbow
        //    Studio ADS: ButtMinF=+4.15u, PeakU=-1.04u, RailR=+0.01u, IK=(0.00, 0.01)
        {
            XBOW_TOOTHPICK,
            "Toothpick",
            /*hipRPos*/   { 0.185f, -0.225f, 0.360f},
            /*hipLPos*/   { 0.025f, -0.255f, 0.455f},
            /*hipRRot*/   {-1.540f, -0.060f, 0.060f},
            /*hipLRot*/   { 0.160f,  0.340f,-0.160f},
            /*adsRPos*/   { 0.000f, -0.255f, 0.400f},
            /*adsLPos*/   {-0.024f, -0.282f, 0.452f},
            /*adsRRot*/   {-1.5708f, 0.000f, 0.000f},
            /*adsLRot*/   { 0.180f,  0.400f,-0.140f},
            /*reloadRPos*/{ 0.085f, -0.255f, 0.325f},
            /*reloadLPos*/{ 0.035f, -0.155f, 0.445f},
            /*fpHipPush*/ 1.45f,
            /*fpAdsPush*/ 3.90f,
            /*adsFovScl*/ 0.62f,
            /*recKick*/   2.4f,
            /*recBackZ*/ -0.058f,
            /*recPitch*/  0.105f,
            /*muzFwd*/    6.60f,
            /*muzRight*/  1.15f,
            /*muzDown*/   0.18f,
            /*strRest*/  {-1.02f,  4.42f,  0.01f},
            /*strLatch*/ {-1.02f,  1.07f,  0.01f},
            /*boltSeat*/ {-1.25f,  2.80f,  0.01f},
            /*foreGrip*/ {-0.15f,  2.35f,  0.01f},
            /*muzTip*/   {-0.96f,  6.24f,  0.01f},
            /*mass*/      0.72f,
            /*walkFreq*/  7.60f,
            /*sprFreq*/  12.40f,
            /*walkBob*/   0.015f,
            /*walkSway*/  0.018f,
            /*walkRot*/   0.030f,
            /*adsDamp*/   0.24f,
            /*sprLFore*/  0.00f, // Crisp agile 1H scout sprint w/ free pumping left arm!
            /*sprPush*/   0.90f,
            /*sprRPos*/  { 0.245f, -0.335f, 0.350f},
            /*sprRRot*/  {-1.640f, -0.220f,-0.160f},
            /*sprLPos*/  {-0.305f, -0.415f, 0.370f},
            /*sprLRot*/  { 0.540f,  0.220f,-0.200f},
            /*sprRPole*/ { 0.90f,  -0.62f, -0.44f},
            /*sprLPole*/ {-0.86f,  -0.62f, -0.44f},
            /*sprTPit*/   0.15f,
            /*sprTYaw*/  -0.06f
        },
        // 2: XBOW_RANGER (Handheld Crossbow.mesh) — balanced tactical medium crossbow
        //    Note: Handheld Crossbow.mesh is modeled offset -0.22u in local Z; adsRPos.x=+0.0245 centers it dead-on!
        //    Studio ADS: ButtMinF=+4.29u, PeakU=-1.03u, RailR=+0.00u, IK=(0.00, 0.01)
        {
            XBOW_RANGER,
            "Ranger",
            /*hipRPos*/   { 0.205f, -0.220f, 0.360f},
            /*hipLPos*/   { 0.035f, -0.258f, 0.460f},
            /*hipRRot*/   {-1.540f, -0.055f, 0.060f},
            /*hipLRot*/   { 0.160f,  0.340f,-0.160f},
            /*adsRPos*/   { 0.0245f,-0.238f, 0.400f},
            /*adsLPos*/   {-0.005f, -0.276f, 0.448f},
            /*adsRRot*/   {-1.5708f, 0.000f, 0.000f},
            /*adsLRot*/   { 0.180f,  0.400f,-0.140f},
            /*reloadRPos*/{ 0.095f, -0.250f, 0.325f},
            /*reloadLPos*/{ 0.045f, -0.150f, 0.445f},
            /*fpHipPush*/ 1.50f,
            /*fpAdsPush*/ 3.85f,
            /*adsFovScl*/ 0.56f,
            /*recKick*/   3.0f,
            /*recBackZ*/ -0.068f,
            /*recPitch*/  0.120f,
            /*muzFwd*/    6.85f,
            /*muzRight*/  1.20f,
            /*muzDown*/   0.19f,
            /*strRest*/  {-0.82f,  3.96f, -0.22f},
            /*strLatch*/ {-0.82f,  1.75f, -0.22f},
            /*boltSeat*/ {-1.16f,  2.85f, -0.22f},
            /*foreGrip*/ { 0.05f,  2.10f, -0.22f},
            /*muzTip*/   {-0.88f,  6.54f, -0.22f},
            /*mass*/      0.86f,
            /*walkFreq*/  7.10f,
            /*sprFreq*/  11.70f,
            /*walkBob*/   0.016f,
            /*walkSway*/  0.019f,
            /*walkRot*/   0.028f,
            /*adsDamp*/   0.22f,
            /*sprLFore*/  0.00f, // Tactical 1H flank sprint w/ free pumping left arm!
            /*sprPush*/   0.88f,
            /*sprRPos*/  { 0.270f, -0.330f, 0.345f},
            /*sprRRot*/  {-1.460f, -0.380f,-0.220f},
            /*sprLPos*/  {-0.275f, -0.375f, 0.365f},
            /*sprLRot*/  { 0.520f,  0.240f,-0.220f},
            /*sprRPole*/ { 0.92f,  -0.58f, -0.44f},
            /*sprLPole*/ {-0.88f,  -0.62f, -0.44f},
            /*sprTPit*/   0.14f,
            /*sprTYaw*/  -0.10f
        },
        // 3: XBOW_OLDWORLD_MK1 (Crossbow01.mesh) — classic heavy rifle-like crossbow
        //    Note: Rear iron-sight/catch peaks at local X=-1.90; adsRPos.y=-0.288 frames it cleanly below crosshair!
        //    Studio ADS: ButtMinF=+4.19u, PeakU=-0.69u, RailR=+0.00u, IK=(0.00, 0.00)
        {
            XBOW_OLDWORLD_MK1,
            "Oldworld Bow MkI",
            /*hipRPos*/   { 0.200f, -0.265f, 0.365f},
            /*hipLPos*/   { 0.025f, -0.290f, 0.465f},
            /*hipRRot*/   {-1.540f, -0.048f, 0.055f},
            /*hipLRot*/   { 0.160f,  0.340f,-0.160f},
            /*adsRPos*/   { 0.005f, -0.288f, 0.400f},
            /*adsLPos*/   {-0.022f, -0.305f, 0.455f},
            /*adsRRot*/   {-1.5708f, 0.000f, 0.000f},
            /*adsLRot*/   { 0.180f,  0.400f,-0.140f},
            /*reloadRPos*/{ 0.090f, -0.295f, 0.345f},
            /*reloadLPos*/{ 0.035f, -0.185f, 0.450f},
            /*fpHipPush*/ 1.85f,
            /*fpAdsPush*/ 4.15f,
            /*adsFovScl*/ 0.52f,
            /*recKick*/   3.6f,
            /*recBackZ*/ -0.078f,
            /*recPitch*/  0.140f,
            /*muzFwd*/    7.35f,
            /*muzRight*/  1.25f,
            /*muzDown*/   0.22f,
            /*strRest*/  {-0.88f,  4.55f, -0.05f},
            /*strLatch*/ {-1.08f,  1.53f, -0.05f},
            /*boltSeat*/ {-1.20f,  3.10f, -0.05f},
            /*foreGrip*/ { 0.15f,  2.50f, -0.05f},
            /*muzTip*/   {-1.05f,  7.14f, -0.05f},
            /*mass*/      1.08f,
            /*walkFreq*/  6.40f,
            /*sprFreq*/  10.60f,
            /*walkBob*/   0.019f,
            /*walkSway*/  0.022f,
            /*walkRot*/   0.032f,
            /*adsDamp*/   0.20f,
            /*sprLFore*/  1.00f, // 2H low-port infantry rifle sprint across lower chest!
            /*sprPush*/   0.85f,
            /*sprRPos*/  { 0.205f, -0.355f, 0.355f},
            /*sprRRot*/  {-1.420f,  0.460f,-0.200f},
            /*sprLPos*/  {-0.060f, -0.340f, 0.440f},
            /*sprLRot*/  { 0.200f,  0.460f,-0.260f},
            /*sprRPole*/ { 0.86f,  -0.66f, -0.38f},
            /*sprLPole*/ {-0.76f,  -0.74f, -0.24f},
            /*sprTPit*/   0.14f,
            /*sprTYaw*/   0.12f
        },
        // 4: XBOW_OLDWORLD_MK2 (crossbow02.mesh) — refined compound-pulley marksman crossbow
        //    Studio ADS: ButtMinF=+4.29u, PeakU=-0.68u, RailR=+0.00u, IK=(0.00, 0.01)
        {
            XBOW_OLDWORLD_MK2,
            "Oldworld Bow MkII",
            /*hipRPos*/   { 0.200f, -0.265f, 0.370f},
            /*hipLPos*/   { 0.025f, -0.290f, 0.468f},
            /*hipRRot*/   {-1.540f, -0.048f, 0.055f},
            /*hipLRot*/   { 0.160f,  0.340f,-0.160f},
            /*adsRPos*/   { 0.005f, -0.286f, 0.400f},
            /*adsLPos*/   {-0.022f, -0.304f, 0.456f},
            /*adsRRot*/   {-1.5708f, 0.000f, 0.000f},
            /*adsLRot*/   { 0.180f,  0.400f,-0.140f},
            /*reloadRPos*/{ 0.090f, -0.295f, 0.350f},
            /*reloadLPos*/{ 0.035f, -0.185f, 0.455f},
            /*fpHipPush*/ 1.90f,
            /*fpAdsPush*/ 4.25f,
            /*adsFovScl*/ 0.48f,
            /*recKick*/   3.4f,
            /*recBackZ*/ -0.074f,
            /*recPitch*/  0.132f,
            /*muzFwd*/    7.65f,
            /*muzRight*/  1.25f,
            /*muzDown*/   0.22f,
            /*strRest*/  {-0.75f,  3.98f, -0.05f},
            /*strLatch*/ {-1.08f,  1.53f, -0.05f},
            /*boltSeat*/ {-1.20f,  3.10f, -0.05f},
            /*foreGrip*/ { 0.15f,  2.60f, -0.05f},
            /*muzTip*/   {-1.05f,  7.66f, -0.05f},
            /*mass*/      1.02f,
            /*walkFreq*/  6.60f,
            /*sprFreq*/  10.90f,
            /*walkBob*/   0.014f,
            /*walkSway*/  0.015f,
            /*walkRot*/   0.022f,
            /*adsDamp*/   0.16f,
            /*sprLFore*/  1.00f, // 2H disciplined low-ready marksman hustle!
            /*sprPush*/   0.80f,
            /*sprRPos*/  { 0.185f, -0.345f, 0.365f},
            /*sprRRot*/  {-1.710f,  0.140f, 0.080f},
            /*sprLPos*/  {-0.010f, -0.375f, 0.460f},
            /*sprLRot*/  { 0.160f,  0.380f,-0.180f},
            /*sprRPole*/ { 0.76f,  -0.76f, -0.32f},
            /*sprLPole*/ {-0.70f,  -0.80f, -0.22f},
            /*sprTPit*/   0.13f,
            /*sprTYaw*/   0.04f
        },
        // 5: XBOW_SPRING_BAT (Spring-Bat.mesh) — chunky high-torque torsion-spring heavy launcher
        //    Studio ADS: ButtMinF=+4.17u, PeakU=-1.02u, RailR=-0.00u, IK=(0.00, 0.01)
        {
            XBOW_SPRING_BAT,
            "Spring Bat",
            /*hipRPos*/   { 0.215f, -0.238f, 0.360f},
            /*hipLPos*/   { 0.032f, -0.270f, 0.462f},
            /*hipRRot*/   {-1.540f, -0.060f, 0.060f},
            /*hipLRot*/   { 0.160f,  0.340f,-0.160f},
            /*adsRPos*/   { 0.000f, -0.255f, 0.400f},
            /*adsLPos*/   {-0.022f, -0.284f, 0.452f},
            /*adsRRot*/   {-1.5708f, 0.000f, 0.000f},
            /*adsLRot*/   { 0.180f,  0.400f,-0.140f},
            /*reloadRPos*/{ 0.095f, -0.240f, 0.425f},
            /*reloadLPos*/{ 0.035f, -0.165f, 0.448f},
            /*fpHipPush*/ 1.75f,
            /*fpAdsPush*/ 4.05f,
            /*adsFovScl*/ 0.58f,
            /*recKick*/   4.2f,
            /*recBackZ*/ -0.088f,
            /*recPitch*/  0.165f,
            /*muzFwd*/    6.95f,
            /*muzRight*/  1.30f,
            /*muzDown*/   0.20f,
            /*strRest*/  {-0.92f,  2.06f,  0.00f},
            /*strLatch*/ {-0.92f, -0.45f,  0.00f},
            /*boltSeat*/ {-1.34f,  1.25f,  0.00f},
            /*foreGrip*/ { 0.48f,  1.95f,  0.00f},
            /*muzTip*/   {-0.95f,  6.46f,  0.00f},
            /*mass*/      1.32f,
            /*walkFreq*/  5.80f,
            /*sprFreq*/   9.80f,
            /*walkBob*/   0.024f,
            /*walkSway*/  0.026f,
            /*walkRot*/   0.040f,
            /*adsDamp*/   0.24f,
            /*sprLFore*/  1.00f, // Heavy 2H hip-slung demolition charge!
            /*sprPush*/   0.78f,
            /*sprRPos*/  { 0.260f, -0.375f, 0.345f},
            /*sprRRot*/  {-1.640f, -0.100f,-0.320f},
            /*sprLPos*/  { 0.080f, -0.390f, 0.435f},
            /*sprLRot*/  { 0.180f,  0.420f,-0.220f},
            /*sprRPole*/ { 0.92f,  -0.58f, -0.40f},
            /*sprLPole*/ {-0.70f,  -0.78f, -0.28f},
            /*sprTPit*/   0.16f,
            /*sprTYaw*/  -0.12f
        },
        // 6: XBOW_EAGLES_CROSS (Eagle's_Cross.mesh) — long-barreled marksman sniper crossbow
        //    Note: Rear sight bridge peaks at X=-2.39, buttstock back at Y=-4.29, barrel tip at Y=+10.95!
        //    Co-witnessed rear/front sights at adsRPos.y=-0.324, fpAdsPush=4.65 -> ButtMinF=+3.87u!
        //    Studio ADS: ButtMinF=+3.87u, PeakU=-0.52u, RailR=+0.00u, IK=(0.00, 0.00)
        {
            XBOW_EAGLES_CROSS,
            "Eagle's Cross",
            /*hipRPos*/   { 0.235f, -0.335f, 0.365f},
            /*hipLPos*/   { 0.035f, -0.338f, 0.468f},
            /*hipRRot*/   {-1.540f, -0.030f, 0.050f},
            /*hipLRot*/   { 0.160f,  0.340f,-0.160f},
            /*adsRPos*/   { 0.000f, -0.324f, 0.390f},
            /*adsLPos*/   {-0.026f, -0.332f, 0.460f},
            /*adsRRot*/   {-1.5708f, 0.000f, 0.000f},
            /*adsLRot*/   { 0.180f,  0.400f,-0.140f},
            /*reloadRPos*/{ 0.105f, -0.350f, 0.365f},
            /*reloadLPos*/{ 0.035f, -0.235f, 0.458f},
            /*fpHipPush*/ 2.45f,
            /*fpAdsPush*/ 4.65f,
            /*adsFovScl*/ 0.42f,
            /*recKick*/   4.6f,
            /*recBackZ*/ -0.096f,
            /*recPitch*/  0.178f,
            /*muzFwd*/    9.40f,
            /*muzRight*/  1.35f,
            /*muzDown*/   0.24f,
            /*strRest*/  {-1.62f,  5.14f,  0.00f},
            /*strLatch*/ {-1.62f,  0.98f,  0.00f},
            /*boltSeat*/ {-2.15f,  3.45f,  0.00f},
            /*foreGrip*/ {-0.62f,  3.20f,  0.00f},
            /*muzTip*/   {-1.60f, 10.95f,  0.00f},
            /*mass*/      1.52f,
            /*walkFreq*/  5.30f,
            /*sprFreq*/   9.20f,
            /*walkBob*/   0.022f,
            /*walkSway*/  0.024f,
            /*walkRot*/   0.034f,
            /*adsDamp*/   0.15f,
            /*sprLFore*/  1.00f, // Heavy 2H barrel-down anti-materiel sniper carry!
            /*sprPush*/   0.45f,
            /*sprRPos*/  { 0.240f, -0.390f, 0.415f},
            /*sprRRot*/  {-1.730f,  0.220f,-0.140f},
            /*sprLPos*/  {-0.010f, -0.435f, 0.510f},
            /*sprLRot*/  { 0.140f,  0.440f,-0.220f},
            /*sprRPole*/ { 0.88f,  -0.64f, -0.38f},
            /*sprLPole*/ {-0.72f,  -0.76f, -0.22f},
            /*sprTPit*/   0.16f,
            /*sprTYaw*/   0.08f
        }
    };

    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= XBOW_COUNT) {
        return kProfiles[XBOW_JUNKBOW];
    }
    return kProfiles[idx];
}

} // namespace bfp
