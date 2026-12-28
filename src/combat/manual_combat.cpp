#include "combat/manual_combat.h"
#include "camera/fp_camera.h"
#include "movement/wasd_move.h"
#include "viewmodel/fp_animator.h"
#include "viewmodel/crossbow_profiles.h"
#include "viewmodel/melee_profiles.h"
#include "viewmodel/melee_choreography.h"
#include "rpg/fp_interact.h"
#include "rpg/fp_inventory.h"
#include "rpg/fp_notifications.h"
#include "rpg/weapon_mods.h"
#include "rpg/dev_range.h"
#include "rpg/quest_engine.h"
#include "core/config.h"
#include "core/log.h"
#include "engine/kenshi_api.h"
#include "engine/mygui_bridge.h"
#include "engine/ogre_bridge.h"
#include "input/input_manager.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bfp {

namespace {

// Exact analytic ray-segment vs capsule surface-entry parameter t in [0, 1].
// Shifts the quadratic origin to p0 = segA + dDir * s0 (within ~r of the capsule) with unit dDir
// so there is ZERO float32 catastrophic cancellation even on 1500u+ long-range sniper rays!
float ComputeRayCapsuleEntryT(const Vec3& segA, const Vec3& segB,
                              const Vec3& capA, const Vec3& capB,
                              float r, const SegmentHit& fallbackSh) {
    Vec3 d = segB - segA;
    float segLen = d.Length();
    if (segLen <= 1e-4f) return fallbackSh.s;
    Vec3 dDir = d / segLen;
    float s0 = std::clamp(fallbackSh.s, 0.0f, 1.0f) * segLen;
    Vec3 p0 = segA + dDir * s0;
    float bestS = segLen + 1.0f;

    auto acceptDs = [&](float ds) {
        float s = s0 + ds;
        if (s < 0.0f) return;
        if (s <= segLen && s < bestS) bestS = s;
    };
    auto testSphere = [&](const Vec3& c) {
        Vec3 oc = p0 - c;
        float b = oc.Dot(dDir);
        float cc = oc.LengthSq() - r * r;
        float disc = b * b - cc;
        if (disc >= 0.0f) {
            float root = std::sqrt(disc);
            float dsEnter = -b - root;
            float dsExit  = -b + root;
            if (s0 + dsExit >= 0.0f) {
                acceptDs(std::max(-s0, dsEnter));
            }
        }
    };
    testSphere(capA);
    testSphere(capB);

    Vec3 ab = capB - capA;
    float abLenSq = ab.LengthSq();
    if (abLenSq > 1e-6f) {
        Vec3 oa = p0 - capA;
        float dDotAb  = dDir.Dot(ab);
        float oaDotAb = oa.Dot(ab);
        Vec3 dPerp  = dDir - ab * (dDotAb / abLenSq);
        Vec3 oaPerp = oa   - ab * (oaDotAb / abLenSq);
        float qa = dPerp.LengthSq();
        if (qa > 1e-8f) {
            float qb = oaPerp.Dot(dPerp);
            float qc = oaPerp.LengthSq() - r * r;
            float disc = qb * qb - qa * qc;
            if (disc >= 0.0f) {
                float root = std::sqrt(disc);
                float dsEnter = (-qb - root) / qa;
                float dsExit  = (-qb + root) / qa;
                if (s0 + dsExit >= 0.0f) {
                    float ds = std::max(-s0, dsEnter);
                    float u = (oaDotAb + ds * dDotAb) / abLenSq;
                    if (u >= 0.0f && u <= 1.0f) acceptDs(ds);
                }
            }
        }
    }

    if (bestS <= segLen) return std::clamp(bestS / segLen, 0.0f, 1.0f);
    float halfChord = std::sqrt(std::max(0.0f, r * r - fallbackSh.distSq));
    return std::max(0.0f, fallbackSh.s - halfChord / segLen);
}

float ReadLimbEffectiveHp(void* hp) {
    if (!IsValidPtr(hp)) return 0.0f;
    float flesh = ReadField<float>(hp, Off::HPS_FLESH, 100.0f);
    float stun  = ReadField<float>(hp, Off::HPS_FLESH_STUN, 0.0f);
    float rig   = ReadField<float>(hp, 0x4C, 0.0f);
    if (!std::isfinite(flesh)) flesh = 100.0f;
    if (!std::isfinite(stun) || stun < 0.0f) stun = 0.0f;
    if (!std::isfinite(rig) || rig < 0.0f) rig = 0.0f;
    return flesh - stun + rig;
}

float ComputeRangedSkillFactor(void* ch) {
    auto& kenshi = GetKenshi();
    const auto& cfg = GetConfig();
    float bows = kenshi.GetWeaponSkillLevel(ch, WSTYLE_CROSSBOW);
    float prec = kenshi.GetCharacterSkill(ch, SKILL_PRECISION_SHOOTING);
    float perc = kenshi.GetCharacterSkill(ch, SKILL_PERCEPTION);
    if (cfg.debugSkillLevelOverride >= 0) {
        float ov = std::clamp(static_cast<float>(cfg.debugSkillLevelOverride), 0.0f, 150.0f);
        bows = ov;
        prec = ov;
        perc = ov;
    }
    return std::clamp((0.55f * bows + 0.30f * prec + 0.15f * perc) / 100.0f, 0.0f, 1.0f);
}

float ComputeArmInjuryFraction(void* ch) {
    if (!IsValidPtr(ch)) return 0.0f;
    auto& kenshi = GetKenshi();
    auto armDmgFor = [&](LeftRightEnum side) -> float {
        void* hp = kenshi.FindHealthPart(ch, PART_ARM, side, true);
        if (!IsValidPtr(hp)) return 0.0f;
        float rawMax = ReadField<float>(hp, Off::HPS_MAX_HEALTH, 100.0f);
        float age    = ReadField<float>(hp, 0x58, 1.0f);
        float hpMult = ReadField<float>(hp, 0x5C, 1.0f);
        if (!std::isfinite(rawMax) || rawMax < 1.0f) rawMax = 100.0f;
        if (!std::isfinite(age) || age <= 0.01f || age > 20.0f) age = 1.0f;
        if (!std::isfinite(hpMult) || hpMult <= 0.01f || hpMult > 20.0f) hpMult = 1.0f;
        float effMax = std::max(1.0f, rawMax * age * hpMult);
        float effHp = std::clamp(ReadLimbEffectiveHp(hp), 0.0f, effMax);
        return std::clamp(1.0f - (effHp / effMax), 0.0f, 1.0f);
    };
    return std::clamp(0.5f * (armDmgFor(SIDE_LEFT) + armDmgFor(SIDE_RIGHT)), 0.0f, 1.0f);
}

float NextSignedUnitRand(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    float u = static_cast<float>(state & 0xFFFFu) / 32767.5f;
    return std::clamp(u - 1.0f, -1.0f, 1.0f);
}

} // namespace

static ManualCombat g_combat;
ManualCombat& GetManualCombat() { return g_combat; }

void ManualCombat::TriggerHitMarker(bool headshot, float damage, const char* limbName) {
    hitMarkerTimer_    = headshot ? 0.34f : 0.24f;
    hitMarkerHeadshot_ = headshot;
    hitMarkerDamage_   = std::isfinite(damage) ? std::max(0.0f, damage) : 0.0f;
    hitMarkerLimb_     = (limbName && *limbName) ? limbName : "Body";
}

float ManualCombat::ComputeCrossbowBloomDeg(
    void* ch,
    const CrossbowModelProfile& xbowProfile,
    const WeaponModStats& activeMods,
    float adsBlend,
    bool isMoving,
    bool isSprinting,
    bool isAirborne,
    float recoilBloomDeg,
    float armPenalty)
{
    const float sk = ComputeRangedSkillFactor(ch);

    float baseSpreadDeg = 2.40f;
    switch (xbowProfile.id) {
        case XBOW_JUNKBOW:      baseSpreadDeg = 4.20f; break;
        case XBOW_TOOTHPICK:    baseSpreadDeg = 2.80f; break;
        case XBOW_SPRING_BAT:   baseSpreadDeg = 3.00f; break;
        case XBOW_RANGER:       baseSpreadDeg = 2.40f; break;
        case XBOW_OLDWORLD_MK1: baseSpreadDeg = 2.00f; break;
        case XBOW_OLDWORLD_MK2: baseSpreadDeg = 1.50f; break;
        case XBOW_EAGLES_CROSS: baseSpreadDeg = 1.15f; break;
        default:                baseSpreadDeg = 2.40f; break;
    }

    // Skill multiplier smoothly scales from 1.35x at Lv 0 -> 0.18x at Lv 100
    const float skillMult = 1.35f + (0.18f - 1.35f) * sk;
    const float ads = std::clamp(adsBlend, 0.0f, 1.0f);
    const float adsMult = 1.0f + (0.28f - 1.0f) * ads;
    const float modSpread = std::isfinite(activeMods.spreadMult)
        ? std::clamp(activeMods.spreadMult, 0.25f, 2.5f) : 1.0f;

    // Sensible skill floor so even full sniper attachments still reward marksmanship skill
    const float skillFloorDeg = (0.04f + 0.36f * (1.0f - sk)) * adsMult;
    float spreadDeg = std::max(baseSpreadDeg * skillMult * adsMult * modSpread, skillFloorDeg);

    // Dynamic penalties: walking, sprinting, airborne, injured arm, and live recoil bloom
    if (isAirborne) {
        spreadDeg += 4.20f;
    } else if (isSprinting) {
        spreadDeg += 2.80f;
    } else if (isMoving) {
        spreadDeg += 0.85f * (1.0f - 0.5f * sk);
    }
    spreadDeg += 1.50f * std::clamp(armPenalty, 0.0f, 1.0f);
    if (std::isfinite(recoilBloomDeg) && recoilBloomDeg > 0.0f) {
        spreadDeg += recoilBloomDeg;
    }

    return std::clamp(spreadDeg, 0.03f, 14.0f);
}

void ManualCombat::PushFeed(const std::string& msg, uint32_t rgba) {
    std::lock_guard<std::mutex> lock(feedMutex_);
    feed_.push_front({msg, rgba, 0.0f});
    while (feed_.size() > 8) feed_.pop_back();
}

void ManualCombat::CancelPendingChargeAndBuffer() {
    lmbHoldActive_ = false;
    lmbHoldSec_ = 0.0f;
    heavyChargeFrac_ = 0.0f;
    bufferedHeavyAttack_ = false;
    bufferedHeavyCharge_ = 0.0f;
    swingBufferTimer_ = 0.0f;
    bufferedDirOverride_ = false;
}

void ManualCombat::CacheTechniquesIfNeeded() {
    if (techsCached_) return;
    auto& kenshi = GetKenshi();

    auto atks = kenshi.GetAllAttackTechniques();
    auto defs = kenshi.GetAllDefenseTechniques();
    if (atks.empty() && defs.empty()) return;

    for (void* t : atks) {
        if (!IsValidPtr(t)) continue;
        bool isBlk = ReadField<uint8_t>(t, Off::CTD_IS_BLOCK, 0) != 0;
        bool isDdg = ReadField<uint8_t>(t, Off::CTD_IS_DODGE, 0) != 0;
        if (isBlk) { defBlocks_.push_back(t); continue; }
        if (isDdg) { defDodges_.push_back(t); continue; }

        atkAll_.push_back(t);

        // Inspect first ImpactPoint's CutDirection to bucket directional swings
        auto* ips = reinterpret_cast<const Lektor<uint8_t>*>(
            reinterpret_cast<const uint8_t*>(t) + Off::CTD_IMPACT_POINTS);
        CutDirection dir = CUT_DEFAULT;
        if (IsValidPtr(ips) && IsValidPtr(ips->stuff) && ips->count > 0 && ips->count < 16) {
            dir = static_cast<CutDirection>(*reinterpret_cast<const int*>(ips->stuff));
        }

        switch (dir) {
            case CUT_DOWNWARD: atkDown_.push_back(t); break;
            case CUT_LEFT:     atkLeft_.push_back(t); break;
            case CUT_RIGHT:    atkRight_.push_back(t); break;
            case CUT_THRUST:   atkThrust_.push_back(t); break;
            default:           atkRight_.push_back(t); break;
        }
    }

    for (void* t : defs) {
        if (!IsValidPtr(t)) continue;
        bool isBlk = ReadField<uint8_t>(t, Off::CTD_IS_BLOCK, 0) != 0;
        bool isDdg = ReadField<uint8_t>(t, Off::CTD_IS_DODGE, 0) != 0;
        bool isStm = ReadField<uint8_t>(t, Off::CTD_STUMBLE_DODGE, 0) != 0;
        const auto* animStr = reinterpret_cast<const MsvcString*>(
            reinterpret_cast<const uint8_t*>(t) + Off::CTD_ANIM_NAME);
        bool nameDodge = animStr && animStr->c_str() && (std::strstr(animStr->c_str(), "dodge") != nullptr || std::strstr(animStr->c_str(), "Dodge") != nullptr);
        if (isDdg || isStm || nameDodge) defDodges_.push_back(t);
        else if (isBlk) defBlocks_.push_back(t);
    }
    if (defDodges_.empty()) {
        for (void* t : atks) {
            if (!IsValidPtr(t)) continue;
            bool isStm = ReadField<uint8_t>(t, Off::CTD_STUMBLE_DODGE, 0) != 0;
            const auto* animStr = reinterpret_cast<const MsvcString*>(
                reinterpret_cast<const uint8_t*>(t) + Off::CTD_ANIM_NAME);
            bool nameDodge = animStr && animStr->c_str() && (std::strstr(animStr->c_str(), "dodge") != nullptr || std::strstr(animStr->c_str(), "Dodge") != nullptr);
            if (isStm || nameDodge) defDodges_.push_back(t);
        }
    }

    techsCached_ = true;
    LogInfo("Cached combat techniques: atkAll=%zu (down=%zu left=%zu right=%zu thrust=%zu) blocks=%zu dodges=%zu",
            atkAll_.size(), atkDown_.size(), atkLeft_.size(), atkRight_.size(), atkThrust_.size(),
            defBlocks_.size(), defDodges_.size());
}

