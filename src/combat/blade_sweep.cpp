#include "combat/blade_sweep.h"
#include "core/config.h"
#include "engine/kenshi_api.h"
#include "camera/fp_camera.h"
#include "rpg/weapon_mods.h"
#include "viewmodel/fp_animator.h"
#include <algorithm>

namespace bfp {

void BladeSweepDetector::BeginNewSwing(uint64_t swingId) {
    swingId_ = swingId;
    alreadyHit_.clear();
    prevBlade_.valid = false;
}

void BladeSweepDetector::ResetHitDedup(uint64_t swingId) {
    swingId_ = swingId;
    alreadyHit_.clear();
}

void BladeSweepDetector::EndSwing() {
    alreadyHit_.clear();
}

std::vector<LimbHitEvent> BladeSweepDetector::UpdateAndDetect(
    void* attackerChar,
    const std::vector<CharacterHitboxSet>& targets,
    bool swingActive,
    float dt)
{
    std::vector<LimbHitEvent> events;
    auto& cfg = GetConfig();

    // Age and trim trail samples
    for (auto& s : trail_) s.ageSec += dt;
    while (!trail_.empty() && (trail_.front().ageSec > 0.35f || trail_.size() > 36)) {
        trail_.pop_front();
    }

    BladeSegment nextBlade{};
    // Drive custom limb hit detection directly from the REAL animated Kenshi skeleton bones!
    //   - Flying Jump Kick / Flying Knee Hit 1: REAL Bip01 R Calf -> Bip01 R Foot!
    //   - Left Jab / Double Strike Hit 1:       REAL Bip01 L Forearm -> Bip01 L Hand!
    //   - Armed / Right / Hit 2 follow-ups:     REAL weapon or right fist segment!
    auto& kenshi = GetKenshi();
    const FPViewmodelPose& pose = GetFPAnimator().GetPose();
    auto curAct = GetFPAnimator().GetCurrentAction();
    if (pose.showJumpKickLeg) {
        Vec3 calf{}, foot{};
        if (kenshi.GetBoneWorldPosition(attackerChar, "Bip01 R Calf", calf) &&
            kenshi.GetBoneWorldPosition(attackerChar, "Bip01 R Foot", foot)) {
            Vec3 d = foot - calf;
            Vec3 dir = (d.LengthSq() > 1e-4f) ? d.Normalized() : Vec3{0.0f, 0.0f, 1.0f};
            nextBlade.valid = true;
            nextBlade.hilt = calf;
            nextBlade.tip  = foot + dir * 2.0f;
        }
    } else if (pose.isLeftHandStrike || curAct == FPAnimAction::PunchLeftJab) {
        Vec3 lfa{}, lh{};
        if (kenshi.GetBoneWorldPosition(attackerChar, "Bip01 L Forearm", lfa) &&
            kenshi.GetBoneWorldPosition(attackerChar, "Bip01 L Hand", lh)) {
            Vec3 d = lh - lfa;
            Vec3 dir = (d.LengthSq() > 1e-4f) ? d.Normalized() : Vec3{0.0f, 0.0f, 1.0f};
            nextBlade.valid = true;
            nextBlade.hilt = lfa;
            nextBlade.tip  = lh + dir * 1.35f;
        }
    }
    if (!nextBlade.valid) {
        float reachScale = cfg.bladeLengthScale * GetWeaponMods().GetActiveWeaponStats().weaponReachMult;
        nextBlade = ComputeWeaponBladeSegment(attackerChar, reachScale);
    }
    if (!nextBlade.valid || !nextBlade.hilt.IsFinite() || !nextBlade.tip.IsFinite()) {
        prevBlade_.valid = false;
        currBlade_.valid = false;
        return events;
    }

    if (!prevBlade_.valid) {
        prevBlade_ = nextBlade;
    } else {
        prevBlade_ = currBlade_;
    }
    currBlade_ = nextBlade;

    trail_.push_back({currBlade_.hilt, currBlade_.tip, swingActive, 0.0f});

    if (!swingActive) return events;

    // Framerate-independent minimum blade velocity check (works cleanly at 30..240 Hz & during hitstop cleave!)
    float tipMove = (currBlade_.tip - prevBlade_.tip).Length();
    float hiltMove = (currBlade_.hilt - prevBlade_.hilt).Length();
    float maxMove = std::max(tipMove, hiltMove);
    float bladeSpeed = maxMove / std::max(dt, 1e-4f);
    if (!GetFPAnimator().IsInHitstop() && bladeSpeed < 3.0f) return events;

    for (const auto& target : targets) {
        if (!IsValidPtr(target.character) || target.character == attackerChar) continue;
        if (target.isFriendly) continue; // Don't accidentally chop own squadmates
        if (target.isDead) continue;     // Don't hit dead corpses or trigger corpse crimes/grunts!

        // Enforce at most ONE anatomical limb hit per character per swing (wide swings can still cleave multiple enemies!)
        HitKey charKey{target.character, nullptr};
        if (std::find(alreadyHit_.begin(), alreadyHit_.end(), charKey) != alreadyHit_.end()) continue;

        // Broad-phase distance rejection (~75 Kenshi units covers large creatures + long polearms!)
        Vec3 bladeMid = (currBlade_.hilt + currBlade_.tip) * 0.5f;
        if ((target.rootPos - bladeMid).LengthSq() > 75.0f * 75.0f) continue;

        // 1. Check physical blade-on-blade clash if enemy is conscious and holding a drawn melee weapon in front
        bool enemyBlocked = false;
        SweptHitResult blockHit{};
        if (!target.isDown && target.hasWeaponCapsule) {
            blockHit = IntersectSweptBladeCapsule(
                prevBlade_.hilt, prevBlade_.tip,
                currBlade_.hilt, currBlade_.tip,
                cfg.bladeRadius * 0.85f,
                target.weaponCapsule,
                6);
            if (blockHit.hit) {
                HitKey clashKey{target.character, reinterpret_cast<void*>(0x1)};
                bool seen = std::find(alreadyHit_.begin(), alreadyHit_.end(), clashKey) != alreadyHit_.end();
                if (!seen) {
                    // Project onto XZ plane so +Y height NEVER causes backstabs from behind to be falsely blocked!
                    Vec3 toAttacker{bladeMid.x - target.rootPos.x, 0.0f, bladeMid.z - target.rootPos.z};
                    Vec3 weaponMid = (target.weaponCapsule.a + target.weaponCapsule.b) * 0.5f;
                    Vec3 toWeapon{weaponMid.x - target.rootPos.x, 0.0f, weaponMid.z - target.rootPos.z};
                    if (toAttacker.LengthSq() > 1e-4f && toWeapon.LengthSq() > 1e-4f &&
                        toAttacker.Normalized().Dot(toWeapon.Normalized()) > 0.25f) {
                        enemyBlocked = true;
                        alreadyHit_.push_back(charKey);
                        alreadyHit_.push_back(clashKey);
                        for (const auto& l : target.limbs) {
                            alreadyHit_.push_back({target.character, l.healthPartPtr});
                        }
                        LimbHitEvent ev{};
                        ev.victimChar = target.character;
                        ev.victimName = target.charName;
                        ev.limbName = "WEAPON BLOCK";
                        ev.blockedByWeapon = true;
                        ev.hitPoint = blockHit.hitPoint;
                        ev.swingVelocity = blockHit.swingVelocity;
                        events.push_back(ev);
                    }
                }
            }
        }
        if (enemyBlocked) continue;

        // 2. Test swept blade against every anatomical limb capsule; pick earliest/closest hit per target
        bool foundLimb = false;
        SweptHitResult bestSweep{};
        const LimbCapsule* bestLimb = nullptr;

        for (const auto& limb : target.limbs) {
            if (!IsValidPtr(limb.healthPartPtr) || limb.severed) continue;
            HitKey key{target.character, limb.healthPartPtr};
            if (std::find(alreadyHit_.begin(), alreadyHit_.end(), key) != alreadyHit_.end()) continue;

            SweptHitResult sh = IntersectSweptBladeCapsule(
                prevBlade_.hilt, prevBlade_.tip,
                currBlade_.hilt, currBlade_.tip,
                cfg.bladeRadius,
                limb.capsule,
                8);
            if (sh.hit) {
                if (!foundLimb || sh.sweepAlpha < bestSweep.sweepAlpha) {
                    foundLimb = true;
                    bestSweep = sh;
                    bestLimb = &limb;
                }
            }
        }

        if (foundLimb && bestLimb) {
            alreadyHit_.push_back({target.character, nullptr}); // Mark character hit for this swing
            alreadyHit_.push_back({target.character, bestLimb->healthPartPtr});
            LimbHitEvent ev{};
            ev.victimChar = target.character;
            ev.victimName = target.charName;
            ev.healthPartPtr = bestLimb->healthPartPtr;
            ev.limbName = bestLimb->name;
            ev.partType = bestLimb->partType;
            ev.blockedByWeapon = false;
            ev.hitPoint = bestSweep.hitPoint;
            ev.swingVelocity = bestSweep.swingVelocity;
            ev.bladeTipFactor = 0.7f + 0.5f * bestSweep.bladeU; // Tip hits harder than hilt!
            events.push_back(ev);
        }
    }

    return events;
}

} // namespace bfp
