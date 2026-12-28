#include "viewmodel/melee_choreography.h"
#include "viewmodel/melee_profiles.h"
#include <algorithm>
#include <cmath>

namespace bfp {

namespace {

// C2-continuous Quintic smootherstep (zero velocity & zero acceleration at endpoints)
float SmootherStep(float e0, float e1, float x) {
    float t = std::clamp((x - e0) / std::max(1e-5f, e1 - e0), 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float LerpF(float a, float b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return a + (b - a) * t;
}

Vec3 LerpV(const Vec3& a, const Vec3& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return a + (b - a) * t;
}

float CatmullRomF(float p0, float p1, float p2, float p3, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float t2 = t * t;
    float t3 = t2 * t;
    return (p1 * 2.0f
          + (p2 - p0) * t
          + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2
          + (-p0 + p1 * 3.0f - p2 * 3.0f + p3) * t3) * 0.5f;
}

Vec3 CatmullRom(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float t2 = t * t;
    float t3 = t2 * t;
    return (p1 * 2.0f
          + (p2 - p0) * t
          + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2
          + (-p0 + p1 * 3.0f - p2 * 3.0f + p3) * t3) * 0.5f;
}

// Non-uniform 5-keyframe C1-continuous Catmull-Rom choreography curve:
//   Rest (0.0) -> Coil/Windup (t1) -> StrikeApex (t2) -> FollowThrough (t3) -> Rest (1.0)
Vec3 EvalArc5(
    const Vec3& k0, const Vec3& k1, const Vec3& k2, const Vec3& k3, const Vec3& k4,
    float u, float t1, float t2, float t3, float strikePunchExp = 1.75f)
{
    u = std::clamp(u, 0.0f, 1.0f);
    if (u <= t1) {
        float s = SmootherStep(0.0f, t1, u);
        return CatmullRom(k0 - (k1 - k0) * 0.35f, k0, k1, k2, s);
    } else if (u <= t2) {
        float lin = (u - t1) / std::max(1e-4f, t2 - t1);
        float s = 1.0f - std::pow(1.0f - lin, strikePunchExp);
        return CatmullRom(k0, k1, k2, k3, s);
    } else if (u <= t3) {
        float lin = (u - t2) / std::max(1e-4f, t3 - t2);
        float s = SmootherStep(0.0f, 1.0f, lin);
        return CatmullRom(k1, k2, k3, k4, s);
    } else {
        float s = SmootherStep(t3, 1.0f, u);
        return CatmullRom(k2, k3, k4, k4 + (k4 - k3) * 0.25f, s);
    }
}

Quat ComposeMeleeEuler(const Vec3& r) {
    // Matches fp_viewmodel.cpp armed melee composition in right-handed (fOrth, uOrth, rOrth) basis:
    //   uOrth = (0,1,0), fOrth = (0,0,1), rOrth = fOrth x uOrth = (-1,0,0)
    return (Quat::FromAxisAngle({ 0.0f, 1.0f, 0.0f},  r.y)
          * Quat::FromAxisAngle({ 0.0f, 0.0f, 1.0f}, -r.z)
          * Quat::FromAxisAngle({-1.0f, 0.0f, 0.0f},  r.x)).Normalized();
}

Vec3 DecomposeMeleeEuler(const Quat& qIn, const Vec3& refEuler) {
    Quat q = qIn.Normalized();
    // Exact inverse of RotY(y) * RotZ(p) * RotX(a), where p = -z and a = -x
    float m00 = 1.0f - 2.0f * (q.y * q.y + q.z * q.z);
    float m10 = 2.0f * (q.x * q.y + q.w * q.z);
    float m20 = 2.0f * (q.x * q.z - q.w * q.y);
    float m11 = 1.0f - 2.0f * (q.x * q.x + q.z * q.z);
    float m12 = 2.0f * (q.y * q.z - q.w * q.x);
    float m02 = 2.0f * (q.x * q.z + q.w * q.y);
    float m22 = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);

    float p = std::asin(std::clamp(m10, -1.0f, 1.0f));
    float cp = std::cos(p);
    float a = 0.0f, y = 0.0f;
    if (std::fabs(cp) > 1e-4f) {
        a = std::atan2(-m12, m11);
        y = std::atan2(-m20, m00);
    } else {
        a = 0.0f;
        y = std::atan2(m02, m22);
    }
    auto wrapPi = [](float v) { return std::remainder(v, 2.0f * PI); };
    Vec3 b1{wrapPi(-a), wrapPi(y), wrapPi(-p)};
    Vec3 b2{wrapPi(-a + PI), wrapPi(y + PI), wrapPi(PI + p)};
    // Also unwrap each branch near refEuler so endpoints match k0/k1/k3/k4 seamlessly!
    auto distSq = [](const Vec3& u, const Vec3& v) {
        Vec3 d = u - v;
        return d.x * d.x + d.y * d.y + d.z * d.z;
    };
    return (distSq(b1, refEuler) <= distSq(b2, refEuler)) ? b1 : b2;
}

// Shortest-path quaternion windup/recovery helper when roll crosses ~PI (|zA - zB| > 1.5f)
Vec3 EvalRotArc5(
    const Vec3& k0, const Vec3& k1, const Vec3& k2, const Vec3& k3, const Vec3& k4,
    float u, float t1, float t2, float t3, float strikePunchExp = 1.75f)
{
    u = std::clamp(u, 0.0f, 1.0f);
    if (u < t1 && std::fabs(k0.z - k1.z) > 1.5f) {
        float s = SmootherStep(0.0f, t1, u);
        return DecomposeMeleeEuler(Quat::Slerp(ComposeMeleeEuler(k0), ComposeMeleeEuler(k1), s), (s < 0.5f) ? k0 : k1);
    }
    if (u > t3 && std::fabs(k3.z - k4.z) > 1.5f) {
        float s = SmootherStep(t3, 1.0f, u);
        return DecomposeMeleeEuler(Quat::Slerp(ComposeMeleeEuler(k3), ComposeMeleeEuler(k4), s), (s < 0.5f) ? k3 : k4);
    }
    return EvalArc5(k0, k1, k2, k3, k4, u, t1, t2, t3, strikePunchExp);
}

// Non-uniform 7-keyframe C1-continuous Catmull-Rom choreography curve for authentic Kenshi 2-HIT techniques:
//   Rest (0.0) -> Coil1 (t1) -> Strike1 (t2) -> Chamber2 (t3) -> Strike2 (t4) -> FollowThrough (t5) -> Rest (1.0)
Vec3 EvalArc7(
    const Vec3& k0, const Vec3& k1, const Vec3& k2, const Vec3& k3,
    const Vec3& k4, const Vec3& k5, const Vec3& k6,
    float u, float t1, float t2, float t3, float t4, float t5, float punchExp = 1.65f)
{
    u = std::clamp(u, 0.0f, 1.0f);
    if (u <= t1) {
        return CatmullRom(k0 - (k1 - k0) * 0.3f, k0, k1, k2, SmootherStep(0.0f, t1, u));
    } else if (u <= t2) {
        float lin = (u - t1) / std::max(1e-4f, t2 - t1);
        return CatmullRom(k0, k1, k2, k3, 1.0f - std::pow(1.0f - lin, punchExp));
    } else if (u <= t3) {
        return CatmullRom(k1, k2, k3, k4, SmootherStep(t2, t3, u));
    } else if (u <= t4) {
        float lin = (u - t3) / std::max(1e-4f, t4 - t3);
        return CatmullRom(k2, k3, k4, k5, 1.0f - std::pow(1.0f - lin, punchExp));
    } else if (u <= t5) {
        return CatmullRom(k3, k4, k5, k6, SmootherStep(t4, t5, u));
    } else {
        return CatmullRom(k4, k5, k6, k6 + (k6 - k5) * 0.25f, SmootherStep(t5, 1.0f, u));
    }
}

float EvalScalar7(
    float k0, float k1, float k2, float k3, float k4, float k5, float k6,
    float u, float t1, float t2, float t3, float t4, float t5, float punchExp = 1.65f)
{
    u = std::clamp(u, 0.0f, 1.0f);
    if (u <= t1) {
        return CatmullRomF(k0 - (k1 - k0) * 0.3f, k0, k1, k2, SmootherStep(0.0f, t1, u));
    } else if (u <= t2) {
        float lin = (u - t1) / std::max(1e-4f, t2 - t1);
        return CatmullRomF(k0, k1, k2, k3, 1.0f - std::pow(1.0f - lin, punchExp));
    } else if (u <= t3) {
        return CatmullRomF(k1, k2, k3, k4, SmootherStep(t2, t3, u));
    } else if (u <= t4) {
        float lin = (u - t3) / std::max(1e-4f, t4 - t3);
        return CatmullRomF(k2, k3, k4, k5, 1.0f - std::pow(1.0f - lin, punchExp));
    } else if (u <= t5) {
        return CatmullRomF(k3, k4, k5, k6, SmootherStep(t4, t5, u));
    } else {
        return CatmullRomF(k4, k5, k6, k6 + (k6 - k5) * 0.25f, SmootherStep(t5, 1.0f, u));
    }
}

float EvalScalar5(
    float k0, float k1, float k2, float k3, float k4,
    float u, float t1, float t2, float t3, float strikePunchExp = 1.75f)
{
    u = std::clamp(u, 0.0f, 1.0f);
    if (u <= t1) {
        float s = SmootherStep(0.0f, t1, u);
        return CatmullRomF(k0 - (k1 - k0) * 0.35f, k0, k1, k2, s);
    } else if (u <= t2) {
        float lin = (u - t1) / std::max(1e-4f, t2 - t1);
        float s = 1.0f - std::pow(1.0f - lin, strikePunchExp);
        return CatmullRomF(k0, k1, k2, k3, s);
    } else if (u <= t3) {
        float lin = (u - t2) / std::max(1e-4f, t3 - t2);
        float s = SmootherStep(0.0f, 1.0f, lin);
        return CatmullRomF(k1, k2, k3, k4, s);
    } else {
        float s = SmootherStep(t3, 1.0f, u);
        return CatmullRomF(k2, k3, k4, k4 + (k4 - k3) * 0.25f, s);
    }
}

// Smooth pulse envelope in [0, 1] peaking during the active strike arc [a, b]
float StrikePulse(float u, float a, float b) {
    if (u <= a || u >= b) return 0.0f;
    float t = (u - a) / std::max(1e-4f, b - a);
    return std::sin(t * PI);
}

int SanitizeArchetype(int archetypeId) {
    if (archetypeId < 0 || archetypeId >= ChoreoArchetype::Count) {
        return ChoreoArchetype::Katana;
    }
    return archetypeId;
}

Vec3 SafeVec3(const Vec3& v, const Vec3& fallback = {}) {
    return v.IsFinite() ? v : fallback;
}

float SafeFloat(float v, float fallback = 0.0f) {
    return std::isfinite(v) ? v : fallback;
}

// Strict anatomical reach & finiteness guarantee so 2-Bone IK never folds backward or produces NaN!
void SanitizePose(MeleeChoreoEval& p) {
    p.rPos = SafeVec3(p.rPos, {0.29f, -0.32f, 0.56f});
    p.rRot = SafeVec3(p.rRot, {0.14f, -0.20f, 0.12f});
    p.lPos = SafeVec3(p.lPos, {-0.31f, -0.50f, 0.36f});
    p.lRot = SafeVec3(p.lRot, {0.14f, 0.22f, -0.12f});
    p.rPole = SafeVec3(p.rPole, {0.84f, -0.68f, -0.28f});
    p.lPole = SafeVec3(p.lPole, {-0.80f, -0.76f, -0.36f});
    p.torsoEuler = SafeVec3(p.torsoEuler, {});
    p.camKick = SafeVec3(p.camKick, {});
    p.kickLegPos = SafeVec3(p.kickLegPos, {0.06f, -0.85f, 0.30f});
    p.kickLegRot = SafeVec3(p.kickLegRot, {-0.50f, 0.0f, 0.0f});
    p.kickKneePole = SafeVec3(p.kickKneePole, {0.25f, 0.90f, 0.0f});
    if (p.kickKneePole.LengthSq() < 1e-4f) p.kickKneePole = {0.25f, 0.90f, 0.0f};
    p.kickKneePole = p.kickKneePole.Normalized();

    // Right hand strict anatomical reach envelope
    p.rPos.x = std::clamp(p.rPos.x, -0.55f, 0.62f);
    p.rPos.y = std::clamp(p.rPos.y, -0.65f, 0.32f);
    p.rPos.z = std::clamp(p.rPos.z,  0.22f, 0.90f);

    // Left hand symmetric anatomical reach envelope
    p.lPos.x = std::clamp(p.lPos.x, -0.62f, 0.55f);
    p.lPos.y = std::clamp(p.lPos.y, -0.65f, 0.32f);
    p.lPos.z = std::clamp(p.lPos.z,  0.22f, 0.90f);

    if (p.rPole.LengthSq() < 1e-4f) p.rPole = {0.84f, -0.68f, -0.28f};
    if (p.lPole.LengthSq() < 1e-4f) p.lPole = {-0.80f, -0.76f, -0.36f};
    p.rPole = p.rPole.Normalized();
    p.lPole = p.lPole.Normalized();

    p.rClavElev = std::clamp(SafeFloat(p.rClavElev), -0.30f, 0.40f);
    p.rClavPro  = std::clamp(SafeFloat(p.rClavPro),  -0.30f, 0.38f);
    p.lClavElev = std::clamp(SafeFloat(p.lClavElev), -0.30f, 0.40f);
    p.lClavPro  = std::clamp(SafeFloat(p.lClavPro),  -0.30f, 0.38f);

    p.jumpSlamTuck = std::clamp(SafeFloat(p.jumpSlamTuck), 0.0f, 1.0f);
    p.leftHandOnWeaponWeight = std::clamp(SafeFloat(p.leftHandOnWeaponWeight), 0.0f, 1.0f);
    p.leftHandSlideY = std::clamp(SafeFloat(p.leftHandSlideY), -2.80f, 2.20f);
}

// Clean fallback helper for left hand position along a two-handed grip when fp_viewmodel blends
// or previews without full 3D handle lock (also ensures smooth elbow IK poles!)
void ApplyLeftSupportArc(
    MeleeChoreoEval& out, const MeleeChoreoEval& base,
    const Vec3& l1, const Vec3& l2, const Vec3& l3,
    const Vec3& lRot1, const Vec3& lRot2, const Vec3& lRot3,
    const Vec3& lPole1, const Vec3& lPole2, const Vec3& lPole3,
    float u, float t1, float t2, float t3, float expCurve)
{
    out.lPos  = EvalArc5(base.lPos,  l1,    l2,    l3,    base.lPos,  u, t1, t2, t3, expCurve);
    out.lRot  = EvalArc5(base.lRot,  lRot1, lRot2, lRot3, base.lRot,  u, t1, t2, t3, expCurve);
    out.lPole = EvalArc5(base.lPole, lPole1,lPole2,lPole3,base.lPole, u, t1, t2, t3, std::max(1.4f, expCurve - 0.2f));
}

} // namespace

// ============================================================================
// Archetype Properties & Combo Chain Lengths
// ============================================================================

bool IsArchetypeTwoHanded(int archetypeId) {
    int a = SanitizeArchetype(archetypeId);
    return a == ChoreoArchetype::Katana   ||
           a == ChoreoArchetype::Heavy    ||
           a == ChoreoArchetype::Hacker2H ||
           a == ChoreoArchetype::Polearm;
}

int GetComboChainLength(int archetypeId, float skillLevel) {
    float sk = std::clamp(SafeFloat(skillLevel, 60.0f), 0.0f, 150.0f);
    switch (SanitizeArchetype(archetypeId)) {
        case ChoreoArchetype::Unarmed:
            if (sk < 5.0f)  return 2; // Lv 0-4:  Novice brawler 2-hit
            if (sk < 15.0f) return 3; // Lv 5-14: + Low Kick & Right Cross
            return 4;                 // Lv 15+:  Full 4-hit evolving Martial Arts chain!
        case ChoreoArchetype::Katana:
        case ChoreoArchetype::ShortBlade:
        case ChoreoArchetype::Sabre:
        case ChoreoArchetype::Polearm:
            // Full 4-hit signature combo chain works freely even at Lv 0 (Lv 15/30/50 upgrade speed & unlock 2-hit master finishers!)
            return 4;
        case ChoreoArchetype::Heavy:
        case ChoreoArchetype::Hacker2H:
        case ChoreoArchetype::Hacker1H:
        case ChoreoArchetype::Blunt:
            // Full 3-hit signature combo chain works freely even at Lv 0 (Lv 50 upgrades finisher to Master special!)
            return 3;
        default:
            return 3;
    }
}

const char* GetSkillUnlockTag(int archetypeId, float skillLevel) {
    float sk = std::clamp(SafeFloat(skillLevel, 0.0f), 0.0f, 150.0f);
    switch (SanitizeArchetype(archetypeId)) {
        case ChoreoArchetype::Unarmed:
            if (sk >= 55.0f) return "FLYING KNEE";
            if (sk >= 45.0f) return "MEGA KICK";
            if (sk >= 35.0f) return "CHUDAN DOUBLE";
            if (sk >= 30.0f) return "JUMP KICK";
            if (sk >= 25.0f) return "DOUBLE STRIKE";
            if (sk >= 15.0f) return "SHOTEI PALM";
            if (sk >=  5.0f) return "LOW KICK";
            return "NOVICE BRAWL";
        case ChoreoArchetype::Katana:
            if (sk >= 50.0f) return "DOUBLE-CUT";
            if (sk >= 30.0f) return "JODAN CLEAVE";
            if (sk >= 15.0f) return "WAIST NUKI";
            return "NOVICE";
        case ChoreoArchetype::ShortBlade:
            if (sk >= 50.0f) return "TWIN FLURRY";
            if (sk >= 30.0f) return "THROAT LUNGE";
            if (sk >= 15.0f) return "RISING FANG";
            return "NOVICE";
        case ChoreoArchetype::Sabre:
            if (sk >= 50.0f) return "DOUBLE RIPOSTE";
            if (sk >= 30.0f) return "FENCING LUNGE";
            if (sk >= 15.0f) return "RISING SWEEP";
            return "NOVICE";
        case ChoreoArchetype::Heavy:
            if (sk >= 50.0f) return "TITAN CLEAVE";
            if (sk >= 15.0f) return "GUILLOTINE";
            return "NOVICE";
        case ChoreoArchetype::Hacker2H:
        case ChoreoArchetype::Hacker1H:
            if (sk >= 50.0f) return "DOUBLE-REND";
            if (sk >= 15.0f) return "ARMOR-SPLITTER";
            return "NOVICE";
        case ChoreoArchetype::Polearm:
            if (sk >= 50.0f) return "TWIN-THRUST";
            if (sk >= 30.0f) return "OVERHEAD SMASH";
            if (sk >= 15.0f) return "REVERSE SWEEP";
            return "NOVICE";
        case ChoreoArchetype::Blunt:
            if (sk >= 50.0f) return "DOUBLE-BASH";
            if (sk >= 15.0f) return "SKULL BASH";
            return "NOVICE";
        default:
            return "";
    }
}

// ============================================================================
// Timing Table for EVERY MeleeMoveId (Archetype-Aware for Shared Specials!)
// ============================================================================

MeleeMoveTiming GetMeleeMoveTiming(MeleeMoveId move, int archetypeId) {
    const int arch = SanitizeArchetype(archetypeId);
    const bool is1HHacker = (arch == ChoreoArchetype::Hacker1H);

    switch (move) {
        // ---- KATANA (4-hit crisp samurai iaido chain: Flat Draw -> Rising -> Center Thrust -> Vertical Chop / 2-Hit!) ----
        case MeleeMoveId::KatanaKesaSlash:
            return {move, "Iai Flat Draw-Cut",  0.50f, 0.13f, 0.27f, 0.10f, 1.00f, CUT_RIGHT};
        case MeleeMoveId::KatanaGyakuRising:
            return {move, "Gyaku Rising Cut",   0.48f, 0.14f, 0.26f, 0.10f, 1.08f, CUT_UPWARD};
        case MeleeMoveId::KatanaWaistNuki:
            return {move, "Tsuki Center Thrust",0.46f, 0.12f, 0.26f, 0.11f, 1.12f, CUT_THRUST};
        case MeleeMoveId::KatanaJodanCleave:
            return {move, "Jodan Vertical Chop",0.60f, 0.20f, 0.35f, 0.14f, 1.24f, CUT_DOWNWARD};
        case MeleeMoveId::KatanaTsukiThrust:
            return {move, "Tsuki Thrust",       0.46f, 0.12f, 0.26f, 0.11f, 1.10f, CUT_THRUST, 9.0f, 9.0f, 1.0f, 15};
        case MeleeMoveId::KatanaDoubleCut:
            // Official vanilla Kenshi 2-hit Downward Combo (power 80 + 60) — unlocked at Katana Lv 50!
            return {move, "Downward Double-Cut",0.70f, 0.15f, 0.26f, 0.14f, 0.92f, CUT_DOWNWARD, 0.42f, 0.52f, 0.82f, 50};

        // ---- SHORT BLADE (4-hit BLAZING-FAST assassin chain: Viper Stab -> Flat Gut-Slice -> Vertical Chin-Flick -> Throat Lunge!) ----
        case MeleeMoveId::ShortShinobiFlick:
            return {move, "Viper Stab",         0.36f, 0.08f, 0.19f, 0.07f, 0.94f, CUT_THRUST};
        case MeleeMoveId::ShortCrossGut:
            return {move, "Flat Gut-Slice",     0.40f, 0.12f, 0.23f, 0.07f, 1.02f, CUT_LEFT};
        case MeleeMoveId::ShortRisingCut:
            return {move, "Vertical Chin-Flick",0.40f, 0.11f, 0.22f, 0.08f, 1.10f, CUT_UPWARD};
        case MeleeMoveId::ShortThroatLunge:
            return {move, "Cross Throat-Cut",   0.48f, 0.125f, 0.26f, 0.09f, 1.18f, CUT_RIGHT};
        case MeleeMoveId::ShortTwinFlurry:
            return {move, "Twin Fang Flurry",   0.56f, 0.11f, 0.21f, 0.10f, 0.86f, CUT_RIGHT, 0.31f, 0.42f, 0.92f, 50};

        // ---- SABRE (4-hit fluid fencing/cavalry chain: Fencing Lunge -> Flat Backhand Whip -> Rising Flick -> Overhead Cleave!) ----
        case MeleeMoveId::SabreMoulinet:
            return {move, "Duelist Lunge",      0.52f, 0.13f, 0.29f, 0.11f, 1.00f, CUT_THRUST};
        case MeleeMoveId::SabreBackhandRiposte:
            return {move, "Flat Backhand Whip", 0.50f, 0.15f, 0.29f, 0.10f, 1.08f, CUT_LEFT};
        case MeleeMoveId::SabreRisingSweep:
            return {move, "Rising Saber Flick", 0.52f, 0.16f, 0.29f, 0.11f, 1.12f, CUT_UPWARD};
        case MeleeMoveId::SabreFencingLunge:
            return {move, "Cavalry Cleave",     0.58f, 0.18f, 0.34f, 0.13f, 1.22f, CUT_DOWNWARD};
        case MeleeMoveId::SabreDoubleRiposte:
            return {move, "Duelist Double-Riposte", 0.72f, 0.15f, 0.27f, 0.14f, 0.90f, CUT_RIGHT, 0.41f, 0.54f, 0.95f, 50};

        // ---- HEAVY (3-hit TITANIC slow-momentum chain: Colossal Flat Cleave -> Earth-Rending Upswing -> Vertical Guillotine!) ----
        case MeleeMoveId::HeavyDiagonalDrag:
            return {move, "Colossal Flat Cleave", 0.98f, 0.34f, 0.62f, 0.24f, 1.12f, CUT_RIGHT};
        case MeleeMoveId::HeavyRisingGolfSwing:
            return {move, "Earth-Rending Upswing",0.94f, 0.33f, 0.58f, 0.22f, 1.18f, CUT_UPWARD};
        case MeleeMoveId::HeavyGuillotineSlam:
            return {move, "Vertical Guillotine",  1.12f, 0.44f, 0.72f, 0.28f, 1.36f, CUT_DOWNWARD};
        case MeleeMoveId::HeavyBatteringThrust:
            return {move, "Battering Thrust",     0.86f, 0.28f, 0.52f, 0.22f, 1.16f, CUT_THRUST, 9.0f, 9.0f, 1.0f, 30};
        case MeleeMoveId::HeavyTitanCleave:
            return {move, "Titan Wide Cleave",    1.08f, 0.38f, 0.68f, 0.28f, 1.54f, CUT_RIGHT, 9.0f, 9.0f, 1.0f, 50};

        // ---- HACKER (Brutal 3-hit: Vertical Executioner Chop -> Flat Rib-Hook -> Armor-Splitter / 2-Hit Double-Rend!) ----
        case MeleeMoveId::HackerBeheadChop:
            return {move, "Vertical Exec Chop",
                    is1HHacker ? 0.58f : 0.78f,
                    is1HHacker ? 0.18f : 0.26f,
                    is1HHacker ? 0.34f : 0.48f,
                    is1HHacker ? 0.14f : 0.20f,
                    is1HHacker ? 1.04f : 1.10f, CUT_DOWNWARD};
        case MeleeMoveId::HackerBackhandHook:
            return {move, "Flat Rib-Hook Wrench",
                    is1HHacker ? 0.56f : 0.76f,
                    is1HHacker ? 0.17f : 0.24f,
                    is1HHacker ? 0.32f : 0.46f,
                    is1HHacker ? 0.13f : 0.19f,
                    is1HHacker ? 1.10f : 1.16f, CUT_LEFT};
        case MeleeMoveId::HackerArmourSplitter:
            return {move, "Armor-Splitter Rend",
                    is1HHacker ? 0.66f : 0.90f,
                    is1HHacker ? 0.23f : 0.33f,
                    is1HHacker ? 0.40f : 0.56f,
                    is1HHacker ? 0.16f : 0.24f,
                    is1HHacker ? 1.22f : 1.30f, CUT_RIGHT};
        case MeleeMoveId::HackerSpikeJab:
            return {move, "Cleaver Spike Jab",
                    is1HHacker ? 0.52f : 0.68f,
                    is1HHacker ? 0.14f : 0.20f,
                    is1HHacker ? 0.29f : 0.40f,
                    is1HHacker ? 0.13f : 0.17f,
                    1.08f, CUT_THRUST, 9.0f, 9.0f, 1.0f, 30};
        case MeleeMoveId::HackerDoubleRend:
            return {move, "Executioner Double-Rend",
                    is1HHacker ? 0.74f : 0.90f,
                    is1HHacker ? 0.16f : 0.20f,
                    is1HHacker ? 0.29f : 0.36f,
                    is1HHacker ? 0.16f : 0.22f,
                    0.94f, CUT_RIGHT,
                    is1HHacker ? 0.42f : 0.51f,
                    is1HHacker ? 0.56f : 0.68f,
                    1.00f, 50};

        // ---- POLEARM (4-hit sliding-shaft spear & flat glaive chain + Lv50 Dragon Twin-Thrust) ----
        case MeleeMoveId::PolearmSpearThrust:
            return {move, "Sliding Spear Thrust", 0.62f, 0.17f, 0.36f, 0.14f, 1.04f, CUT_THRUST};
        case MeleeMoveId::PolearmWideGlaiveR:
            return {move, "Flat Glaive Sweep R",  0.74f, 0.22f, 0.44f, 0.16f, 1.10f, CUT_RIGHT};
        case MeleeMoveId::PolearmReverseSweepL:
            return {move, "Flat Reverse Sweep L", 0.72f, 0.21f, 0.42f, 0.16f, 1.14f, CUT_LEFT};
        case MeleeMoveId::PolearmOverheadSmash:
            return {move, "Halberd Overhead",     0.84f, 0.29f, 0.52f, 0.20f, 1.26f, CUT_DOWNWARD};
        case MeleeMoveId::PolearmDoubleThrust:
            return {move, "Dragon Twin-Thrust",   0.78f, 0.16f, 0.30f, 0.16f, 0.90f, CUT_THRUST, 0.44f, 0.58f, 1.02f, 50};

        // ---- BLUNT (3-hit percussive: Flat Bat Swing -> Riot Sternum Jab -> Vertical Skull Bash / 2-Hit!) ----
        case MeleeMoveId::BluntTempleCrack:
            return {move, "Flat Bat Swing",       0.56f, 0.15f, 0.31f, 0.13f, 1.02f, CUT_RIGHT};
        case MeleeMoveId::BluntBackhandSnap:
            return {move, "Riot Sternum Jab",     0.48f, 0.12f, 0.29f, 0.11f, 1.06f, CUT_THRUST};
        case MeleeMoveId::BluntSkullBash:
            return {move, "Vertical Skull Bash",  0.72f, 0.24f, 0.44f, 0.19f, 1.24f, CUT_DOWNWARD};
        case MeleeMoveId::BluntBatonJab:
            return {move, "Baton Jab",            0.48f, 0.12f, 0.29f, 0.11f, 1.04f, CUT_THRUST, 9.0f, 9.0f, 1.0f, 30};
        case MeleeMoveId::BluntDoubleBash:
            return {move, "Concussive Double-Bash", 0.76f, 0.16f, 0.29f, 0.16f, 0.92f, CUT_RIGHT, 0.43f, 0.57f, 0.96f, 50};

        // ---- OFFICIAL VANILLA KENSHI MARTIAL ARTS PROGRESSION (EXACT FCS LEVELS!) ----
        case MeleeMoveId::UnarmedBadPunch:
            // Lv 0-19 (ma badpunch, power 50): sloppy wide amateur swing!
            return {move, "Sloppy Punch",       0.56f, 0.16f, 0.33f, 0.14f, 0.80f, CUT_RIGHT, 9.0f, 9.0f, 1.0f, 0};
        case MeleeMoveId::UnarmedLowKick:
            // Lv 5+ (ma kicklow, power 70): crisp low right-leg shin kick!
            return {move, "Low Kick",           0.52f, 0.13f, 0.31f, 0.11f, 0.95f, CUT_LOW, 9.0f, 9.0f, 1.0f, 5};
        case MeleeMoveId::UnarmedLeftJab:
            return {move, "Left Jab",           0.42f, 0.09f, 0.25f, 0.08f, 0.96f, CUT_THRUST, 9.0f, 9.0f, 1.0f, 15};
        case MeleeMoveId::UnarmedPalmStrike:
            // Lv 15+ (ma shotei L, power 100): sharp open-palm Shotei thrust!
            return {move, "Shotei Palm Strike", 0.48f, 0.11f, 0.28f, 0.10f, 1.12f, CUT_THRUST, 9.0f, 9.0f, 1.0f, 15};
        case MeleeMoveId::UnarmedRightCross:
            return {move, "Right Cross",        0.48f, 0.12f, 0.29f, 0.10f, 1.06f, CUT_RIGHT, 9.0f, 9.0f, 1.0f, 5};
        case MeleeMoveId::UnarmedLeftHook:
            return {move, "Left Hook",          0.50f, 0.13f, 0.31f, 0.11f, 1.12f, CUT_LEFT, 9.0f, 9.0f, 1.0f, 15};
        case MeleeMoveId::UnarmedDoubleStrike:
            // Lv 25+ (ma Double strike, power 60+100 = 2-hit!): blazing palm + knifehand twin combo!
            return {move, "Double Strike",      0.66f, 0.12f, 0.24f, 0.12f, 0.74f, CUT_LEFT, 0.36f, 0.49f, 1.05f, 25};
        case MeleeMoveId::UnarmedJumpKick:
            // Lv 30+ / Airborne (ma jumpkick, power 120): soaring Kenshi Flying Jump Kick!
            return {move, "Flying Jump Kick",   0.68f, 0.14f, 0.44f, 0.16f, 1.35f, CUT_THRUST, 9.0f, 9.0f, 1.0f, 30};
        case MeleeMoveId::UnarmedDoublePunch:
            // Lv 35+ (ma Double punch mid / chudan, power 80+100 = 2-hit!): twin midsection karate punches!
            return {move, "Chudan Double Punch",0.64f, 0.11f, 0.23f, 0.11f, 0.88f, CUT_THRUST, 0.35f, 0.47f, 1.12f, 35};
        case MeleeMoveId::UnarmedUppercut:
            return {move, "Rising Uppercut",    0.56f, 0.15f, 0.35f, 0.13f, 1.22f, CUT_UPWARD, 9.0f, 9.0f, 1.0f, 20};
        case MeleeMoveId::UnarmedMegaKick:
            // Lv 45+ (ma mega kick, power 180!): devastating spinning roundhouse Mega Kick!
            return {move, "MEGA KICK",          0.74f, 0.18f, 0.46f, 0.18f, 1.75f, CUT_RIGHT, 9.0f, 9.0f, 1.0f, 45};
        case MeleeMoveId::UnarmedFlyingKnee:
            // Lv 55+ (ma jump knee, power 100+150 = 2-hit!): legendary soaring Tiger Knee + elbow smash!
            return {move, "FLYING KNEE",        0.78f, 0.15f, 0.32f, 0.18f, 1.10f, CUT_UPWARD, 0.44f, 0.60f, 1.50f, 55};

        // ---- UNIVERSAL SPECIALS (scaled by weapon mass!) ----
        case MeleeMoveId::JumpPlungeSlam: {
            float wt = 1.0f;
            if      (arch == ChoreoArchetype::Heavy)    wt = 1.28f;
            else if (arch == ChoreoArchetype::Polearm ||
                     arch == ChoreoArchetype::Hacker2H) wt = 1.16f;
            else if (arch == ChoreoArchetype::ShortBlade) wt = 0.86f;
            else if (arch == ChoreoArchetype::Blunt)    wt = 1.06f;
            return {move, "Plunging Slam", 0.76f * wt, 0.17f * wt, 0.52f * wt, 0.20f * wt, 1.35f, CUT_DOWNWARD};
        }
        case MeleeMoveId::GuardParryDeflect: {
            float wt = (arch == ChoreoArchetype::Heavy) ? 1.18f
                     : (arch == ChoreoArchetype::ShortBlade ? 0.85f : 1.0f);
            return {move, "Parry Deflect", 0.36f * wt, 0.04f, 0.18f * wt, 0.08f, 0.0f, CUT_DEFAULT};
        }
        case MeleeMoveId::WeaponDrawFlourish: {
            float wt = (arch == ChoreoArchetype::Heavy || arch == ChoreoArchetype::Polearm) ? 1.24f
                     : (arch == ChoreoArchetype::ShortBlade ? 0.80f : 1.0f);
            return {move, "Draw Weapon", 0.46f * wt, 0.40f * wt, 0.45f * wt, 0.05f, 0.0f, CUT_DEFAULT};
        }
        case MeleeMoveId::WeaponSheatheTuck: {
            float wt = (arch == ChoreoArchetype::Heavy || arch == ChoreoArchetype::Polearm) ? 1.18f : 1.0f;
            return {move, "Sheathe Weapon", 0.36f * wt, 0.30f * wt, 0.34f * wt, 0.05f, 0.0f, CUT_DEFAULT};
        }
        case MeleeMoveId::EvasiveDodge:
            return {move, "Evasive Dodge", 0.42f, 0.06f, 0.30f, 0.08f, 0.0f, CUT_DEFAULT};

        case MeleeMoveId::None:
        default:
            return {MeleeMoveId::None, "Idle", 0.50f, 0.15f, 0.32f, 0.10f, 1.0f, CUT_DEFAULT};
    }
}

// ============================================================================
// Combo Selector & Directional Attack Router
// ============================================================================

MeleeMoveTiming SelectMeleeComboMove(
    int archetypeId,
    CutDirection requestedDir,
    int comboStep,
    bool airborne,
    bool directionalOverride,
    float skillLevel)
{
    const int arch = SanitizeArchetype(archetypeId);
    const float sk = std::clamp(SafeFloat(skillLevel, 60.0f), 0.0f, 150.0f);

    // 1. Airborne attacks trigger signature aerial finishers (Master MA Lv55+ unlocks airborne Flying Knee!)
    if (airborne) {
        if (arch == ChoreoArchetype::Unarmed) {
            if (sk >= 55.0f) return GetMeleeMoveTiming(MeleeMoveId::UnarmedFlyingKnee, arch);
            return GetMeleeMoveTiming(MeleeMoveId::UnarmedJumpKick, arch);
        }
        return GetMeleeMoveTiming(MeleeMoveId::JumpPlungeSlam, arch);
    }

    // 2. Explicit thrust ONLY when intentionally steered (directionalOverride == true),
    //    so normal LMB taps NEVER break combo chaining when swinging at air or looking around!
    if (directionalOverride && requestedDir == CUT_THRUST) {
        switch (arch) {
            case ChoreoArchetype::Katana:     return GetMeleeMoveTiming(MeleeMoveId::KatanaTsukiThrust, arch);
            case ChoreoArchetype::ShortBlade: return GetMeleeMoveTiming(MeleeMoveId::ShortThroatLunge, arch);
            case ChoreoArchetype::Sabre:      return GetMeleeMoveTiming(MeleeMoveId::SabreFencingLunge, arch);
            case ChoreoArchetype::Heavy:      return GetMeleeMoveTiming(MeleeMoveId::HeavyBatteringThrust, arch);
            case ChoreoArchetype::Hacker2H:
            case ChoreoArchetype::Hacker1H:   return GetMeleeMoveTiming(MeleeMoveId::HackerSpikeJab, arch);
            case ChoreoArchetype::Polearm:
                return GetMeleeMoveTiming((sk >= 50.0f) ? MeleeMoveId::PolearmDoubleThrust : MeleeMoveId::PolearmSpearThrust, arch);
            case ChoreoArchetype::Blunt:      return GetMeleeMoveTiming(MeleeMoveId::BluntBatonJab, arch);
            case ChoreoArchetype::Unarmed:
            default:
                if (sk >= 35.0f) return GetMeleeMoveTiming(MeleeMoveId::UnarmedDoublePunch, arch);
                if (sk >= 15.0f) return GetMeleeMoveTiming(MeleeMoveId::UnarmedPalmStrike, arch);
                return GetMeleeMoveTiming((sk >= 5.0f) ? MeleeMoveId::UnarmedRightCross : MeleeMoveId::UnarmedBadPunch, arch);
        }
    }

    // 3. Intentional directional mouse steering -> archetype-specific directional strike!
    if (directionalOverride && requestedDir != CUT_DEFAULT) {
        switch (arch) {
            case ChoreoArchetype::Katana:
                if (requestedDir == CUT_LEFT)     return GetMeleeMoveTiming((sk >= 15.0f) ? MeleeMoveId::KatanaWaistNuki : MeleeMoveId::KatanaGyakuRising, arch);
                if (requestedDir == CUT_UPWARD ||
                    requestedDir == CUT_LOW)      return GetMeleeMoveTiming(MeleeMoveId::KatanaGyakuRising, arch);
                if (requestedDir == CUT_DOWNWARD) return GetMeleeMoveTiming((sk >= 50.0f) ? MeleeMoveId::KatanaDoubleCut : ((sk >= 30.0f) ? MeleeMoveId::KatanaJodanCleave : MeleeMoveId::KatanaKesaSlash), arch);
                return GetMeleeMoveTiming(MeleeMoveId::KatanaKesaSlash, arch);

            case ChoreoArchetype::ShortBlade:
                if (requestedDir == CUT_LEFT)     return GetMeleeMoveTiming(MeleeMoveId::ShortCrossGut, arch);
                if (requestedDir == CUT_UPWARD ||
                    requestedDir == CUT_LOW)      return GetMeleeMoveTiming((sk >= 15.0f) ? MeleeMoveId::ShortRisingCut : MeleeMoveId::ShortCrossGut, arch);
                if (requestedDir == CUT_DOWNWARD) return GetMeleeMoveTiming((sk >= 50.0f) ? MeleeMoveId::ShortTwinFlurry : ((sk >= 30.0f) ? MeleeMoveId::ShortThroatLunge : MeleeMoveId::ShortShinobiFlick), arch);
                return GetMeleeMoveTiming(MeleeMoveId::ShortShinobiFlick, arch);

            case ChoreoArchetype::Sabre:
                if (requestedDir == CUT_LEFT)     return GetMeleeMoveTiming(MeleeMoveId::SabreBackhandRiposte, arch);
                if (requestedDir == CUT_UPWARD ||
                    requestedDir == CUT_LOW)      return GetMeleeMoveTiming((sk >= 15.0f) ? MeleeMoveId::SabreRisingSweep : MeleeMoveId::SabreBackhandRiposte, arch);
                if (requestedDir == CUT_DOWNWARD) return GetMeleeMoveTiming((sk >= 50.0f) ? MeleeMoveId::SabreDoubleRiposte : MeleeMoveId::SabreMoulinet, arch);
                return GetMeleeMoveTiming(MeleeMoveId::SabreMoulinet, arch);

            case ChoreoArchetype::Heavy:
                if (requestedDir == CUT_LEFT ||
                    requestedDir == CUT_UPWARD ||
                    requestedDir == CUT_LOW)      return GetMeleeMoveTiming(MeleeMoveId::HeavyRisingGolfSwing, arch);
                if (requestedDir == CUT_DOWNWARD) return GetMeleeMoveTiming((sk >= 15.0f) ? MeleeMoveId::HeavyGuillotineSlam : MeleeMoveId::HeavyDiagonalDrag, arch);
                return GetMeleeMoveTiming((sk >= 50.0f) ? MeleeMoveId::HeavyTitanCleave : MeleeMoveId::HeavyDiagonalDrag, arch);

            case ChoreoArchetype::Hacker2H:
            case ChoreoArchetype::Hacker1H:
                if (requestedDir == CUT_LEFT ||
                    requestedDir == CUT_UPWARD ||
                    requestedDir == CUT_LOW)      return GetMeleeMoveTiming(MeleeMoveId::HackerBackhandHook, arch);
                if (requestedDir == CUT_DOWNWARD) return GetMeleeMoveTiming((sk >= 50.0f) ? MeleeMoveId::HackerDoubleRend : ((sk >= 15.0f) ? MeleeMoveId::HackerArmourSplitter : MeleeMoveId::HackerBeheadChop), arch);
                return GetMeleeMoveTiming(MeleeMoveId::HackerBeheadChop, arch);

            case ChoreoArchetype::Polearm:
                if (requestedDir == CUT_LEFT)     return GetMeleeMoveTiming((sk >= 15.0f) ? MeleeMoveId::PolearmReverseSweepL : MeleeMoveId::PolearmWideGlaiveR, arch);
                if (requestedDir == CUT_DOWNWARD) return GetMeleeMoveTiming((sk >= 30.0f) ? MeleeMoveId::PolearmOverheadSmash : MeleeMoveId::PolearmWideGlaiveR, arch);
                if (requestedDir == CUT_RIGHT)    return GetMeleeMoveTiming(MeleeMoveId::PolearmWideGlaiveR, arch);
                return GetMeleeMoveTiming((sk >= 50.0f) ? MeleeMoveId::PolearmDoubleThrust : MeleeMoveId::PolearmSpearThrust, arch);

            case ChoreoArchetype::Blunt:
                if (requestedDir == CUT_LEFT ||
                    requestedDir == CUT_UPWARD ||
                    requestedDir == CUT_LOW)      return GetMeleeMoveTiming(MeleeMoveId::BluntBackhandSnap, arch);
                if (requestedDir == CUT_DOWNWARD) return GetMeleeMoveTiming((sk >= 50.0f) ? MeleeMoveId::BluntDoubleBash : ((sk >= 15.0f) ? MeleeMoveId::BluntSkullBash : MeleeMoveId::BluntTempleCrack), arch);
                return GetMeleeMoveTiming(MeleeMoveId::BluntTempleCrack, arch);

            case ChoreoArchetype::Unarmed:
            default:
                if (sk < 5.0f) return GetMeleeMoveTiming(MeleeMoveId::UnarmedBadPunch, arch);
                if (requestedDir == CUT_LOW)      return GetMeleeMoveTiming(MeleeMoveId::UnarmedLowKick, arch);
                if (requestedDir == CUT_LEFT)     return GetMeleeMoveTiming((sk >= 25.0f) ? MeleeMoveId::UnarmedDoubleStrike : ((sk >= 15.0f) ? MeleeMoveId::UnarmedPalmStrike : MeleeMoveId::UnarmedLowKick), arch);
                if (requestedDir == CUT_UPWARD)   return GetMeleeMoveTiming((sk >= 55.0f) ? MeleeMoveId::UnarmedFlyingKnee : ((sk >= 20.0f) ? MeleeMoveId::UnarmedUppercut : MeleeMoveId::UnarmedRightCross), arch);
                if (requestedDir == CUT_DOWNWARD) return GetMeleeMoveTiming((sk >= 45.0f) ? MeleeMoveId::UnarmedMegaKick : ((sk >= 35.0f) ? MeleeMoveId::UnarmedDoublePunch : MeleeMoveId::UnarmedRightCross), arch);
                return GetMeleeMoveTiming((sk >= 15.0f) ? MeleeMoveId::UnarmedPalmStrike : MeleeMoveId::UnarmedRightCross, arch);
        }
    }

    // 4. Skill-Gated Signature Combo Chain Progression!
    //    Each skill milestone seamlessly expands your combo chain AND upgrades finishers!
    int chainLen = GetComboChainLength(arch, sk);
    int step = ((comboStep % chainLen) + chainLen) % chainLen;

    switch (arch) {
        case ChoreoArchetype::Katana: {
            MeleeMoveId chain[4] = {
                MeleeMoveId::KatanaKesaSlash,
                MeleeMoveId::KatanaGyakuRising,
                MeleeMoveId::KatanaWaistNuki,
                (sk >= 50.0f) ? MeleeMoveId::KatanaDoubleCut : MeleeMoveId::KatanaJodanCleave
            };
            return GetMeleeMoveTiming(chain[step], arch);
        }
        case ChoreoArchetype::ShortBlade: {
            MeleeMoveId chain[4] = {
                MeleeMoveId::ShortShinobiFlick,
                MeleeMoveId::ShortCrossGut,
                MeleeMoveId::ShortRisingCut,
                (sk >= 50.0f) ? MeleeMoveId::ShortTwinFlurry : MeleeMoveId::ShortThroatLunge
            };
            return GetMeleeMoveTiming(chain[step], arch);
        }
        case ChoreoArchetype::Sabre: {
            MeleeMoveId chain[4] = {
                MeleeMoveId::SabreMoulinet,
                MeleeMoveId::SabreBackhandRiposte,
                MeleeMoveId::SabreRisingSweep,
                (sk >= 50.0f) ? MeleeMoveId::SabreDoubleRiposte : MeleeMoveId::SabreFencingLunge
            };
            return GetMeleeMoveTiming(chain[step], arch);
        }
        case ChoreoArchetype::Heavy: {
            // ALWAYS 3 completely orthogonal colossal planes (NEVER R->L, L->R, R->L!):
            //   Step 1: Dead-Flat 180-deg Dragonslayer Cleave (Lv 50+: Titan Flat Cleave!)
            //   Step 2: Bottom-to-Top Earth-Rending Skyward Uppercut!
            //   Step 3: Sky-to-Earth Pure Vertical Guillotine Slam!
            MeleeMoveId chain[3] = {
                (sk >= 50.0f) ? MeleeMoveId::HeavyTitanCleave : MeleeMoveId::HeavyDiagonalDrag,
                MeleeMoveId::HeavyRisingGolfSwing,
                MeleeMoveId::HeavyGuillotineSlam
            };
            return GetMeleeMoveTiming(chain[step], arch);
        }
        case ChoreoArchetype::Hacker2H:
        case ChoreoArchetype::Hacker1H: {
            MeleeMoveId chain[3] = {
                MeleeMoveId::HackerBeheadChop,
                MeleeMoveId::HackerBackhandHook,
                (sk >= 50.0f) ? MeleeMoveId::HackerDoubleRend : MeleeMoveId::HackerArmourSplitter
            };
            return GetMeleeMoveTiming(chain[step], arch);
        }
        case ChoreoArchetype::Polearm: {
            MeleeMoveId chain[4] = {
                (sk >= 50.0f) ? MeleeMoveId::PolearmDoubleThrust : MeleeMoveId::PolearmSpearThrust,
                MeleeMoveId::PolearmWideGlaiveR,
                MeleeMoveId::PolearmReverseSweepL,
                MeleeMoveId::PolearmOverheadSmash
            };
            return GetMeleeMoveTiming(chain[step], arch);
        }
        case ChoreoArchetype::Blunt: {
            MeleeMoveId chain[3] = {
                MeleeMoveId::BluntTempleCrack,
                MeleeMoveId::BluntBackhandSnap,
                (sk >= 50.0f) ? MeleeMoveId::BluntDoubleBash : MeleeMoveId::BluntSkullBash
            };
            return GetMeleeMoveTiming(chain[step], arch);
        }
        case ChoreoArchetype::Unarmed:
        default: {
            // Exact official Kenshi Martial Arts skill progression tiers!
            if (sk < 5.0f) {
                // Lv 0-4: Sloppy amateur brawler (ma badpunch only)
                return GetMeleeMoveTiming(MeleeMoveId::UnarmedBadPunch, arch);
            } else if (sk < 15.0f) {
                // Lv 5-14: Bad Punch + Low Kick (ma kicklow) + Right Cross
                static constexpr MeleeMoveId kTier[3] = {
                    MeleeMoveId::UnarmedBadPunch,
                    MeleeMoveId::UnarmedLowKick,
                    MeleeMoveId::UnarmedRightCross
                };
                return GetMeleeMoveTiming(kTier[step % 3], arch);
            } else if (sk < 25.0f) {
                // Lv 15-24: Shotei Palm Strike (Lv15) + Low Kick + Left Hook + Uppercut (Bad Punch retires at Lv20!)
                MeleeMoveId kTier[4] = {
                    (sk < 20.0f) ? MeleeMoveId::UnarmedBadPunch : MeleeMoveId::UnarmedLeftJab,
                    MeleeMoveId::UnarmedPalmStrike,
                    MeleeMoveId::UnarmedLowKick,
                    (sk >= 20.0f) ? MeleeMoveId::UnarmedUppercut : MeleeMoveId::UnarmedRightCross
                };
                return GetMeleeMoveTiming(kTier[step], arch);
            } else if (sk < 35.0f) {
                // Lv 25-34: Shotei Palm -> Double Strike (Lv25 2-hit!) -> Low Kick -> Jump Kick (Lv30+) / Uppercut
                MeleeMoveId kTier[4] = {
                    MeleeMoveId::UnarmedPalmStrike,
                    MeleeMoveId::UnarmedDoubleStrike,
                    MeleeMoveId::UnarmedLowKick,
                    (sk >= 30.0f) ? MeleeMoveId::UnarmedJumpKick : MeleeMoveId::UnarmedUppercut
                };
                return GetMeleeMoveTiming(kTier[step], arch);
            } else if (sk < 45.0f) {
                // Lv 35-44: Palm Strike -> Double Strike (2-hit!) -> Chudan Double Punch (Lv35 2-hit!) -> Flying Jump Kick
                static constexpr MeleeMoveId kTier[4] = {
                    MeleeMoveId::UnarmedPalmStrike,
                    MeleeMoveId::UnarmedDoubleStrike,
                    MeleeMoveId::UnarmedDoublePunch,
                    MeleeMoveId::UnarmedJumpKick
                };
                return GetMeleeMoveTiming(kTier[step], arch);
            } else if (sk < 55.0f) {
                // Lv 45-54: Double Strike (2-hit!) -> Chudan Double Punch (2-hit!) -> Uppercut -> MEGA KICK (Lv45!)
                static constexpr MeleeMoveId kTier[4] = {
                    MeleeMoveId::UnarmedDoubleStrike,
                    MeleeMoveId::UnarmedDoublePunch,
                    MeleeMoveId::UnarmedUppercut,
                    MeleeMoveId::UnarmedMegaKick
                };
                return GetMeleeMoveTiming(kTier[step], arch);
            } else {
                // Lv 55+ (Grandmaster!): Double Strike -> Chudan Double Punch -> MEGA KICK -> FLYING KNEE (Lv55 2-hit!)
                static constexpr MeleeMoveId kTier[4] = {
                    MeleeMoveId::UnarmedDoubleStrike,
                    MeleeMoveId::UnarmedDoublePunch,
                    MeleeMoveId::UnarmedMegaKick,
                    MeleeMoveId::UnarmedFlyingKnee
                };
                return GetMeleeMoveTiming(kTier[step], arch);
            }
        }
    }
}

// ============================================================================
// Weapon-Specific Drawn-Weapon Walk -> Jog -> Sprint Choreography
// ============================================================================

void EvalDrawnSprintPose(
    int archetypeId,
    float walkPhase,
    float moveBlend,
    float sprintBlend,
    float strafeInput,
    MeleeChoreoEval& inOutPose,
    float locoSpeed)
{
    const int arch = SanitizeArchetype(archetypeId);
    const MeleeWeaponProfile& mp = GetMeleeProfile(static_cast<MeleeArchetype>(arch));
    walkPhase   = SafeFloat(walkPhase);
    moveBlend   = std::clamp(SafeFloat(moveBlend), 0.0f, 1.0f);
    sprintBlend = std::clamp(SafeFloat(sprintBlend), 0.0f, 1.0f);
    strafeInput = std::clamp(SafeFloat(strafeInput), -1.0f, 1.0f);
    locoSpeed   = std::clamp(SafeFloat(locoSpeed, 0.82f), 0.15f, 1.25f);

    const bool twoHanded = mp.isTwoHanded;
    inOutPose.useSprintGrip = (sprintBlend > 0.25f);
    inOutPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
    inOutPose.leftHandSlideY = 0.0f;

    if (moveBlend <= 0.005f && sprintBlend <= 0.005f) {
        SanitizePose(inOutPose);
        return;
    }

    // Smooth 4-tier locomotion weights: Walk (0.35) -> Jog (0.60) -> Run (0.82) -> Sprint (1.0)
    const float walkW     = SmootherStep(0.0f, 1.0f, moveBlend);
    const float sprintW   = SmootherStep(0.0f, 1.0f, sprintBlend);
    const float paceScale = std::clamp(0.46f + 0.66f * locoSpeed, 0.55f, 1.15f);
    const float walkPoseW = walkW * std::clamp(0.68f + 0.38f * locoSpeed, 0.0f, 1.0f);

    const float s1    = std::sin(walkPhase);
    const float c1    = std::cos(walkPhase);
    const float s2    = std::sin(walkPhase * 2.0f);
    const float c2    = std::cos(walkPhase * 2.0f);
    const float s1Lag = std::sin(walkPhase - mp.walkPhaseLag);
    const float c2Lag = std::cos(walkPhase * 2.0f - mp.walkPhaseLag * 1.4f);
    const float s2Lag = std::sin(walkPhase * 2.0f - mp.walkPhaseLag * 1.2f);
    const float bob2    = -0.5f * c2 - 0.5f;    // [-1, 0], dips cleanly on foot plant
    const float bob2Lag = -0.5f * c2Lag - 0.5f; // [-1, 0], weight-delayed secondary settle

    // ---- STAGE 1: BESPOKE WALK / JOG / RUN CHOREOGRAPHY (ALL 9 ARCHETYPES!) ----
    Vec3 wRPos = mp.walkRPos;
    Vec3 wRRot = mp.walkRRot;
    Vec3 wLPos = mp.walkLPos;
    Vec3 wLRot = mp.walkLRot;
    Vec3 wRPole = mp.idleRPole;
    Vec3 wLPole = mp.idleLPole;
    Vec3 wTorso{mp.walkTorsoPitch * paceScale, mp.walkTorsoYaw, -strafeInput * 0.045f};
    float wRClavE = 0.0f, wRClavP = 0.0f, wLClavE = 0.0f, wLClavP = 0.0f;

    switch (arch) {
        case ChoreoArchetype::Katana: {
            // Composed gliding Chudan samurai march: disciplined suriashi glide, minimal bounce!
            float sway = s1 * mp.walkSwayAmp * paceScale;
            float bob  = bob2 * mp.walkBobAmp * paceScale;
            wRPos  += Vec3{sway, bob, s2 * 0.006f * paceScale};
            wRRot  += Vec3{c2Lag * 0.016f * paceScale, s1Lag * 0.022f * paceScale, -s1 * 0.022f * paceScale};
            wLPos  += Vec3{sway * 0.85f, bob * 0.90f, s2 * 0.005f * paceScale};
            wTorso += Vec3{c2 * 0.006f * paceScale, s1 * 0.024f * paceScale, -s1 * 0.010f * paceScale};
            break;
        }
        case ChoreoArchetype::ShortBlade: {
            // Crouched prowling shinobi stalk: low center of gravity, silent snappy counter-stride!
            float pump = s1 * 0.042f * paceScale;
            float bob  = bob2 * mp.walkBobAmp * paceScale;
            wRPos  += Vec3{s1 * mp.walkSwayAmp * paceScale, bob, -pump * 0.30f};
            wRRot  += Vec3{c2 * 0.024f * paceScale, s1 * 0.032f * paceScale, -s1 * 0.036f * paceScale};
            wLPos  += Vec3{-s1 * 0.012f * paceScale, bob + std::max(0.0f, pump) * 0.32f, pump};
            wLRot  += Vec3{pump * 1.40f, 0.0f, -s1 * 0.04f * paceScale};
            wTorso += Vec3{c2 * 0.010f * paceScale, s1 * 0.042f * paceScale, -s1 * 0.020f * paceScale};
            wLClavP = pump * 0.65f;
            break;
        }
        case ChoreoArchetype::Sabre: {
            // Upright swashbuckling duelist stride: buoyant figure-8 sway & graceful off-hand counterbalance!
            float pump = s1 * 0.048f * paceScale;
            float bob  = bob2 * mp.walkBobAmp * paceScale;
            wRPos  += Vec3{s1 * mp.walkSwayAmp * paceScale, bob, s2 * 0.010f * paceScale - pump * 0.22f};
            wRRot  += Vec3{c2Lag * 0.028f * paceScale, s1Lag * 0.038f * paceScale, -s1Lag * 0.046f * paceScale};
            wLPos  += Vec3{-s1 * 0.018f * paceScale, bob * 0.85f + std::max(0.0f, pump) * 0.38f, pump};
            wLRot  += Vec3{pump * 1.35f, s1 * 0.05f * paceScale, -s1 * 0.05f * paceScale};
            wTorso += Vec3{c2 * 0.008f * paceScale, s1 * 0.040f * paceScale, -s1 * 0.018f * paceScale};
            wLClavP = pump * 0.60f;
            break;
        }
        case ChoreoArchetype::Heavy: {
            // Iconic Vom Tag over-right-shoulder lumbering march: heavy delayed lag=0.52 footfall rock!
            float sway = s1Lag * mp.walkSwayAmp * paceScale;
            float thud = bob2Lag * mp.walkBobAmp * paceScale;
            float shoulderRock = c2Lag * 0.068f * paceScale; // unmistakable heavy greatsword shoulder rock!
            wRPos  += Vec3{sway, thud + std::max(0.0f, -s2Lag) * 0.006f * paceScale, s2Lag * 0.010f * paceScale};
            wRRot  += Vec3{shoulderRock, s1Lag * 0.042f * paceScale, -s1Lag * 0.055f * paceScale};
            wLPos  += Vec3{sway * 0.85f, thud * 0.92f, s2Lag * 0.008f * paceScale};
            wTorso += Vec3{c2Lag * 0.018f * paceScale, s1 * 0.055f * paceScale, -s1 * 0.038f * paceScale};
            wRClavE = 0.06f * paceScale + c2Lag * 0.035f * paceScale;
            wLClavE = 0.03f * paceScale;
            break;
        }
        case ChoreoArchetype::Hacker2H: {
            // Intimidating upright paladin march: heavy authoritative stride & delayed cleaver-head nod!
            float sway = s1Lag * mp.walkSwayAmp * paceScale;
            float bob  = bob2Lag * mp.walkBobAmp * paceScale;
            wRPos  += Vec3{sway, bob, s2Lag * 0.009f * paceScale};
            wRRot  += Vec3{c2Lag * 0.048f * paceScale, s1Lag * 0.036f * paceScale, -s1Lag * 0.042f * paceScale};
            wLPos  += Vec3{sway * 0.88f, bob * 0.92f, s2Lag * 0.008f * paceScale};
            wTorso += Vec3{c2Lag * 0.014f * paceScale, s1 * 0.044f * paceScale, -s1 * 0.028f * paceScale};
            wRClavE = 0.04f * paceScale;
            break;
        }
        case ChoreoArchetype::Hacker1H: {
            // Choppy hatchet-brawler swagger: punchy asymmetric wrist nod + loose brawler off-hand!
            float pump = s1 * 0.046f * paceScale;
            float bob  = bob2 * mp.walkBobAmp * paceScale;
            float chopBounce = (-0.5f * c2Lag - 0.5f) * 0.056f * paceScale;
            wRPos  += Vec3{s1 * mp.walkSwayAmp * paceScale, bob, -pump * 0.32f};
            wRRot  += Vec3{chopBounce, s1Lag * 0.042f * paceScale, -s1Lag * 0.052f * paceScale};
            wLPos  += Vec3{-s1 * 0.015f * paceScale, bob + std::max(0.0f, pump) * 0.35f, pump};
            wLRot  += Vec3{pump * 1.45f, 0.0f, -s1 * 0.04f * paceScale};
            wTorso += Vec3{c2 * 0.012f * paceScale, s1 * 0.046f * paceScale, -s1 * 0.026f * paceScale};
            wLClavP = pump * 0.65f;
            break;
        }
        case ChoreoArchetype::Polearm: {
            // Sentinel spearman/monk march: measured disciplined vertical spear cadence, crosshair clear!
            float sway = s1Lag * mp.walkSwayAmp * paceScale;
            float bob  = bob2Lag * mp.walkBobAmp * paceScale;
            wRPos  += Vec3{sway, bob, s2Lag * 0.010f * paceScale};
            wRRot  += Vec3{c2Lag * 0.032f * paceScale, s1Lag * 0.024f * paceScale, -s1Lag * 0.026f * paceScale};
            wLPos  += Vec3{sway * 0.72f, bob * 0.85f, s2Lag * 0.008f * paceScale};
            wTorso += Vec3{c2 * 0.010f * paceScale, s1 * 0.032f * paceScale, -s1 * 0.018f * paceScale};
            break;
        }
        case ChoreoArchetype::Blunt: {
            // Cocky street-enforcer shoulder-propped club swagger: rhythmic club bounce on every stride!
            float pump = s1 * 0.046f * paceScale;
            float bob  = bob2 * mp.walkBobAmp * paceScale;
            float clubBounce = std::sin(walkPhase * 2.0f - mp.walkPhaseLag) * 0.072f * paceScale;
            wRPos  += Vec3{s1Lag * mp.walkSwayAmp * paceScale, bob + std::max(0.0f, s2Lag) * 0.010f * paceScale, -pump * 0.25f};
            wRRot  += Vec3{clubBounce, s1Lag * 0.038f * paceScale, -0.048f * s1Lag * paceScale + c2Lag * 0.028f * paceScale};
            wLPos  += Vec3{-s1 * 0.016f * paceScale, bob + std::max(0.0f, pump) * 0.36f, pump};
            wLRot  += Vec3{pump * 1.40f, 0.0f, -s1 * 0.04f * paceScale};
            wTorso += Vec3{c2 * 0.012f * paceScale, s1 * 0.050f * paceScale, -s1 * 0.032f * paceScale};
            wRClavE = 0.04f * paceScale;
            wLClavP = pump * 0.65f;
            break;
        }
        case ChoreoArchetype::Unarmed:
        default: {
            // Relaxed low alternating stride walk: natural counter-swinging arms & soft torso twist!
            float pump = s1 * 0.040f * paceScale;
            float bob  = bob2 * mp.walkBobAmp * paceScale;
            wRPos  += Vec3{c1 * 0.008f * paceScale, bob + std::max(0.0f, -pump) * 0.25f, -pump};
            wRRot  += Vec3{-pump * 1.80f, 0.0f, -s1 * 0.03f * paceScale};
            wLPos  += Vec3{-c1 * 0.008f * paceScale, bob + std::max(0.0f,  pump) * 0.25f,  pump};
            wLRot  += Vec3{ pump * 1.80f, 0.0f,  s1 * 0.03f * paceScale};
            wTorso += Vec3{c2 * 0.008f * paceScale, s1 * 0.045f * paceScale, -s1 * 0.016f * paceScale};
            wRClavP = -pump * 0.55f;
            wLClavP =  pump * 0.55f;
            break;
        }
    }

    // Subtle run-tier forward lean hint when running briskly (locoSpeed 0.60 -> 0.82) before full sprint!
    const float runHint = SmootherStep(0.55f, 0.90f, locoSpeed) * 0.16f * (1.0f - sprintW);
    if (runHint > 0.005f) {
        wRPos  = LerpV(wRPos,  mp.sprintRPos,  runHint);
        wRRot  = LerpV(wRRot,  mp.sprintRRot,  runHint);
        wLPos  = LerpV(wLPos,  mp.sprintLPos,  runHint);
        wLRot  = LerpV(wLRot,  mp.sprintLRot,  runHint);
        wRPole = LerpV(wRPole, mp.sprintRPole, runHint);
        wLPole = LerpV(wLPole, mp.sprintLPole, runHint);
        wTorso.x = LerpF(wTorso.x, mp.sprintTorsoPitch, runHint);
    }

    inOutPose.rPos       = LerpV(inOutPose.rPos,       wRPos,  walkPoseW);
    inOutPose.rRot       = LerpV(inOutPose.rRot,       wRRot,  walkPoseW);
    inOutPose.lPos       = LerpV(inOutPose.lPos,       wLPos,  walkPoseW);
    inOutPose.lRot       = LerpV(inOutPose.lRot,       wLRot,  walkPoseW);
    inOutPose.rPole      = LerpV(inOutPose.rPole,      wRPole, walkPoseW);
    inOutPose.lPole      = LerpV(inOutPose.lPole,      wLPole, walkPoseW);
    inOutPose.torsoEuler = LerpV(inOutPose.torsoEuler, wTorso, walkW);
    inOutPose.rClavElev  = LerpF(inOutPose.rClavElev,  wRClavE, walkW);
    inOutPose.rClavPro   = LerpF(inOutPose.rClavPro,   wRClavP, walkW);
    inOutPose.lClavElev  = LerpF(inOutPose.lClavElev,  wLClavE, walkW);
    inOutPose.lClavPro   = LerpF(inOutPose.lClavPro,   wLClavP, walkW);

    // ---- STAGE 2: BESPOKE SPRINT CARRY & HIGH-ENERGY STRIDE DYNAMICS ----
    if (sprintW > 0.005f) {
        Vec3 rSprPos  = mp.sprintRPos;
        Vec3 rSprRot  = mp.sprintRRot;
        Vec3 lSprPos  = mp.sprintLPos;
        Vec3 lSprRot  = mp.sprintLRot;
        Vec3 rSprPole = mp.sprintRPole;
        Vec3 lSprPole = mp.sprintLPole;
        Vec3 sprTorso{mp.sprintTorsoPitch, mp.sprintTorsoYaw, -strafeInput * 0.085f};
        float rClavE = 0.0f, rClavP = 0.0f, lClavE = 0.0f, lClavP = 0.0f;
        float slideY = mp.sprintSlideY;

        switch (arch) {
            case ChoreoArchetype::Katana: {
                // Sleek low-right Waki-gamae samurai dash (rRot.z ~= -0.80, center clear, both hands locked on tsuka!)
                float bounce = bob2 * mp.sprintBobAmp;
                float sway   = s1 * mp.sprintSwayAmp;
                rSprPos  += Vec3{sway * 0.75f, bounce, -s2 * 0.012f};
                rSprRot  += Vec3{c2Lag * 0.042f, s1Lag * 0.055f, -s1 * 0.048f};
                lSprPos  += Vec3{sway * 0.65f, bounce, -s2 * 0.010f};
                sprTorso += Vec3{c2 * 0.014f, s1 * 0.045f, 0.025f - s1 * 0.018f};
                rClavE   = -0.04f;
                rClavP   = -0.08f;
                lClavP   =  0.14f;
                break;
            }
            case ChoreoArchetype::ShortBlade: {
                // Explosive tight low-right flank ninja dash with sharp free left-arm counter-pump!
                float pump = s1 * 0.092f;
                float bob  = bob2 * mp.sprintBobAmp;
                rSprPos  += Vec3{s1 * mp.sprintSwayAmp * 0.80f, bob, -pump * 0.28f};
                rSprRot  += Vec3{c2 * 0.045f, s1 * 0.050f, -s1 * 0.065f};
                lSprPos  += Vec3{c1 * 0.018f, bob + std::max(0.0f, pump) * 0.52f, pump};
                lSprRot  += Vec3{pump * 1.45f, 0.0f, -pump * 0.35f};
                sprTorso += Vec3{c2 * 0.014f, s1 * 0.068f, -s1 * 0.024f};
                lClavP   = std::max(-0.14f, pump * 1.05f);
                break;
            }
            case ChoreoArchetype::Sabre: {
                // Sweeping cavalry trail-run with graceful off-hand counterbalance!
                float pump = s1 * 0.088f;
                float bob  = bob2 * mp.sprintBobAmp;
                rSprPos  += Vec3{s1 * mp.sprintSwayAmp * 0.85f, bob, -pump * 0.26f};
                rSprRot  += Vec3{c2Lag * 0.052f, s1Lag * 0.058f, -s1Lag * 0.065f};
                lSprPos  += Vec3{-s1 * 0.020f, bob + std::max(0.0f, pump) * 0.48f, pump};
                lSprRot  += Vec3{pump * 1.30f, s1 * 0.06f, -pump * 0.30f};
                sprTorso += Vec3{c2 * 0.014f, s1 * 0.062f, -s1 * 0.024f};
                lClavP   = pump * 0.88f;
                break;
            }
            case ChoreoArchetype::Heavy: {
                // Thunderous low-right two-handed momentum haul (rPos.x >= 0.24, rRot.z ~= -0.92, blade far right!)
                float thud = bob2Lag * mp.sprintBobAmp;
                float sway = s1Lag * mp.sprintSwayAmp;
                rSprPos  += Vec3{sway * 0.85f, thud, s2Lag * 0.014f};
                rSprRot  += Vec3{c2Lag * 0.065f, s1Lag * 0.065f, -s1Lag * 0.065f};
                lSprPos  += Vec3{sway * 0.85f, thud, s2Lag * 0.012f};
                sprTorso += Vec3{c2Lag * 0.018f, s1 * 0.070f, -s1 * 0.042f};
                rClavE   = 0.08f;
                rClavP   = 0.06f;
                lClavE   = 0.05f;
                lClavP   = 0.14f;
                break;
            }
            case ChoreoArchetype::Hacker2H: {
                // Fierce lowered right-angled cleave charge (-0.84 RIGHT so cleaver NEVER crosses crosshair!)
                float thud = bob2Lag * mp.sprintBobAmp;
                float sway = s1Lag * mp.sprintSwayAmp;
                rSprPos  += Vec3{sway * 0.85f, thud, s2Lag * 0.014f};
                rSprRot  += Vec3{c2Lag * 0.056f, s1Lag * 0.060f, -s1Lag * 0.058f};
                lSprPos  += Vec3{sway * 0.82f, thud, s2Lag * 0.012f};
                sprTorso += Vec3{c2Lag * 0.016f, s1 * 0.058f, -s1 * 0.032f};
                rClavP   = 0.10f;
                lClavP   = 0.12f;
                break;
            }
            case ChoreoArchetype::Hacker1H: {
                // Vicious 1H raider sprint (-0.62 RIGHT!) with punching off-hand pump
                float pump = s1 * 0.084f;
                float bob  = bob2 * mp.sprintBobAmp;
                rSprPos  += Vec3{s1 * mp.sprintSwayAmp * 0.85f, bob, -pump * 0.24f};
                rSprRot  += Vec3{c2Lag * 0.055f, s1Lag * 0.052f, -s1Lag * 0.060f};
                lSprPos  += Vec3{-s1 * 0.016f, bob + std::max(0.0f, pump) * 0.45f, pump};
                lSprRot  += Vec3{pump * 1.25f, 0.0f, -pump * 0.28f};
                sprTorso += Vec3{c2 * 0.015f, s1 * 0.062f, -s1 * 0.026f};
                lClavP   = pump * 0.82f;
                break;
            }
            case ChoreoArchetype::Polearm: {
                // Low-right/diagonal couched spearman dash (rPos={0.29,-0.37,0.27}, rRot={-0.48,-0.34,+0.62}, slideY=+0.25f)
                float bob  = bob2Lag * mp.sprintBobAmp;
                float sway = s1Lag * mp.sprintSwayAmp;
                rSprPos  += Vec3{sway * 0.80f, bob, s2Lag * 0.012f};
                rSprRot  += Vec3{c2Lag * 0.044f, s1Lag * 0.038f, -s1Lag * 0.036f};
                lSprPos  += Vec3{sway * 0.55f, bob * 0.90f, s2Lag * 0.012f};
                sprTorso += Vec3{c2 * 0.015f, s1 * 0.042f, -s1 * 0.022f};
                rClavP   = -0.06f;
                lClavP   =  0.18f;
                break;
            }
            case ChoreoArchetype::Blunt: {
                // Heavy bruiser brawler run: aggressive pumping left fist + hefty club swing!
                float pump = s1 * 0.088f;
                float bob  = bob2 * mp.sprintBobAmp;
                rSprPos  += Vec3{s1Lag * mp.sprintSwayAmp * 0.85f, bob, -pump * 0.28f};
                rSprRot  += Vec3{c2Lag * 0.060f, s1Lag * 0.054f, -s1Lag * 0.068f};
                lSprPos  += Vec3{-s1 * 0.016f, bob + std::max(0.0f, pump) * 0.48f, pump};
                lSprRot  += Vec3{pump * 1.32f, 0.0f, -pump * 0.28f};
                sprTorso += Vec3{c2 * 0.016f, s1 * 0.066f, -s1 * 0.028f};
                lClavP   = pump * 0.85f;
                break;
            }
            case ChoreoArchetype::Unarmed:
            default: {
                // Crisp athletic 90-deg-elbow sprinter piston pump!
                float pump = s1 * 0.068f;
                float bob  = bob2 * mp.sprintBobAmp;
                rSprPos  += Vec3{c1 * 0.012f, bob + std::max(0.0f, -pump) * 0.48f, -pump};
                rSprRot  += Vec3{-pump * 2.10f, 0.0f, -s1 * 0.05f};
                lSprPos  += Vec3{-c1 * 0.012f, bob + std::max(0.0f,  pump) * 0.48f,  pump};
                lSprRot  += Vec3{ pump * 2.10f, 0.0f,  s1 * 0.05f};
                sprTorso += Vec3{c2 * 0.015f, s1 * 0.082f, -s1 * 0.028f};
                rClavP   = -pump * 1.15f;
                lClavP   =  pump * 1.15f;
                break;
            }
        }

        inOutPose.rPos       = LerpV(inOutPose.rPos,       rSprPos,  sprintW);
        inOutPose.rRot       = LerpV(inOutPose.rRot,       rSprRot,  sprintW);
        inOutPose.lPos       = LerpV(inOutPose.lPos,       lSprPos,  sprintW);
        inOutPose.lRot       = LerpV(inOutPose.lRot,       lSprRot,  sprintW);
        inOutPose.rPole      = LerpV(inOutPose.rPole,      rSprPole, sprintW);
        inOutPose.lPole      = LerpV(inOutPose.lPole,      lSprPole, sprintW);
        inOutPose.torsoEuler = LerpV(inOutPose.torsoEuler, sprTorso, sprintW);
        inOutPose.rClavElev  = LerpF(inOutPose.rClavElev,  rClavE,   sprintW);
        inOutPose.rClavPro   = LerpF(inOutPose.rClavPro,   rClavP,   sprintW);
        inOutPose.lClavElev  = LerpF(inOutPose.lClavElev,  lClavE,   sprintW);
        inOutPose.lClavPro   = LerpF(inOutPose.lClavPro,   lClavP,   sprintW);
        inOutPose.leftHandOnWeaponWeight = LerpF(twoHanded ? 1.0f : 0.0f, mp.sprintLeftOnWeapon, sprintW);
        inOutPose.leftHandSlideY         = LerpF(inOutPose.leftHandSlideY, slideY, sprintW);
    }

    // Strict 1P-safe locomotion envelope (keeps chest clear, wrists ergonomic, & Heavy blade far right!)
    inOutPose.torsoEuler.x = std::min(inOutPose.torsoEuler.x, 0.18f);
    inOutPose.rPos.x = std::clamp(inOutPose.rPos.x, 0.16f, 0.36f);
    if (arch == ChoreoArchetype::Heavy && sprintW > 0.50f) {
        inOutPose.rPos.x = std::max(inOutPose.rPos.x, 0.24f);
    }
    inOutPose.rPos.y = std::clamp(inOutPose.rPos.y, -0.44f, -0.14f);
    inOutPose.rPos.z = std::clamp(inOutPose.rPos.z,  0.26f,  0.44f);

    SanitizePose(inOutPose);
}

// ============================================================================
// Weapon-Specific Block / Guard Stances (with Parry-Window Tension!)
// ============================================================================

void EvalWeaponGuardPose(
    int archetypeId,
    float blockBlend,
    bool isParryWindow,
    float breathPhase,
    MeleeChoreoEval& inOutPose)
{
    const int arch = SanitizeArchetype(archetypeId);
    blockBlend  = std::clamp(SafeFloat(blockBlend), 0.0f, 1.0f);
    breathPhase = SafeFloat(breathPhase);

    if (blockBlend <= 0.005f) {
        inOutPose.useGuardGrip = false;
        SanitizePose(inOutPose);
        return;
    }

    const float bW = SmootherStep(0.0f, 1.0f, blockBlend);
    const float parrySnap = isParryWindow ? 1.0f : 0.0f;
    const float microBreath = std::sin(breathPhase * 1.1f) * 0.006f;

    Vec3 rBlkPos{0.15f, -0.17f, 0.62f};
    Vec3 rBlkRot{0.08f, -0.20f, 1.06f};
    Vec3 lBlkPos{-0.18f, -0.27f, 0.56f};
    Vec3 lBlkRot{0.26f, 0.54f, -0.34f};
    Vec3 rBlkPole{0.70f, -0.60f, 0.12f};
    Vec3 lBlkPole{-0.70f, -0.60f, 0.12f};
    Vec3 blkTorso{0.04f, 0.16f, 0.02f};
    float rCE = 0.12f, rCP = 0.14f, lCE = 0.10f, lCP = 0.12f;
    float leftWeight = IsArchetypeTwoHanded(arch) ? 1.0f : 0.0f;
    float slideY = 0.0f;

    switch (arch) {
        case ChoreoArchetype::Katana:
            // Crisp Uke-nagashi diagonal katana deflection across upper chest/brow!
            rBlkPos  = {0.16f, -0.16f + microBreath, 0.62f + parrySnap * 0.03f};
            rBlkRot  = {0.12f, -0.18f, 0.80f + parrySnap * 0.06f};
            lBlkPos  = {0.02f, -0.28f + microBreath, 0.56f};
            lBlkRot  = {0.24f, 0.56f, -0.36f};
            rBlkPole = {0.72f, -0.58f, 0.14f};
            lBlkPole = {-0.66f, -0.66f, 0.08f};
            blkTorso = {0.04f, 0.18f, 0.03f};
            break;

        case ChoreoArchetype::ShortBlade:
            // Tight close-in shinobi angled elbow ward + left forearm cross-check
            rBlkPos  = {0.12f, -0.18f + microBreath, 0.56f + parrySnap * 0.04f};
            rBlkRot  = {0.18f, -0.22f, 0.88f + parrySnap * 0.08f};
            lBlkPos  = {-0.14f, -0.22f + microBreath, 0.52f};
            lBlkRot  = {0.54f, 0.42f, -0.46f};
            rBlkPole = {0.66f, -0.66f, 0.18f};
            lBlkPole = {-0.64f, -0.68f, 0.16f};
            blkTorso = {0.07f, 0.22f, 0.04f};
            break;

        case ChoreoArchetype::Sabre:
            // Duelist Prime/Quarte high hanging parry guard, off-hand poised back for balance
            rBlkPos  = {0.14f, -0.12f + microBreath, 0.64f + parrySnap * 0.04f};
            rBlkRot  = {-0.12f, -0.18f, 0.84f + parrySnap * 0.06f};
            lBlkPos  = {-0.32f, -0.36f + microBreath, 0.36f};
            lBlkRot  = {0.36f, 0.32f, -0.24f};
            rBlkPole = {0.74f, -0.48f, 0.16f};
            lBlkPole = {-0.84f, -0.68f, -0.36f};
            blkTorso = {0.03f, 0.24f, 0.02f};
            break;

        case ChoreoArchetype::Heavy:
            // Massive diagonal iron-wall broad-blade brace across face & shoulders!
            rBlkPos  = {0.20f, -0.20f + microBreath, 0.58f + parrySnap * 0.03f};
            rBlkRot  = {0.06f, -0.12f, 0.74f + parrySnap * 0.05f};
            lBlkPos  = {-0.04f, -0.34f + microBreath, 0.52f};
            lBlkRot  = {0.28f, 0.58f, -0.40f};
            rBlkPole = {0.78f, -0.56f, 0.12f};
            lBlkPole = {-0.74f, -0.62f, 0.08f};
            blkTorso = {0.10f, 0.18f, 0.05f};
            rCE = 0.16f; rCP = 0.16f; lCE = 0.14f; lCP = 0.16f;
            break;

        case ChoreoArchetype::Hacker2H:
            // Sturdy two-handed angled cleaver-wall brace
            rBlkPos  = {0.18f, -0.18f + microBreath, 0.60f + parrySnap * 0.03f};
            rBlkRot  = {0.08f, -0.15f, 0.78f + parrySnap * 0.06f};
            lBlkPos  = {-0.08f, -0.30f + microBreath, 0.54f};
            lBlkRot  = {0.26f, 0.56f, -0.36f};
            blkTorso = {0.08f, 0.18f, 0.04f};
            break;

        case ChoreoArchetype::Hacker1H:
            // Tilted cleaver ward + raised defensive off-hand
            rBlkPos  = {0.15f, -0.17f + microBreath, 0.60f + parrySnap * 0.04f};
            rBlkRot  = {0.08f, -0.18f, 0.82f + parrySnap * 0.06f};
            lBlkPos  = {-0.20f, -0.24f + microBreath, 0.48f};
            lBlkRot  = {0.58f, 0.38f, -0.34f};
            blkTorso = {0.06f, 0.20f, 0.03f};
            break;

        case ChoreoArchetype::Polearm:
            // Wide two-handed quarterstaff cross-brace!
            rBlkPos  = {0.20f, -0.30f + microBreath, 0.30f + parrySnap * 0.03f};
            rBlkRot  = {0.06f, -0.10f, 0.92f + parrySnap * 0.05f};
            lBlkPos  = {-0.28f, -0.12f + microBreath, 0.60f + parrySnap * 0.04f};
            lBlkRot  = {0.22f, 0.48f, -0.44f};
            rBlkPole = {0.82f, -0.62f, 0.06f};
            lBlkPole = {-0.82f, -0.56f, 0.06f};
            blkTorso = {0.08f, 0.12f, 0.02f};
            rCE = 0.10f; rCP = 0.16f; lCE = 0.14f; lCP = 0.18f;
            slideY = 0.60f;
            break;

        case ChoreoArchetype::Blunt:
            // High diagonal baton ward + off-hand boxing check
            rBlkPos  = {0.16f, -0.16f + microBreath, 0.58f + parrySnap * 0.04f};
            rBlkRot  = {0.10f, -0.18f, 0.84f + parrySnap * 0.06f};
            lBlkPos  = {-0.18f, -0.20f + microBreath, 0.50f};
            lBlkRot  = {0.64f, 0.36f, -0.28f};
            blkTorso = {0.06f, 0.18f, 0.03f};
            break;

        case ChoreoArchetype::Unarmed:
        default:
            // Tight Muay Thai / Peek-a-Boo high shell guard protecting jaw & temple!
            rBlkPos  = {0.17f, -0.19f + microBreath, 0.46f + parrySnap * 0.03f};
            rBlkRot  = {0.68f, -0.34f, 0.24f};
            lBlkPos  = {-0.17f, -0.19f + microBreath, 0.46f + parrySnap * 0.03f};
            lBlkRot  = {0.68f, 0.34f, -0.24f};
            rBlkPole = {0.58f, -0.72f, 0.22f};
            lBlkPole = {-0.58f, -0.72f, 0.22f};
            blkTorso = {0.09f, 0.10f, 0.0f};
            break;
    }

    inOutPose.rPos       = LerpV(inOutPose.rPos,       rBlkPos,  bW);
    inOutPose.rRot       = LerpV(inOutPose.rRot,       rBlkRot,  bW);
    inOutPose.lPos       = LerpV(inOutPose.lPos,       lBlkPos,  bW);
    inOutPose.lRot       = LerpV(inOutPose.lRot,       lBlkRot,  bW);
    inOutPose.rPole      = LerpV(inOutPose.rPole,      rBlkPole, bW);
    inOutPose.lPole      = LerpV(inOutPose.lPole,      lBlkPole, bW);
    inOutPose.torsoEuler = LerpV(inOutPose.torsoEuler, blkTorso, bW);
    inOutPose.rClavElev  = LerpF(inOutPose.rClavElev,  rCE,      bW);
    inOutPose.rClavPro   = LerpF(inOutPose.rClavPro,   rCP,      bW);
    inOutPose.lClavElev  = LerpF(inOutPose.lClavElev,  lCE,      bW);
    inOutPose.lClavPro   = LerpF(inOutPose.lClavPro,   lCP,      bW);
    inOutPose.leftHandOnWeaponWeight = LerpF(inOutPose.leftHandOnWeaponWeight, leftWeight, bW);
    inOutPose.leftHandSlideY         = LerpF(inOutPose.leftHandSlideY, slideY, bW);
    inOutPose.useGuardGrip           = (blockBlend > 0.20f);

    SanitizePose(inOutPose);
}

// ============================================================================
// Master 5-Keyframe Curved Martial Choreography Evaluator (ALL 39+ Moves!)
// ============================================================================

void EvalMeleeMove(
    MeleeMoveId move,
    int archetypeId,
    float u,
    float strafeInput,
    const MeleeChoreoEval& baseStance,
    MeleeChoreoEval& outPose)
{
    const int arch = SanitizeArchetype(archetypeId);
    u = std::clamp(SafeFloat(u), 0.0f, 1.0f);
    strafeInput = std::clamp(SafeFloat(strafeInput), -1.0f, 1.0f);

    // Start from sanitized base stance so every output field is cleanly initialized
    MeleeChoreoEval base = baseStance;
    SanitizePose(base);
    outPose = base;
    outPose.showJumpKickLeg = false;
    outPose.jumpSlamTuck = 0.0f;
    outPose.camKick = {};
    outPose.leftHandSlideY = 0.0f;
    outPose.useGuardGrip = false;
    outPose.useSprintGrip = false;

    const bool twoHanded = IsArchetypeTwoHanded(arch);
    outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;

    switch (move) {
        // ====================================================================
        // KATANA — Flowing 4-hit samurai chain: Flat Iai Draw -> Rising Dragon -> Center Thrust -> Vertical Jodan!
        // ====================================================================
        case MeleeMoveId::KatanaKesaSlash: {
            // Step 1: RAZOR-FLAT DEAD-HORIZONTAL IAIDO DRAW-CUT R->L at chest height!
            // effPitch = -1.57 (0 deg FLAT!), roll = -1.55 (sharp edge LEFT!), yaw sweeps -1.42 (RIGHT) -> 0 -> +1.45 (LEFT)!
            outPose.rPos  = EvalArc5(base.rPos,  {0.48f, -0.24f, 0.36f}, {0.04f, -0.24f, 0.80f}, {-0.42f, -0.24f, 0.50f}, base.rPos,  u, 0.24f, 0.52f, 0.76f, 1.85f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,-1.42f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f,  1.45f,-1.55f}, base.rRot,  u, 0.24f, 0.52f, 0.76f, 1.85f);
            ApplyLeftSupportArc(outPose, base,
                                {0.22f, -0.28f, 0.36f}, {-0.18f, -0.26f, 0.70f}, {-0.46f, -0.26f, 0.44f},
                                {0.16f, 0.54f, -0.34f}, {0.10f, 0.36f, 0.10f}, {0.14f, 0.20f, 0.30f},
                                {-0.64f, -0.70f, 0.08f}, {-0.76f, -0.62f, 0.14f}, {-0.86f, -0.70f, -0.18f},
                                u, 0.24f, 0.52f, 0.76f, 1.80f);
            outPose.rPole = EvalArc5(base.rPole, {0.98f, -0.48f,-0.44f}, {0.64f, -0.44f, 0.22f}, { 0.24f, -0.74f, 0.22f}, base.rPole, u, 0.24f, 0.52f, 0.76f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.05f, -0.38f, -0.06f}, {0.08f, 0.36f, 0.07f}, {0.04f, 0.38f, 0.04f}, base.torsoEuler, u, 0.24f, 0.52f, 0.76f, 1.80f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.04f, 0.02f, -0.04f, base.rClavElev, u, 0.24f, 0.52f, 0.76f, 1.7f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.22f, 0.26f, 0.18f, base.rClavPro,  u, 0.24f, 0.52f, 0.76f, 1.7f);
            float p = StrikePulse(u, 0.24f, 0.56f);
            outPose.camKick = {0.0f, 0.026f * p, 0.014f * p};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }
        case MeleeMoveId::KatanaGyakuRising: {
            // Step 2: TRUE BOTTOM-TO-TOP RISING DRAGON UNDERCUT!
            // With roll=PI (edge UP!), pitching x from -0.45 (tip LOW at floor) -> -1.32 (center) -> -1.94 (tip UP-AND-FORWARD clear of face!)
            outPose.rPos  = EvalArc5(base.rPos,  {-0.18f, -0.54f, 0.54f}, {0.06f, -0.14f, 0.78f}, {0.22f,  0.22f, 0.62f}, base.rPos,  u, 0.26f, 0.56f, 0.78f, 1.75f);
            outPose.rRot  = EvalRotArc5(base.rRot,  {-0.45f,  0.24f, 3.04f}, {-1.32f, 0.00f, 3.04f}, {-1.94f,-0.22f, 3.04f}, base.rRot,  u, 0.26f, 0.56f, 0.78f, 1.75f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.38f, -0.56f, 0.44f}, {-0.14f, -0.24f, 0.70f}, {0.04f,  0.10f, 0.46f},
                                {0.22f, 0.24f, 0.26f}, {0.14f, 0.48f, -0.24f}, {0.26f, 0.58f, -0.44f},
                                {-0.84f, -0.78f, -0.18f}, {-0.70f, -0.58f, 0.12f}, {-0.58f, -0.34f, 0.16f},
                                u, 0.26f, 0.54f, 0.78f, 1.75f);
            outPose.rPole = EvalArc5(base.rPole, {0.36f, -0.82f, 0.18f}, {0.74f, -0.40f, 0.18f}, {0.92f,  0.24f,-0.22f}, base.rPole, u, 0.26f, 0.54f, 0.78f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.14f, 0.28f, 0.06f}, {-0.08f, -0.22f, -0.06f}, {-0.12f, -0.24f, -0.04f}, base.torsoEuler, u, 0.26f, 0.54f, 0.78f, 1.75f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, -0.14f, 0.18f, 0.28f, base.rClavElev, u, 0.26f, 0.54f, 0.78f, 1.7f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro,   0.18f, 0.22f,-0.12f, base.rClavPro,  u, 0.26f, 0.54f, 0.78f, 1.7f);
            float p = StrikePulse(u, 0.26f, 0.58f);
            outPose.camKick = {-0.022f * p, -0.014f * p, -0.010f * p};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }
        case MeleeMoveId::KatanaWaistNuki: {
            // Step 3: Dead-center two-handed Tsuki throat thrust lunging straight through the crosshair!
            outPose.rPos  = EvalArc5(base.rPos,  {0.28f, -0.30f, 0.28f}, {0.04f, -0.14f, 0.86f}, {0.06f, -0.18f, 0.76f}, base.rPos,  u, 0.23f, 0.49f, 0.72f, 2.00f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot,  u, 0.23f, 0.49f, 0.72f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {0.14f, -0.36f, 0.26f}, {-0.08f, -0.18f, 0.72f}, {-0.06f, -0.22f, 0.66f},
                                {-0.38f, 0.38f, -0.20f}, {-0.52f, 0.30f, -0.16f}, {-0.46f, 0.32f, -0.16f},
                                {-0.72f, -0.78f, -0.48f}, {-0.60f, -0.62f, -0.12f}, {-0.64f, -0.66f, -0.20f},
                                u, 0.23f, 0.49f, 0.72f, 1.90f);
            outPose.rPole = EvalArc5(base.rPole, {0.72f, -0.80f,-0.52f}, {0.58f, -0.58f,-0.08f}, {0.66f, -0.64f,-0.18f}, base.rPole, u, 0.23f, 0.49f, 0.72f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.26f, 0.0f}, {0.14f, 0.26f, 0.04f}, {0.10f, 0.20f, 0.02f}, base.torsoEuler, u, 0.23f, 0.49f, 0.72f, 1.90f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.22f, 0.28f, 0.20f, base.rClavPro, u, 0.23f, 0.49f, 0.72f, 1.85f);
            float p = StrikePulse(u, 0.23f, 0.54f);
            outPose.camKick = {0.014f * p, 0.006f * p, 0.0f};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }
        case MeleeMoveId::KatanaJodanCleave: {
            // Step 4 Finisher: Jōdan-no-kamae high overhead raise -> PURE 180-deg VERTICAL CROWN-SPLITTER!
            outPose.rPos  = EvalArc5(base.rPos,  {0.12f,  0.26f, 0.44f}, {0.04f, -0.22f, 0.82f}, {0.02f, -0.54f, 0.62f}, base.rPos,  u, 0.26f, 0.54f, 0.78f, 1.95f);
            outPose.rRot  = EvalArc5(base.rRot,  {1.22f,  0.00f, 0.00f}, {-1.15f, 0.00f, 0.00f}, {-1.88f, 0.00f, 0.00f}, base.rRot,  u, 0.26f, 0.54f, 0.78f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.04f, 0.16f, 0.44f}, {-0.10f, -0.22f, 0.72f}, {-0.14f, -0.52f, 0.54f},
                                {0.62f, 0.32f, -0.24f}, {0.06f, 0.34f, -0.16f}, {-0.24f, 0.30f, -0.14f},
                                {-0.72f, 0.42f, 0.32f}, {-0.74f, -0.18f, 0.28f}, {-0.66f, -0.74f, -0.14f},
                                u, 0.30f, 0.56f, 0.79f, 1.90f);
            outPose.rPole = EvalArc5(base.rPole, {0.74f,  0.46f, 0.34f}, {0.74f, -0.16f, 0.30f}, {0.66f, -0.74f, -0.14f}, base.rPole, u, 0.30f, 0.56f, 0.79f, 1.70f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.18f, -0.04f, 0.0f}, {0.24f, 0.04f, 0.0f}, {0.18f, 0.02f, 0.0f}, base.torsoEuler, u, 0.30f, 0.56f, 0.79f, 1.85f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.28f, -0.06f, -0.10f, base.rClavElev, u, 0.30f, 0.56f, 0.79f, 1.8f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, 0.26f, -0.06f, -0.10f, base.lClavElev, u, 0.30f, 0.56f, 0.79f, 1.8f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.08f,  0.24f,  0.16f, base.rClavPro,  u, 0.30f, 0.56f, 0.79f, 1.8f);
            outPose.camKick = {(u < 0.30f) ? -0.018f * SmootherStep(0.0f, 0.30f, u) : 0.032f * StrikePulse(u, 0.30f, 0.64f), 0.0f, 0.0f};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }
        case MeleeMoveId::KatanaTsukiThrust: {
            // Razor-straight two-handed Tsuki throat thrust!
            outPose.rPos  = EvalArc5(base.rPos,  {0.28f, -0.30f, 0.30f}, {0.04f, -0.14f, 0.86f}, {0.06f, -0.18f, 0.78f}, base.rPos,  u, 0.24f, 0.50f, 0.72f, 2.00f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot,  u, 0.24f, 0.50f, 0.72f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {0.14f, -0.36f, 0.26f}, {-0.08f, -0.18f, 0.72f}, {-0.06f, -0.22f, 0.66f},
                                {-0.38f, 0.38f, -0.20f}, {-0.52f, 0.30f, -0.16f}, {-0.46f, 0.32f, -0.16f},
                                {-0.72f, -0.78f, -0.48f}, {-0.60f, -0.62f, -0.12f}, {-0.64f, -0.66f, -0.20f},
                                u, 0.24f, 0.50f, 0.72f, 1.90f);
            outPose.rPole = EvalArc5(base.rPole, {0.72f, -0.80f,-0.52f}, {0.58f, -0.58f,-0.08f}, {0.66f, -0.64f,-0.18f}, base.rPole, u, 0.24f, 0.50f, 0.72f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.26f, 0.0f}, {0.14f, 0.26f, 0.04f}, {0.10f, 0.20f, 0.02f}, base.torsoEuler, u, 0.24f, 0.50f, 0.72f, 1.90f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.22f, 0.28f, 0.20f, base.rClavPro, u, 0.24f, 0.50f, 0.72f, 1.9f);
            outPose.lClavPro  = EvalScalar5(base.lClavPro, -0.12f, 0.24f, 0.16f, base.lClavPro, u, 0.24f, 0.50f, 0.72f, 1.9f);
            float p = StrikePulse(u, 0.24f, 0.54f);
            outPose.camKick = {0.012f * p, 0.008f * p, 0.0f};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }

        // ====================================================================
        // SHORT BLADE — 4-hit BLAZING-FAST assassin chain: Viper Stab -> Flat Gut-Slice -> Vertical Chin-Flick -> Flat Throat-Cut!
        // ====================================================================
        case MeleeMoveId::ShortShinobiFlick: {
            // Step 1: Blazing-fast assassin Viper Stab darting straight forward from the ribs!
            outPose.rPos  = EvalArc5(base.rPos,  {0.30f, -0.30f, 0.28f}, {0.04f, -0.14f, 0.86f}, {0.06f, -0.18f, 0.76f}, base.rPos,  u, 0.20f, 0.46f, 0.70f, 1.95f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.30f, 0.00f,-0.25f}, {-1.38f, 0.00f,-0.25f}, {-1.34f, 0.00f,-0.20f}, base.rRot,  u, 0.20f, 0.46f, 0.70f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.24f, -0.24f, 0.46f}, {-0.38f, -0.34f, 0.32f}, {-0.32f, -0.38f, 0.36f},
                                {0.46f, 0.34f, -0.22f}, {0.28f, 0.20f, -0.16f}, {0.24f, 0.22f, -0.14f},
                                {-0.72f, -0.68f, -0.20f}, {-0.86f, -0.62f, -0.42f}, {-0.80f, -0.70f, -0.34f},
                                u, 0.20f, 0.46f, 0.70f, 1.65f);
            outPose.rPole = EvalArc5(base.rPole, {0.72f, -0.82f,-0.54f}, {0.56f, -0.54f,-0.06f}, {0.64f, -0.62f,-0.18f}, base.rPole, u, 0.20f, 0.46f, 0.70f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.24f, -0.04f}, {0.12f, 0.28f, 0.05f}, {0.08f, 0.20f, 0.03f}, base.torsoEuler, u, 0.20f, 0.46f, 0.70f, 1.90f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.20f, 0.28f, 0.18f, base.rClavPro, u, 0.20f, 0.46f, 0.70f, 1.85f);
            float p = StrikePulse(u, 0.20f, 0.50f);
            outPose.camKick = {0.012f * p, 0.006f * p, 0.0f};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::ShortCrossGut: {
            // Step 2: DEAD-FLAT HORIZONTAL BELLY SLICE L->R! (effPitch=-1.57 flat, roll=+1.55 edge RIGHT, yaw +1.28 -> -1.35!)
            outPose.rPos  = EvalArc5(base.rPos,  {-0.20f, -0.32f, 0.48f}, {0.08f, -0.32f, 0.78f}, {0.42f, -0.32f, 0.50f}, base.rPos,  u, 0.25f, 0.52f, 0.75f, 1.60f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,  1.28f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.35f, 1.55f}, base.rRot,  u, 0.25f, 0.52f, 0.75f, 1.60f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.34f, -0.26f, 0.36f}, {-0.24f, -0.30f, 0.46f}, {-0.28f, -0.38f, 0.40f},
                                {0.48f, 0.34f, -0.22f}, {0.40f, 0.30f, -0.18f}, {0.28f, 0.24f, -0.14f},
                                {-0.82f, -0.66f, -0.38f}, {-0.72f, -0.68f, -0.20f}, {-0.78f, -0.74f, -0.32f},
                                u, 0.25f, 0.52f, 0.75f, 1.60f);
            outPose.rPole = EvalArc5(base.rPole, {0.32f, -0.70f, 0.22f}, {0.82f, -0.34f, 0.14f}, {1.04f, -0.44f,-0.34f}, base.rPole, u, 0.25f, 0.52f, 0.75f, 1.55f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.06f, 0.26f, 0.06f}, {0.08f, -0.24f, -0.07f}, {0.04f, -0.22f, -0.04f}, base.torsoEuler, u, 0.25f, 0.52f, 0.75f, 1.75f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, 0.18f, 0.20f, -0.14f, base.rClavPro, u, 0.25f, 0.52f, 0.75f, 1.7f);
            float p = StrikePulse(u, 0.25f, 0.56f);
            outPose.camKick = {0.0f, -0.018f * p, -0.012f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::ShortRisingCut: {
            // Step 3: PURE VERTICAL BOTTOM-TO-TOP RISING ASSASSIN CHIN-FLICK (sharp edge straight UP, EdgeDot = +1.00!)
            outPose.rPos  = EvalArc5(base.rPos,  {0.08f, -0.52f, 0.50f}, {0.06f, -0.14f, 0.76f}, {0.04f,  0.20f, 0.62f}, base.rPos,  u, 0.25f, 0.54f, 0.77f, 1.70f);
            outPose.rRot  = EvalRotArc5(base.rRot,  {-0.45f, 0.00f, 3.04f}, {-1.32f, 0.00f, 3.04f}, {-1.92f, 0.00f, 3.04f}, base.rRot,  u, 0.25f, 0.54f, 0.77f, 1.70f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.26f, -0.28f, 0.44f}, {-0.34f, -0.34f, 0.34f}, {-0.30f, -0.40f, 0.38f},
                                {0.48f, 0.36f, -0.24f}, {0.36f, 0.28f, -0.18f}, {0.24f, 0.24f, -0.14f},
                                {-0.76f, -0.68f, -0.24f}, {-0.84f, -0.66f, -0.36f}, {-0.80f, -0.74f, -0.34f},
                                u, 0.25f, 0.54f, 0.77f, 1.65f);
            outPose.rPole = EvalArc5(base.rPole, {0.64f, -0.90f,-0.34f}, {0.58f, -0.72f, 0.20f}, {0.54f, -0.42f, 0.34f}, base.rPole, u, 0.25f, 0.54f, 0.77f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.12f, -0.16f, -0.04f}, {-0.08f, 0.16f, 0.04f}, {-0.06f, 0.12f, 0.02f}, base.torsoEuler, u, 0.25f, 0.54f, 0.77f, 1.75f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, -0.14f, 0.18f, 0.24f, base.rClavElev, u, 0.25f, 0.54f, 0.77f, 1.75f);
            float p = StrikePulse(u, 0.25f, 0.56f);
            outPose.camKick = {-0.018f * p, 0.006f * p, 0.004f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::ShortThroatLunge: {
            // Step 4 Finisher: HIGH DEAD-FLAT HORIZONTAL ASSASSIN THROAT-CUT R->L at neck height!
            outPose.rPos  = EvalArc5(base.rPos,  {0.44f, -0.10f, 0.42f}, {0.06f, -0.10f, 0.80f}, {-0.28f, -0.10f, 0.52f}, base.rPos,  u, 0.24f, 0.52f, 0.70f, 1.65f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,-1.32f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f,  1.36f,-1.55f}, base.rRot,  u, 0.24f, 0.52f, 0.70f, 1.65f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.22f, -0.24f, 0.46f}, {-0.38f, -0.34f, 0.30f}, {-0.34f, -0.40f, 0.34f},
                                {0.46f, 0.34f, -0.20f}, {0.26f, 0.18f, -0.14f}, {0.22f, 0.20f, -0.12f},
                                {-0.72f, -0.68f, -0.18f}, {-0.88f, -0.62f, -0.44f}, {-0.82f, -0.70f, -0.36f},
                                u, 0.24f, 0.52f, 0.70f, 1.65f);
            outPose.rPole = EvalArc5(base.rPole, {0.98f, -0.20f,-0.32f}, {0.64f, -0.40f, 0.22f}, {0.28f, -0.74f, 0.20f}, base.rPole, u, 0.24f, 0.52f, 0.70f, 1.55f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.03f, -0.26f, -0.05f}, {0.08f, 0.28f, 0.06f}, {0.04f, 0.22f, 0.04f}, base.torsoEuler, u, 0.24f, 0.52f, 0.70f, 1.75f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.20f, 0.26f, 0.18f, base.rClavPro, u, 0.24f, 0.52f, 0.70f, 1.75f);
            float p = StrikePulse(u, 0.24f, 0.54f);
            outPose.camKick = {0.002f * p, 0.020f * p, 0.012f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }

        // ====================================================================
        // SABRE — 4-hit duelist/cavalry chain: Lunge -> Flat Backhand Whip -> Skyward Flick -> Vertical Cleave!
        // ====================================================================
        case MeleeMoveId::SabreMoulinet: {
            // Step 1: Opening full-extension fencing lunge straight down the crosshair!
            outPose.rPos  = EvalArc5(base.rPos,  {0.32f, -0.28f, 0.30f}, {0.04f, -0.12f, 0.88f}, {0.06f, -0.16f, 0.78f}, base.rPos,  u, 0.23f, 0.49f, 0.72f, 2.00f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot,  u, 0.23f, 0.49f, 0.72f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.26f, -0.26f, 0.44f}, {-0.50f, -0.24f, 0.24f}, {-0.44f, -0.34f, 0.30f},
                                {0.36f, 0.28f, -0.20f}, {0.16f, -0.18f, -0.34f}, {0.18f, 0.08f, -0.22f},
                                {-0.76f, -0.66f, -0.20f}, {-0.96f, -0.46f, -0.52f}, {-0.86f, -0.66f, -0.40f},
                                u, 0.23f, 0.49f, 0.72f, 1.75f);
            outPose.rPole = EvalArc5(base.rPole, {0.72f, -0.78f,-0.54f}, {0.56f, -0.56f,-0.08f}, {0.64f, -0.62f,-0.18f}, base.rPole, u, 0.23f, 0.49f, 0.72f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.03f, -0.28f, -0.04f}, {0.15f, 0.34f, 0.06f}, {0.10f, 0.24f, 0.03f}, base.torsoEuler, u, 0.23f, 0.49f, 0.72f, 1.95f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.20f, 0.30f, 0.22f, base.rClavPro, u, 0.23f, 0.49f, 0.72f, 1.9f);
            outPose.lClavPro  = EvalScalar5(base.lClavPro,  0.08f,-0.22f,-0.14f, base.lClavPro, u, 0.23f, 0.49f, 0.72f, 1.8f);
            float p = StrikePulse(u, 0.23f, 0.54f);
            outPose.camKick = {0.014f * p, 0.012f * p, 0.006f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::SabreBackhandRiposte: {
            // Step 2: DEAD-FLAT HORIZONTAL FENCING BACKHAND WHIP L->R across chest plane!
            outPose.rPos  = EvalArc5(base.rPos,  {-0.26f, -0.20f, 0.46f}, {0.08f, -0.20f, 0.80f}, {0.48f, -0.20f, 0.52f}, base.rPos,  u, 0.26f, 0.54f, 0.76f, 1.65f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,  1.38f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.42f, 1.55f}, base.rRot,  u, 0.26f, 0.54f, 0.76f, 1.65f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.40f, -0.30f, 0.34f}, {-0.26f, -0.34f, 0.44f}, {-0.34f, -0.42f, 0.38f},
                                {0.28f, 0.22f, -0.20f}, {0.36f, 0.34f, -0.24f}, {0.22f, 0.24f, -0.16f},
                                {-0.88f, -0.62f, -0.42f}, {-0.76f, -0.68f, -0.22f}, {-0.82f, -0.74f, -0.34f},
                                u, 0.26f, 0.54f, 0.76f, 1.60f);
            outPose.rPole = EvalArc5(base.rPole, {0.28f, -0.56f, 0.24f}, {0.84f, -0.26f, 0.14f}, {1.08f, -0.44f,-0.34f}, base.rPole, u, 0.26f, 0.54f, 0.76f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, 0.34f, 0.08f}, {0.08f, -0.32f, -0.09f}, {0.04f, -0.34f, -0.05f}, base.torsoEuler, u, 0.26f, 0.54f, 0.76f, 1.75f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, 0.20f, 0.22f, -0.18f, base.rClavPro, u, 0.26f, 0.54f, 0.76f, 1.75f);
            float p = StrikePulse(u, 0.26f, 0.58f);
            outPose.camKick = {0.0f, -0.024f * p, -0.016f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::SabreRisingSweep: {
            // Step 3: TRUE BOTTOM-TO-TOP RISING DUELIST UPPERCUT FLICK (sharp edge straight UP, EdgeDot = +1.00!)
            outPose.rPos  = EvalArc5(base.rPos,  {-0.18f, -0.50f, 0.50f}, {0.08f, -0.14f, 0.78f}, {0.26f,  0.20f, 0.62f}, base.rPos,  u, 0.26f, 0.54f, 0.77f, 1.70f);
            outPose.rRot  = EvalRotArc5(base.rRot,  {-0.45f,  0.28f, 3.04f}, {-1.32f, 0.00f, 3.04f}, {-1.94f,-0.24f, 3.04f}, base.rRot,  u, 0.26f, 0.54f, 0.77f, 1.70f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.40f, -0.38f, 0.32f}, {-0.36f, -0.28f, 0.36f}, {-0.32f, -0.40f, 0.38f},
                                {0.24f, 0.18f, -0.18f}, {0.32f, 0.28f, -0.22f}, {0.20f, 0.24f, -0.14f},
                                {-0.86f, -0.66f, -0.42f}, {-0.84f, -0.58f, -0.34f}, {-0.80f, -0.74f, -0.34f},
                                u, 0.26f, 0.54f, 0.77f, 1.60f);
            outPose.rPole = EvalArc5(base.rPole, {0.32f, -0.78f, 0.18f}, {0.80f, -0.36f, 0.16f}, {1.04f,  0.14f,-0.28f}, base.rPole, u, 0.26f, 0.54f, 0.77f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.10f, 0.30f, 0.08f}, {-0.08f, -0.24f, -0.08f}, {-0.10f, -0.26f, -0.05f}, base.torsoEuler, u, 0.26f, 0.54f, 0.77f, 1.75f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, -0.12f, 0.18f, 0.26f, base.rClavElev, u, 0.26f, 0.54f, 0.77f, 1.7f);
            float p = StrikePulse(u, 0.26f, 0.58f);
            outPose.camKick = {-0.020f * p, -0.016f * p, -0.012f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::SabreFencingLunge: {
            // Step 4 Finisher: PURE 180-deg VERTICAL OVERHEAD CAVALRY CLEAVE straight down centerline!
            outPose.rPos  = EvalArc5(base.rPos,  {0.14f,  0.26f, 0.44f}, {0.04f, -0.22f, 0.80f}, {0.02f, -0.52f, 0.60f}, base.rPos,  u, 0.26f, 0.54f, 0.78f, 1.95f);
            outPose.rRot  = EvalArc5(base.rRot,  {1.22f,  0.00f, 0.00f}, {-1.15f, 0.00f, 0.00f}, {-1.88f, 0.00f, 0.00f}, base.rRot,  u, 0.26f, 0.54f, 0.78f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.26f, -0.24f, 0.44f}, {-0.44f, -0.36f, 0.28f}, {-0.38f, -0.42f, 0.34f},
                                {0.36f, 0.28f, -0.20f}, {0.20f, 0.10f, -0.24f}, {0.20f, 0.18f, -0.16f},
                                {-0.76f, -0.62f, -0.20f}, {-0.92f, -0.58f, -0.46f}, {-0.84f, -0.70f, -0.36f},
                                u, 0.29f, 0.56f, 0.79f, 1.75f);
            outPose.rPole = EvalArc5(base.rPole, {0.74f,  0.46f, 0.34f}, {0.74f, -0.16f, 0.30f}, {0.66f, -0.74f, -0.14f}, base.rPole, u, 0.29f, 0.56f, 0.79f, 1.70f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.18f, -0.04f, 0.0f}, {0.24f, 0.04f, 0.0f}, {0.18f, 0.02f, 0.0f}, base.torsoEuler, u, 0.29f, 0.56f, 0.79f, 1.90f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.28f, -0.06f, -0.10f, base.rClavElev, u, 0.29f, 0.56f, 0.79f, 1.8f);
            outPose.camKick = {(u < 0.29f) ? -0.018f * SmootherStep(0.0f, 0.29f, u) : 0.032f * StrikePulse(u, 0.29f, 0.62f), 0.0f, 0.0f};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }

        // ====================================================================
        // HEAVY — 3-hit COLOSSAL ORTHOGONAL CHAIN: Dead-Flat Cleave -> Skyward Uppercut -> Vertical Guillotine!
        // ====================================================================
        case MeleeMoveId::HeavyDiagonalDrag: {
            // Step 1: COLOSSAL 170-deg DEAD-FLAT DRAGONSLAYER HORIZONTAL CLEAVE R->L!
            // Blade lies 0 deg PARALLEL TO THE HORIZON (x=-1.35, z=-1.55) sweeping all the way from right horizon (-1.48) to left horizon (+1.48)!
            outPose.rPos  = EvalArc5(base.rPos,  {0.52f, -0.34f, 0.34f}, {0.04f, -0.34f, 0.80f}, {-0.46f, -0.34f, 0.48f}, base.rPos,  u, 0.35f, 0.63f, 0.83f, 1.65f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,-1.48f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f,  1.48f,-1.55f}, base.rRot,  u, 0.35f, 0.63f, 0.83f, 1.65f);
            ApplyLeftSupportArc(outPose, base,
                                {0.22f, -0.38f, 0.34f}, {-0.18f, -0.36f, 0.68f}, {-0.50f, -0.38f, 0.44f},
                                {0.16f, 0.58f, -0.38f}, {0.10f, 0.40f, 0.10f}, {0.16f, 0.22f, 0.32f},
                                {-0.62f, -0.74f, 0.06f}, {-0.78f, -0.64f, 0.12f}, {-0.86f, -0.76f, -0.22f},
                                u, 0.35f, 0.63f, 0.83f, 1.65f);
            outPose.rPole = EvalArc5(base.rPole, {1.04f, -0.54f,-0.46f}, {0.68f, -0.44f, 0.22f}, { 0.26f, -0.80f, 0.18f}, base.rPole, u, 0.35f, 0.63f, 0.83f, 1.55f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.08f, -0.50f, -0.10f}, {0.16f, 0.48f, 0.12f}, {0.12f, 0.50f, 0.08f}, base.torsoEuler, u, 0.35f, 0.63f, 0.83f, 1.70f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, -0.06f, 0.04f, -0.08f, base.rClavElev, u, 0.35f, 0.63f, 0.83f, 1.7f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, -0.04f, 0.02f, -0.08f, base.lClavElev, u, 0.35f, 0.63f, 0.83f, 1.7f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.26f,  0.28f,  0.22f, base.rClavPro,  u, 0.35f, 0.63f, 0.83f, 1.7f);
            float p = StrikePulse(u, 0.35f, 0.68f);
            outPose.camKick = {0.004f * p, 0.044f * p, 0.024f * p};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }
        case MeleeMoveId::HeavyRisingGolfSwing: {
            // Step 2: EARTH-RENDING BOTTOM-TO-TOP SKYWARD UPPERCUT!
            // Dips colossal slab LOW near floor (x=-0.42 after PI roll -> pointing down at ground!) -> heaves UP-AND-FORWARD INTO THE SKY (x=-1.92, clear of 1P eye!)
            outPose.rPos  = EvalArc5(base.rPos,  { 0.06f, -0.56f, 0.62f}, {0.24f, -0.22f, 0.82f}, {0.30f,  0.18f, 0.66f}, base.rPos,  u, 0.33f, 0.62f, 0.82f, 1.70f);
            outPose.rRot  = EvalRotArc5(base.rRot,  {-0.42f,  0.20f, 3.04f}, {-1.32f, 0.00f, 3.04f}, {-1.92f,-0.18f, 3.04f}, base.rRot,  u, 0.33f, 0.62f, 0.82f, 1.70f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.34f, -0.58f, 0.48f}, {-0.12f, -0.24f, 0.70f}, {0.06f,  0.08f, 0.56f},
                                {0.24f, 0.22f, 0.28f}, {0.14f, 0.50f, -0.26f}, {0.34f, 0.58f, -0.44f},
                                {-0.84f, -0.78f, -0.14f}, {-0.74f, -0.58f, 0.10f}, {-0.64f, -0.34f, 0.16f},
                                u, 0.33f, 0.62f, 0.82f, 1.70f);
            outPose.rPole = EvalArc5(base.rPole, {0.34f, -0.86f, 0.16f}, {0.76f, -0.36f, 0.18f}, {0.96f,  0.32f,-0.22f}, base.rPole, u, 0.33f, 0.62f, 0.82f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.22f, 0.32f, 0.08f}, {-0.14f, -0.26f, -0.08f}, {-0.20f, -0.28f, -0.05f}, base.torsoEuler, u, 0.33f, 0.62f, 0.82f, 1.75f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, -0.18f, 0.24f, 0.36f, base.rClavElev, u, 0.33f, 0.62f, 0.82f, 1.7f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, -0.16f, 0.20f, 0.30f, base.lClavElev, u, 0.33f, 0.62f, 0.82f, 1.7f);
            float p = StrikePulse(u, 0.33f, 0.66f);
            outPose.camKick = {-0.038f * p, -0.016f * p, -0.012f * p};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }
        case MeleeMoveId::HeavyGuillotineSlam: {
            // Step 3 Finisher: EARTH-SHATTERING PURE 180-deg VERTICAL OVERHEAD GUILLOTINE SLAM!
            // Long tense overhead hoist (t1=0.35) -> crashes STRAIGHT DOWN VERTICALLY through crosshair into the earth!
            outPose.rPos  = EvalArc5(base.rPos,  {0.12f,  0.30f, 0.42f}, {0.04f, -0.24f, 0.80f}, {0.02f, -0.56f, 0.62f}, base.rPos,  u, 0.35f, 0.62f, 0.83f, 1.85f);
            outPose.rRot  = EvalArc5(base.rRot,  {1.30f,  0.00f, 0.00f}, {-1.22f, 0.00f, 0.00f}, {-1.92f, 0.00f, 0.00f}, base.rRot,  u, 0.35f, 0.62f, 0.83f, 1.85f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.08f, 0.18f, 0.42f}, {-0.14f, -0.24f, 0.72f}, {-0.18f, -0.56f, 0.52f},
                                {0.70f, 0.30f, -0.22f}, {0.04f, 0.34f, -0.16f}, {-0.30f, 0.28f, -0.12f},
                                {-0.76f, 0.50f, 0.34f}, {-0.76f, -0.16f, 0.28f}, {-0.66f, -0.78f, -0.14f},
                                u, 0.38f, 0.65f, 0.84f, 1.75f);
            outPose.rPole = EvalArc5(base.rPole, {0.78f,  0.52f, 0.34f}, {0.76f, -0.14f, 0.30f}, {0.66f, -0.78f, -0.14f}, base.rPole, u, 0.38f, 0.65f, 0.84f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.26f, -0.02f, 0.0f}, {0.34f, 0.02f, 0.0f}, {0.28f, 0.02f, 0.0f}, base.torsoEuler, u, 0.38f, 0.65f, 0.84f, 1.85f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.36f, -0.12f, -0.16f, base.rClavElev, u, 0.38f, 0.65f, 0.84f, 1.8f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, 0.34f, -0.12f, -0.16f, base.lClavElev, u, 0.38f, 0.65f, 0.84f, 1.8f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.10f,  0.28f,  0.20f, base.rClavPro,  u, 0.38f, 0.65f, 0.84f, 1.8f);
            outPose.camKick = {(u < 0.38f) ? -0.030f * SmootherStep(0.0f, 0.38f, u) : 0.052f * StrikePulse(u, 0.38f, 0.70f), 0.0f, 0.0f};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }
        case MeleeMoveId::HeavyBatteringThrust: {
            // Heavy hip-braced two-handed battering ram drive straight forward!
            outPose.rPos  = EvalArc5(base.rPos,  {0.34f, -0.36f, 0.28f}, {0.06f, -0.18f, 0.86f}, {0.08f, -0.22f, 0.76f}, base.rPos,  u, 0.28f, 0.56f, 0.76f, 1.90f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot,  u, 0.28f, 0.56f, 0.76f, 1.85f);
            ApplyLeftSupportArc(outPose, base,
                                {0.10f, -0.40f, 0.24f}, {-0.14f, -0.22f, 0.68f}, {-0.12f, -0.26f, 0.62f},
                                {-0.34f, 0.42f, -0.22f}, {-0.48f, 0.34f, -0.18f}, {-0.42f, 0.36f, -0.18f},
                                {-0.76f, -0.80f, -0.48f}, {-0.64f, -0.62f, -0.10f}, {-0.68f, -0.66f, -0.20f},
                                u, 0.28f, 0.56f, 0.76f, 1.80f);
            outPose.rPole = EvalArc5(base.rPole, {0.74f, -0.82f,-0.52f}, {0.60f, -0.58f,-0.08f}, {0.66f, -0.64f,-0.18f}, base.rPole, u, 0.28f, 0.56f, 0.76f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.06f, -0.30f, -0.04f}, {0.18f, 0.28f, 0.06f}, {0.14f, 0.22f, 0.04f}, base.torsoEuler, u, 0.28f, 0.56f, 0.76f, 1.85f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.24f, 0.28f, 0.20f, base.rClavPro, u, 0.28f, 0.56f, 0.76f, 1.8f);
            outPose.lClavPro  = EvalScalar5(base.lClavPro, -0.14f, 0.24f, 0.16f, base.lClavPro, u, 0.28f, 0.56f, 0.76f, 1.8f);
            float p = StrikePulse(u, 0.28f, 0.60f);
            outPose.camKick = {0.022f * p, 0.012f * p, 0.0f};
            outPose.leftHandOnWeaponWeight = 1.0f;
            break;
        }

        // ====================================================================
        // HACKER (2H & 1H) — 3-hit brutal executioner chain: Vertical Chop -> Flat Rib-Hook -> Rising Armor-Ripper!
        // ====================================================================
        case MeleeMoveId::HackerBeheadChop: {
            // Step 1: PURE 180-deg VERTICAL OVERHEAD EXECUTIONER CHOP straight down the crown!
            outPose.rPos  = EvalArc5(base.rPos,  {0.14f,  0.26f, 0.44f}, {0.04f, -0.22f, 0.82f}, {0.02f, -0.54f, 0.60f}, base.rPos,  u, 0.28f, 0.56f, 0.79f, 1.90f);
            outPose.rRot  = EvalArc5(base.rRot,  {1.24f,  0.00f, 0.00f}, {-1.18f, 0.00f, 0.00f}, {-1.90f, 0.00f, 0.00f}, base.rRot,  u, 0.28f, 0.56f, 0.79f, 1.90f);
            if (twoHanded) {
                ApplyLeftSupportArc(outPose, base,
                                    {-0.06f, 0.16f, 0.44f}, {-0.12f, -0.24f, 0.72f}, {-0.16f, -0.54f, 0.52f},
                                    {0.68f, 0.32f, -0.22f}, {0.04f, 0.34f, -0.16f}, {-0.28f, 0.28f, -0.14f},
                                    {-0.74f, 0.46f, 0.34f}, {-0.76f, -0.18f, 0.28f}, {-0.66f, -0.76f, -0.14f},
                                    u, 0.31f, 0.58f, 0.80f, 1.85f);
            } else {
                ApplyLeftSupportArc(outPose, base,
                                    {-0.26f, -0.24f, 0.44f}, {-0.38f, -0.36f, 0.34f}, {-0.34f, -0.42f, 0.36f},
                                    {0.48f, 0.34f, -0.24f}, {0.34f, 0.26f, -0.18f}, {0.24f, 0.24f, -0.14f},
                                    {-0.78f, -0.62f, -0.20f}, {-0.86f, -0.66f, -0.38f}, {-0.82f, -0.74f, -0.34f},
                                    u, 0.31f, 0.58f, 0.80f, 1.75f);
            }
            outPose.rPole = EvalArc5(base.rPole, {0.76f,  0.48f, 0.34f}, {0.74f, -0.14f, 0.30f}, {0.66f, -0.76f, -0.14f}, base.rPole, u, 0.31f, 0.58f, 0.80f, 1.70f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.20f, -0.04f, 0.0f}, {0.26f, 0.04f, 0.0f}, {0.20f, 0.02f, 0.0f}, base.torsoEuler, u, 0.31f, 0.58f, 0.80f, 1.85f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.30f, -0.08f, -0.12f, base.rClavElev, u, 0.31f, 0.58f, 0.80f, 1.8f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, twoHanded ? 0.28f : 0.08f, -0.08f, -0.10f, base.lClavElev, u, 0.31f, 0.58f, 0.80f, 1.8f);
            outPose.camKick = {(u < 0.31f) ? -0.022f * SmootherStep(0.0f, 0.31f, u) : 0.038f * StrikePulse(u, 0.31f, 0.64f), 0.0f, 0.0f};
            outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
            break;
        }
        case MeleeMoveId::HackerBackhandHook: {
            // Step 2: DEAD-FLAT HORIZONTAL RIB-HOOK WRENCH L->R tearing armor plates sideways!
            outPose.rPos  = EvalArc5(base.rPos,  {-0.32f, -0.26f, 0.46f}, {0.08f, -0.26f, 0.80f}, {0.50f, -0.26f, 0.52f}, base.rPos,  u, 0.28f, 0.56f, 0.78f, 1.75f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,  1.40f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.44f, 1.55f}, base.rRot,  u, 0.28f, 0.56f, 0.78f, 1.75f);
            if (twoHanded) {
                ApplyLeftSupportArc(outPose, base,
                                    {-0.46f, -0.28f, 0.40f}, {-0.14f, -0.32f, 0.68f}, {0.22f, -0.34f, 0.48f},
                                    {0.20f, 0.24f, 0.26f}, {0.12f, 0.44f, -0.20f}, {0.24f, 0.56f, -0.38f},
                                    {-0.84f, -0.74f, -0.20f}, {-0.72f, -0.62f, 0.12f}, {-0.60f, -0.44f, 0.16f},
                                    u, 0.28f, 0.56f, 0.78f, 1.75f);
            } else {
                ApplyLeftSupportArc(outPose, base,
                                    {-0.38f, -0.28f, 0.34f}, {-0.26f, -0.32f, 0.44f}, {-0.32f, -0.40f, 0.38f},
                                    {0.42f, 0.32f, -0.22f}, {0.38f, 0.30f, -0.20f}, {0.24f, 0.24f, -0.14f},
                                    {-0.86f, -0.64f, -0.40f}, {-0.74f, -0.68f, -0.22f}, {-0.80f, -0.74f, -0.34f},
                                    u, 0.28f, 0.56f, 0.78f, 1.65f);
            }
            outPose.rPole = EvalArc5(base.rPole, {0.26f, -0.62f, 0.22f}, {0.82f, -0.30f, 0.14f}, {1.06f, -0.44f,-0.34f}, base.rPole, u, 0.28f, 0.56f, 0.78f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.06f, 0.36f, 0.09f}, {0.10f, -0.32f, -0.10f}, {0.06f, -0.36f, -0.06f}, base.torsoEuler, u, 0.28f, 0.56f, 0.78f, 1.75f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, 0.20f, 0.22f, -0.18f, base.rClavPro, u, 0.28f, 0.56f, 0.78f, 1.75f);
            float p = StrikePulse(u, 0.28f, 0.60f);
            outPose.camKick = {0.004f * p, -0.030f * p, -0.018f * p};
            outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
            break;
        }
        case MeleeMoveId::HackerArmourSplitter: {
            // Step 3 Finisher: BRUTAL BOTTOM-TO-TOP BREASTPLATE-RIPPING RISING CLEAVER UPPERCUT (EdgeDot = +1.00!)
            outPose.rPos  = EvalArc5(base.rPos,  {-0.16f, -0.54f, 0.54f}, {0.06f, -0.14f, 0.78f}, {0.22f,  0.20f, 0.64f}, base.rPos,  u, 0.30f, 0.58f, 0.80f, 1.75f);
            outPose.rRot  = EvalRotArc5(base.rRot,  {-0.42f,  0.22f, 3.04f}, {-1.32f, 0.00f, 3.04f}, {-1.92f,-0.20f, 3.04f}, base.rRot,  u, 0.30f, 0.58f, 0.80f, 1.75f);
            if (twoHanded) {
                ApplyLeftSupportArc(outPose, base,
                                    {-0.38f, -0.56f, 0.42f}, {-0.14f, -0.24f, 0.70f}, {0.00f,  0.10f, 0.44f},
                                    {0.24f, 0.22f, 0.28f}, {0.14f, 0.50f, -0.26f}, {0.32f, 0.58f, -0.44f},
                                    {-0.84f, -0.80f, -0.18f}, {-0.72f, -0.58f, 0.14f}, {-0.58f, -0.28f, 0.20f},
                                    u, 0.30f, 0.58f, 0.80f, 1.70f);
            } else {
                ApplyLeftSupportArc(outPose, base,
                                    {-0.26f, -0.32f, 0.44f}, {-0.42f, -0.36f, 0.32f}, {-0.36f, -0.42f, 0.36f},
                                    {0.44f, 0.34f, -0.24f}, {0.30f, 0.20f, -0.18f}, {0.24f, 0.22f, -0.14f},
                                    {-0.76f, -0.66f, -0.22f}, {-0.88f, -0.60f, -0.42f}, {-0.82f, -0.72f, -0.34f},
                                    u, 0.30f, 0.58f, 0.80f, 1.65f);
            }
            outPose.rPole = EvalArc5(base.rPole, {0.36f, -0.84f, 0.16f}, {0.76f, -0.36f, 0.18f}, {0.96f,  0.28f,-0.22f}, base.rPole, u, 0.30f, 0.58f, 0.80f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.18f, 0.28f, 0.08f}, {-0.12f, -0.24f, -0.08f}, {-0.16f, -0.26f, -0.05f}, base.torsoEuler, u, 0.30f, 0.58f, 0.80f, 1.75f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, -0.16f, 0.22f, 0.32f, base.rClavElev, u, 0.30f, 0.58f, 0.80f, 1.7f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro,   0.18f, 0.24f,-0.14f, base.rClavPro,  u, 0.30f, 0.58f, 0.80f, 1.7f);
            float p = StrikePulse(u, 0.30f, 0.62f);
            outPose.camKick = {-0.030f * p, -0.014f * p, -0.010f * p};
            outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
            break;
        }
        case MeleeMoveId::HackerSpikeJab: {
            // Punchy forward spike/cleaver-tip jab straight through armor gaps!
            outPose.rPos  = EvalArc5(base.rPos,  {0.32f, -0.34f, 0.30f}, {0.06f, -0.16f, 0.86f}, {0.08f, -0.20f, 0.76f}, base.rPos,  u, 0.25f, 0.52f, 0.74f, 1.95f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot,  u, 0.25f, 0.52f, 0.74f, 1.90f);
            ApplyLeftSupportArc(outPose, base,
                                twoHanded ? Vec3{0.12f, -0.38f, 0.26f} : Vec3{-0.26f, -0.28f, 0.44f},
                                twoHanded ? Vec3{-0.10f, -0.20f, 0.70f} : Vec3{-0.38f, -0.36f, 0.32f},
                                twoHanded ? Vec3{-0.08f, -0.24f, 0.64f} : Vec3{-0.34f, -0.40f, 0.36f},
                                {0.20f, 0.36f, -0.20f}, {0.10f, 0.28f, -0.16f}, {0.16f, 0.28f, -0.16f},
                                {-0.74f, -0.76f, -0.44f}, {-0.64f, -0.62f, -0.14f}, {-0.72f, -0.68f, -0.24f},
                                u, 0.25f, 0.52f, 0.74f, 1.85f);
            outPose.rPole = EvalArc5(base.rPole, {0.72f, -0.80f,-0.54f}, {0.58f, -0.56f,-0.08f}, {0.64f, -0.62f,-0.18f}, base.rPole, u, 0.25f, 0.52f, 0.74f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.26f, -0.03f}, {0.14f, 0.28f, 0.05f}, {0.10f, 0.20f, 0.03f}, base.torsoEuler, u, 0.25f, 0.52f, 0.74f, 1.90f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.22f, 0.28f, 0.20f, base.rClavPro, u, 0.25f, 0.52f, 0.74f, 1.9f);
            float p = StrikePulse(u, 0.25f, 0.56f);
            outPose.camKick = {0.016f * p, 0.010f * p, 0.0f};
            outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
            break;
        }

        // ====================================================================
        // POLEARM — 4-hit sliding-shaft spear & DEAD-FLAT glaive chain!
        // ====================================================================
        case MeleeMoveId::PolearmSpearThrust: {
            // Step 1: Signature sliding-shaft spear thrust!
            outPose.rPos  = EvalArc5(base.rPos,  {0.34f, -0.36f, 0.28f}, {0.08f, -0.16f, 0.86f}, {0.10f, -0.20f, 0.78f}, base.rPos,  u, 0.24f, 0.52f, 0.74f, 2.05f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot,  u, 0.24f, 0.52f, 0.74f, 2.00f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.08f, -0.26f, 0.66f}, {-0.14f, -0.20f, 0.62f}, {-0.12f, -0.22f, 0.64f},
                                {0.22f, 0.42f, -0.26f}, {0.16f, 0.34f, -0.20f}, {0.18f, 0.36f, -0.22f},
                                {-0.76f, -0.68f, -0.18f}, {-0.72f, -0.66f, -0.22f}, {-0.74f, -0.68f, -0.20f},
                                u, 0.24f, 0.52f, 0.74f, 1.85f);
            outPose.rPole = EvalArc5(base.rPole, {0.74f, -0.82f,-0.56f}, {0.58f, -0.56f,-0.10f}, {0.66f, -0.64f,-0.20f}, base.rPole, u, 0.24f, 0.52f, 0.74f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.05f, -0.28f, -0.04f}, {0.15f, 0.28f, 0.05f}, {0.10f, 0.20f, 0.03f}, base.torsoEuler, u, 0.24f, 0.52f, 0.74f, 1.95f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.22f, 0.30f, 0.22f, base.rClavPro, u, 0.24f, 0.52f, 0.74f, 1.9f);
            outPose.lClavPro  = EvalScalar5(base.lClavPro,  0.18f, 0.14f, 0.16f, base.lClavPro, u, 0.24f, 0.52f, 0.74f, 1.7f);
            outPose.leftHandOnWeaponWeight = 1.0f;
            outPose.leftHandSlideY = EvalScalar5(0.0f, 0.38f, -2.20f, -1.80f, 0.0f, u, 0.24f, 0.52f, 0.74f, 2.05f);
            float p = StrikePulse(u, 0.24f, 0.56f);
            outPose.camKick = {0.015f * p, 0.008f * p, 0.0f};
            break;
        }
        case MeleeMoveId::PolearmWideGlaiveR: {
            // Step 2: DEAD-FLAT WIDE HORIZONTAL GLAIVE SWEEP R->L across chest plane!
            outPose.rPos  = EvalArc5(base.rPos,  {0.40f, -0.26f, 0.40f}, {0.06f, -0.26f, 0.78f}, {-0.34f, -0.26f, 0.52f}, base.rPos,  u, 0.28f, 0.56f, 0.78f, 1.75f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,-1.32f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f,  1.34f,-1.55f}, base.rRot,  u, 0.28f, 0.56f, 0.78f, 1.75f);
            ApplyLeftSupportArc(outPose, base,
                                {0.20f, -0.26f, 0.50f}, {-0.26f, -0.28f, 0.64f}, {-0.50f, -0.32f, 0.42f},
                                {0.22f, 0.52f, -0.34f}, {0.12f, 0.38f, 0.06f}, {0.16f, 0.20f, 0.26f},
                                {-0.62f, -0.58f, 0.14f}, {-0.78f, -0.62f, 0.06f}, {-0.86f, -0.76f, -0.24f},
                                u, 0.28f, 0.56f, 0.78f, 1.75f);
            outPose.rPole = EvalArc5(base.rPole, {1.06f, -0.40f,-0.38f}, {0.68f, -0.40f, 0.24f}, { 0.26f, -0.80f, 0.20f}, base.rPole, u, 0.28f, 0.56f, 0.78f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.38f, -0.09f}, {0.10f, 0.36f, 0.10f}, {0.06f, 0.40f, 0.06f}, base.torsoEuler, u, 0.28f, 0.56f, 0.78f, 1.80f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.22f, 0.26f, 0.18f, base.rClavPro, u, 0.28f, 0.56f, 0.78f, 1.8f);
            outPose.leftHandOnWeaponWeight = 1.0f;
            outPose.leftHandSlideY = EvalScalar5(0.0f, 0.45f, 0.70f, 0.40f, 0.0f, u, 0.28f, 0.56f, 0.78f, 1.65f);
            float p = StrikePulse(u, 0.28f, 0.60f);
            outPose.camKick = {0.0f, 0.028f * p, 0.016f * p};
            break;
        }
        case MeleeMoveId::PolearmReverseSweepL: {
            // Step 3: DEAD-FLAT REVERSE HORIZONTAL GLAIVE SWEEP L->R!
            outPose.rPos  = EvalArc5(base.rPos,  {-0.30f, -0.26f, 0.46f}, {0.08f, -0.26f, 0.78f}, {0.42f, -0.26f, 0.52f}, base.rPos,  u, 0.27f, 0.55f, 0.77f, 1.75f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,  1.30f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.34f, 1.55f}, base.rRot,  u, 0.27f, 0.55f, 0.77f, 1.75f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.48f, -0.34f, 0.40f}, {-0.18f, -0.30f, 0.66f}, {0.22f, -0.34f, 0.48f},
                                {0.18f, 0.22f, 0.28f}, {0.14f, 0.42f, -0.18f}, {0.24f, 0.56f, -0.38f},
                                {-0.86f, -0.74f, -0.22f}, {-0.74f, -0.62f, 0.10f}, {-0.60f, -0.48f, 0.16f},
                                u, 0.27f, 0.55f, 0.77f, 1.75f);
            outPose.rPole = EvalArc5(base.rPole, {0.26f, -0.68f, 0.22f}, {0.82f, -0.32f, 0.16f}, {1.06f, -0.40f,-0.34f}, base.rPole, u, 0.27f, 0.55f, 0.77f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.06f, 0.38f, 0.09f}, {0.10f, -0.34f, -0.10f}, {0.06f, -0.36f, -0.06f}, base.torsoEuler, u, 0.27f, 0.55f, 0.77f, 1.80f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, 0.20f, 0.22f, -0.18f, base.rClavPro, u, 0.27f, 0.55f, 0.77f, 1.8f);
            outPose.leftHandOnWeaponWeight = 1.0f;
            outPose.leftHandSlideY = EvalScalar5(0.0f, 0.45f, 0.65f, 0.35f, 0.0f, u, 0.27f, 0.55f, 0.77f, 1.65f);
            float p = StrikePulse(u, 0.27f, 0.59f);
            outPose.camKick = {0.008f * p, -0.026f * p, -0.020f * p};
            break;
        }
        case MeleeMoveId::PolearmOverheadSmash: {
            // Step 4 Finisher: Pure vertical overhead halberd crushing smash (offset slightly outside right shoulder so long rear shaft clears torso!)
            outPose.rPos  = EvalArc5(base.rPos,  {0.24f,  0.24f, 0.48f}, {0.16f, -0.22f, 0.78f}, {0.14f, -0.48f, 0.62f}, base.rPos,  u, 0.27f, 0.55f, 0.78f, 1.90f);
            outPose.rRot  = EvalArc5(base.rRot,  {1.06f,  0.00f, 0.14f}, {-1.05f, 0.00f, 0.16f}, {-1.60f, 0.00f, 0.16f}, base.rRot,  u, 0.27f, 0.55f, 0.78f, 1.90f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.06f, 0.16f, 0.46f}, {-0.14f, -0.24f, 0.70f}, {-0.18f, -0.54f, 0.50f},
                                {0.68f, 0.32f, -0.24f}, {0.06f, 0.34f, -0.16f}, {-0.28f, 0.28f, -0.14f},
                                {-0.76f, 0.48f, 0.34f}, {-0.76f, -0.16f, 0.28f}, {-0.66f, -0.76f, -0.14f},
                                u, 0.30f, 0.57f, 0.79f, 1.90f);
            outPose.rPole = EvalArc5(base.rPole, {0.76f,  0.48f, 0.34f}, {0.74f, -0.14f, 0.30f}, {0.66f, -0.76f, -0.14f}, base.rPole, u, 0.30f, 0.57f, 0.79f, 1.70f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.22f, -0.06f, 0.0f}, {0.26f, 0.06f, 0.0f}, {0.20f, 0.04f, 0.0f}, base.torsoEuler, u, 0.30f, 0.57f, 0.79f, 1.90f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.30f, -0.08f, -0.12f, base.rClavElev, u, 0.30f, 0.57f, 0.79f, 1.8f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, 0.28f, -0.08f, -0.12f, base.lClavElev, u, 0.30f, 0.57f, 0.79f, 1.8f);
            outPose.leftHandOnWeaponWeight = 1.0f;
            outPose.leftHandSlideY = EvalScalar5(0.0f, 0.30f, -0.75f, -0.45f, 0.0f, u, 0.30f, 0.57f, 0.79f, 1.90f);
            outPose.camKick = {(u < 0.30f) ? -0.020f * SmootherStep(0.0f, 0.30f, u) : 0.036f * StrikePulse(u, 0.30f, 0.64f), 0.0f, 0.0f};
            break;
        }

        // ====================================================================
        // BLUNT — 3-hit percussive: Dead-Flat Bat Swing -> Riot Sternum Jab -> Pure Vertical Skull Bash!
        // ====================================================================
        case MeleeMoveId::BluntTempleCrack: {
            // Step 1: DEAD-FLAT HORIZONTAL BASEBALL-BAT HOME-RUN SWING R->L at jaw height!
            outPose.rPos  = EvalArc5(base.rPos,  {0.48f, -0.20f, 0.38f}, {0.06f, -0.20f, 0.80f}, {-0.40f, -0.20f, 0.50f}, base.rPos,  u, 0.26f, 0.54f, 0.76f, 1.80f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,-1.40f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f,  1.44f,-1.55f}, base.rRot,  u, 0.26f, 0.54f, 0.76f, 1.80f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.24f, -0.26f, 0.44f}, {-0.38f, -0.34f, 0.34f}, {-0.32f, -0.40f, 0.38f},
                                {0.52f, 0.34f, -0.22f}, {0.36f, 0.26f, -0.18f}, {0.26f, 0.24f, -0.14f},
                                {-0.74f, -0.66f, -0.20f}, {-0.86f, -0.62f, -0.40f}, {-0.80f, -0.72f, -0.34f},
                                u, 0.26f, 0.54f, 0.76f, 1.65f);
            outPose.rPole = EvalArc5(base.rPole, {1.02f, -0.36f,-0.36f}, {0.66f, -0.40f, 0.24f}, { 0.28f, -0.78f, 0.18f}, base.rPole, u, 0.26f, 0.54f, 0.76f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.34f, -0.08f}, {0.10f, 0.34f, 0.09f}, {0.06f, 0.36f, 0.05f}, base.torsoEuler, u, 0.26f, 0.54f, 0.76f, 1.80f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.04f, 0.02f, -0.04f, base.rClavElev, u, 0.26f, 0.54f, 0.76f, 1.7f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.22f,  0.26f,  0.18f, base.rClavPro,  u, 0.26f, 0.54f, 0.76f, 1.7f);
            float p = StrikePulse(u, 0.26f, 0.58f);
            outPose.camKick = {0.002f * p, 0.028f * p, 0.016f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::BluntBackhandSnap: {
            // Step 2: Crisp forward riot-baton sternum poke straight down the center!
            outPose.rPos  = EvalArc5(base.rPos,  {0.32f, -0.32f, 0.28f}, {0.06f, -0.16f, 0.86f}, {0.08f, -0.20f, 0.76f}, base.rPos,  u, 0.22f, 0.49f, 0.72f, 2.00f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot,  u, 0.22f, 0.49f, 0.72f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.22f, -0.22f, 0.46f}, {-0.34f, -0.30f, 0.34f}, {-0.30f, -0.38f, 0.38f},
                                {0.58f, 0.36f, -0.22f}, {0.42f, 0.26f, -0.18f}, {0.26f, 0.24f, -0.14f},
                                {-0.72f, -0.66f, -0.18f}, {-0.84f, -0.64f, -0.38f}, {-0.80f, -0.74f, -0.34f},
                                u, 0.22f, 0.49f, 0.72f, 1.70f);
            outPose.rPole = EvalArc5(base.rPole, {0.72f, -0.80f,-0.54f}, {0.56f, -0.56f,-0.08f}, {0.64f, -0.62f,-0.18f}, base.rPole, u, 0.22f, 0.49f, 0.72f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.26f, -0.03f}, {0.14f, 0.28f, 0.05f}, {0.10f, 0.20f, 0.03f}, base.torsoEuler, u, 0.22f, 0.49f, 0.72f, 1.90f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.20f, 0.28f, 0.20f, base.rClavPro, u, 0.22f, 0.49f, 0.72f, 1.9f);
            float p = StrikePulse(u, 0.22f, 0.54f);
            outPose.camKick = {0.014f * p, 0.008f * p, 0.0f};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::BluntSkullBash: {
            // Step 3 Finisher: Bone-rattling PURE 180-deg VERTICAL OVERHEAD SKULL BASH!
            outPose.rPos  = EvalArc5(base.rPos,  {0.14f,  0.26f, 0.44f}, {0.04f, -0.22f, 0.80f}, {0.02f, -0.54f, 0.58f}, base.rPos,  u, 0.26f, 0.54f, 0.78f, 1.95f);
            outPose.rRot  = EvalArc5(base.rRot,  {1.22f,  0.00f, 0.00f}, {-1.16f, 0.00f, 0.00f}, {-1.88f, 0.00f, 0.00f}, base.rRot,  u, 0.26f, 0.54f, 0.78f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.24f, -0.22f, 0.44f}, {-0.36f, -0.34f, 0.34f}, {-0.32f, -0.40f, 0.38f},
                                {0.54f, 0.34f, -0.22f}, {0.38f, 0.28f, -0.18f}, {0.26f, 0.24f, -0.14f},
                                {-0.76f, -0.62f, -0.20f}, {-0.84f, -0.66f, -0.36f}, {-0.80f, -0.74f, -0.34f},
                                u, 0.29f, 0.56f, 0.78f, 1.75f);
            outPose.rPole = EvalArc5(base.rPole, {0.76f,  0.46f, 0.34f}, {0.74f, -0.16f, 0.30f}, {0.66f, -0.74f, -0.14f}, base.rPole, u, 0.29f, 0.56f, 0.78f, 1.70f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.18f, -0.04f, 0.0f}, {0.26f, 0.04f, 0.0f}, {0.20f, 0.02f, 0.0f}, base.torsoEuler, u, 0.29f, 0.56f, 0.78f, 1.90f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.28f, -0.08f, -0.12f, base.rClavElev, u, 0.29f, 0.56f, 0.78f, 1.8f);
            outPose.camKick = {(u < 0.29f) ? -0.020f * SmootherStep(0.0f, 0.29f, u) : 0.036f * StrikePulse(u, 0.29f, 0.62f), 0.0f, 0.0f};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::BluntBatonJab: {
            // Riot-baton sternum poke straight forward!
            outPose.rPos  = EvalArc5(base.rPos,  {0.32f, -0.32f, 0.28f}, {0.06f, -0.16f, 0.86f}, {0.08f, -0.20f, 0.76f}, base.rPos,  u, 0.23f, 0.50f, 0.72f, 2.00f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot,  u, 0.23f, 0.50f, 0.72f, 1.95f);
            ApplyLeftSupportArc(outPose, base,
                                {-0.22f, -0.22f, 0.46f}, {-0.34f, -0.30f, 0.34f}, {-0.30f, -0.38f, 0.38f},
                                {0.58f, 0.36f, -0.22f}, {0.42f, 0.26f, -0.18f}, {0.26f, 0.24f, -0.14f},
                                {-0.72f, -0.66f, -0.18f}, {-0.84f, -0.64f, -0.38f}, {-0.80f, -0.74f, -0.34f},
                                u, 0.23f, 0.50f, 0.72f, 1.70f);
            outPose.rPole = EvalArc5(base.rPole, {0.72f, -0.80f,-0.54f}, {0.56f, -0.56f,-0.08f}, {0.64f, -0.62f,-0.18f}, base.rPole, u, 0.23f, 0.50f, 0.72f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.26f, -0.03f}, {0.14f, 0.28f, 0.05f}, {0.10f, 0.20f, 0.03f}, base.torsoEuler, u, 0.23f, 0.50f, 0.72f, 1.90f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.20f, 0.28f, 0.20f, base.rClavPro, u, 0.23f, 0.50f, 0.72f, 1.9f);
            float p = StrikePulse(u, 0.23f, 0.54f);
            outPose.camKick = {0.014f * p, 0.008f * p, 0.0f};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }

        // ====================================================================
        // UNARMED — 4-hit martial arts boxing chain + Flying Jump Kick!
        // ====================================================================
        case MeleeMoveId::UnarmedLeftJab: {
            // Step 1: Lightning left jab with right hand high on jaw guard!
            outPose.isLeftHandStrike = true;
            outPose.lPos  = EvalArc5(base.lPos,  {-0.26f, -0.26f, 0.30f}, {-0.04f, -0.12f, 0.80f}, {-0.10f, -0.22f, 0.62f}, base.lPos,  u, 0.20f, 0.48f, 0.72f, 1.95f);
            outPose.lRot  = EvalArc5(base.lRot,  { 0.35f,  0.38f,-0.20f}, { 0.06f,  0.04f,-1.32f}, { 0.12f,  0.10f,-0.90f}, base.lRot,  u, 0.20f, 0.48f, 0.72f, 2.05f);
            outPose.rPos  = EvalArc5(base.rPos,  { 0.20f, -0.24f, 0.42f}, { 0.26f, -0.28f, 0.36f}, { 0.24f, -0.34f, 0.38f}, base.rPos,  u, 0.20f, 0.48f, 0.72f, 1.55f);
            outPose.lPole = EvalArc5(base.lPole, {-0.66f, -0.80f,-0.36f}, {-0.76f, -0.34f,-0.20f}, {-0.70f, -0.70f,-0.30f}, base.lPole, u, 0.20f, 0.48f, 0.72f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.02f, 0.14f, 0.0f}, {0.08f, -0.26f, -0.06f}, {0.04f, -0.18f, -0.03f}, base.torsoEuler, u, 0.20f, 0.48f, 0.72f, 1.85f);
            outPose.lClavPro  = EvalScalar5(base.lClavPro, -0.08f, 0.28f, 0.16f, base.lClavPro, u, 0.20f, 0.48f, 0.72f, 1.8f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, 0.04f, 0.16f, 0.08f, base.lClavElev, u, 0.20f, 0.48f, 0.72f, 1.8f);
            float p = StrikePulse(u, 0.20f, 0.50f);
            outPose.camKick = {0.008f * p, -0.012f * p, -0.008f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedRightCross: {
            // Step 2: Explosive full-torque right cross!
            outPose.rPos  = EvalArc5(base.rPos,  { 0.32f, -0.24f, 0.28f}, { 0.02f, -0.11f, 0.86f}, {-0.02f, -0.20f, 0.68f}, base.rPos,  u, 0.23f, 0.51f, 0.74f, 2.15f);
            outPose.rRot  = EvalArc5(base.rRot,  { 0.40f, -0.45f, 0.20f}, { 0.06f, -0.10f, 1.38f}, { 0.10f, -0.14f, 0.95f}, base.rRot,  u, 0.23f, 0.51f, 0.74f, 2.15f);
            outPose.lPos  = EvalArc5(base.lPos,  {-0.18f, -0.22f, 0.42f}, {-0.28f, -0.28f, 0.34f}, {-0.26f, -0.34f, 0.36f}, base.lPos,  u, 0.23f, 0.51f, 0.74f, 1.60f);
            outPose.rPole = EvalArc5(base.rPole, { 0.66f, -0.80f,-0.36f}, { 0.78f, -0.30f,-0.18f}, { 0.72f, -0.70f,-0.30f}, base.rPole, u, 0.23f, 0.51f, 0.74f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.03f, -0.26f, -0.05f}, {0.12f, 0.34f, 0.08f}, {0.08f, 0.26f, 0.05f}, base.torsoEuler, u, 0.23f, 0.51f, 0.74f, 1.90f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.18f, 0.30f, 0.20f, base.rClavPro, u, 0.23f, 0.51f, 0.74f, 1.9f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.04f, 0.18f, 0.10f, base.rClavElev, u, 0.23f, 0.51f, 0.74f, 1.9f);
            float p = StrikePulse(u, 0.23f, 0.54f);
            outPose.camKick = {0.012f * p, 0.018f * p, 0.012f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedLeftHook: {
            // Step 3: Whipping left hook curling horizontally straight across the temple!
            outPose.isLeftHandStrike = true;
            outPose.lPos  = EvalArc5(base.lPos,  {-0.42f, -0.22f, 0.42f}, {-0.04f, -0.14f, 0.76f}, { 0.24f, -0.20f, 0.56f}, base.lPos,  u, 0.24f, 0.52f, 0.75f, 1.85f);
            outPose.lRot  = EvalArc5(base.lRot,  { 0.26f,  0.64f,-0.46f}, { 0.14f, -0.36f,-1.44f}, { 0.18f, -0.72f,-1.18f}, base.lRot,  u, 0.24f, 0.52f, 0.75f, 2.05f);
            outPose.rPos  = EvalArc5(base.rPos,  { 0.18f, -0.20f, 0.44f}, { 0.26f, -0.24f, 0.36f}, { 0.24f, -0.32f, 0.40f}, base.rPos,  u, 0.24f, 0.52f, 0.75f, 1.60f);
            outPose.lPole = EvalArc5(base.lPole, {-0.96f, -0.20f,-0.24f}, {-0.88f,  0.12f, 0.18f}, {-0.62f, -0.24f, 0.34f}, base.lPole, u, 0.24f, 0.52f, 0.75f, 1.70f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, 0.28f, 0.06f}, {0.10f, -0.34f, -0.09f}, {0.06f, -0.28f, -0.05f}, base.torsoEuler, u, 0.24f, 0.52f, 0.75f, 1.90f);
            outPose.lClavPro  = EvalScalar5(base.lClavPro, -0.18f, 0.28f, 0.18f, base.lClavPro, u, 0.24f, 0.52f, 0.75f, 1.8f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, 0.12f, 0.20f, 0.10f, base.lClavElev, u, 0.24f, 0.52f, 0.75f, 1.8f);
            float p = StrikePulse(u, 0.24f, 0.56f);
            outPose.camKick = {0.008f * p, -0.024f * p, -0.018f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedUppercut: {
            // Step 4 Finisher: Deep hip dip -> thunderous rising shovel uppercut under the chin!
            outPose.rPos  = EvalArc5(base.rPos,  { 0.26f, -0.56f, 0.32f}, { 0.08f, -0.20f, 0.74f}, { 0.04f,  0.10f, 0.78f}, base.rPos,  u, 0.26f, 0.56f, 0.76f, 2.05f);
            outPose.rRot  = EvalArc5(base.rRot,  {-0.38f, -0.20f, 0.15f}, { 0.56f, -0.16f, 0.28f}, { 1.28f, -0.14f, 0.35f}, base.rRot,  u, 0.26f, 0.56f, 0.76f, 2.05f);
            outPose.lPos  = EvalArc5(base.lPos,  {-0.18f, -0.22f, 0.44f}, {-0.26f, -0.24f, 0.38f}, {-0.24f, -0.32f, 0.40f}, base.lPos,  u, 0.26f, 0.56f, 0.76f, 1.60f);
            outPose.rPole = EvalArc5(base.rPole, { 0.55f, -0.95f,-0.35f}, { 0.45f, -0.85f, 0.15f}, { 0.40f, -0.68f, 0.35f}, base.rPole, u, 0.26f, 0.56f, 0.76f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.16f, -0.24f, -0.10f}, {-0.12f, 0.24f, 0.08f}, {-0.08f, 0.18f, 0.06f}, base.torsoEuler, u, 0.26f, 0.56f, 0.76f, 1.85f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, -0.16f, 0.20f, 0.26f, base.rClavElev, u, 0.26f, 0.56f, 0.76f, 1.8f);
            float p = StrikePulse(u, 0.26f, 0.60f);
            outPose.camKick = {-0.024f * p, 0.014f * p, 0.010f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedJumpKick: {
            // Lv 30+ / Airborne: Dying-Light / Kenshi Flying Right-Leg Jump Kick with splayed counter-balanced arms!
            outPose.showJumpKickLeg = true;
            outPose.kickKneePole = {0.22f, 0.92f, 0.12f};
            outPose.kickLegPos = EvalArc5({0.24f, -0.78f, 0.44f}, {0.20f, -0.52f, 0.56f}, {0.06f, -0.40f, 0.76f}, {0.08f, -0.44f, 0.72f}, {0.22f, -0.78f, 0.44f}, u, 0.18f, 0.48f, 0.76f, 1.85f);
            outPose.kickLegRot = EvalArc5({-0.45f,-0.25f, 0.10f}, {-0.25f,-0.22f, 0.12f}, {0.18f, -0.28f, 0.14f}, {0.05f, -0.22f, 0.10f}, {-0.45f,-0.25f, 0.10f}, u, 0.18f, 0.48f, 0.76f, 1.80f);
            outPose.rPos = EvalArc5(base.rPos, {0.42f, -0.22f, 0.46f}, {0.48f, -0.12f, 0.42f}, {0.42f, -0.22f, 0.48f}, base.rPos, u, 0.18f, 0.48f, 0.76f, 1.65f);
            outPose.lPos = EvalArc5(base.lPos, {-0.42f,-0.22f, 0.46f}, {-0.48f,-0.12f, 0.42f}, {-0.42f,-0.22f, 0.48f}, base.lPos, u, 0.18f, 0.48f, 0.76f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.20f, 0.10f, -0.06f}, {-0.28f, 0.18f, -0.10f}, {-0.16f, 0.10f, -0.04f}, base.torsoEuler, u, 0.18f, 0.48f, 0.76f, 1.65f);
            float p = StrikePulse(u, 0.18f, 0.52f);
            outPose.camKick = {-0.022f * p, 0.010f * p, -0.016f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }

        // ---- SKILL-UNLOCKED MARTIAL ARTS TECHNIQUES (EXACT VANILLA KENSHI LEVELS!) ----
        case MeleeMoveId::UnarmedBadPunch: {
            // Lv 0-19 (ma badpunch): Telegraphed, clumsy amateur wide haymaker swing (left arm flails slightly!)
            outPose.rPos  = EvalArc5(base.rPos,  { 0.44f, -0.30f, 0.28f}, { 0.06f, -0.18f, 0.74f}, {-0.20f, -0.34f, 0.54f}, base.rPos,  u, 0.29f, 0.56f, 0.78f, 1.65f);
            outPose.rRot  = EvalArc5(base.rRot,  { 0.18f, -0.62f, 0.42f}, { 0.08f,  0.22f, 1.12f}, {-0.14f,  0.54f, 0.90f}, base.rRot,  u, 0.29f, 0.56f, 0.78f, 1.65f);
            outPose.lPos  = EvalArc5(base.lPos,  {-0.22f, -0.44f, 0.36f}, {-0.38f, -0.48f, 0.30f}, {-0.30f, -0.50f, 0.34f}, base.lPos,  u, 0.29f, 0.56f, 0.78f, 1.50f);
            outPose.rPole = EvalArc5(base.rPole, { 0.96f, -0.42f,-0.32f}, { 0.88f, -0.28f, 0.16f}, { 0.54f, -0.72f, 0.22f}, base.rPole, u, 0.29f, 0.56f, 0.78f, 1.55f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.06f, -0.30f, -0.10f}, {0.14f, 0.34f, 0.12f}, {0.10f, 0.28f, 0.08f}, base.torsoEuler, u, 0.29f, 0.56f, 0.78f, 1.70f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.20f, 0.26f, 0.16f, base.rClavPro, u, 0.29f, 0.56f, 0.78f, 1.7f);
            float p = StrikePulse(u, 0.29f, 0.60f);
            outPose.camKick = {0.010f * p, 0.018f * p, 0.016f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedLowKick: {
            // Lv 5+ (ma kicklow): Snapping low right-leg shin/knee sweeping kick with high defensive fists!
            outPose.showJumpKickLeg = true;
            outPose.kickKneePole = {0.68f, 0.55f, 0.35f};
            outPose.kickLegPos = EvalArc5({0.28f, -0.82f, 0.42f}, {0.34f, -0.66f, 0.52f}, {0.04f, -0.48f, 0.96f}, {-0.14f, -0.56f, 0.82f}, {0.26f, -0.82f, 0.42f}, u, 0.24f, 0.54f, 0.76f, 1.85f);
            outPose.kickLegRot = EvalArc5({-0.55f,-0.15f, 0.10f}, {-0.38f, 0.15f, 0.16f}, {-0.12f,-0.25f, 0.22f}, {-0.22f,-0.32f, 0.14f}, {-0.55f,-0.15f, 0.10f}, u, 0.24f, 0.54f, 0.76f, 1.75f);
            outPose.rPos = EvalArc5(base.rPos, {0.22f, -0.22f, 0.46f}, {0.34f, -0.24f, 0.40f}, {0.26f, -0.32f, 0.42f}, base.rPos, u, 0.24f, 0.54f, 0.76f, 1.60f);
            outPose.lPos = EvalArc5(base.lPos, {-0.22f,-0.20f, 0.48f}, {-0.26f,-0.18f, 0.46f}, {-0.24f,-0.28f, 0.44f}, base.lPos, u, 0.24f, 0.54f, 0.76f, 1.60f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, -0.14f, -0.06f}, {-0.08f, 0.24f, -0.14f}, {-0.04f, 0.16f, -0.08f}, base.torsoEuler, u, 0.24f, 0.54f, 0.76f, 1.70f);
            float p = StrikePulse(u, 0.24f, 0.58f);
            outPose.camKick = {-0.010f * p, 0.014f * p, -0.016f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedPalmStrike: {
            // Lv 15+ (ma shotei L): Razor-crisp open-palm left Shotei karate thrust straight into sternum!
            outPose.isLeftHandStrike = true;
            outPose.lPos  = EvalArc5(base.lPos,  {-0.28f, -0.32f, 0.28f}, {-0.02f, -0.14f, 0.80f}, {-0.06f, -0.18f, 0.68f}, base.lPos,  u, 0.22f, 0.50f, 0.74f, 2.00f);
            outPose.lRot  = EvalArc5(base.lRot,  { 0.48f,  0.34f,-0.22f}, { 0.82f,  0.04f,-0.18f}, { 0.64f,  0.08f,-0.14f}, base.lRot,  u, 0.22f, 0.50f, 0.74f, 1.95f);
            outPose.rPos  = EvalArc5(base.rPos,  { 0.26f, -0.28f, 0.42f}, { 0.30f, -0.32f, 0.32f}, { 0.26f, -0.36f, 0.36f}, base.rPos,  u, 0.22f, 0.50f, 0.74f, 1.60f);
            outPose.lPole = EvalArc5(base.lPole, {-0.64f, -0.84f,-0.42f}, {-0.68f, -0.46f,-0.12f}, {-0.68f, -0.68f,-0.24f}, base.lPole, u, 0.22f, 0.50f, 0.74f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.03f, 0.22f, 0.04f}, {0.10f, -0.30f, -0.06f}, {0.06f, -0.22f, -0.03f}, base.torsoEuler, u, 0.22f, 0.50f, 0.74f, 1.85f);
            outPose.lClavPro  = EvalScalar5(base.lClavPro, -0.16f, 0.30f, 0.20f, base.lClavPro, u, 0.22f, 0.50f, 0.74f, 1.85f);
            float p = StrikePulse(u, 0.22f, 0.54f);
            outPose.camKick = {0.012f * p, -0.016f * p, -0.010f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedDoubleStrike: {
            // Lv 25+ (ma Double strike — 2-HIT!): Blistering Left-Palm Snap -> Right-Knifehand Cross Chop!
            outPose.isLeftHandStrike = (u < 0.48f);
            outPose.lPos  = EvalArc7(base.lPos,  {-0.28f,-0.28f, 0.30f}, {-0.02f,-0.14f, 0.76f}, {-0.24f,-0.26f, 0.40f}, {-0.30f,-0.32f, 0.34f}, {-0.26f,-0.34f, 0.38f}, base.lPos, u, 0.16f, 0.34f, 0.50f, 0.70f, 0.85f, 1.50f);
            outPose.lRot  = EvalArc7(base.lRot,  { 0.44f, 0.32f,-0.22f}, { 0.76f, 0.04f,-0.26f}, { 0.34f, 0.28f,-0.18f}, { 0.28f, 0.24f,-0.16f}, { 0.24f, 0.22f,-0.14f}, base.lRot, u, 0.16f, 0.34f, 0.50f, 0.70f, 0.85f, 1.55f);
            outPose.rPos  = EvalArc7(base.rPos,  { 0.24f,-0.24f, 0.42f}, { 0.30f,-0.26f, 0.36f}, { 0.32f,-0.20f, 0.42f}, { 0.02f,-0.16f, 0.72f}, {-0.14f,-0.26f, 0.56f}, base.rPos, u, 0.16f, 0.34f, 0.50f, 0.70f, 0.85f, 1.45f);
            outPose.rRot  = EvalArc7(base.rRot,  { 0.36f,-0.26f, 0.18f}, { 0.40f,-0.36f, 0.22f}, { 0.46f,-0.50f,-0.20f}, { 0.12f, 0.22f, 1.14f}, { 0.10f, 0.34f, 0.88f}, base.rRot, u, 0.16f, 0.34f, 0.50f, 0.70f, 0.85f, 1.55f);
            outPose.lPole = EvalArc7(base.lPole, {-0.68f,-0.80f,-0.36f}, {-0.72f,-0.42f,-0.14f}, {-0.74f,-0.72f,-0.32f}, {-0.76f,-0.74f,-0.34f}, {-0.74f,-0.74f,-0.34f}, base.lPole, u, 0.16f, 0.34f, 0.50f, 0.70f, 0.85f, 1.60f);
            outPose.rPole = EvalArc7(base.rPole, { 0.70f,-0.76f,-0.34f}, { 0.74f,-0.74f,-0.38f}, { 0.92f,-0.38f,-0.36f}, { 0.74f,-0.34f, 0.14f}, { 0.56f,-0.66f, 0.16f}, base.rPole, u, 0.16f, 0.34f, 0.50f, 0.70f, 0.85f, 1.60f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {0.03f, 0.18f, 0.04f}, {0.09f, -0.26f, -0.06f}, {0.05f, -0.28f, -0.05f}, {0.11f, 0.34f, 0.08f}, {0.06f, 0.24f, 0.04f}, base.torsoEuler, u, 0.16f, 0.34f, 0.50f, 0.70f, 0.85f, 1.75f);
            float p1 = StrikePulse(u, 0.16f, 0.38f);
            float p2 = StrikePulse(u, 0.50f, 0.74f);
            outPose.camKick = {0.010f * (p1 + p2), -0.014f * p1 + 0.020f * p2, -0.010f * p1 + 0.016f * p2};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedDoublePunch: {
            // Lv 35+ (ma Double punch mid / Chudan — 2-HIT!): Explosive twin karate Chudan-zuki midsection punches!
            outPose.isLeftHandStrike = (u < 0.48f);
            outPose.lPos  = EvalArc7(base.lPos,  {-0.28f,-0.30f, 0.28f}, {-0.02f,-0.16f, 0.80f}, {-0.26f,-0.30f, 0.34f}, {-0.28f,-0.32f, 0.30f}, {-0.24f,-0.34f, 0.36f}, base.lPos, u, 0.15f, 0.33f, 0.48f, 0.69f, 0.84f, 1.80f);
            outPose.lRot  = EvalArc7(base.lRot,  { 0.36f, 0.34f,-0.22f}, { 0.08f, 0.04f,-1.24f}, { 0.28f, 0.24f,-0.46f}, { 0.32f, 0.26f,-0.24f}, { 0.26f, 0.22f,-0.18f}, base.lRot, u, 0.15f, 0.33f, 0.48f, 0.69f, 0.84f, 1.80f);
            outPose.rPos  = EvalArc7(base.rPos,  { 0.26f,-0.28f, 0.36f}, { 0.32f,-0.32f, 0.28f}, { 0.32f,-0.30f, 0.28f}, { 0.02f,-0.16f, 0.82f}, { 0.04f,-0.22f, 0.66f}, base.rPos, u, 0.15f, 0.33f, 0.48f, 0.69f, 0.84f, 1.80f);
            outPose.rRot  = EvalArc7(base.rRot,  { 0.36f,-0.30f, 0.18f}, { 0.42f,-0.40f, 0.22f}, { 0.42f,-0.42f, 0.22f}, { 0.08f,-0.08f, 1.30f}, { 0.12f,-0.12f, 0.90f}, base.rRot, u, 0.15f, 0.33f, 0.48f, 0.69f, 0.84f, 1.80f);
            outPose.lPole = EvalArc7(base.lPole, {-0.66f,-0.82f,-0.38f}, {-0.72f,-0.42f,-0.16f}, {-0.70f,-0.78f,-0.36f}, {-0.72f,-0.78f,-0.36f}, {-0.72f,-0.76f,-0.34f}, base.lPole, u, 0.15f, 0.33f, 0.48f, 0.69f, 0.84f, 1.65f);
            outPose.rPole = EvalArc7(base.rPole, { 0.68f,-0.80f,-0.38f}, { 0.68f,-0.82f,-0.44f}, { 0.68f,-0.82f,-0.44f}, { 0.74f,-0.36f,-0.14f}, { 0.70f,-0.68f,-0.28f}, base.rPole, u, 0.15f, 0.33f, 0.48f, 0.69f, 0.84f, 1.65f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {0.03f, 0.20f, 0.04f}, {0.10f, -0.28f, -0.06f}, {0.05f, -0.26f, -0.04f}, {0.12f, 0.34f, 0.08f}, {0.06f, 0.22f, 0.04f}, base.torsoEuler, u, 0.15f, 0.33f, 0.48f, 0.69f, 0.84f, 1.80f);
            float p1 = StrikePulse(u, 0.15f, 0.36f);
            float p2 = StrikePulse(u, 0.48f, 0.72f);
            outPose.camKick = {0.012f * p1 + 0.016f * p2, -0.014f * p1 + 0.018f * p2, -0.008f * p1 + 0.012f * p2};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedMegaKick: {
            // Lv 45+ (ma mega kick — 1.75x POWER!): Devastating high-arcing horizontal Roundhouse / Tornado Mega Kick!
            outPose.showJumpKickLeg = true;
            outPose.kickKneePole = {0.86f, 0.38f, 0.18f};
            outPose.kickLegPos = EvalArc5({0.30f, -0.78f, 0.42f}, {0.42f, -0.46f, 0.52f}, {0.04f, -0.32f, 0.84f}, {-0.28f, -0.38f, 0.70f}, {0.24f, -0.78f, 0.42f}, u, 0.24f, 0.54f, 0.78f, 1.90f);
            outPose.kickLegRot = EvalArc5({-0.45f, 0.22f, 0.14f}, {-0.18f, 0.42f, 0.28f}, {0.22f, -0.16f, 0.38f}, {0.10f, -0.48f, 0.22f}, {-0.45f, 0.22f, 0.14f}, u, 0.24f, 0.54f, 0.78f, 1.90f);
            outPose.rPos = EvalArc5(base.rPos, {0.42f, -0.22f, 0.44f}, {0.46f, -0.14f, 0.38f}, {0.38f, -0.24f, 0.44f}, base.rPos, u, 0.24f, 0.54f, 0.78f, 1.65f);
            outPose.lPos = EvalArc5(base.lPos, {-0.38f,-0.20f, 0.48f}, {-0.46f,-0.16f, 0.42f}, {-0.38f,-0.24f, 0.46f}, base.lPos, u, 0.24f, 0.54f, 0.78f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.12f, -0.26f, -0.12f}, {-0.26f, 0.34f, -0.22f}, {-0.14f, 0.26f, -0.12f}, base.torsoEuler, u, 0.24f, 0.54f, 0.78f, 1.85f);
            float p = StrikePulse(u, 0.24f, 0.60f);
            outPose.camKick = {-0.026f * p, 0.030f * p, -0.032f * p};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }
        case MeleeMoveId::UnarmedFlyingKnee: {
            // Lv 55+ (ma jump knee — 2-HIT LEGENDARY FINISHER!): Soaring vertical Tiger Knee -> Crushing Elbow Smash!
            outPose.showJumpKickLeg = (u < 0.62f);
            outPose.kickKneePole = {0.10f, 0.55f, 0.85f}; // Drives knee straight UP-AND-FORWARD into opponent's jaw!
            outPose.kickLegPos = EvalArc7({0.20f,-0.80f, 0.42f}, {0.16f,-0.66f, 0.42f}, {0.06f,-0.48f, 0.82f}, {0.08f,-0.56f, 0.68f}, {0.18f,-0.74f, 0.46f}, {0.22f,-0.78f, 0.44f}, {0.20f,-0.80f, 0.42f}, u, 0.16f, 0.36f, 0.52f, 0.72f, 0.86f, 1.80f);
            outPose.kickLegRot = EvalArc7({-0.55f,-0.15f, 0.06f}, {-0.40f,-0.12f, 0.08f}, {0.28f,-0.08f, 0.10f}, {0.08f,-0.10f, 0.08f}, {-0.38f,-0.14f, 0.06f}, {-0.50f,-0.15f, 0.06f}, {-0.55f,-0.15f, 0.06f}, u, 0.16f, 0.36f, 0.52f, 0.72f, 0.86f, 1.80f);
            // Arms pull opponent's collar into the knee, then right arm unleashes a crushing downward clinch-elbow / hammerfist!
            outPose.lPos  = EvalArc7(base.lPos,  {-0.26f,-0.14f, 0.58f}, {-0.24f,-0.30f, 0.38f}, {-0.26f,-0.24f, 0.44f}, {-0.30f,-0.32f, 0.36f}, {-0.26f,-0.36f, 0.40f}, base.lPos, u, 0.16f, 0.36f, 0.52f, 0.72f, 0.86f, 1.70f);
            outPose.rPos  = EvalArc7(base.rPos,  { 0.26f,-0.14f, 0.58f}, { 0.24f,-0.30f, 0.38f}, { 0.34f, 0.08f, 0.44f}, { 0.02f,-0.18f, 0.80f}, {-0.14f,-0.36f, 0.56f}, base.rPos, u, 0.16f, 0.36f, 0.52f, 0.72f, 0.86f, 1.80f);
            outPose.rRot  = EvalArc7(base.rRot,  { 0.32f,-0.22f, 0.14f}, { 0.26f,-0.18f, 0.18f}, { 0.72f,-0.30f,-0.22f}, {-0.34f, 0.16f, 0.96f}, {-0.28f, 0.34f, 0.74f}, base.rRot, u, 0.16f, 0.36f, 0.52f, 0.72f, 0.86f, 1.80f);
            outPose.rPole = EvalArc7(base.rPole, { 0.74f,-0.54f, 0.06f}, { 0.78f,-0.74f,-0.24f}, { 0.96f, 0.18f,-0.20f}, { 0.72f,-0.26f, 0.24f}, { 0.56f,-0.68f, 0.14f}, base.rPole, u, 0.16f, 0.36f, 0.52f, 0.72f, 0.86f, 1.65f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {0.06f, 0.08f, 0.0f}, {-0.22f, 0.16f, -0.08f}, {-0.12f, -0.22f, -0.06f}, {0.20f, 0.30f, 0.10f}, {0.10f, 0.18f, 0.04f}, base.torsoEuler, u, 0.16f, 0.36f, 0.52f, 0.72f, 0.86f, 1.80f);
            float p1 = StrikePulse(u, 0.16f, 0.40f);
            float p2 = StrikePulse(u, 0.52f, 0.76f);
            outPose.camKick = {-0.024f * p1 + 0.028f * p2, 0.010f * p1 + 0.016f * p2, -0.014f * p1 + 0.018f * p2};
            outPose.leftHandOnWeaponWeight = 0.0f;
            break;
        }

        // ---- MASTER WEAPON-SKILL SPECIAL UNLOCKS (LV 50+!) ----
        case MeleeMoveId::KatanaDoubleCut: {
            // Lv 50+ (vanilla Kenshi 2-hit Downward Combo!): Pure Vertical Overhead Chop -> Dead-Flat Horizontal Return L->R!
            outPose.rPos  = EvalArc7(base.rPos,  { 0.12f, 0.24f, 0.44f}, { 0.04f,-0.32f, 0.76f}, {-0.28f,-0.24f, 0.48f}, { 0.08f,-0.24f, 0.78f}, { 0.44f,-0.24f, 0.50f}, base.rPos, u, 0.18f, 0.37f, 0.54f, 0.74f, 0.87f, 1.50f);
            outPose.rRot  = EvalArc7(base.rRot,  { 1.18f, 0.00f, 0.00f}, {-1.50f, 0.00f, 0.00f}, {-1.32f, 1.24f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.36f, 1.55f}, base.rRot, u, 0.18f, 0.37f, 0.54f, 0.74f, 0.87f, 1.50f);
            outPose.rPole = EvalArc7(base.rPole, { 0.78f, 0.42f, 0.30f}, { 0.66f,-0.40f, 0.24f}, { 0.32f,-0.72f, 0.20f}, { 0.78f,-0.32f, 0.18f}, { 0.98f,-0.40f,-0.28f}, base.rPole, u, 0.18f, 0.37f, 0.54f, 0.74f, 0.87f, 1.50f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {-0.14f,-0.08f, 0.00f}, {0.20f, 0.14f, 0.04f}, {0.08f, 0.32f, 0.06f}, {0.10f,-0.30f,-0.08f}, {0.04f,-0.28f,-0.04f}, base.torsoEuler, u, 0.18f, 0.37f, 0.54f, 0.74f, 0.87f, 1.60f);
            outPose.leftHandOnWeaponWeight = 1.0f;
            float p1 = StrikePulse(u, 0.18f, 0.39f);
            float p2 = StrikePulse(u, 0.54f, 0.76f);
            outPose.camKick = {0.022f * p1, -0.024f * p2, -0.016f * p2};
            break;
        }
        case MeleeMoveId::ShortTwinFlurry: {
            // Lv 50+ Short Blade: Blistering DEAD-FLAT R->L + DEAD-FLAT L->R twin fang flurry (2-HIT!)
            outPose.rPos  = EvalArc7(base.rPos,  { 0.40f,-0.16f, 0.44f}, { 0.04f,-0.16f, 0.78f}, {-0.30f,-0.22f, 0.48f}, { 0.08f,-0.22f, 0.78f}, { 0.42f,-0.22f, 0.50f}, base.rPos, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.50f);
            outPose.rRot  = EvalArc7(base.rRot,  {-1.32f,-1.28f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f, 1.24f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.32f, 1.55f}, base.rRot, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.50f);
            outPose.lPos  = EvalArc7(base.lPos,  {-0.26f,-0.30f, 0.44f}, {-0.36f,-0.34f, 0.34f}, {-0.32f,-0.28f, 0.38f}, {-0.24f,-0.32f, 0.46f}, {-0.30f,-0.38f, 0.40f}, base.lPos, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.rPole = EvalArc7(base.rPole, { 0.94f,-0.24f,-0.28f}, { 0.64f,-0.42f, 0.22f}, { 0.34f,-0.70f, 0.20f}, { 0.80f,-0.34f, 0.14f}, { 0.98f,-0.42f,-0.28f}, base.rPole, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {0.04f,-0.24f,-0.05f}, {0.08f, 0.24f, 0.06f}, {0.06f, 0.26f, 0.06f}, {0.08f,-0.26f,-0.06f}, {0.04f,-0.20f,-0.04f}, base.torsoEuler, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.65f);
            outPose.leftHandOnWeaponWeight = 0.0f;
            float p1 = StrikePulse(u, 0.18f, 0.39f);
            float p2 = StrikePulse(u, 0.53f, 0.75f);
            outPose.camKick = {0.004f * (p1 + p2), 0.018f * p1 - 0.018f * p2, 0.012f * p1 - 0.012f * p2};
            break;
        }
        case MeleeMoveId::SabreDoubleRiposte: {
            // Lv 50+ Sabre: Master cavalry DEAD-FLAT R->L + DEAD-FLAT L->R double riposte (2-HIT!)
            outPose.rPos  = EvalArc7(base.rPos,  { 0.44f,-0.20f, 0.42f}, { 0.04f,-0.20f, 0.78f}, {-0.30f,-0.20f, 0.48f}, { 0.08f,-0.20f, 0.80f}, { 0.44f,-0.20f, 0.50f}, base.rPos, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.rRot  = EvalArc7(base.rRot,  {-1.32f,-1.34f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f, 1.30f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.36f, 1.55f}, base.rRot, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.lPos  = EvalArc7(base.lPos,  {-0.28f,-0.32f, 0.44f}, {-0.40f,-0.36f, 0.32f}, {-0.36f,-0.30f, 0.36f}, {-0.26f,-0.34f, 0.44f}, {-0.32f,-0.40f, 0.38f}, base.lPos, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.rPole = EvalArc7(base.rPole, { 0.98f,-0.22f,-0.26f}, { 0.66f,-0.38f, 0.24f}, { 0.32f,-0.70f, 0.20f}, { 0.82f,-0.30f, 0.14f}, { 1.00f,-0.42f,-0.30f}, base.rPole, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {0.02f,-0.30f,-0.06f}, {0.10f, 0.30f, 0.08f}, {0.06f, 0.32f, 0.07f}, {0.08f,-0.30f,-0.08f}, {0.04f,-0.26f,-0.04f}, base.torsoEuler, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.65f);
            outPose.leftHandOnWeaponWeight = 0.0f;
            float p1 = StrikePulse(u, 0.18f, 0.39f);
            float p2 = StrikePulse(u, 0.53f, 0.75f);
            outPose.camKick = {0.004f * (p1 + p2), 0.022f * p1 - 0.022f * p2, 0.016f * p1 - 0.016f * p2};
            break;
        }
        case MeleeMoveId::HeavyTitanCleave: {
            // Lv 50+ Heavy Step 1: COLOSSAL 195-deg DEAD-FLAT TITAN CLEAVE R->L parallel to the horizon (1.48x power!)
            outPose.rPos  = EvalArc5(base.rPos,  { 0.54f,-0.30f, 0.34f}, { 0.04f,-0.30f, 0.82f}, {-0.48f,-0.30f, 0.46f}, base.rPos, u, 0.34f, 0.62f, 0.83f, 1.65f);
            outPose.rRot  = EvalArc5(base.rRot,  {-1.32f,-1.62f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f, 1.62f,-1.55f}, base.rRot, u, 0.34f, 0.62f, 0.83f, 1.65f);
            ApplyLeftSupportArc(outPose, base,
                                { 0.24f,-0.34f, 0.34f}, {-0.18f,-0.34f, 0.68f}, {-0.50f,-0.34f, 0.44f},
                                { 0.20f, 0.56f,-0.38f}, { 0.10f, 0.40f, 0.08f}, { 0.16f, 0.22f, 0.30f},
                                {-0.62f,-0.62f, 0.08f}, {-0.78f,-0.64f, 0.12f}, {-0.86f,-0.76f,-0.22f},
                                u, 0.34f, 0.62f, 0.83f, 1.65f);
            outPose.rPole = EvalArc5(base.rPole, { 1.04f,-0.42f,-0.38f}, { 0.66f,-0.40f, 0.24f}, { 0.26f,-0.78f, 0.20f}, base.rPole, u, 0.34f, 0.62f, 0.83f, 1.55f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.06f,-0.52f,-0.10f}, {0.14f, 0.50f, 0.12f}, {0.10f, 0.52f, 0.08f}, base.torsoEuler, u, 0.34f, 0.62f, 0.83f, 1.75f);
            outPose.leftHandOnWeaponWeight = 1.0f;
            float p = StrikePulse(u, 0.34f, 0.66f);
            outPose.camKick = {0.006f * p, 0.048f * p, 0.028f * p};
            break;
        }
        case MeleeMoveId::HackerDoubleRend: {
            // Lv 50+ Hacker 2H/1H: Pure Vertical Executioner Chop -> Dead-Flat Horizontal Rib-Hook Return L->R (2-HIT!)
            outPose.rPos  = EvalArc7(base.rPos,  { 0.14f, 0.24f, 0.44f}, { 0.04f,-0.34f, 0.76f}, {-0.30f,-0.26f, 0.48f}, { 0.08f,-0.26f, 0.80f}, { 0.46f,-0.26f, 0.50f}, base.rPos, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.rRot  = EvalArc7(base.rRot,  { 1.22f, 0.00f, 0.00f}, {-1.55f, 0.00f, 0.00f}, {-1.32f, 1.30f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.38f, 1.55f}, base.rRot, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.rPole = EvalArc7(base.rPole, { 0.78f, 0.44f, 0.30f}, { 0.66f,-0.36f, 0.24f}, { 0.32f,-0.74f, 0.20f}, { 0.80f,-0.32f, 0.16f}, { 1.00f,-0.42f,-0.30f}, base.rPole, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {-0.18f,-0.06f, 0.00f}, {0.22f, 0.10f, 0.04f}, {0.08f, 0.34f, 0.07f}, {0.10f,-0.32f,-0.09f}, {0.06f,-0.28f,-0.05f}, base.torsoEuler, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.65f);
            outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
            float p1 = StrikePulse(u, 0.18f, 0.39f);
            float p2 = StrikePulse(u, 0.53f, 0.75f);
            outPose.camKick = {0.026f * p1, -0.026f * p2, -0.018f * p2};
            break;
        }
        case MeleeMoveId::PolearmDoubleThrust: {
            // Lv 50+ Polearm: Blistering Dragon Twin-Thrust sliding the shaft through the left guide hand TWICE (2-HIT!)
            outPose.rPos  = EvalArc7(base.rPos,  { 0.30f,-0.34f, 0.30f}, { 0.06f,-0.18f, 0.80f}, { 0.28f,-0.32f, 0.34f}, { 0.06f,-0.14f, 0.84f}, { 0.10f,-0.20f, 0.70f}, base.rPos, u, 0.16f, 0.35f, 0.51f, 0.71f, 0.86f, 1.75f);
            outPose.rRot  = EvalArc7(base.rRot,  {-1.28f, 0.00f, 0.00f}, {-1.38f, 0.00f, 0.00f}, {-1.28f, 0.00f, 0.00f}, {-1.40f, 0.00f, 0.00f}, {-1.34f, 0.00f, 0.00f}, base.rRot, u, 0.16f, 0.35f, 0.51f, 0.71f, 0.86f, 1.75f);
            outPose.rPole = EvalArc7(base.rPole, { 0.74f,-0.80f,-0.52f}, { 0.60f,-0.58f,-0.08f}, { 0.72f,-0.78f,-0.46f}, { 0.58f,-0.54f,-0.06f}, { 0.66f,-0.64f,-0.20f}, base.rPole, u, 0.16f, 0.35f, 0.51f, 0.71f, 0.86f, 1.60f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {0.04f,-0.26f,-0.03f}, {0.14f, 0.26f, 0.04f}, {0.06f,-0.20f,-0.02f}, {0.16f, 0.30f, 0.05f}, {0.10f, 0.20f, 0.02f}, base.torsoEuler, u, 0.16f, 0.35f, 0.51f, 0.71f, 0.86f, 1.75f);
            outPose.leftHandOnWeaponWeight = 1.0f;
            outPose.leftHandSlideY = EvalScalar7(0.0f, 0.55f, -1.65f, 0.35f, -1.95f, -0.95f, 0.0f, u, 0.16f, 0.35f, 0.51f, 0.71f, 0.86f, 1.70f);
            float p1 = StrikePulse(u, 0.16f, 0.37f);
            float p2 = StrikePulse(u, 0.51f, 0.73f);
            outPose.camKick = {0.012f * p1 + 0.018f * p2, 0.006f * (p1 + p2), 0.0f};
            break;
        }
        case MeleeMoveId::BluntDoubleBash: {
            // Lv 50+ Blunt: Skull-rattling DEAD-FLAT R->L + DEAD-FLAT L->R double bat bash (2-HIT!)
            outPose.rPos  = EvalArc7(base.rPos,  { 0.44f,-0.20f, 0.40f}, { 0.04f,-0.20f, 0.78f}, {-0.30f,-0.20f, 0.48f}, { 0.08f,-0.20f, 0.80f}, { 0.44f,-0.20f, 0.50f}, base.rPos, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.rRot  = EvalArc7(base.rRot,  {-1.32f,-1.34f,-1.55f}, {-1.35f, 0.00f,-1.55f}, {-1.32f, 1.30f, 1.55f}, {-1.35f, 0.00f, 1.55f}, {-1.32f,-1.36f, 1.55f}, base.rRot, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.lPos  = EvalArc7(base.lPos,  {-0.26f,-0.26f, 0.44f}, {-0.36f,-0.32f, 0.34f}, {-0.32f,-0.28f, 0.38f}, {-0.24f,-0.30f, 0.44f}, {-0.30f,-0.38f, 0.38f}, base.lPos, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.rPole = EvalArc7(base.rPole, { 0.98f,-0.24f,-0.28f}, { 0.66f,-0.38f, 0.24f}, { 0.32f,-0.68f, 0.20f}, { 0.80f,-0.30f, 0.14f}, { 0.98f,-0.42f,-0.30f}, base.rPole, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.55f);
            outPose.torsoEuler = EvalArc7(base.torsoEuler, {0.03f,-0.30f,-0.07f}, {0.10f, 0.30f, 0.08f}, {0.06f, 0.30f, 0.07f}, {0.08f,-0.28f,-0.08f}, {0.04f,-0.24f,-0.04f}, base.torsoEuler, u, 0.18f, 0.37f, 0.53f, 0.73f, 0.87f, 1.65f);
            outPose.leftHandOnWeaponWeight = 0.0f;
            float p1 = StrikePulse(u, 0.18f, 0.39f);
            float p2 = StrikePulse(u, 0.53f, 0.75f);
            outPose.camKick = {0.006f * (p1 + p2), 0.022f * p1 - 0.022f * p2, 0.016f * p1 - 0.016f * p2};
            break;
        }

        // ====================================================================
        // UNIVERSAL SPECIALS (Archetype-Adaptive!)
        // ====================================================================
        case MeleeMoveId::JumpPlungeSlam: {
            // Sky-high airborne coil -> meteoric plunging cleave (angled cleanly clear of camera & chest even on 20u Polearms!)
            const bool isPole = (arch == ChoreoArchetype::Polearm);
            const float xBias = isPole ? 0.16f : 0.10f;
            const float maxDownRot = isPole ? -1.04f : -1.24f;
            outPose.rPos  = EvalArc5(base.rPos,  {0.16f + xBias, 0.24f, 0.50f}, {0.08f + xBias * 0.6f, -0.08f, 0.82f}, {0.06f + xBias * 0.6f, -0.46f, 0.66f}, base.rPos,  u, 0.26f, 0.56f, 0.80f, 2.00f);
            outPose.rRot  = EvalArc5(base.rRot,  {0.92f, -0.12f, isPole ? 0.22f : 0.12f}, {-0.58f,-0.08f, isPole ? 0.24f : 0.14f}, {maxDownRot, -0.08f, isPole ? 0.26f : 0.14f}, base.rRot, u, 0.26f, 0.56f, 0.80f, 2.05f);
            if (twoHanded) {
                ApplyLeftSupportArc(outPose, base,
                                    {-0.10f, 0.20f, 0.40f}, {-0.14f, -0.22f, 0.76f}, {-0.16f, -0.54f, 0.58f},
                                    {0.72f, 0.30f, -0.22f}, {0.04f, 0.34f, -0.16f}, {-0.34f, 0.28f, -0.12f},
                                    {-0.78f, 0.52f, 0.34f}, {-0.76f, -0.12f, 0.32f}, {-0.65f, -0.78f, -0.12f},
                                    u, 0.26f, 0.56f, 0.80f, 2.00f);
            } else {
                ApplyLeftSupportArc(outPose, base,
                                    {-0.38f, -0.18f, 0.40f}, {-0.46f, -0.28f, 0.32f}, {-0.38f, -0.38f, 0.36f},
                                    {0.44f, 0.24f, -0.26f}, {0.26f, 0.14f, -0.22f}, {0.20f, 0.20f, -0.16f},
                                    {-0.88f, -0.44f, -0.26f}, {-0.92f, -0.58f, -0.42f}, {-0.84f, -0.72f, -0.34f},
                                    u, 0.26f, 0.56f, 0.80f, 1.75f);
            }
            outPose.rPole = EvalArc5(base.rPole, {0.78f,  0.52f, 0.34f}, {0.76f, -0.12f, 0.32f}, {0.65f, -0.78f, -0.12f}, base.rPole, u, 0.26f, 0.56f, 0.80f, 1.70f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.26f, 0.0f, 0.0f}, {0.34f, 0.0f, 0.0f}, {0.26f, 0.0f, 0.0f}, base.torsoEuler, u, 0.26f, 0.56f, 0.80f, 1.95f);
            outPose.rClavElev = EvalScalar5(base.rClavElev, 0.34f, -0.10f, -0.14f, base.rClavElev, u, 0.26f, 0.56f, 0.80f, 1.85f);
            outPose.lClavElev = EvalScalar5(base.lClavElev, twoHanded ? 0.32f : 0.14f, -0.10f, -0.12f, base.lClavElev, u, 0.26f, 0.56f, 0.80f, 1.85f);
            outPose.rClavPro  = EvalScalar5(base.rClavPro, -0.08f,  0.26f,  0.18f, base.rClavPro,  u, 0.26f, 0.56f, 0.80f, 1.85f);
            outPose.jumpSlamTuck = std::sin(u * PI);
            outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
            if (arch == ChoreoArchetype::Polearm) {
                outPose.leftHandSlideY = EvalScalar5(0.0f, -2.05f, -2.25f, -1.85f, 0.0f, u, 0.26f, 0.56f, 0.80f, 1.65f);
            }
            outPose.camKick = {(u < 0.26f) ? -0.024f * SmootherStep(0.0f, 0.26f, u) : 0.036f * StrikePulse(u, 0.26f, 0.64f), 0.0f, 0.0f};
            break;
        }
        case MeleeMoveId::GuardParryDeflect: {
            // Crisp steel-on-steel deflection burst tailored to each weapon class!
            outPose.useGuardGrip = true;
            if (arch == ChoreoArchetype::Polearm) {
                // Wide two-handed quarterstaff cross-shove deflection!
                outPose.rPos = EvalArc5(base.rPos, {0.14f, -0.22f, 0.34f}, {0.22f, -0.16f, 0.44f}, {0.20f, -0.24f, 0.40f}, base.rPos, u, 0.20f, 0.52f, 0.78f, 2.05f);
                outPose.rRot = EvalArc5(base.rRot, {0.18f, -0.32f, 1.46f}, {-0.14f, 0.34f, 0.88f}, {0.06f, -0.08f, 0.54f}, base.rRot, u, 0.20f, 0.52f, 0.78f, 2.05f);
                ApplyLeftSupportArc(outPose, base,
                                    {-0.30f, -0.08f, 0.58f}, {-0.16f, 0.02f, 0.70f}, {-0.24f, -0.14f, 0.62f},
                                    {0.24f, 0.44f, -0.44f}, {0.12f, 0.36f, -0.34f}, {0.18f, 0.40f, -0.30f},
                                    {-0.82f, -0.52f, 0.12f}, {-0.76f, -0.46f, 0.20f}, {-0.80f, -0.60f, 0.06f},
                                    u, 0.20f, 0.52f, 0.78f, 1.85f);
                outPose.leftHandOnWeaponWeight = 1.0f;
                outPose.leftHandSlideY = EvalScalar5(0.0f, 0.85f, 1.05f, 0.65f, 0.0f, u, 0.24f, 0.54f, 0.80f, 1.65f);
            } else if (arch == ChoreoArchetype::Unarmed) {
                // Twin-forearm boxing parry slip & snap-clear!
                outPose.rPos = EvalArc5(base.rPos, {0.12f, -0.16f, 0.50f}, {0.30f, -0.18f, 0.54f}, {0.26f, -0.28f, 0.46f}, base.rPos, u, 0.26f, 0.56f, 0.80f, 1.70f);
                outPose.lPos = EvalArc5(base.lPos, {-0.12f,-0.16f, 0.50f}, {-0.30f,-0.18f, 0.54f}, {-0.26f,-0.28f, 0.46f}, base.lPos, u, 0.26f, 0.56f, 0.80f, 1.70f);
                outPose.rRot = EvalArc5(base.rRot, {0.54f, -0.44f, 0.44f}, {0.34f, 0.20f, 0.16f}, {0.26f, -0.12f, 0.12f}, base.rRot, u, 0.26f, 0.56f, 0.80f, 1.70f);
                outPose.lRot = EvalArc5(base.lRot, {0.54f,  0.44f,-0.44f}, {0.34f,-0.20f,-0.16f}, {0.26f,  0.12f,-0.12f}, base.lRot, u, 0.26f, 0.56f, 0.80f, 1.70f);
                outPose.leftHandOnWeaponWeight = 0.0f;
            } else {
                // Classic armed clang-deflection: tight inward catch -> snappy outward throw clearing the enemy blade!
                outPose.rPos = EvalArc5(base.rPos, {-0.04f, -0.12f, 0.42f}, {0.14f, -0.10f, 0.48f}, {0.18f, -0.22f, 0.44f}, base.rPos, u, 0.26f, 0.56f, 0.80f, 1.75f);
                outPose.rRot = EvalArc5(base.rRot, { 0.22f,-0.40f, 1.24f}, {-0.16f, 0.44f, 0.52f}, {0.06f, -0.10f, 0.26f}, base.rRot, u, 0.26f, 0.56f, 0.80f, 1.75f);
                outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
            }
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.04f, 0.22f, 0.07f}, {0.04f, -0.20f, -0.07f}, {0.0f, -0.06f, 0.0f}, base.torsoEuler, u, 0.20f, 0.52f, 0.78f, 1.85f);
            float p = StrikePulse(u, 0.08f, 0.52f);
            outPose.camKick = {-0.016f * p, 0.018f * p, -0.020f * p};
            break;
        }
        case MeleeMoveId::WeaponDrawFlourish: {
            // Archetype-bespoke unsheathe flourishes!
            if (arch == ChoreoArchetype::Heavy || arch == ChoreoArchetype::Hacker2H) {
                // Over-the-right-shoulder massive draw & weighty two-handed settle!
                outPose.rPos = EvalArc5({0.26f,  0.22f, 0.26f}, {0.46f,  0.14f, 0.46f}, {0.38f, -0.22f, 0.70f}, {0.32f, -0.32f, 0.60f}, base.rPos, u, 0.28f, 0.62f, 0.84f, 1.70f);
                outPose.rRot = EvalArc5({1.10f,  0.42f,-0.62f}, {0.58f,  0.20f,-0.40f}, {-0.20f,-0.16f, 0.20f}, {0.12f, -0.18f, 0.14f}, base.rRot, u, 0.28f, 0.62f, 0.84f, 1.70f);
                outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.10f, -0.22f, -0.06f}, {0.08f, 0.10f, 0.04f}, {0.02f, 0.02f, 0.0f}, base.torsoEuler, u, 0.28f, 0.62f, 0.84f, 1.60f);
                outPose.leftHandOnWeaponWeight = SmootherStep(0.40f, 0.84f, u);
            } else if (arch == ChoreoArchetype::Polearm) {
                // Back-sling sweep forward -> crisp diagonal staff catch with left hand!
                outPose.rPos = EvalArc5({0.28f,  0.18f, 0.28f}, {0.44f, -0.14f, 0.56f}, {0.34f, -0.26f, 0.68f}, {0.30f, -0.32f, 0.60f}, base.rPos, u, 0.26f, 0.60f, 0.82f, 1.75f);
                outPose.rRot = EvalArc5({0.85f,  0.30f,-0.45f}, {-0.48f,-0.25f, 0.42f}, {-0.26f,-0.14f, 0.26f}, {0.06f, -0.16f, 0.14f}, base.rRot, u, 0.26f, 0.60f, 0.82f, 1.75f);
                outPose.torsoEuler = EvalArc5(base.torsoEuler, {-0.08f, -0.18f, -0.04f}, {0.06f, 0.12f, 0.04f}, {0.0f, 0.02f, 0.0f}, base.torsoEuler, u, 0.26f, 0.60f, 0.82f, 1.60f);
                outPose.leftHandOnWeaponWeight = SmootherStep(0.36f, 0.80f, u);
                outPose.leftHandSlideY = LerpF(0.60f, 0.0f, SmootherStep(0.45f, 0.92f, u));
            } else if (arch == ChoreoArchetype::ShortBlade) {
                // Snappy shinobi hip-flick draw!
                outPose.rPos = EvalArc5({0.24f, -0.58f, 0.28f}, {0.12f, -0.38f, 0.48f}, {0.38f, -0.22f, 0.68f}, {0.34f, -0.30f, 0.60f}, base.rPos, u, 0.22f, 0.56f, 0.80f, 1.95f);
                outPose.rRot = EvalArc5({-0.80f,-0.80f, 0.90f}, {-0.20f,-0.30f, 0.55f}, { 0.34f, 0.16f,-0.24f}, {0.18f, -0.14f, 0.10f}, base.rRot, u, 0.22f, 0.56f, 0.80f, 1.95f);
                outPose.leftHandOnWeaponWeight = 0.0f;
            } else {
                // Classic Katana / Sabre / Blunt / Hacker1H sweeping hip unsheathe flourish!
                outPose.rPos = EvalArc5({0.14f, -0.60f, 0.30f}, {-0.06f,-0.44f, 0.52f}, {0.42f, -0.16f, 0.74f}, {0.36f, -0.28f, 0.66f}, base.rPos, u, 0.26f, 0.62f, 0.82f, 1.80f);
                outPose.rRot = EvalArc5({-0.85f,-0.95f, 1.15f}, {-0.40f,-0.45f, 0.75f}, {0.32f,  0.18f,-0.20f}, {0.20f, -0.12f, 0.08f}, base.rRot, u, 0.26f, 0.62f, 0.82f, 1.80f);
                outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.04f, 0.16f, 0.04f}, {0.02f, -0.12f, -0.04f}, {0.0f, -0.04f, 0.0f}, base.torsoEuler, u, 0.26f, 0.62f, 0.82f, 1.55f);
                outPose.leftHandOnWeaponWeight = twoHanded ? SmootherStep(0.42f, 0.86f, u) : 0.0f;
            }
            break;
        }
        case MeleeMoveId::WeaponSheatheTuck: {
            // Smooth weapon tuck back into hip scabbard or back sling (releasing left hand cleanly!)
            if (arch == ChoreoArchetype::Heavy || arch == ChoreoArchetype::Polearm || arch == ChoreoArchetype::Hacker2H) {
                outPose.rPos = EvalArc5(base.rPos, {0.36f, -0.16f, 0.52f}, {0.30f, 0.16f, 0.30f}, {0.28f, -0.34f, 0.42f}, base.rPos, u, 0.26f, 0.62f, 0.84f, 1.65f);
                outPose.rRot = EvalArc5(base.rRot, {0.44f,  0.20f,-0.32f}, {1.05f, 0.40f,-0.55f}, {0.20f, -0.12f, 0.10f}, base.rRot, u, 0.26f, 0.62f, 0.84f, 1.65f);
            } else {
                outPose.rPos = EvalArc5(base.rPos, {0.24f, -0.44f, 0.54f}, {0.04f,-0.60f, 0.34f}, {0.22f, -0.46f, 0.46f}, base.rPos, u, 0.25f, 0.60f, 0.82f, 1.65f);
                outPose.rRot = EvalArc5(base.rRot, {-0.35f,-0.55f, 0.65f}, {-0.90f,-0.85f, 1.05f}, {-0.20f,-0.35f, 0.35f}, base.rRot, u, 0.25f, 0.60f, 0.82f, 1.65f);
            }
            outPose.leftHandOnWeaponWeight = twoHanded ? (1.0f - SmootherStep(0.08f, 0.40f, u)) : 0.0f;
            break;
        }
        case MeleeMoveId::EvasiveDodge: {
            // Athletic evasive side-step / weave tuck banking cleanly in the strafe direction!
            float bank = (std::fabs(strafeInput) > 0.15f) ? strafeInput : 1.0f;
            outPose.rPos = EvalArc5(base.rPos, {0.40f, -0.40f, 0.44f}, {0.38f, -0.46f, 0.40f}, {0.34f, -0.36f, 0.50f}, base.rPos, u, 0.24f, 0.58f, 0.82f, 1.65f);
            outPose.lPos = EvalArc5(base.lPos, {-0.40f,-0.40f, 0.44f}, {-0.38f,-0.46f, 0.40f}, {-0.34f,-0.36f, 0.50f}, base.lPos, u, 0.24f, 0.58f, 0.82f, 1.65f);
            outPose.torsoEuler = EvalArc5(base.torsoEuler, {0.14f, 0.0f, -bank * 0.16f}, {0.18f, 0.0f, -bank * 0.22f}, {0.08f, 0.0f, -bank * 0.10f}, base.torsoEuler, u, 0.24f, 0.58f, 0.82f, 1.65f);
            outPose.leftHandOnWeaponWeight = twoHanded ? 1.0f : 0.0f;
            float p = StrikePulse(u, 0.05f, 0.72f);
            outPose.camKick = {0.012f * p, 0.0f, -bank * 0.024f * p};
            break;
        }

        case MeleeMoveId::None:
        default:
            break;
    }

    SanitizePose(outPose);
}

// ============================================================================
// Hold-LMB Signature Heavy Attack Selection & Wind-Up Charge Coil Pose
// ============================================================================

MeleeMoveTiming SelectMeleeHeavyMove(int archetypeId, float chargeFrac, float skillLevel) {
    const int arch = SanitizeArchetype(archetypeId);
    float cf = std::clamp(SafeFloat(chargeFrac, 1.0f), 0.0f, 1.0f);
    float sk = std::clamp(SafeFloat(skillLevel, 60.0f), 0.0f, 150.0f);
    MeleeMoveId move = MeleeMoveId::KatanaTsukiThrust;
    switch (arch) {
        case ChoreoArchetype::Katana:
            move = (sk >= 50.0f) ? MeleeMoveId::KatanaDoubleCut : MeleeMoveId::KatanaTsukiThrust;
            break;
        case ChoreoArchetype::ShortBlade:
            move = (sk >= 50.0f) ? MeleeMoveId::ShortTwinFlurry : MeleeMoveId::ShortThroatLunge;
            break;
        case ChoreoArchetype::Sabre:
            move = (sk >= 50.0f) ? MeleeMoveId::SabreDoubleRiposte : MeleeMoveId::SabreFencingLunge;
            break;
        case ChoreoArchetype::Heavy:
            move = (sk >= 50.0f) ? MeleeMoveId::HeavyTitanCleave : MeleeMoveId::HeavyGuillotineSlam;
            break;
        case ChoreoArchetype::Hacker2H:
        case ChoreoArchetype::Hacker1H:
            move = (sk >= 50.0f) ? MeleeMoveId::HackerDoubleRend : MeleeMoveId::HackerArmourSplitter;
            break;
        case ChoreoArchetype::Polearm:
            move = (sk >= 50.0f) ? MeleeMoveId::PolearmDoubleThrust : MeleeMoveId::PolearmSpearThrust;
            break;
        case ChoreoArchetype::Blunt:
            move = (sk >= 50.0f) ? MeleeMoveId::BluntDoubleBash : MeleeMoveId::BluntSkullBash;
            break;
        case ChoreoArchetype::Unarmed:
            // Official Kenshi Martial Arts Heavy Power Progression!
            if      (sk >= 55.0f) move = MeleeMoveId::UnarmedFlyingKnee;
            else if (sk >= 45.0f) move = MeleeMoveId::UnarmedMegaKick;
            else if (sk >= 30.0f) move = MeleeMoveId::UnarmedJumpKick;
            else if (sk >= 15.0f) move = MeleeMoveId::UnarmedPalmStrike;
            else if (sk >=  5.0f) move = MeleeMoveId::UnarmedLowKick;
            else                  move = MeleeMoveId::UnarmedBadPunch;
            break;
        default:
            move = MeleeMoveId::KatanaTsukiThrust;
            break;
    }
    MeleeMoveTiming mt = GetMeleeMoveTiming(move, arch);
    // Heavy power attack: meaty release with charge-scaled damage multiplier!
    float heavyBoost = 1.35f + 0.40f * cf;
    if (mt.IsMultiHit()) {
        // 2-hit master heavy splits heavy boost cleanly across BOTH impacts!
        mt.damageMult     *= (0.78f + 0.24f * cf);
        mt.hit2DamageMult *= (0.82f + 0.26f * cf);
    } else {
        mt.damageMult = std::max(mt.damageMult * (1.10f + 0.20f * cf), heavyBoost);
    }
    // Scale timing uniformly by 0.90x so activeHitWindow ALWAYS opens strictly after windup apex!
    mt.durationSec      *= 0.90f;
    mt.hitStartSec      *= 0.90f;
    mt.hitEndSec        *= 0.90f;
    if (mt.IsMultiHit()) {
        mt.hit2StartSec *= 0.90f;
        mt.hit2EndSec   *= 0.90f;
    }
    mt.recoveryAfterSec *= 1.15f;
    return mt;
}

void EvalHeavyChargePose(
    int archetypeId,
    float chargeFrac,
    float breathPhase,
    MeleeChoreoEval& inOutPose)
{
    const int arch = SanitizeArchetype(archetypeId);
    float c = std::clamp(SafeFloat(chargeFrac), 0.0f, 1.0f);
    breathPhase = SafeFloat(breathPhase);
    if (c <= 0.005f) return;

    float k = SmootherStep(0.0f, 1.0f, c);
    // Subtle high-frequency muscular tension tremor when near/at full charge!
    float tension = SmootherStep(0.70f, 1.0f, c);
    float tremX = std::sin(breathPhase * 22.0f) * 0.0045f * tension;
    float tremY = std::cos(breathPhase * 19.0f) * 0.0045f * tension;

    Vec3 cRPos = inOutPose.rPos;
    Vec3 cRRot = inOutPose.rRot;
    Vec3 cLPos = inOutPose.lPos;
    Vec3 cLRot = inOutPose.lRot;
    Vec3 cRPole = inOutPose.rPole;
    Vec3 cLPole = inOutPose.lPole;
    Vec3 cTorso = inOutPose.torsoEuler;
    float cRClavE = inOutPose.rClavElev;
    float cRClavP = inOutPose.rClavPro;
    float cLClavE = inOutPose.lClavElev;
    float cLClavP = inOutPose.lClavPro;
    float cLeftW  = IsArchetypeTwoHanded(arch) ? 1.0f : 0.0f;
    float cSlideY = 0.0f;

    switch (arch) {
        case ChoreoArchetype::Katana:
            // Deep samurai Tsuki chamber: hilt cocked tightly at right ribs, tip leveled dead-center!
            cRPos  = {0.32f, -0.34f, 0.30f};
            cRRot  = {-1.24f, -0.14f, 0.10f};
            cLPos  = {0.14f, -0.38f, 0.28f};
            cLRot  = {-0.62f,  0.48f, -0.28f};
            cRPole = {0.74f, -0.78f, -0.58f};
            cLPole = {-0.66f, -0.80f, -0.36f};
            cTorso = {0.06f, -0.32f, -0.05f};
            cRClavP = -0.26f;
            break;
        case ChoreoArchetype::ShortBlade:
            // Low coiled shinobi throat-lunge chamber!
            cRPos  = {0.34f, -0.34f, 0.28f};
            cRRot  = {-1.30f, -0.10f, 0.16f};
            cLPos  = {-0.14f, -0.22f, 0.56f};
            cLRot  = {0.26f,  0.44f, -0.28f};
            cRPole = {0.72f, -0.82f, -0.60f};
            cLPole = {-0.74f, -0.66f, 0.10f};
            cTorso = {0.10f, -0.30f, -0.06f};
            cRClavP = -0.26f;
            break;
        case ChoreoArchetype::Sabre:
            // Classic fencing/duelist poised lunge chamber!
            cRPos  = {0.38f, -0.24f, 0.32f};
            cRRot  = {-1.16f, -0.08f, 0.08f};
            cLPos  = {-0.38f, -0.34f, 0.30f};
            cLRot  = {0.20f,  0.16f, -0.18f};
            cRPole = {0.82f, -0.66f, -0.56f};
            cLPole = {-0.88f, -0.68f, -0.44f};
            cTorso = {0.05f, -0.34f, -0.06f};
            cRClavP = -0.24f;
            break;
        case ChoreoArchetype::Heavy:
            // Colossal two-handed Guillotine high-overhead hoist!
            cRPos  = {0.24f,  0.24f, 0.42f};
            cRRot  = {1.12f, -0.16f, -0.14f};
            cLPos  = {-0.04f, 0.12f, 0.40f};
            cLRot  = {0.78f,  0.34f, -0.26f};
            cRPole = {0.86f,  0.48f, 0.26f};
            cLPole = {-0.76f, 0.42f, 0.26f};
            cTorso = {-0.22f, -0.14f, -0.04f};
            cRClavE = 0.34f;
            cLClavE = 0.28f;
            break;
        case ChoreoArchetype::Hacker2H:
        case ChoreoArchetype::Hacker1H:
            // Menacing Armour-Splitter high-right overhead cleave wind-up!
            cRPos  = {0.30f,  0.20f, 0.44f};
            cRRot  = {1.02f, -0.12f, -0.22f};
            cLPos  = (arch == ChoreoArchetype::Hacker2H) ? Vec3{0.02f, 0.08f, 0.42f} : Vec3{-0.30f, -0.30f, 0.44f};
            cLRot  = {0.62f,  0.38f, -0.24f};
            cRPole = {0.88f,  0.42f, 0.22f};
            cLPole = {-0.74f, 0.34f, 0.16f};
            cTorso = {-0.18f, -0.18f, -0.05f};
            cRClavE = 0.30f;
            cLClavE = (arch == ChoreoArchetype::Hacker2H) ? 0.24f : 0.06f;
            break;
        case ChoreoArchetype::Polearm:
            // Sliding-shaft pool-cue spear thrust chamber (left hand braced forward, right hand cocked back!)
            cRPos  = {0.42f, -0.24f, 0.16f};
            cRRot  = {-1.32f, -0.10f, 0.08f};
            cLPos  = {-0.06f, -0.24f, 0.62f};
            cLRot  = {-0.40f,  0.46f, -0.30f};
            cRPole = {0.76f, -0.78f, -0.58f};
            cLPole = {-0.70f, -0.68f, 0.16f};
            cTorso = {0.06f, -0.34f, -0.04f};
            cRClavP = -0.26f;
            cLClavP =  0.18f;
            cSlideY =  0.75f; // Brace front hand up the shaft ready to slide back cleanly on thrust!
            break;
        case ChoreoArchetype::Blunt:
            // High skull-basher club cocked above right temple!
            cRPos  = {0.36f,  0.18f, 0.42f};
            cRRot  = {0.98f,  0.10f, -0.32f};
            cLPos  = {-0.26f, -0.26f, 0.48f};
            cLRot  = {0.36f,  0.42f, -0.26f};
            cRPole = {0.96f,  0.34f, 0.10f};
            cLPole = {-0.76f, -0.62f, 0.08f};
            cTorso = {-0.14f, -0.26f, -0.06f};
            cRClavE = 0.26f;
            break;
        case ChoreoArchetype::Unarmed:
        default:
            // Visibly coiled boxer haymaker/uppercut chamber (right fist cocked back at ribs, lead left hand raised in guard!)
            cRPos  = {0.38f, -0.36f, 0.25f};
            cRRot  = {-0.24f, -0.38f, 0.34f};
            cLPos  = {-0.14f, -0.18f, 0.54f};
            cLRot  = {0.42f,  0.38f, -0.24f};
            cRPole = {0.74f, -0.82f, -0.54f};
            cLPole = {-0.68f, -0.68f, 0.06f};
            cTorso = {0.14f, -0.34f, -0.10f};
            cRClavE = -0.10f;
            cRClavP = -0.26f;
            break;
    }

    inOutPose.rPos = LerpV(inOutPose.rPos, cRPos + Vec3{tremX, tremY, 0.0f}, k);
    inOutPose.rRot = LerpV(inOutPose.rRot, cRRot, k);
    inOutPose.lPos = LerpV(inOutPose.lPos, cLPos + Vec3{tremX * 0.6f, tremY * 0.6f, 0.0f}, k);
    inOutPose.lRot = LerpV(inOutPose.lRot, cLRot, k);
    inOutPose.rPole = LerpV(inOutPose.rPole, cRPole, k);
    inOutPose.lPole = LerpV(inOutPose.lPole, cLPole, k);
    inOutPose.torsoEuler = LerpV(inOutPose.torsoEuler, cTorso, k);
    inOutPose.rClavElev = LerpF(inOutPose.rClavElev, cRClavE, k);
    inOutPose.rClavPro  = LerpF(inOutPose.rClavPro,  cRClavP, k);
    inOutPose.lClavElev = LerpF(inOutPose.lClavElev, cLClavE, k);
    inOutPose.lClavPro  = LerpF(inOutPose.lClavPro,  cLClavP, k);
    inOutPose.leftHandOnWeaponWeight = LerpF(inOutPose.leftHandOnWeaponWeight, cLeftW, k);
    inOutPose.leftHandSlideY = LerpF(inOutPose.leftHandSlideY, cSlideY, k);
    inOutPose.useGuardGrip  = false;
    inOutPose.useSprintGrip = false;
    inOutPose.camKick = {-0.012f * k, -0.010f * k, -0.008f * k};

    SanitizePose(inOutPose);
}

} // namespace bfp