void* ManualCombat::PickAttackTechnique(CutDirection dir) {
    const std::vector<void*>* bucket = &atkAll_;
    if      (dir == CUT_DOWNWARD && !atkDown_.empty())   bucket = &atkDown_;
    else if (dir == CUT_LEFT     && !atkLeft_.empty())   bucket = &atkLeft_;
    else if (dir == CUT_RIGHT    && !atkRight_.empty())  bucket = &atkRight_;
    else if (dir == CUT_THRUST   && !atkThrust_.empty()) bucket = &atkThrust_;

    if (bucket->empty()) return nullptr;
    void* tech = (*bucket)[comboIdx_ % bucket->size()];
    ++comboIdx_;
    return tech;
}

void* ManualCombat::PickBlockTechnique() {
    if (defBlocks_.empty()) return nullptr;
    return defBlocks_[comboIdx_ % defBlocks_.size()];
}

void* ManualCombat::PickDodgeTechnique() {
    if (defDodges_.empty()) return nullptr;
    return defDodges_[comboIdx_ % defDodges_.size()];
}

CutDirection ManualCombat::DetermineSwingDirection() const {
    if (!GetConfig().enableDirectionalSwings) {
        static const CutDirection cycle[4] = {CUT_RIGHT, CUT_LEFT, CUT_DOWNWARD, CUT_THRUST};
        return cycle[comboIdx_ % 4];
    }
    auto& cam = GetFPCamera();
    float dx = cam.GetLastMouseDx();
    float dy = cam.GetLastMouseDy();
    if (std::fabs(dx) < 2.0f && std::fabs(dy) < 2.0f) {
        // Default alternating horizontal / overhead combo when mouse is steady
        static const CutDirection cycle[3] = {CUT_RIGHT, CUT_LEFT, CUT_DOWNWARD};
        return cycle[comboIdx_ % 3];
    }
    if (std::fabs(dx) > std::fabs(dy)) {
        return (dx > 0.0f) ? CUT_RIGHT : CUT_LEFT;
    }
    return (dy < 0.0f) ? CUT_DOWNWARD : CUT_THRUST;
}

void ManualCombat::StartSwing(void* playerChar, CutDirection dir, bool isHeavy, float heavyChargeFrac) {
    auto& kenshi = GetKenshi();
    auto& cfg = GetConfig();
    auto& cam = GetFPCamera();

    // Immediately trigger crisp combat body pivot toward camera aim (e.g. running away then attacking behind you!)
    if (cam.IsEnabled()) {
        kenshi.FaceDirection(playerChar, cam.GetFlatForward());
        GetWasdMovement().TriggerCombatFaceTurn(0.55f);
    }

    WeaponInfo wi = kenshi.GetWeaponInfo(playerChar);
    if (debugStyleOverride_ >= 0) wi.style = static_cast<WeaponStyle>(debugStyleOverride_);
    bool airborne = GetWasdMovement().IsAirborne();
    WeaponModStats meleeMods = GetWeaponMods().GetActiveWeaponStats();

    // Resolve exact melee weapon archetype & live RPG weapon / Martial Arts skill level!
    MeleeArchetype arch = DetectMeleeArchetype(wi.style, wi.weaponName.c_str());
    float effSkill = (cfg.debugSkillLevelOverride >= 0)
        ? static_cast<float>(cfg.debugSkillLevelOverride)
        : wi.skillLevel;
    float skillSpd = 0.92f + 0.004f * std::clamp(effSkill, 0.0f, 65.0f);
    float totalSpd = meleeMods.swingSpeedMult * skillSpd;

    MeleeMoveTiming mt{};
    if (isHeavy && !airborne) {
        float cf = std::clamp(heavyChargeFrac, 0.0f, 1.0f);
        mt = GetFPAnimator().TriggerHeavyAttack(arch, cf, totalSpd, effSkill);
        bufferedDirOverride_ = false;
        activeAttackIsHeavy_ = true;
        activeHeavyChargeFrac_ = cf;
        activeMoveDamageMult_ = std::clamp(mt.damageMult, 0.95f, 2.05f);
        activeMoveHit2DamageMult_ = mt.IsMultiHit() ? std::clamp(mt.hit2DamageMult, 0.65f, 1.85f) : activeMoveDamageMult_;
        meleeComboStep_ = 0;
        meleeComboResetTimer_ = 0.0f;
    } else {
        int chainLen = std::max(1, GetComboChainLength(static_cast<int>(arch), effSkill));
        int curStep  = (meleeComboResetTimer_ > 0.0f) ? (meleeComboStep_ % chainLen) : 0;
        mt = GetFPAnimator().TriggerComboAttack(
            arch, dir, curStep, airborne, bufferedDirOverride_, totalSpd, effSkill);
        bufferedDirOverride_ = false;
        activeAttackIsHeavy_ = false;
        activeHeavyChargeFrac_ = 0.0f;
        activeMoveDamageMult_ = std::clamp(mt.damageMult, 0.65f, 1.85f);
        activeMoveHit2DamageMult_ = mt.IsMultiHit() ? std::clamp(mt.hit2DamageMult, 0.65f, 1.85f) : activeMoveDamageMult_;
        meleeComboStep_ = (curStep + 1) % chainLen;
        meleeComboResetTimer_ = mt.durationSec + mt.recoveryAfterSec + kMeleeComboWindowSec;
    }
    lastSwingHitPhase_ = 0;
    activeAttackIsAirborne_ = airborne;
    activeMoveName_ = mt.moveName ? mt.moveName : "";
    activeMoveIsSkillSpecial_ = (mt.requiredSkillLevel > 0);

    // Play native Wwise weapon swing whoosh / unarmed punch or kick audio!
    bool isKickMove = (wi.style == WSTYLE_UNARMED) &&
                      (airborne ||
                       mt.move == MeleeMoveId::UnarmedLowKick ||
                       mt.move == MeleeMoveId::UnarmedJumpKick ||
                       mt.move == MeleeMoveId::UnarmedMegaKick ||
                       mt.move == MeleeMoveId::UnarmedFlyingKnee);
    kenshi.PlayWeaponSwingSound(playerChar, wi, isKickMove);

    if (!GetFPCamera().IsEnabled()) {
        if (void* tech = PickAttackTechnique(mt.effectiveCutDir)) {
            kenshi.PlayCombatTechnique(playerChar, tech, 1.15f);
        }
    }

    swingRecoveryAfterAnim_ = std::clamp(mt.recoveryAfterSec, 0.06f, 0.38f);

    swingInProgress_ = true;
    swingActive_ = false;
    swingElapsed_ = 0.0f;
    swingCooldown_ = cfg.swingCooldownSec;
    swingBufferTimer_ = 0.0f;
    currentCutDir_ = mt.effectiveCutDir;
    ++comboIdx_;
    ++swingCounter_;
    sweep_.BeginNewSwing(swingCounter_);
}

void ManualCombat::TriggerTestSwing(CutDirection dir, bool forceAirborne) {
    void* player = GetKenshi().GetControlledCharacter();
    if (!IsValidPtr(player)) return;
    WeaponInfo wi = GetKenshi().GetWeaponInfo(player);
    if (debugStyleOverride_ >= 0) wi.style = static_cast<WeaponStyle>(debugStyleOverride_);
    bool airborne = forceAirborne || GetWasdMovement().IsAirborne();
    GetFPAnimator().TriggerAttack(dir, wi.style, airborne);
    swingInProgress_ = true;
    swingActive_ = false;
    swingElapsed_ = 0.0f;
    lastSwingHitPhase_ = 0;
    activeAttackIsHeavy_ = false;
    activeHeavyChargeFrac_ = 0.0f;
    activeAttackIsAirborne_ = airborne;
    activeMoveDamageMult_ = 1.0f;
    activeMoveHit2DamageMult_ = 1.0f;
    activeMoveName_.clear();
    activeMoveIsSkillSpecial_ = false;
    currentCutDir_ = dir;
    ++comboIdx_;
    ++swingCounter_;
    sweep_.BeginNewSwing(swingCounter_);
}

void ManualCombat::StartDodge(void* playerChar) {
    CancelPendingChargeAndBuffer();
    auto& kenshi = GetKenshi();
    auto& cam = GetFPCamera();
    GetFPAnimator().TriggerDodge();
    if (!cam.IsEnabled()) {
        void* tech = PickDodgeTechnique();
        if (tech) kenshi.PlayCombatTechnique(playerChar, tech, 1.15f);
    }
    if (cam.IsEnabled()) {
        // Quick evasive footwork burst in Action Cam (1st or 3rd person!) without locking CharMovement!
        auto& input = GetInput();
        Vec3 dodgeDir = -cam.GetFlatForward();
        if (input.IsKeyDown('A')) dodgeDir = -cam.GetFlatRight();
        else if (input.IsKeyDown('D')) dodgeDir = cam.GetFlatRight();
        else if (input.IsKeyDown('W')) dodgeDir = cam.GetFlatForward();
        kenshi.ClearCombatMovementLock(playerChar);
        kenshi.SetDirectMovement(playerChar, dodgeDir.Normalized(), 120.0f);
        kenshi.PlayCharacterSound(playerChar, "Footsteps", 0u);
    }
    dodgeCooldown_ = 0.85f;
    PushFeed("DODGE", 0xFF66E0FF);
}

AimedLimbInfo ManualCombat::RaycastAimedLimb(const std::vector<CharacterHitboxSet>& sets, float maxRange) const {
    AimedLimbInfo best{};
    auto& cam = GetFPCamera();
    if (!cam.IsEnabled()) return best;

    Vec3 origin = cam.GetEyePosition();
    Vec3 pivot  = cam.GetPivotPosition();
    if (!pivot.IsFinite()) pivot = origin;
    float zoomDist = cam.GetActualZoomDist();
    float minRayT  = std::max(0.0f, zoomDist - 4.0f);
    float maxRayT  = maxRange + zoomDist;
    if (maxRayT <= 1e-4f) return best;

    Vec3 dir = cam.GetAimRayForward();
    if (!dir.IsFinite() || dir.LengthSq() < 1e-4f) {
        dir = cam.GetForward();
    } else {
        dir = dir.Normalized();
    }
    Vec3 rayEnd = origin + dir * maxRayT;
    float bestEntryDist = maxRayT + 1.0f;
    float bestDistSq = 1e12f;

    for (const auto& set : sets) {
        if (set.isFriendly || set.isDead) continue;
        for (const auto& limb : set.limbs) {
            if (limb.severed) continue;
            SegmentHit sh = ClosestPointsSegmentSegment(origin, rayEnd, limb.capsule.a, limb.capsule.b);
            float hitRad = limb.capsule.radius * 1.15f;
            if (sh.distSq <= hitRad * hitRad) {
                float axisDist = sh.s * maxRayT;
                if (axisDist < minRayT) continue;
                float tEntry = ComputeRayCapsuleEntryT(origin, rayEnd, limb.capsule.a, limb.capsule.b, hitRad, sh);
                float entryDist = tEntry * maxRayT;
                if (!best.valid || entryDist < bestEntryDist - 0.02f ||
                    (std::fabs(entryDist - bestEntryDist) <= 0.02f && sh.distSq < bestDistSq)) {
                    bestEntryDist = entryDist;
                    bestDistSq = sh.distSq;
                    best.valid = true;
                    best.charName = !set.charName.empty() ? set.charName : "Target";
                    best.limbName = limb.name ? limb.name : "Limb";
                    best.partType = limb.partType;
                    best.health = limb.health;
                    best.maxHealth = limb.maxHealth;
                    Vec3 surfaceHit = origin + dir * entryDist;
                    best.distance = (surfaceHit - pivot).Length();
                    best.hitWorldPos = surfaceHit;
                    best.character = set.character;
                    best.healthPart = limb.healthPartPtr;
                }
            }
        }
    }
    return best;
}

bool ManualCombat::ShouldSuppressPlayerAutoCombat(void* ch) const {
    auto& cfg = GetConfig();
    if (!cfg.customCombatEnabled || !cfg.suppressVanillaAutoAttack) return false;
    if (!GetFPCamera().IsEnabled()) return false;
    return ch != nullptr && ch == GetKenshi().GetControlledCharacter();
}

bool ManualCombat::ShouldKeepWeaponDrawn(void* ch) const {
    if (allowNextSheathe_) return false;
    if (!GetFPCamera().IsEnabled() || !wantWeaponDrawn_) return false;
    auto& kenshi = GetKenshi();
    if (!IsValidPtr(ch) || ch != kenshi.GetControlledCharacter()) return false;
    // Allow engine sheathe during inventory unequip/drop, dialogue, KO/death, ragdoll, or restrained states!
    if (GetFPInventory().IsNativeInventoryOpen() || GetFPInventory().IsOpen() ||
        kenshi.IsAnyNativeUiModalOpen() ||
        GetFPInteract().IsInDialogue() ||
        kenshi.IsCharacterUnconsciousOrDead(ch) || kenshi.IsCharacterRagdolled(ch) ||
        kenshi.GetCharRpgState(ch).IsMovementBlockedByState()) {
        return false;
    }
    return true;
}

bool ManualCombat::ShouldBlockAutoDrawWeapon(void* ch, void* requestedWeapon) const {
    if (allowNextDraw_) return false;
    if (!GetFPCamera().IsEnabled()) return false;
    auto& kenshi = GetKenshi();
    if (!IsValidPtr(ch) || ch != kenshi.GetControlledCharacter()) return false;
    // Allow inventory equip/unequip, dialogue, KO/death, ragdoll, and restrained states cleanly!
    if (GetFPInventory().IsNativeInventoryOpen() || GetFPInventory().IsOpen() ||
        kenshi.IsAnyNativeUiModalOpen() ||
        GetFPInteract().IsInDialogue() ||
        kenshi.IsCharacterUnconsciousOrDead(ch) || kenshi.IsCharacterRagdolled(ch) ||
        kenshi.GetCharRpgState(ch).IsMovementBlockedByState()) {
        return false;
    }
    // Block close-range AI crossbow -> melee weapon auto-swaps (Task_EquipBestWeapon @ 0x346C30 &
    // Task_MeleeAttack::selectBestWeapon @ 0x345C10) AND block AI re-drawing after manual sheathe (R)!
    if (kenshi.IsWeaponInHands(ch)) {
        void* cur = ReadField<void*>(ch, Off::CHAR_WEAPON_IN_HANDS, nullptr);
        if (requestedWeapon != cur) {
            return true;
        }
    }
    if (explicitlySheathed_) {
        return true;
    }
    return false;
}

bool ManualCombat::ShouldBlockAutoCrossbowFire(void* shooter) const {
    if (allowNextCrossbowFire_) return false;
    if (!GetFPCamera().IsEnabled()) return false;
    return IsValidPtr(shooter) && shooter == GetKenshi().GetControlledCharacter();
}

bool ManualCombat::BeginPhysicsHarpoonHit(void* victim, void* shooter, void* harpoon) {
    pendingHarpoonImpact_ = {};
    pendingBluntDamageMult_ = 1.0f;

    if (!GetConfig().customCombatEnabled || !IsValidPtr(victim) || !IsValidPtr(harpoon)) {
        return false;
    }
    auto& kenshi = GetKenshi();
    auto& ogre   = GetOgre();
    void* med = kenshi.GetMedicalSystem(victim);
    if (!IsValidPtr(med)) return false;

    void* boltNode = ReadField<void*>(harpoon, 0x58, nullptr);
    if (!IsValidPtr(boltNode)) return false;

    Vec3 boltPos = ogre.NodeGetDerivedPosition(boltNode);
    if (!boltPos.IsFinite()) return false;

    // Convert Ogre floating-origin SceneNode coordinates -> Kenshi world coordinates!
    // Apply originOff whenever shifted boltPos is strictly closer to victim world position
    // (fixes <= 100u floating-origin shift mismatch!).
    void* vAnim = kenshi.GetAnimationClass(victim);
    void* vSn   = IsValidPtr(vAnim) ? ReadField<void*>(vAnim, 0xB0, nullptr) : nullptr;
    if (IsValidPtr(vSn)) {
        Vec3 vSnPos = ogre.NodeGetDerivedPosition(vSn);
        Vec3 vWorld = kenshi.GetCharacterPosition(victim);
        if (vSnPos.IsFinite() && vWorld.IsFinite()) {
            Vec3 originOff = vWorld - vSnPos;
            if (((boltPos + originOff) - vWorld).LengthSq() < (boltPos - vWorld).LengthSq()) {
                boltPos += originOff;
            }
        }
    }

    Quat boltOri = ogre.NodeGetDerivedOrientation(boltNode);
    Vec3 boltDir = boltOri.Rotate({0.0f, 0.0f, 1.0f});
    if (!boltDir.IsFinite() || boltDir.LengthSq() < 0.01f) {
        Vec3 shooterPos = IsValidPtr(shooter) ? kenshi.GetCharacterPosition(shooter) : (boltPos - Vec3{0, 0, 1});
        boltDir = (boltPos - shooterPos).Normalized();
    } else {
        boltDir = boltDir.Normalized();
    }

    // Build victim's live scaled, gap-free anatomical capsules and intersect the bolt's exact 3D trajectory!
    CharacterHitboxSet set;
    if (!BuildCharacterHitboxes(victim, shooter, set) || set.limbs.empty()) {
        return false;
    }

    // Widen backward sweep (-36u .. +6u = 42u) to compensate Harpoon::update's 1-frame async
    // double-translation overshoot on high-velocity Eagle's Cross / Oldworld MkII bolts!
    constexpr float kBackSweep  = 36.0f;
    constexpr float kFrontSweep = 6.0f;
    constexpr float kSegLen     = kBackSweep + kFrontSweep;
    Vec3 segA = boltPos - boltDir * kBackSweep;
    Vec3 segB = boltPos + boltDir * kFrontSweep;

    const LimbCapsule* bestDirect = nullptr;
    float bestDirectEntryDist = kSegLen + 1.0f;
    float bestDirectDistSq = 1e12f;
    Vec3  bestDirectImpactPos = boltPos;

    const LimbCapsule* bestNearest = nullptr;
    float bestNearestDistSq = 1e12f;
    Vec3  bestNearestImpactPos = boltPos;

    for (const auto& limb : set.limbs) {
        if (!IsValidPtr(limb.healthPartPtr) || limb.severed) continue;
        SegmentHit sh = ClosestPointsSegmentSegment(segA, segB, limb.capsule.a, limb.capsule.b);
        float hitRad = limb.capsule.radius * 1.15f;
        // Exact analytic capsule surface-entry priority: smallest entryDist ALWAYS wins (consistent 0.02u tie eps!)
        if (sh.distSq <= hitRad * hitRad) {
            float tEntry = ComputeRayCapsuleEntryT(segA, segB, limb.capsule.a, limb.capsule.b, hitRad, sh);
            float entryDist = tEntry * kSegLen;
            if (!bestDirect || entryDist < bestDirectEntryDist - 0.02f ||
                (std::fabs(entryDist - bestDirectEntryDist) <= 0.02f && sh.distSq < bestDirectDistSq)) {
                bestDirectEntryDist = entryDist;
                bestDirectDistSq = sh.distSq;
                bestDirect = &limb;
                bestDirectImpactPos = segA + boltDir * entryDist;
            }
        }
        // Fallback: closest limb capsule to exact impact point (handles grazing Havok capsule hits cleanly!)
        SegmentHit ptHit = ClosestPointsSegmentSegment(boltPos, boltPos, limb.capsule.a, limb.capsule.b);
        if (ptHit.distSq < bestNearestDistSq) {
            bestNearestDistSq = ptHit.distSq;
            bestNearest = &limb;
            bestNearestImpactPos = ptHit.pointOnSeg2;
        }
    }

    const LimbCapsule* chosen = bestDirect ? bestDirect : bestNearest;
    if (!chosen || !IsValidPtr(chosen->healthPartPtr)) return false;
    Vec3 impactPos = bestDirect ? bestDirectImpactPos : bestNearestImpactPos;

    // Match the firing bolt from our 16-shot ring buffer (immune to squad switches & multi-shot rapid fire!)
    FiredBoltContext* matchedBolt = nullptr;
    float bestBoltScore = 1e12f;
    for (size_t i = 0; i < kRecentBoltCapacity; ++i) {
        auto& b = recentBolts_[i];
        if (!b.valid || b.shooter != shooter) continue;
        Vec3 rel = boltPos - b.muzzlePos;
        float along = rel.Dot(b.shotDir);
        if (along < -8.0f) continue;
        Vec3 closestOnRay = b.muzzlePos + b.shotDir * std::max(0.0f, along);
        float perpDist = (boltPos - closestOnRay).Length();
        float targetBonus = (b.expectedTarget == victim) ? -6.0f : 0.0f;
        float score = perpDist + b.ageSec * 2.5f + targetBonus;
        if (score < bestBoltScore) {
            bestBoltScore = score;
            matchedBolt = &b;
        }
    }

    auto& ctx = kenshi.GetCustomHitContext();
    ctx.active        = true;
    ctx.forcedMedical = med;
    ctx.forcedPart    = chosen->healthPartPtr;
    ctx.forcedForce   = boltDir * 18.0f;
    ctx.damageMult    = 1.0f;
    ctx.bleedMult     = 1.0f;
    ctx.apBonus       = 0.0f;
    pendingBluntDamageMult_ = 1.0f;

    bool isPlayerShot = IsValidPtr(shooter) &&
                        (shooter == kenshi.GetControlledCharacter() || matchedBolt != nullptr);
    if (isPlayerShot) {
        WeaponModStats rMods = matchedBolt
            ? matchedBolt->mods
            : GetWeaponMods().GetActiveWeaponStats();
        if (matchedBolt) {
            matchedBolt->valid = false;
        }
        ctx.damageMult          = rMods.cutDamageMult;
        pendingBluntDamageMult_ = rMods.bluntDamageMult;
        ctx.bleedMult           = rMods.bleedMult;
        ctx.apBonus             = rMods.armourPenBonus;
        ctx.forcedForce         = boltDir * (18.0f * rMods.severForceMult);

        const char* vName = !set.charName.empty() ? set.charName.c_str() : "Target";
        const char* lName = chosen->name ? chosen->name : "Body";
        pendingHarpoonImpact_.active         = true;
        pendingHarpoonImpact_.isPlayerShot   = true;
        pendingHarpoonImpact_.victim         = victim;
        pendingHarpoonImpact_.struckPart     = chosen->healthPartPtr;
        pendingHarpoonImpact_.partType       = chosen->partType;
        pendingHarpoonImpact_.victimName     = vName;
        pendingHarpoonImpact_.limbName       = lName;
        pendingHarpoonImpact_.impactWorldPos = impactPos;
        pendingHarpoonImpact_.preHitLimbHp   = ReadLimbEffectiveHp(chosen->healthPartPtr);

        char buf[144];
        if (chosen->partType == PART_HEAD) {
            std::snprintf(buf, sizeof(buf), "HEADSHOT! %s [%s]", vName, lName);
            PushFeed(buf, 0xFF4866FF);
        } else {
            std::snprintf(buf, sizeof(buf), "BOLT HIT %s [%s]", vName, lName);
            PushFeed(buf, 0xFF66FFAA);
        }
        LogInfo("[CROSSBOW-HIT] Physics limb hit: victim=\"%s\" limb=\"%s\" direct=%d entryT=%.3f boltPos=(%.1f,%.1f,%.1f)",
                vName, lName, bestDirect ? 1 : 0, bestDirect ? (bestDirectEntryDist / kSegLen) : -1.0f,
                boltPos.x, boltPos.y, boltPos.z);
    }
    return true;
}

void ManualCombat::EndPhysicsHarpoonHit(void* victim, void* /*shooter*/, bool engineHitResult, float rawAppliedDamage) {
    pendingBluntDamageMult_ = 1.0f;
    if (!pendingHarpoonImpact_.active || pendingHarpoonImpact_.victim != victim) {
        pendingHarpoonImpact_ = {};
        return;
    }

    const auto imp = pendingHarpoonImpact_;
    pendingHarpoonImpact_ = {};

    if (!imp.isPlayerShot) return;

    float postHp = ReadLimbEffectiveHp(imp.struckPart);
    float hpDrop = std::max(0.0f, imp.preHitLimbHp - postHp);
    float dealt  = (hpDrop > 0.05f) ? hpDrop : std::max(0.0f, rawAppliedDamage);
    if (engineHitResult || dealt > 0.05f) {
        TriggerHitMarker(imp.partType == PART_HEAD, dealt, imp.limbName.c_str());
        GetDevRange().RecordShotImpact(
            victim,
            static_cast<int>(imp.partType),
            imp.limbName.c_str(),
            imp.impactWorldPos,
            dealt);
    }
}

void ManualCombat::ResetOnWorldUnload() {
    lastPlayerChar_ = nullptr;
    techsCached_ = false;
    atkAll_.clear();
    atkDown_.clear();
    atkLeft_.clear();
    atkRight_.clear();
    atkThrust_.clear();
    defBlocks_.clear();
    defDodges_.clear();
    swingInProgress_ = false;
    swingActive_ = false;
    swingElapsed_ = 0.0f;
    swingCooldown_ = 0.0f;
    meleeComboStep_ = 0;
    meleeComboResetTimer_ = 0.0f;
    activeMoveDamageMult_ = 1.0f;
    activeMoveHit2DamageMult_ = 1.0f;
    lastSwingHitPhase_ = 0;
    activeMoveName_.clear();
    activeMoveIsSkillSpecial_ = false;
    CancelPendingChargeAndBuffer();
    activeAttackIsHeavy_ = false;
    activeHeavyChargeFrac_ = 0.0f;
    activeAttackIsAirborne_ = false;
    blocking_ = false;
    parryAttemptActive_ = false;
    justParried_ = false;
    wasStumbling_ = false;
    wantWeaponDrawn_ = false;
    explicitlySheathed_ = false;
    blockHoldTime_ = 0.0f;
    parryCooldown_ = 0.0f;
    blockReleaseCooldown_ = 0.0f;
    stumbleFlashTimer_ = 0.0f;
    dodgeCooldown_ = 0.0f;
    crossbowLoaded_ = false;
    crossbowReloading_ = false;
    prevCrossbowReloading_ = false;
    crossbowHasAmmo_ = false;
    crossbowReloadFrac_ = 0.0f;
    crossbowFireCooldown_ = 0.0f;
    crossbowMsgCooldown_ = 0.0f;
    recoilBloomDeg_ = 0.0f;
    currentCrossbowBloomRad_ = 0.0f;
    currentAimSwayPitchRad_ = 0.0f;
    currentAimSwayYawRad_ = 0.0f;
    for (auto& b : recentBolts_) b = {};
    recentBoltHead_ = 0;
    pendingHarpoonImpact_ = {};
    pendingBluntDamageMult_ = 1.0f;
    hitMarkerTimer_ = 0.0f;
    hitMarkerHeadshot_ = false;
    hitMarkerDamage_ = 0.0f;
    hitMarkerLimb_.clear();
    stickyTargetChar_ = nullptr;
    stickyTargetGraceSec_ = 0.0f;
    stickyAimedLimbIdx_ = -1;
    lastTargetCard_ = {};
    aiGuardedChar_ = nullptr;
    savedHoldOrder_ = false;
    savedPassiveOrder_ = false;
    prevHoldingCrossbow_ = false;
    GetFPCamera().SetCrossbowAdsTarget(false);
    sweep_.EndSwing();
    GetFPAnimator().Reset();
    {
        std::lock_guard<std::mutex> fLock(feedMutex_);
        feed_.clear();
    }
    std::lock_guard<std::mutex> lock(snapMutex_);
    latestSnap_ = {};
}

void ManualCombat::SetWeaponDrawn(void* ch, bool draw) {
    if (!IsValidPtr(ch)) return;
    CancelPendingChargeAndBuffer();
    auto& kenshi = GetKenshi();
    if (draw) {
        wantWeaponDrawn_ = true;
        explicitlySheathed_ = false;
        if (!kenshi.IsWeaponInHands(ch)) {
            const char* usedSlot = nullptr;
            const char* wName = nullptr;
            allowNextDraw_ = true;
            bool drew = kenshi.DrawWeaponFromSlot(ch, preferredSlot_.c_str(), &usedSlot, &wName);
            allowNextDraw_ = false;
            if (drew) {
                if (usedSlot) preferredSlot_ = usedSlot;
                WeaponInfo drawnWi = kenshi.GetWeaponInfo(ch);
                GetFPAnimator().TriggerDrawWeapon(drawnWi.style, DetectMeleeArchetype(drawnWi.style, drawnWi.weaponName.c_str()));
                kenshi.PlayWeaponDrawSheatheSound(ch, drawnWi, true);
                char buf[96];
                std::snprintf(buf, sizeof(buf), "DRAWN: %s [%s]",
                              wName ? wName : "Weapon",
                              (usedSlot && std::strcmp(usedSlot, "hip") == 0) ? "Secondary" : "Primary");
                PushFeed(buf, 0xFFE6C878);
            } else {
                PushFeed("NO WEAPON EQUIPPED", 0xFFBBBBBB);
            }
        }
    } else {
        wantWeaponDrawn_ = false;
        explicitlySheathed_ = true;
        if (kenshi.IsWeaponInHands(ch)) {
            WeaponInfo prevWi = kenshi.GetWeaponInfo(ch);
            allowNextSheathe_ = true;
            kenshi.SheatheWeapon(ch);
            allowNextSheathe_ = false;
            GetFPAnimator().TriggerSheatheWeapon();
            kenshi.PlayWeaponDrawSheatheSound(ch, prevWi, false);
            PushFeed("SHEATHED / UNARMED", 0xFFAAC8E0);
        }
    }
}

void ManualCombat::ToggleWeaponDraw(void* ch) {
    if (!IsValidPtr(ch)) return;
    bool drawnNow = GetKenshi().IsWeaponInHands(ch);
    SetWeaponDrawn(ch, !drawnNow);
}

void ManualCombat::SwitchWeaponSlot(void* ch) {
    if (!IsValidPtr(ch)) return;
    CancelPendingChargeAndBuffer();
    auto& kenshi = GetKenshi();

    bool hasBack = kenshi.HasWeaponInSlot(ch, "back");
    bool hasHip  = kenshi.HasWeaponInSlot(ch, "hip");
    if (!hasBack && !hasHip) {
        PushFeed("NO WEAPONS EQUIPPED", 0xFFBBBBBB);
        return;
    }

    const char* curSlot = kenshi.GetDrawnWeaponSlot(ch);
    const char* nextSlot = nullptr;
    if (hasBack && hasHip) {
        if (curSlot && std::strcmp(curSlot, "back") == 0) nextSlot = "hip";
        else if (curSlot && std::strcmp(curSlot, "hip") == 0) nextSlot = "back";
        else nextSlot = (preferredSlot_ == "back") ? "hip" : "back";
    } else {
        nextSlot = hasBack ? "back" : "hip";
        if (curSlot && std::strcmp(curSlot, nextSlot) == 0) {
            PushFeed("ONLY 1 WEAPON EQUIPPED", 0xFFBBBBBB);
            return;
        }
    }

    // Sheathe current weapon cleanly before drawing the other slot!
    if (kenshi.IsWeaponInHands(ch)) {
        allowNextSheathe_ = true;
        kenshi.SheatheWeapon(ch);
        allowNextSheathe_ = false;
    }

    preferredSlot_ = nextSlot;
    wantWeaponDrawn_ = true;
    explicitlySheathed_ = false;
    const char* usedSlot = nullptr;
    const char* wName = nullptr;
    allowNextDraw_ = true;
    bool drew = kenshi.DrawWeaponFromSlot(ch, nextSlot, &usedSlot, &wName);
    allowNextDraw_ = false;
    if (drew) {
        if (usedSlot) preferredSlot_ = usedSlot;
        WeaponInfo drawnWi = kenshi.GetWeaponInfo(ch);
        GetFPAnimator().TriggerDrawWeapon(drawnWi.style, DetectMeleeArchetype(drawnWi.style, drawnWi.weaponName.c_str()));
        kenshi.PlayWeaponDrawSheatheSound(ch, drawnWi, true);
        // Kill any residual combat-chase velocity immediately on weapon switch so switching off crossbow NEVER walks into melee!
        if (GetFPCamera().IsEnabled()) {
            kenshi.ClearCombatMovementLock(ch);
            kenshi.SetDirectMovement(ch, {0.0f, 0.0f, 0.0f}, 0.0f);
        }
        char buf[96];
        std::snprintf(buf, sizeof(buf), "WEAPON: %s [%s]",
                      wName ? wName : "Weapon",
                      (usedSlot && std::strcmp(usedSlot, "hip") == 0) ? "Secondary" : "Primary");
        PushFeed(buf, 0xFF88E8FF);
    }
}

bool ManualCombat::OnVanillaMeleeHit(void* victim, CutDirection /*dir*/, KenshiDamages* dmg, void* attacker, int& outHitMaterial) {
    auto& cfg = GetConfig();
    if (!cfg.customCombatEnabled || !GetFPCamera().IsEnabled()) return false;

    void* player = GetKenshi().GetControlledCharacter();
    if (!IsValidPtr(player)) return false;

    // 1. Suppress vanilla RNG hits dealed BY the player — our swept-blade hitbox engine owns player hits!
    if (cfg.suppressVanillaAutoHit && attacker == player) {
        outHitMaterial = 0; // HIT_MISS
        return true;
    }

    // 2. Intercept incoming enemy hits AGAINST the player for manual Block & Timed Perfect Parry!
    //    RANGED WEAPONS CANNOT BLOCK — holding RMB with a crossbow is Iron-Sights ADS, never a melee guard!
    if (victim == player && IsValidPtr(dmg)) {
        WeaponInfo playerWi = GetKenshi().GetWeaponInfo(player);
        bool canDefend = !playerWi.isCrossbow &&
                         !GetKenshi().IsCharacterUnconsciousOrDead(player) &&
                         !GetKenshi().IsCharacterRagdolled(player) &&
                         !GetKenshi().IsCharacterStumbling(player);
        if (blocking_ && canDefend) {
            if (parryAttemptActive_ && blockHoldTime_ <= parryWindowLimit_) {
                // PERFECT PARRY! Negate damage completely, trigger a crisp 1-step LIGHT stagger
                // (total dmg = 3.0f stays under Character::_startStumble's heavy-knockback threshold so
                // enemies recoil right in front of you for a riposte instead of launching 50 ft!),
                // and play layered native Wwise Parry + Steel Deflection SFX!
                if (IsValidPtr(attacker) && attacker != player) {
                    void* chestHp = GetKenshi().FindHealthPart(attacker, PART_TORSO, SIDE_LEFT, true);
                    void* chestData = IsValidPtr(chestHp) ? ReadField<void*>(chestHp, Off::HPS_GAMEDATA, nullptr) : nullptr;
                    if (IsValidPtr(chestData)) {
                        KenshiDamages staggerDmg{};
                        staggerDmg.blunt = 1.5f;
                        staggerDmg.extraStun = 1.5f;
                        GetKenshi().TriggerStumble(attacker, CUT_RIGHT, staggerDmg, chestData, player);
                    }
                }
                WeaponInfo pWi = GetKenshi().GetWeaponInfo(player);
                GetKenshi().PlayCombatImpactSound(player, attacker, pWi, false, false, true, false);
                parryAttemptActive_ = false;
                justParried_ = true;
                parryCooldown_ = 0.85f;
                blockReleaseCooldown_ = 0.0f; // Instant riposte window after a clean parry!
                swingCooldown_ = 0.0f;
                GetFPAnimator().TriggerHitImpact(true, false, false);
                GetFPNotifications().PushToast(NotificationCategory::Parry, "PERFECT PARRY!");
                PushFeed("PERFECT PARRY!", 0xFF00E5FF);
                LogInfo("[COMBAT] PERFECT PARRY vs \"%s\"!",
                        IsValidPtr(attacker) ? GetKenshi().GetCharacterName(attacker) : "?");
                outHitMaterial = 5; // Kenshi HIT_SWORD = 5 (sparks & clang; 2 was HIT_FLESH!)
                return true;
            } else {
                // HELD BLOCK! Heavily mitigate damage AND stun through weapon guard + play metallic block clang!
                float keep = std::clamp(1.0f - cfg.blockDamageReduction, 0.05f, 1.0f);
                dmg->cut *= keep;
                dmg->blunt *= keep;
                dmg->pierce *= keep;
                dmg->extraStun *= keep;
                WeaponInfo pWi = GetKenshi().GetWeaponInfo(player);
                GetKenshi().PlayCombatImpactSound(player, attacker, pWi, false, true, false, false);
                GetFPAnimator().TriggerHitImpact(false, true, false);
                PushFeed("BLOCKED", 0xFFFFD54F);
                return false; // Let reduced chip damage + block VFX run cleanly
            }
        } else {
            // Unblocked hit landed on player -> trigger visceral camera recoil, vocal grunt, & stagger flash!
            float totalDmg = dmg->cut + dmg->blunt + dmg->pierce + dmg->extraStun;
            if (totalDmg > 2.0f) {
                float strength = std::clamp(totalDmg / 18.0f, 0.55f, 1.5f);
                GetFPCamera().TriggerStumbleJolt(strength);
                stumbleFlashTimer_ = std::max(stumbleFlashTimer_, 0.55f);
                GetKenshi().PlayCharacterSound(player, "VO_Get_Hit", 1000000u);
            }
        }
    }

    return false;
}

void ManualCombat::Update(float dt) {
    auto& cfg = GetConfig();
    auto& kenshi = GetKenshi();
    auto& ogre = GetOgre();
    auto& cam = GetFPCamera();
    auto& input = GetInput();

    parryWindowLimit_ = cfg.parryWindowSec;

    // Age feed entries
    {
        std::lock_guard<std::mutex> fLock(feedMutex_);
        for (auto& f : feed_) f.ageSec += dt;
        while (!feed_.empty() && feed_.back().ageSec > 4.5f) feed_.pop_back();
    }

    CacheTechniquesIfNeeded();

    void* player = kenshi.GetControlledCharacter();
    if (!IsValidPtr(player)) {
        if (!kenshi.IsWorldTransitioning() && IsValidPtr(aiGuardedChar_) && kenshi.IsPlayerCharacter(aiGuardedChar_)) {
            kenshi.SetStandingOrder(aiGuardedChar_, 12 /* HOLD */, savedHoldOrder_);
            kenshi.SetStandingOrder(aiGuardedChar_, 13 /* PASSIVE */, savedPassiveOrder_);
            aiGuardedChar_ = nullptr;
        }
        if (lastPlayerChar_ != nullptr) {
            ResetOnWorldUnload();
        }
        return;
    }

    // ANTI-AUTO-CHASE GUARD IN FP/3P ACTION CAM:
    // While in Action Cam with custom combat enabled, enforce Kenshi's native HOLD (12) + PASSIVE (13)
    // standing orders on the player-controlled character so unequipping a crossbow, pressing [F], or
    // opening Inventory [I] in combat NEVER lets Kenshi's AI hijack your feet and march you to melee!
    // (Restores exact original HOLD/PASSIVE orders on squad switch or exit to World Cam;
    //  Jobs [J], Talk/Loot [E], and Obedient Slave labour all still work 100% normally!)
    bool wantAiCombatGuard = cam.IsEnabled() && cfg.customCombatEnabled && cfg.suppressVanillaAutoAttack;
    if (IsValidPtr(aiGuardedChar_) && (!wantAiCombatGuard || aiGuardedChar_ != player)) {
        if (kenshi.IsPlayerCharacter(aiGuardedChar_)) {
            kenshi.SetStandingOrder(aiGuardedChar_, 12 /* HOLD */, savedHoldOrder_);
            kenshi.SetStandingOrder(aiGuardedChar_, 13 /* PASSIVE */, savedPassiveOrder_);
        }
        aiGuardedChar_ = nullptr;
    }
    if (wantAiCombatGuard) {
        if (aiGuardedChar_ != player) {
            savedHoldOrder_    = kenshi.GetStandingOrder(player, 12 /* HOLD */);
            savedPassiveOrder_ = kenshi.GetStandingOrder(player, 13 /* PASSIVE */);
            aiGuardedChar_     = player;
        }
        if (!kenshi.GetStandingOrder(player, 12 /* HOLD */)) {
            kenshi.SetStandingOrder(player, 12 /* HOLD */, true);
        }
        if (!kenshi.GetStandingOrder(player, 13 /* PASSIVE */)) {
            kenshi.SetStandingOrder(player, 13 /* PASSIVE */, true);
        }
    }

    if (player != lastPlayerChar_) {
        lastPlayerChar_ = player;
        swingInProgress_ = false;
        swingActive_ = false;
        lastSwingHitPhase_ = 0;
        activeMoveName_.clear();
        activeMoveIsSkillSpecial_ = false;
        CancelPendingChargeAndBuffer();
        activeAttackIsHeavy_ = false;
        activeAttackIsAirborne_ = false;
        blocking_ = false;
        parryAttemptActive_ = false;
        justParried_ = false;
        // Preserve already-drawn weapon state when bouncing to another armed squadmate!
        wantWeaponDrawn_ = kenshi.IsWeaponInHands(player);
        explicitlySheathed_ = false;
        sweep_.EndSwing();
        GetFPAnimator().CancelAction();
    }

    if (!cam.IsEnabled()) {
        cam.SetCrossbowAdsTarget(false);
        CancelPendingChargeAndBuffer();
        if (swingInProgress_ || blocking_) {
            swingInProgress_ = false;
            swingActive_ = false;
            activeAttackIsHeavy_ = false;
            activeAttackIsAirborne_ = false;
            blocking_ = false;
            parryAttemptActive_ = false;
            justParried_ = false;
            sweep_.EndSwing();
            GetFPAnimator().CancelAction();
        }
        CombatRenderSnapshot emptySnap{};
        emptySnap.fpEnabled = false;
        const char* pName = kenshi.GetCharacterName(player);
        emptySnap.playerName = pName ? pName : "";
        {
            std::lock_guard<std::mutex> fLock(feedMutex_);
            emptySnap.feed.assign(feed_.begin(), feed_.end());
        }
        std::lock_guard<std::mutex> lock(snapMutex_);
        latestSnap_ = std::move(emptySnap);
        return;
    }

    bool paused = kenshi.IsGamePaused();
    float scaledDt = paused ? 0.0f : (dt * kenshi.GetFrameSpeedMult());
    if (swingCooldown_ > 0.0f)        swingCooldown_        = std::max(0.0f, swingCooldown_ - scaledDt);
    if (dodgeCooldown_ > 0.0f)        dodgeCooldown_        = std::max(0.0f, dodgeCooldown_ - scaledDt);
    if (parryCooldown_ > 0.0f)        parryCooldown_        = std::max(0.0f, parryCooldown_ - scaledDt);
    if (blockReleaseCooldown_ > 0.0f) blockReleaseCooldown_ = std::max(0.0f, blockReleaseCooldown_ - scaledDt);
    if (swingBufferTimer_ > 0.0f)     swingBufferTimer_     = std::max(0.0f, swingBufferTimer_ - scaledDt);
    if (meleeComboResetTimer_ > 0.0f) {
        meleeComboResetTimer_ = std::max(0.0f, meleeComboResetTimer_ - scaledDt);
        if (meleeComboResetTimer_ <= 0.0f) meleeComboStep_ = 0;
    }
    if (stumbleFlashTimer_ > 0.0f)    stumbleFlashTimer_    = std::max(0.0f, stumbleFlashTimer_ - dt);
    if (crossbowFireCooldown_ > 0.0f) crossbowFireCooldown_ = std::max(0.0f, crossbowFireCooldown_ - scaledDt);
    if (crossbowMsgCooldown_ > 0.0f)  crossbowMsgCooldown_  = std::max(0.0f, crossbowMsgCooldown_ - dt);
    if (hitMarkerTimer_ > 0.0f)       hitMarkerTimer_       = std::max(0.0f, hitMarkerTimer_ - dt);
    for (auto& b : recentBolts_) {
        if (!b.valid) continue;
        b.ageSec += scaledDt;
        if (b.ageSec > 8.0f) b.valid = false;
    }

    bool playerDowned    = kenshi.IsCharacterUnconsciousOrDead(player) || kenshi.IsCharacterRagdolled(player);
    bool playerStumbling = !playerDowned && kenshi.IsCharacterStumbling(player);
    if (playerStumbling || playerDowned) {
        if (playerStumbling && !wasStumbling_) {
            GetFPCamera().TriggerStumbleJolt(1.1f);
            PushFeed("STAGGERED!", 0xFFFF6E40);
            LogInfo("[COMBAT] Player STAGGERED (stumble anim active)");
        }
        if (playerStumbling) stumbleFlashTimer_ = std::max(stumbleFlashTimer_, 0.35f);
        // Cancel any active swing/block/jump-kick cleanly while staggered or downed!
        if (swingInProgress_ || blocking_ || lmbHoldActive_ || GetFPAnimator().IsActionActive()) {
            swingInProgress_ = false;
            swingActive_ = false;
            CancelPendingChargeAndBuffer();
            activeAttackIsHeavy_ = false;
            activeAttackIsAirborne_ = false;
            blocking_ = false;
            parryAttemptActive_ = false;
            justParried_ = false;
            sweep_.EndSwing();
            GetFPAnimator().CancelAction();
        }
        if (playerDowned) wantWeaponDrawn_ = false;
    }
    wasStumbling_ = playerStumbling;

    // Gather live anatomical limb hitboxes for all nearby characters
    WeaponInfo liveWi = kenshi.GetWeaponInfo(player);
    bool holdingCrossbow = (liveWi.style == WSTYLE_CROSSBOW && liveWi.isDrawn && IsValidPtr(liveWi.gunPtr));
    // If the player just unequipped or switched off a crossbow in Action Cam, kill any residual AI chase velocity!
    if (prevHoldingCrossbow_ && !holdingCrossbow && cam.IsEnabled() && !kenshi.IsGamePaused()) {
        kenshi.ClearCombatMovementLock(player);
        kenshi.SetDirectMovement(player, {0.0f, 0.0f, 0.0f}, 0.0f);
    }
    prevHoldingCrossbow_ = holdingCrossbow;
    std::string activeWeaponKey = !liveWi.weaponName.empty()
        ? liveWi.weaponName
        : (liveWi.isCrossbow ? std::string(GetCrossbowProfile(liveWi.crossbowModel).displayName) : std::string("Unarmed"));
    GetWeaponMods().SetActiveWeapon(activeWeaponKey, liveWi.isCrossbow, liveWi.style);
    WeaponModStats activeMods = GetWeaponMods().GetActiveWeaponStats();
    parryWindowLimit_ = cfg.parryWindowSec * activeMods.parryWindowMult;
    const CrossbowModelProfile& xbowProfile = GetCrossbowProfile(liveWi.crossbowModel);

    // Live locomotion speed, ranged skill factor, recoil bloom decay, & camera aim sway
    const int speedMode = GetWasdMovement().GetSpeedMode();
    const float locoSpeed = GetWasdMovement().IsSprinting() ? 1.0f
                          : (speedMode == 0 ? 0.35f : (speedMode == 1 ? 0.60f : 0.82f));
    const float rangedSk = ComputeRangedSkillFactor(player);
    if (scaledDt > 0.0f && recoilBloomDeg_ > 0.0f) {
        recoilBloomDeg_ *= std::exp(-(2.8f + 2.2f * rangedSk) * scaledDt);
        if (recoilBloomDeg_ < 0.005f) recoilBloomDeg_ = 0.0f;
    }
    const float swayMoveFactor = GetWasdMovement().IsAirborne() ? 1.25f
                               : (GetWasdMovement().IsMoving() ? locoSpeed : 0.0f);
    if (!paused) {
        cam.UpdateAimSway(scaledDt > 0.0f ? scaledDt : dt,
                          activeMods.swayMult,
                          rangedSk,
                          swayMoveFactor,
                          cam.GetCrossbowAdsBlend(),
                          holdingCrossbow);
    }
    cam.GetAimSwayAngles(currentAimSwayPitchRad_, currentAimSwayYawRad_);

    float currentCrossbowBloomDeg = 0.0f;
    if (holdingCrossbow) {
        const float armPenalty = ComputeArmInjuryFraction(player);
        currentCrossbowBloomDeg = ComputeCrossbowBloomDeg(
            player, xbowProfile, activeMods, cam.GetCrossbowAdsBlend(),
            GetWasdMovement().IsMoving(), GetWasdMovement().IsSprinting(),
            GetWasdMovement().IsAirborne(), recoilBloomDeg_, armPenalty);
        currentCrossbowBloomRad_ = currentCrossbowBloomDeg * DEG2RAD;
    } else {
        currentCrossbowBloomRad_ = 0.0f;
    }

    Vec3 playerPos = kenshi.GetCharacterPosition(player);
    float queryRange = holdingCrossbow ? std::max(cfg.hitboxDrawRange, 1500.0f) : cfg.hitboxDrawRange;
    auto nearby = kenshi.GetNearbyCharacters(playerPos, queryRange, player);
    std::vector<CharacterHitboxSet> hitboxSets;
    hitboxSets.reserve(nearby.size());
    for (void* npc : nearby) {
        CharacterHitboxSet set;
        if (BuildCharacterHitboxes(npc, player, set)) {
            hitboxSets.push_back(std::move(set));
        }
    }
    AimedLimbInfo aimedLimb = RaycastAimedLimb(hitboxSets, holdingCrossbow ? 1500.0f : 160.0f);

    // --- Unified Non-Flashing On-Target All-Limbs Card (with 0.45s hysteresis & body-cone fallback!) ---
    auto mapLimbToSlot = [](PartTypeEnum pt, LeftRightEnum side, const char* limbName, int& torsoCount) -> int {
        switch (pt) {
            case PART_HEAD:  return 0;
            case PART_TORSO:
                if (limbName && std::strstr(limbName, "Stomach") != nullptr) return 2;
                if (limbName && std::strstr(limbName, "Chest") != nullptr)   return 1;
                return (torsoCount++ == 0) ? 1 : 2;
            case PART_ARM:   return (side == SIDE_LEFT) ? 3 : 4;
            case PART_LEG:   return (side == SIDE_LEFT) ? 5 : 6;
            default:         return -1;
        }
    };

    const CharacterHitboxSet* cardSet = nullptr;
    int cardAimedLimbIdx = -1;
    float cardDist = 0.0f;

    if (aimedLimb.valid && IsValidPtr(aimedLimb.character)) {
        for (const auto& s : hitboxSets) {
            if (s.character == aimedLimb.character) {
                cardSet = &s;
                cardDist = aimedLimb.distance;
                int tSeen = 0;
                for (const auto& lm : s.limbs) {
                    int slot = mapLimbToSlot(lm.partType, lm.side, lm.name, tSeen);
                    if (slot >= 0 && lm.healthPartPtr == aimedLimb.healthPart) {
                        cardAimedLimbIdx = slot;
                        break;
                    }
                }
                break;
            }
        }
    } else if (cam.IsEnabled()) {
        // Generous torso bounding-capsule check so micro-movements in limb gaps NEVER blink the card!
        Vec3 rayOrigin = cam.GetEyePosition();
        Vec3 rayDir    = cam.GetAimRayForward();
        if (!rayDir.IsFinite() || rayDir.LengthSq() < 1e-4f) rayDir = cam.GetForward();
        Vec3 pivot     = cam.GetPivotPosition();
        if (!pivot.IsFinite()) pivot = rayOrigin;
        float zoomDist = cam.GetActualZoomDist();
        float maxRange = holdingCrossbow ? 1500.0f : 160.0f;
        Vec3 rayEnd    = rayOrigin + rayDir * (maxRange + zoomDist);
        float bestD    = maxRange + zoomDist;
        for (const auto& s : hitboxSets) {
            if (s.isFriendly || s.isDead) continue;
            float sc = std::clamp(s.charScale, 0.55f, 3.0f);
            Vec3 bodyA = s.rootPos + Vec3{0.0f, 2.0f * sc, 0.0f};
            Vec3 bodyB = s.rootPos + Vec3{0.0f, 18.5f * sc, 0.0f};
            if (s.isDown && !s.limbs.empty()) {
                Vec3 minP{}, maxP{};
                bool hasAny = false;
                Vec3 headP{}, footP{};
                bool hasHead = false, hasFoot = false;
                for (const auto& lm : s.limbs) {
                    if (lm.severed) continue;
                    auto accum = [&](const Vec3& pt) {
                        if (!pt.IsFinite()) return;
                        if (!hasAny) {
                            minP = maxP = pt;
                            hasAny = true;
                        } else {
                            minP.x = std::min(minP.x, pt.x);
                            minP.y = std::min(minP.y, pt.y);
                            minP.z = std::min(minP.z, pt.z);
                            maxP.x = std::max(maxP.x, pt.x);
                            maxP.y = std::max(maxP.y, pt.y);
                            maxP.z = std::max(maxP.z, pt.z);
                        }
                    };
                    accum(lm.capsule.a);
                    accum(lm.capsule.b);
                    if (lm.partType == PART_HEAD && lm.capsule.b.IsFinite()) {
                        headP = lm.capsule.b;
                        hasHead = true;
                    } else if (lm.partType == PART_LEG && lm.capsule.b.IsFinite()) {
                        footP = lm.capsule.b;
                        hasFoot = true;
                    }
                }
                if (hasHead && hasFoot) {
                    bodyA = footP;
                    bodyB = headP;
                } else if (hasAny) {
                    bodyA = minP;
                    bodyB = maxP;
                }
            }
            float coneRad = 4.8f * sc;
            SegmentHit sh = ClosestPointsSegmentSegment(rayOrigin, rayEnd, bodyA, bodyB);
            if (sh.distSq <= coneRad * coneRad) {
                float d = (sh.pointOnSeg1 - rayOrigin).Length();
                if (d >= std::max(0.0f, zoomDist - 4.0f) && d < bestD) {
                    bestD = d;
                    cardSet = &s;
                    cardDist = (sh.pointOnSeg1 - pivot).Length();
                }
            }
        }
    }

    bool useCachedTargetCard = false;
    if (cardSet) {
        stickyTargetChar_ = cardSet->character;
        stickyTargetGraceSec_ = 0.45f;
        if (cardAimedLimbIdx >= 0) stickyAimedLimbIdx_ = cardAimedLimbIdx;
    } else if (IsValidPtr(stickyTargetChar_) && stickyTargetGraceSec_ > 0.0f) {
        stickyTargetGraceSec_ = std::max(0.0f, stickyTargetGraceSec_ - dt);
        for (const auto& s : hitboxSets) {
            if (s.character == stickyTargetChar_ && !s.isDead) {
                cardSet = &s;
                cardDist = (s.rootPos - playerPos).Length();
                cardAimedLimbIdx = stickyAimedLimbIdx_;
                break;
            }
        }
        // If NPC temporarily skipped a throttled update frame, hold cached card cleanly through grace window
        // instead of wiping stickyTargetChar_ and flashing the body health UI off for 1 frame!
        if (!cardSet && stickyTargetGraceSec_ > 0.0f && lastTargetCard_.valid &&
            lastTargetCard_.character == stickyTargetChar_ && !lastTargetCard_.isDead) {
            useCachedTargetCard = true;
        } else if (!cardSet && stickyTargetGraceSec_ <= 0.0f) {
            stickyTargetChar_ = nullptr;
            stickyAimedLimbIdx_ = -1;
            lastTargetCard_ = {};
        }
    } else {
        stickyTargetChar_ = nullptr;
        stickyTargetGraceSec_ = 0.0f;
        stickyAimedLimbIdx_ = -1;
        lastTargetCard_ = {};
    }

    TargetCardInfo targetCard{};
    if (cardSet) {
        static const char* const kShortLabels[TargetCardInfo::kLimbSlots] = {
            "HD", "CH", "ST", "LA", "RA", "LL", "RL"
        };
        targetCard.valid = true;
        targetCard.character = cardSet->character;
        targetCard.charName = !cardSet->charName.empty() ? cardSet->charName : "Target";
        targetCard.distance = cardDist;
        targetCard.isDead = cardSet->isDead;
        targetCard.isUnconscious = kenshi.IsCharacterUnconsciousOrDead(cardSet->character) && !cardSet->isDead;
        targetCard.aimedLimbIdx = cardAimedLimbIdx;
        Vec3 headAnchor = cardSet->rootPos + Vec3{0.0f, 21.5f, 0.0f};
        for (int i = 0; i < TargetCardInfo::kLimbSlots; ++i) {
            targetCard.limbs[i].shortLabel = kShortLabels[i];
        }
        int tSeen = 0;
        for (const auto& lm : cardSet->limbs) {
            if (lm.partType == PART_HEAD && lm.capsule.b.IsFinite()) {
                headAnchor = lm.capsule.b + Vec3{0.0f, 3.6f, 0.0f};
            }
            int slot = mapLimbToSlot(lm.partType, lm.side, lm.name, tSeen);
            if (slot < 0 || slot >= TargetCardInfo::kLimbSlots) continue;
            auto& dst = targetCard.limbs[slot];
            dst.present = true;
            dst.health = lm.health;
            dst.maxHealth = std::max(1.0f, lm.maxHealth);
            bool isExt = (lm.partType == PART_ARM || lm.partType == PART_LEG);
            dst.severed = isExt && (lm.health <= -dst.maxHealth + 0.5f);
        }
        targetCard.anchorWorldPos = headAnchor;
        lastTargetCard_ = targetCard;
    } else if (useCachedTargetCard) {
        targetCard = lastTargetCard_;
    }

    CharRpgState rpg = kenshi.GetCharRpgState(player);
    bool combatBlockedByRpgState = rpg.IsMovementBlockedByState() || rpg.isCarrying;
    bool combatInputAllowed = cam.IsEnabled() && cfg.customCombatEnabled &&
                              !cfg.showOverlayMenu && !kenshi.IsGamePaused() &&
                              !GetFPInteract().IsInDialogue() && !GetFPInventory().IsOpen() &&
                              !GetFPInventory().IsNativeInventoryOpen() &&
                              !GetWeaponMods().IsWorkbenchOpen() &&
                              !GetQuestEngine().IsDialogueOpen() &&
                              !GetQuestEngine().IsJournalOpen() &&
                              !kenshi.IsAnyNativeUiModalOpen() &&
                              input.IsCursorCaptured() &&
                              !kenshi.IsCharacterUnconsciousOrDead(player) &&
                              !kenshi.IsCharacterRagdolled(player) &&
                              !playerStumbling &&
                              !combatBlockedByRpgState;

    // Quick-cycle equipped crossbow optic/scope live in the field with [O]!
    if (combatInputAllowed && holdingCrossbow && input.WasKeyPressed('O')) {
        std::string nextOptic = GetWeaponMods().CycleRangedOptic(activeWeaponKey);
        activeMods = GetWeaponMods().GetActiveWeaponStats();
        char obuf[112];
        std::snprintf(obuf, sizeof(obuf), "OPTIC [%s]: %s", activeWeaponKey.c_str(),
                      nextOptic.empty() ? "Iron Sights" : nextOptic.c_str());
        PushFeed(obuf, 0xFF88F0FF);
    }

    // --- Native Crossbow Auto-Reload & Live Muzzle Transform Sync ---
    if (holdingCrossbow) {
        if (!paused && !playerDowned && !playerStumbling && !combatBlockedByRpgState) {
            crossbowLoaded_ = kenshi.TickCrossbowReload(
                player, liveWi.gunPtr, crossbowReloading_, crossbowReloadFrac_, crossbowHasAmmo_,
                activeMods.reloadSpeedMult, scaledDt);
            if (prevCrossbowReloading_ && !crossbowReloading_ && crossbowLoaded_) {
                kenshi.PlayWeaponDrawSheatheSound(player, liveWi, true);
                PushFeed("BOLT CHAMBERED", 0xFF90FF98);
            }
            prevCrossbowReloading_ = crossbowReloading_;
        } else {
            crossbowLoaded_ = (liveWi.ammoLoaded > 0);
        }
    } else {
        crossbowLoaded_ = false;
        crossbowReloading_ = false;
        prevCrossbowReloading_ = false;
        crossbowHasAmmo_ = false;
        crossbowReloadFrac_ = 0.0f;
        cam.SetCrossbowAdsTarget(false);
    }

    // --- Deliberate Manual Block & Timed Parry (Melee) OR True FPS Iron-Sights / Scope ADS Zoom (Crossbow!) ---
    if (holdingCrossbow) {
        // Ranged weapons CANNOT block! RMB smoothly zooms FOV & aligns per-gun 3D iron sights or optical scope!
        bool wantAds = combatInputAllowed && input.IsMouseRightDown() && !crossbowReloading_ && !GetFPAnimator().IsActionActive();
        blocking_ = wantAds;
        parryAttemptActive_ = false;
        justParried_ = false;
        blockHoldTime_ = 0.0f;
        float adsScale = xbowProfile.adsFovScale * activeMods.adsFovMult;
        if (activeMods.targetOpticZoom > 1.01f) {
            float baseFovRad = std::clamp(cfg.fovDeg, 55.0f, 115.0f) * DEG2RAD;
            adsScale = (2.0f * std::atan(std::tan(baseFovRad * 0.5f) / activeMods.targetOpticZoom)) / baseFovRad;
        }
        cam.SetCrossbowAdsParams(adsScale, activeMods.adsSpeedMult);
        cam.SetCrossbowAdsTarget(wantAds);
        if (wantAds) {
            kenshi.FaceDirection(player, cam.GetFlatForward());
        }
    } else {
        cam.SetCrossbowAdsTarget(false);
        bool wantBlock = (combatInputAllowed && !swingInProgress_ && input.IsMouseRightDown()) || debugBlockHold_;
        if (wantBlock) {
            if (cam.IsThirdPersonAction()) {
                kenshi.FaceDirection(player, cam.GetFlatForward());
            }
            if (!blocking_) {
                blocking_ = true;
                blockHoldTime_ = 0.0f;
                justParried_ = false;
                CancelPendingChargeAndBuffer();
                parryAttemptActive_ = (parryCooldown_ <= 0.0f);
                // Unified full-body IK rig smoothly raises your guard in BOTH 1st-Person AND 3rd-Person Action Cam!
            } else {
                blockHoldTime_ += scaledDt;
                if (parryAttemptActive_ && blockHoldTime_ > parryWindowLimit_) {
                    parryAttemptActive_ = false;
                    parryCooldown_ = 0.65f; // Held past parry window -> brief cooldown before next fresh parry
                }
            }
        } else {
            if (blocking_) {
                blocking_ = false;
                if (justParried_) {
                    // Instant riposte after a clean Perfect Parry: zero guard-drop lockout!
                    blockReleaseCooldown_ = 0.0f;
                    justParried_ = false;
                } else {
                    // Releasing RMB without a parry puts Perfect Parry on deliberate cooldown (0.95s)
                    if (parryAttemptActive_ || blockHoldTime_ < parryWindowLimit_ + 0.15f) {
                        parryCooldown_ = std::max(parryCooldown_, 0.95f);
                    }
                    blockReleaseCooldown_ = 0.15f; // Brief guard-drop recovery before swinging
                }
                parryAttemptActive_ = false;
            }
            blockHoldTime_ = 0.0f;
        }
    }

    // --- Draw / Sheathe REAL 3D Weapon (R key) ---
    if (combatInputAllowed && !swingInProgress_ && input.WasKeyPressed('R')) {
        ToggleWeaponDraw(player);
    }

    // --- Switch Primary / Secondary Weapon (F key) ---
    if (combatInputAllowed && !swingInProgress_ && input.WasKeyPressed('F')) {
        SwitchWeaponSlot(player);
    }

    // --- Manual Dodge (Q) ---
    if (combatInputAllowed && !swingInProgress_ && input.WasKeyPressed(cfg.vkDodge) && dodgeCooldown_ <= 0.0f) {
        blocking_ = false;
        parryAttemptActive_ = false;
        StartDodge(player);
    }

    // --- Manual Crossbow Fire OR Tap-LMB Combo / Hold-LMB Charged Heavy Melee Attack! ---
    if (holdingCrossbow) {
        CancelPendingChargeAndBuffer();
        if (combatInputAllowed && input.WasMouseLeftPressed() && crossbowFireCooldown_ <= 0.0f) {
            if (crossbowLoaded_) {
                const float adsBlend = std::clamp(cam.GetCrossbowAdsBlend(), 0.0f, 1.0f);
                const bool isAdsNow  = blocking_ || (adsBlend > 0.35f);
                kenshi.FaceDirection(player, cam.GetFlatForward());
                Vec3 eye   = cam.GetEyePosition();
                Vec3 fwd   = cam.GetAimRayForward();
                if (!fwd.IsFinite() || fwd.LengthSq() < 1e-4f) fwd = cam.GetForward();
                else fwd = fwd.Normalized();
                Vec3 right = cam.GetRight();
                Vec3 rOrth = (right - fwd * right.Dot(fwd)).Normalized();
                if (!rOrth.IsFinite() || rOrth.LengthSq() < 0.1f) rOrth = right.Normalized();
                Vec3 up    = rOrth.Cross(fwd).Normalized();
                if (up.y < 0.0f) up = -up;

                Vec3 aimPos{};
                void* targetChar = nullptr;
                if (aimedLimb.valid && aimedLimb.hitWorldPos.IsFinite()) {
                    aimPos = aimedLimb.hitWorldPos;
                    targetChar = aimedLimb.character;
                } else {
                    // Start world raycast cleanly past eye/player body (1.5u in 1P, zoomDist+1.5u in 3P)
                    // without skipping near cover, converging at 30m (300u) if aiming into open sky!
                    const bool usingFp = cam.IsUsingFirstPersonView();
                    const float startOff = usingFp ? 1.5f : (cam.GetActualZoomDist() + 1.5f);
                    Vec3 rayOrigin = eye + fwd * startOff;
                    Vec3 worldHit{};
                    if (kenshi.RaycastWorld(rayOrigin, fwd, worldHit, 0xFFE04u)) {
                        float hitDist = (worldHit - eye).Dot(fwd);
                        if (hitDist > startOff * 0.5f && hitDist <= 1500.0f) {
                            aimPos = worldHit;
                        } else {
                            aimPos = eye + fwd * 300.0f;
                        }
                    } else {
                        aimPos = eye + fwd * 300.0f;
                    }
                }

                // Compute parallax-free, point-blank-safe muzzle world position smoothly blended by adsBlend!
                const float targetDist = (aimPos - eye).Length();
                const float clampedMuzzleFwd = std::max(1.2f, std::min(targetDist * 0.42f, xbowProfile.muzzleFwdOffset));
                Vec3 muzzlePos{};
                if (cam.IsUsingFirstPersonView()) {
                    const float latOff  = xbowProfile.muzzleRightOffset * (1.0f - adsBlend);
                    const float downOff = xbowProfile.muzzleDownOffset + (0.18f - xbowProfile.muzzleDownOffset) * adsBlend;
                    const float pbScale = std::clamp((targetDist - 2.0f) / 8.0f, 0.0f, 1.0f);
                    muzzlePos = eye + fwd * clampedMuzzleFwd
                              + rOrth * (latOff * pbScale)
                              - up    * downOff;
                } else {
                    Vec3 rHandPos{};
                    if (kenshi.GetBoneWorldPosition(player, "Bip01 R Hand", rHandPos) && rHandPos.IsFinite()) {
                        float handDist = (aimPos - rHandPos).Length();
                        float handFwd  = std::max(1.2f, std::min(handDist * 0.42f, xbowProfile.muzzleFwdOffset));
                        muzzlePos = rHandPos + fwd * handFwd;
                    } else {
                        Vec3 pivot = cam.GetPivotPosition();
                        if (!pivot.IsFinite()) pivot = eye;
                        float tpDist = (aimPos - pivot).Length();
                        float tpFwd  = std::max(1.2f, std::min(tpDist * 0.42f, xbowProfile.muzzleFwdOffset));
                        muzzlePos = pivot + fwd * tpFwd - up * 1.0f;
                    }
                }

                allowNextCrossbowFire_ = true;
                bool firedOk = kenshi.FireCrossbowAt(
                    player, liveWi.gunPtr, targetChar, muzzlePos, aimPos,
                    isAdsNow, activeMods.spreadMult,
                    currentCrossbowBloomDeg, activeMods.projectileSpeedMult, activeMods.rangeMult);
                allowNextCrossbowFire_ = false;
                if (firedOk) {
                    // Enqueue per-shot FiredBoltContext into 16-slot ring buffer (immune to squad switches / rapid fire!)
                    FiredBoltContext& slot = recentBolts_[recentBoltHead_];
                    recentBoltHead_ = (recentBoltHead_ + 1) % kRecentBoltCapacity;
                    slot.valid          = true;
                    slot.shooter        = player;
                    slot.expectedTarget = targetChar;
                    slot.muzzlePos      = muzzlePos;
                    slot.aimWorldPos    = aimPos;
                    Vec3 sDir           = (aimPos - muzzlePos).Normalized();
                    slot.shotDir        = (sDir.LengthSq() > 1e-4f) ? sDir : fwd;
                    slot.mods           = activeMods;
                    slot.ageSec         = 0.0f;

                    crossbowLoaded_ = false;
                    crossbowFireCooldown_ = 0.25f;
                    GetWasdMovement().TriggerCombatFaceTurn(0.45f);

                    // Physical camera recoil climb + FOV kick + recoil bloom kick
                    const float pitchKickRad = xbowProfile.recoilPitchUp * (isAdsNow ? 0.26f : 0.18f) * activeMods.recoilMult;
                    const float yawKickRad   = NextSignedUnitRand(recoilRngState_) * pitchKickRad * 0.28f;
                    cam.ApplyRecoilKick(pitchKickRad, yawKickRad);
                    float fovKick = xbowProfile.recoilKickDeg * (isAdsNow ? 1.0f : 0.65f) * activeMods.recoilMult;
                    cam.TriggerCrossbowFovKick(fovKick);
                    const float bloomKick = (0.45f + 0.18f * xbowProfile.recoilKickDeg) * activeMods.recoilMult * (isAdsNow ? 0.65f : 1.0f);
                    recoilBloomDeg_ = std::min(6.0f, recoilBloomDeg_ + bloomKick);

                    GetFPAnimator().TriggerCrossbowFire(liveWi.crossbowModel, activeMods.recoilMult);

                    // Record POA-vs-POI ballistic telemetry in DevRangeController
                    const float targetDistM = (aimedLimb.valid ? aimedLimb.distance : targetDist) * 0.1f;
                    GetDevRange().RecordShotFired(
                        muzzlePos, aimPos, eye, fwd, rOrth, up,
                        aimedLimb.valid ? aimedLimb.character : nullptr,
                        aimedLimb.valid ? static_cast<int>(aimedLimb.partType) : -1,
                        activeWeaponKey.c_str(),
                        activeMods.opticName,
                        isAdsNow,
                        currentCrossbowBloomDeg,
                        targetDistM);

                    if (aimedLimb.valid) {
                        char buf[128];
                        std::snprintf(buf, sizeof(buf), "BOLT FIRED -> %s [%s]",
                                      aimedLimb.charName.c_str(), aimedLimb.limbName.c_str());
                        PushFeed(buf, 0xFF88F0FF);
                    } else {
                        PushFeed("BOLT FIRED!", 0xFF88F0FF);
                    }
                }
            } else if (crossbowMsgCooldown_ <= 0.0f) {
                crossbowMsgCooldown_ = 0.85f;
                if (crossbowReloading_) {
                    char buf[64];
                    std::snprintf(buf, sizeof(buf), "RELOADING... (%d%%)",
                                  static_cast<int>(crossbowReloadFrac_ * 100.0f));
                    PushFeed(buf, 0xFFFFD54F);
                } else {
                    PushFeed("OUT OF BOLTS!", 0xFFFF6666);
                }
            }
        }
    } else {
        // TAP LMB (< 0.22s) = crisp Light Combo Attack (or mouse-flick directional cut)
        // HOLD LMB (>= 0.22s) = Charged Heavy Power Attack (visible weapon coil + HUD charge arc -> 1.35x..1.75x damage!)
        // AIRBORNE LMB = instant Jump Slam / Flying Jump Kick on press!
        // Pressing RMB while charging cleanly feints/cancels into Block/Parry!
        constexpr float kHeavyVisualStartSec   = 0.10f;
        constexpr float kHeavyHoldThresholdSec = 0.22f;
        constexpr float kHeavyFullChargeSec    = 0.68f;
        constexpr float kHeavyAutoReleaseSec   = 0.98f;

        bool isAirborneNow = GetWasdMovement().IsAirborne();
        bool readyToSwing = combatInputAllowed && !blocking_ &&
                            !swingInProgress_ && !GetFPAnimator().IsActionActive() &&
                            (isAirborneNow || (swingCooldown_ <= 0.0f && blockReleaseCooldown_ <= 0.0f));

        if (!combatInputAllowed || blocking_) {
            // Feint / cancel any in-progress Heavy charge & buffered swing cleanly when blocking, staggered, or in UI!
            CancelPendingChargeAndBuffer();
        } else {
            if (input.WasMouseLeftPressed()) {
                float mdx = std::fabs(cam.GetLastMouseDx());
                float mdy = std::fabs(cam.GetLastMouseDy());
                // Only override the natural combo chain on an intentional sharp flick (>= 26px)!
                // Normal LMB taps & looking around ALWAYS smoothly advance Step 1 -> 2 -> 3 -> 4 even swinging at air!
                bufferedDirOverride_ = cfg.enableDirectionalSwings && (mdx >= 26.0f || mdy >= 26.0f);
                bufferedSwingDir_ = DetermineSwingDirection();
                if (isAirborneNow) {
                    // Instant airborne Jump Slam / Flying Jump Kick with zero release delay!
                    bufferedHeavyAttack_ = false;
                    bufferedHeavyCharge_ = 0.0f;
                    swingBufferTimer_ = 0.32f;
                    lmbHoldActive_ = false;
                    lmbHoldSec_ = 0.0f;
                    heavyChargeFrac_ = 0.0f;
                } else {
                    lmbHoldActive_ = true;
                    lmbHoldSec_ = 0.0f;
                    heavyChargeFrac_ = 0.0f;
                }
            }

            if (lmbHoldActive_) {
                if (input.IsMouseLeftDown()) {
                    if (!swingInProgress_ && !GetFPAnimator().IsActionActive()) {
                        lmbHoldSec_ += scaledDt;
                    }
                    if (lmbHoldSec_ > kHeavyVisualStartSec) {
                        heavyChargeFrac_ = std::clamp(
                            (lmbHoldSec_ - kHeavyVisualStartSec) / (kHeavyFullChargeSec - kHeavyVisualStartSec),
                            0.0f, 1.0f);
                        if (cam.IsThirdPersonAction()) {
                            kenshi.FaceDirection(player, cam.GetFlatForward());
                            GetWasdMovement().TriggerCombatFaceTurn(0.18f);
                        }
                    } else {
                        heavyChargeFrac_ = 0.0f;
                    }
                    if (lmbHoldSec_ >= kHeavyAutoReleaseSec && readyToSwing) {
                        bufferedHeavyAttack_ = true;
                        bufferedHeavyCharge_ = 1.0f;
                        swingBufferTimer_ = 0.32f;
                        lmbHoldActive_ = false;
                        lmbHoldSec_ = 0.0f;
                        heavyChargeFrac_ = 0.0f;
                    }
                } else {
                    // Released LMB! Distinguish crisp Light Combo Tap vs Charged Heavy Power Attack!
                    if (lmbHoldSec_ >= kHeavyHoldThresholdSec) {
                        float charge = std::clamp(
                            (lmbHoldSec_ - kHeavyHoldThresholdSec) / (kHeavyFullChargeSec - kHeavyHoldThresholdSec),
                            0.0f, 1.0f);
                        bufferedHeavyAttack_ = true;
                        bufferedHeavyCharge_ = charge;
                    } else {
                        bufferedHeavyAttack_ = false;
                        bufferedHeavyCharge_ = 0.0f;
                    }
                    swingBufferTimer_ = 0.32f;
                    lmbHoldActive_ = false;
                    lmbHoldSec_ = 0.0f;
                    heavyChargeFrac_ = 0.0f;
                }
            }
        }

        if (readyToSwing && swingBufferTimer_ > 0.0f) {
            swingBufferTimer_ = 0.0f;
            bool doHeavy = bufferedHeavyAttack_;
            float doHeavyCharge = bufferedHeavyCharge_;
            bufferedHeavyAttack_ = false;
            bufferedHeavyCharge_ = 0.0f;

            bool drewCrossbowJustNow = false;
            // Automatically draw equipped weapon on first swing unless player explicitly pressed R to fight unarmed!
            if (!explicitlySheathed_ && !kenshi.IsWeaponInHands(player)) {
                const char* usedSlot = nullptr;
                const char* wName = nullptr;
                allowNextDraw_ = true;
                bool drew = kenshi.DrawWeaponFromSlot(player, preferredSlot_.c_str(), &usedSlot, &wName);
                allowNextDraw_ = false;
                if (drew) {
                    wantWeaponDrawn_ = true;
                    if (usedSlot) preferredSlot_ = usedSlot;
                    WeaponInfo drawnWi = kenshi.GetWeaponInfo(player);
                    kenshi.PlayWeaponDrawSheatheSound(player, drawnWi, true);
                    PushFeed(wName ? std::string("DRAWN: ") + wName : "WEAPON DRAWN", 0xFFE6C878);
                    if (drawnWi.style == WSTYLE_CROSSBOW) {
                        GetFPAnimator().TriggerDrawWeapon(drawnWi.style);
                        drewCrossbowJustNow = true;
                    }
                }
            }
            if (!drewCrossbowJustNow) {
                StartSwing(player, bufferedSwingDir_, doHeavy, doHeavyCharge);
            }
        }
    }

    // --- Update Procedural 3D First-Person Viewmodel Animator (frozen cleanly when paused!) ---
    WeaponInfo curWi = kenshi.GetWeaponInfo(player);
    if (debugStyleOverride_ >= 0) curWi.style = static_cast<WeaponStyle>(debugStyleOverride_);
    if (debugCyberArms_) { curWi.leftArmRobotic = true; curWi.rightArmRobotic = true; }

    float strafeIn = (input.IsKeyDown('D') ? 1.0f : 0.0f) - (input.IsKeyDown('A') ? 1.0f : 0.0f);
    bool enclosedScope = (activeMods.optic == OPTIC_RECON_25X || activeMods.optic == OPTIC_MARKSMAN_45X);
    if (!paused) {
        GetFPAnimator().Update(
            scaledDt > 0.0f ? scaledDt : dt, curWi,
            GetWasdMovement().IsMoving(),
            GetWasdMovement().GetSprintFactor(),
            GetWasdMovement().IsAirborne(),
            blocking_,
            IsInParryWindow(),
            cam.GetLastMouseDx(),
            cam.GetLastMouseDy(),
            strafeIn,
            crossbowReloading_,
            crossbowReloadFrac_,
            activeMods.adsSpeedMult,
            activeMods.swayMult,
            enclosedScope,
            heavyChargeFrac_,
            kenshi.GetPlayerHealMode(),
            locoSpeed);
    }

    // --- Sync Active Hit Window Directly With Animated FP Viewmodel (Supporting True 2-Hit Multi-Impact Specials!) ---
    if (swingInProgress_ && !paused && !playerDowned && !playerStumbling) {
        swingElapsed_ += scaledDt;
        int hitPhase = GetFPAnimator().GetActiveHitPhase();
        if (hitPhase == 2 && lastSwingHitPhase_ < 2) {
            // 2nd impact of a 2-hit Martial Arts or Master Weapon technique!
            // Reset swept-hit dedup without dropping prevBlade_ so Hit 2 never misses its first sweep frame!
            ++swingCounter_;
            sweep_.ResetHitDedup(swingCounter_);
            activeMoveDamageMult_ = activeMoveHit2DamageMult_;
            kenshi.PlayWeaponSwingSound(player, curWi, false);
        }
        if (hitPhase > lastSwingHitPhase_) {
            lastSwingHitPhase_ = hitPhase;
        }
        swingActive_ = (hitPhase > 0);
        if (!GetFPAnimator().IsActionActive() && swingElapsed_ > 0.12f) {
            swingInProgress_ = false;
            swingActive_ = false;
            lastSwingHitPhase_ = 0;
            // Enforce deliberate weapon-weight recovery AFTER animation finishes!
            swingCooldown_ = std::max(swingCooldown_, swingRecoveryAfterAnim_);
            sweep_.EndSwing();
        }
    } else if (!paused) {
        swingActive_ = false;
    }

    // --- Run Continuous Swept-Blade / Fist / Jump-Kick Collision Detection (only while unpaused & alive!) ---
    std::vector<LimbHitEvent> hits;
    if (!paused && !playerDowned && !playerStumbling && cfg.customCombatEnabled && curWi.style != WSTYLE_CROSSBOW) {
        hits = sweep_.UpdateAndDetect(player, hitboxSets, swingActive_, scaledDt > 0.0f ? scaledDt : dt);
    }
    if (!hits.empty()) {
        for (const auto& h : hits) {
            if (h.blockedByWeapon) {
                GetFPAnimator().TriggerHitImpact(false, true, false);
                kenshi.PlayCombatImpactSound(h.victimChar, player, curWi, false, false, false, true);
                char buf[128];
                std::snprintf(buf, sizeof(buf), "CLASH! %s blocked your swing", h.victimName.c_str());
                PushFeed(buf, 0xFFFFB74D);
                LogInfo("%s", buf);
                continue;
            }

            // Compute directional, sweet-spot, & airborne jump-kick / jump-slam bonus damages!
            // Respect pure-blunt vs pure-cut weapons (Kenshi Weapon::cutDamage/bluntDamage are 0.0..2.5 ratings).
            bool isJumpAttack = activeAttackIsAirborne_;
            float baseCut = 0.0f;
            float baseBlunt = 0.0f;
            if (curWi.style == WSTYLE_UNARMED) {
                float effMaSkill = (cfg.debugSkillLevelOverride >= 0)
                    ? static_cast<float>(cfg.debugSkillLevelOverride)
                    : curWi.skillLevel;
                baseCut = 0.0f;
                // Authentic Kenshi Martial Arts progression: clumsy Lv 0 punches (~10) -> devastating Lv 60+ strikes (~31+)
                baseBlunt = 10.0f + 0.35f * std::clamp(effMaSkill, 0.0f, 85.0f);
            } else {
                bool hasAnyStat = (curWi.cutDamage > 0.02f || curWi.bluntDamage > 0.02f);
                if (hasAnyStat) {
                    bool pureBlunt = (curWi.style == WSTYLE_BLUNT && curWi.cutDamage < 0.05f);
                    baseCut   = (!pureBlunt && curWi.cutDamage > 0.02f) ? std::max(5.0f, curWi.cutDamage   * 26.0f) : 0.0f;
                    baseBlunt = (curWi.bluntDamage > 0.02f)             ? std::max(8.0f, curWi.bluntDamage * 26.0f) : 0.0f;
                } else {
                    baseCut = (curWi.style == WSTYLE_BLUNT) ? 0.0f : 16.0f;
                    baseBlunt = 12.0f;
                }
            }
            float mult = cfg.damageMultiplier * h.bladeTipFactor * activeMoveDamageMult_ * (isJumpAttack ? 1.55f : 1.0f);

            float heavyStunMult  = activeAttackIsHeavy_ ? (1.65f + 0.55f * activeHeavyChargeFrac_) : 1.0f;
            float heavyApBonus   = activeAttackIsHeavy_ ? (0.14f + 0.10f * activeHeavyChargeFrac_) : 0.0f;
            float heavySeverMult = activeAttackIsHeavy_ ? (1.30f + 0.25f * activeHeavyChargeFrac_) : 1.0f;

            KenshiDamages dmg{};
            dmg.cut = baseCut * mult * activeMods.cutDamageMult;
            dmg.blunt = baseBlunt * mult * activeMods.bluntDamageMult;
            dmg.pierce = (currentCutDir_ == CUT_THRUST) ? (baseCut * 0.45f * mult * activeMods.cutDamageMult) : 0.0f;
            dmg.extraStun = (isJumpAttack ? 16.0f : 4.5f) * mult * heavyStunMult * activeMods.bluntDamageMult;
            dmg.bleedMult = activeMods.bleedMult * (activeAttackIsHeavy_ ? 1.20f : 1.0f);
            dmg.armourPenetration = std::clamp(((currentCutDir_ == CUT_THRUST) ? 0.25f : 0.05f) + heavyApBonus + activeMods.armourPenBonus, 0.0f, 0.90f);

            // Severing / knockback force vector follows the real 3D velocity of the sword / jump-kick!
            float effSeverForce = cfg.severForceScale * activeMods.severForceMult * heavySeverMult;
            Vec3 severForce = h.swingVelocity.Normalized() * effSeverForce;
            if (severForce.LengthSq() < 1.0f) {
                severForce = cam.GetForward() * effSeverForce;
            }

            bool applied = kenshi.ApplyTargetedLimbDamage(
                h.victimChar, h.healthPartPtr, player, dmg, currentCutDir_, severForce, true);

            if (applied) {
                TriggerHitMarker(h.partType == PART_HEAD, dmg.cut + dmg.blunt + dmg.pierce, h.limbName);
                GetQuestEngine().OnCombatHit(
                    h.victimChar, player, dmg.cut + dmg.blunt + dmg.pierce,
                    kenshi.IsCharacterDead(h.victimChar),
                    kenshi.IsCharacterUnconsciousOrDead(h.victimChar));
                GetFPAnimator().TriggerHitImpact(false, false, true);
                bool heavyImpact = activeAttackIsHeavy_ || isJumpAttack || (h.partType == PART_HEAD) ||
                                   (currentCutDir_ == CUT_DOWNWARD) || ((dmg.cut + dmg.blunt) >= 18.0f);
                kenshi.PlayCombatImpactSound(h.victimChar, player, curWi, heavyImpact, false, false, false);
                char buf[160];
                if (activeMoveIsSkillSpecial_ && !activeMoveName_.empty()) {
                    const char* hitTag = (lastSwingHitPhase_ >= 2) ? " [2ND HIT]" : "";
                    std::snprintf(buf, sizeof(buf), "%s%s -> %s [%s]  -%.1f cut / -%.1f blunt",
                                  activeMoveName_.c_str(), hitTag,
                                  h.victimName.c_str(), h.limbName, dmg.cut, dmg.blunt);
                } else {
                    const char* verb = (activeAttackIsAirborne_ && curWi.style == WSTYLE_UNARMED) ? "JUMP-KICKED"
                                     : activeAttackIsAirborne_ ? "JUMP-SLAMMED"
                                     : activeAttackIsHeavy_ ? (curWi.style == WSTYLE_UNARMED ? "HEAVY UPPERCUT"
                                                             : (currentCutDir_ == CUT_THRUST ? "HEAVY THRUST" : "HEAVY CLEAVE"))
                                     : (curWi.style == WSTYLE_UNARMED && GetFPAnimator().GetCurrentAction() == FPAnimAction::JumpKick) ? "KICKED"
                                     : (curWi.style == WSTYLE_UNARMED) ? "PUNCHED"
                                     : (curWi.style == WSTYLE_BLUNT)   ? "SMASHED" : "SLASHED";
                    std::snprintf(buf, sizeof(buf), "%s %s [%s]  -%.1f cut / -%.1f blunt",
                                  verb, h.victimName.c_str(), h.limbName, dmg.cut, dmg.blunt);
                }
                uint32_t col = (h.partType == PART_HEAD) ? 0xFF4444FF
                             : (activeMoveIsSkillSpecial_ ? 0xFF55E8FF
                             : (activeAttackIsHeavy_ ? 0xFF50C8FF : 0xFF55FF88));
                PushFeed(buf, col);
                LogInfo("LIMB HIT: %s", buf);
            }
        }
    }

    // --- Update Render Snapshot for D3D11 Overlay + 3D FP Viewmodel Renderer ---
    CombatRenderSnapshot snap;
    void* ogreCam = kenshi.GetOgreCamera();
    void* camCls  = kenshi.GetCameraClass();
    snap.viewProjValid = IsValidPtr(ogreCam) && ogre.CameraGetViewProj(ogreCam, snap.viewProj);
    if (cam.IsEnabled()) {
        // Use live synchronized FirstPersonCamera basis + exact ADS/sprint FOV so 3D target cards & hitboxes
        // NEVER lag 1 frame behind or misalign during ADS zoom!
        Vec3 cPos   = cam.GetEyePosition();
        Vec3 cFwd   = cam.GetForward();
        Vec3 cRight = cam.GetRight();
        Vec3 cUp    = cRight.Cross(cFwd).Normalized();
        if (cUp.y < 0.0f) cUp = -cUp;
        if (cFwd.IsFinite() && cFwd.LengthSq() > 0.1f && cRight.IsFinite() && cUp.IsFinite() && cPos.IsFinite()) {
            snap.camPos = cPos;
            snap.camFwd = cFwd.Normalized();
            snap.camRight = cRight.Normalized();
            snap.camUp = cUp.Normalized();
            snap.camFovYRad = std::clamp(cam.GetCurrentFovDeg(), 8.5f, 125.0f) * DEG2RAD;
            snap.camBasisValid = true;
        }
    } else if (IsValidPtr(ogreCam)) {
        Vec3 cFwd   = ogre.CameraGetDerivedDirection(ogreCam);
        Vec3 cRight = ogre.CameraGetDerivedRight(ogreCam);
        Vec3 cUp    = ogre.CameraGetDerivedUp(ogreCam);
        Vec3 cPos   = IsValidPtr(camCls) ? ogre.NodeGetDerivedPosition(ReadField<void*>(camCls, Off::CAM_NODE, nullptr)) : Vec3{};
        if (cFwd.IsFinite() && cFwd.LengthSq() > 0.1f && cRight.IsFinite() && cUp.IsFinite() && cPos.IsFinite()) {
            snap.camPos = cPos;
            snap.camFwd = cFwd.Normalized();
            snap.camRight = cRight.Normalized();
            snap.camUp = cUp.Normalized();
            snap.camFovYRad = 45.0f * DEG2RAD;
            snap.camBasisValid = true;
        }
    }
    snap.fpEnabled = cam.IsEnabled();
    snap.hideFpHudForUi = !cam.IsEnabled() ||
                          cfg.showOverlayMenu ||
                          kenshi.IsAnyNativeUiModalOpen() ||
                          GetFPInventory().IsNativeInventoryOpen() ||
                          GetFPInventory().IsOpen() ||
                          GetFPInteract().IsInDialogue() ||
                          GetWeaponMods().IsWorkbenchOpen() ||
                          GetQuestEngine().IsDialogueOpen() ||
                          GetQuestEngine().IsJournalOpen() ||
                          input.IsKeyDown(VK_LMENU) ||
                          GetMyGui().IsWidgetSubstringVisible("MainMenuPopupPanel");
    snap.swingActive = swingActive_;
    snap.blocking = blocking_;
    snap.parryReady = IsInParryWindow();
    snap.parryOnCooldown = (parryCooldown_ > 0.0f);
    snap.playerStumbling = playerStumbling;
    snap.stumbleAlpha = std::clamp(stumbleFlashTimer_ / 0.55f, 0.0f, 1.0f);
    {
        void* pMed = kenshi.GetMedicalSystem(player);
        bool ko = IsValidPtr(pMed) && (ReadField<uint8_t>(pMed, Off::MED_UNCONSCIOUS, 0) != 0);
        bool dead = kenshi.IsCharacterDead(player);
        int prone = ReadField<int>(player, Off::CHAR_PRONE_STATE, 0);
        float koSec = IsValidPtr(pMed) ? ReadField<float>(pMed, 0xA0, 0.0f) : 0.0f;
        if (!std::isfinite(koSec) || koSec < 0.0f || koSec > 9999.0f) koSec = 0.0f;
        snap.playerUnconscious = ko && !dead;
        snap.playerPlayingDead = !ko && !dead && (prone == 3 /* PS_PLAYING_DEAD */);
        snap.playerKoTimerSec  = koSec;
    }
    snap.crossbowEquipped = (curWi.style == WSTYLE_CROSSBOW && curWi.isDrawn);
    snap.crossbowLoaded = crossbowLoaded_;
    snap.crossbowReloading = crossbowReloading_;
    snap.crossbowHasAmmo = crossbowHasAmmo_;
    snap.crossbowReloadFrac = crossbowReloadFrac_;
    snap.crossbowAdsBlend = cam.GetCrossbowAdsBlend();
    snap.crossbowBloomRad = currentCrossbowBloomRad_;
    snap.aimSwayPitchRad = currentAimSwayPitchRad_;
    snap.aimSwayYawRad = currentAimSwayYawRad_;
    snap.camFovDeg = std::clamp(cam.GetCurrentFovDeg(), 8.5f, 125.0f);
    snap.hitMarkerTimer = hitMarkerTimer_;
    snap.hitMarkerHeadshot = hitMarkerHeadshot_;
    snap.hitMarkerDamage = hitMarkerDamage_;
    snap.hitMarkerLimb = hitMarkerLimb_;
    snap.heavyChargeFrac = heavyChargeFrac_;
    snap.heavyChargeReady = lmbHoldActive_ && (lmbHoldSec_ >= 0.22f);
    if (!snap.crossbowEquipped && (swingInProgress_ || meleeComboResetTimer_ > 0.0f) && !activeMoveName_.empty()) {
        MeleeArchetype cArch = DetectMeleeArchetype(curWi.style, curWi.weaponName.c_str());
        float cSk = (cfg.debugSkillLevelOverride >= 0) ? static_cast<float>(cfg.debugSkillLevelOverride) : curWi.skillLevel;
        int cMax = std::max(1, GetComboChainLength(static_cast<int>(cArch), cSk));
        int dispStep = (meleeComboStep_ == 0) ? cMax : meleeComboStep_;
        snap.activeComboStep = activeAttackIsHeavy_ ? 0 : dispStep;
        snap.activeComboMax  = cMax;
        snap.activeComboMoveName = activeMoveName_;
    }
    snap.thermalHighlight = activeMods.thermalHighlight;
    snap.activeWeaponName = activeWeaponKey;
    snap.swingDir = currentCutDir_;
    snap.playerName = kenshi.GetCharacterName(player);
    snap.aimedLimb = aimedLimb;
    snap.targetCard = std::move(targetCard);
    snap.hitboxes = std::move(hitboxSets);
    snap.bladeTrail = sweep_.GetTrail();
    {
        std::lock_guard<std::mutex> fLock(feedMutex_);
        snap.feed.assign(feed_.begin(), feed_.end());
    }
    snap.vmPose = GetFPAnimator().GetPose();

    std::lock_guard<std::mutex> lock(snapMutex_);
    latestSnap_ = std::move(snap);
}

CombatRenderSnapshot ManualCombat::CaptureRenderSnapshot() const {
    std::lock_guard<std::mutex> lock(snapMutex_);
    return latestSnap_;
}

} // namespace bfp
