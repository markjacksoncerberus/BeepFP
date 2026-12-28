#include "rpg/dev_range.h"
#include "engine/kenshi_api.h"
#include "engine/offsets.h"
#include "core/log.h"

#ifndef BEEPFP_HEADLESS_TEST
#include "input/input_manager.h"
#include <windows.h>
#include <imgui.h>
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace bfp {

namespace {

constexpr int kOrderHold    = 12; // StandingOrder::HOLD
constexpr int kOrderPassive = 13; // StandingOrder::PASSIVE
constexpr uintptr_t kMedHungerOffset = 0x60; // MedicalSystem::hunger (float)
constexpr float kTracerFadeDurationSec = 8.0f;
constexpr float kImpactMatchWindowSec  = 2.5f;

Quat MakeFacingYawQuat(const Vec3& fromPos, const Vec3& toPos) {
    Vec3 dir = toPos - fromPos;
    dir.y = 0.0f;
    float lenSq = dir.x * dir.x + dir.z * dir.z;
    if (lenSq < 1e-4f) {
        return Quat{0.0f, 0.0f, 1.0f, 0.0f}; // default facing -Z toward player
    }
    // Kenshi character local forward is +Z -> yaw = atan2(dx, dz) around +Y
    float yaw = std::atan2(dir.x, dir.z);
    return Quat::FromAxisAngle(Vec3{0.0f, 1.0f, 0.0f}, yaw);
}

float ComputeEffectiveLimbMax(const HealthPartInfo& hp) {
    if (!IsValidPtr(hp.partPtr)) {
        return std::max(1.0f, hp.maxHealth);
    }
    float rawMax = ReadField<float>(hp.partPtr, Off::HPS_MAX_HEALTH, 100.0f);
    float age    = ReadField<float>(hp.partPtr, 0x58, 1.0f); // HealthPartStatus::age
    float hpMult = ReadField<float>(hp.partPtr, 0x5C, 1.0f); // HealthPartStatus::HPMult
    if (!std::isfinite(rawMax) || rawMax < 10.0f || rawMax > 5000.0f) rawMax = 100.0f;
    if (!std::isfinite(age) || age <= 0.01f || age > 20.0f) age = 1.0f;
    if (!std::isfinite(hpMult) || hpMult <= 0.01f || hpMult > 20.0f) hpMult = 1.0f;
    float effMax = rawMax * age * hpMult;
    if (!std::isfinite(effMax) || effMax < 10.0f || effMax > 10000.0f) effMax = rawMax;
    return effMax;
}

float ComputeAverageLimbHpFrac(const std::vector<HealthPartInfo>& parts) {
    if (parts.empty()) return 1.0f;
    float sum = 0.0f;
    int count = 0;
    for (const auto& p : parts) {
        float maxH = std::max(1.0f, p.maxHealth);
        float eff = std::clamp((p.flesh - std::max(0.0f, p.stun)) / maxH, 0.0f, 1.0f);
        sum += eff;
        ++count;
    }
    return (count > 0) ? (sum / static_cast<float>(count)) : 1.0f;
}

float ComputeEffectiveLimbHpSum(const std::vector<HealthPartInfo>& parts, bool& outAnyDamaged) {
    outAnyDamaged = false;
    float sum = 0.0f;
    for (const auto& p : parts) {
        float effMax = ComputeEffectiveLimbMax(p);
        float eff = p.flesh - std::max(0.0f, p.stun);
        float wear = IsValidPtr(p.partPtr) ? ReadField<float>(p.partPtr, Off::HPS_WEAR_DAMAGE, 0.0f) : 0.0f;
        if (!std::isfinite(wear)) wear = 0.0f;
        if (p.flesh < effMax - 0.5f || p.stun > 0.5f || wear > 0.5f) {
            outAnyDamaged = true;
        }
        sum += eff;
    }
    return sum;
}

std::string ExtractShortTagFromDummyName(const char* name) {
    if (!name || !*name) return {};
    const char* open = std::strchr(name, '(');
    if (!open) return {};
    const char* close = std::strchr(open + 1, ')');
    if (!close || close <= open + 1) return {};
    size_t len = static_cast<size_t>(close - (open + 1));
    if (len > 12) len = 12;
    std::string tag(open + 1, len);
    while (!tag.empty() && tag.front() == ' ') tag.erase(tag.begin());
    while (!tag.empty() && tag.back() == ' ') tag.pop_back();
    return tag;
}

std::string ToUpperLimbTag(const char* limbName) {
    if (!limbName || !*limbName) return "BODY";
    std::string out;
    out.reserve(16);
    for (const char* p = limbName; *p && out.size() < 14; ++p) {
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(*p))));
    }
    return out.empty() ? std::string("BODY") : out;
}

void BuildOrthonormalTargetBasis(
    const Vec3& aimDirIn,
    const Vec3& eyePos,
    const Vec3& aimWorldPos,
    const Vec3& camRightIn,
    const Vec3& camUpIn,
    Vec3& outFwd,
    Vec3& outRight,
    Vec3& outUp)
{
    Vec3 fwd = aimDirIn.IsFinite() ? aimDirIn.Normalized() : Vec3{};
    if (fwd.LengthSq() < 1e-6f && aimWorldPos.IsFinite() && eyePos.IsFinite()) {
        fwd = (aimWorldPos - eyePos).Normalized();
    }
    if (fwd.LengthSq() < 1e-6f) {
        fwd = Vec3{0.0f, 0.0f, 1.0f};
    }

    Vec3 right = camRightIn.IsFinite() ? (camRightIn - fwd * camRightIn.Dot(fwd)) : Vec3{};
    if (right.LengthSq() < 1e-6f) {
        right = fwd.Cross(Vec3{0.0f, 1.0f, 0.0f});
        if (right.LengthSq() < 1e-6f) {
            right = Vec3{1.0f, 0.0f, 0.0f};
        }
    }
    right = right.Normalized();

    Vec3 up = camUpIn.IsFinite()
        ? (camUpIn - fwd * camUpIn.Dot(fwd) - right * camUpIn.Dot(right))
        : Vec3{};
    if (up.LengthSq() < 1e-6f) {
        up = right.Cross(fwd);
        if (up.y < 0.0f) up = -up;
    }
    up = up.Normalized();

    outFwd = fwd;
    outRight = right;
    outUp = up;
}

} // namespace

static DevRangeController g_devRange;
DevRangeController& GetDevRange() { return g_devRange; }

bool DevRangeController::IsPointNearDevRoom(const Vec3& pos, float radius) {
    if (!pos.IsFinite() || radius <= 0.0f) return false;
    float dx = pos.x - kDevRoomOrigin.x;
    float dz = pos.z - kDevRoomOrigin.z;
    return (dx * dx + dz * dz) <= (radius * radius);
}

bool DevRangeController::IsTaggedRangeDummyName(const char* name) {
    if (!name || !*name) return false;
    return std::strncmp(name, "Range Dummy", 11) == 0;
}

float DevRangeController::ParseNominalRangeMeters(const char* name) {
    if (!IsTaggedRangeDummyName(name)) return -1.0f;
    const char* p = name + 11;
    while (*p == ' ' || *p == '-' || *p == ':') ++p;
    if (*p < '0' || *p > '9') return -1.0f;
    char* endPtr = nullptr;
    float val = std::strtof(p, &endPtr);
    if (endPtr == p || !std::isfinite(val) || val <= 0.0f || val > 500.0f) return -1.0f;
    return val;
}

void DevRangeController::UpdateActiveFlag() {
    const bool en = enabled_.load(std::memory_order_acquire);
    const bool ov = hasManualOverride_.load(std::memory_order_acquire);
    const bool dr = inDevRoom_.load(std::memory_order_acquire);
    const bool active = ov ? en : (en || dr);
    activeAtomic_.store(active, std::memory_order_release);
}

void DevRangeController::SetEnabled(bool on) {
    enabled_.store(on, std::memory_order_release);
    hasManualOverride_.store(true, std::memory_order_release);
    UpdateActiveFlag();
    LogInfo("[DEV_RANGE] Manual override set: enabled=%d (inDevRoom=%d, active=%d)",
            on ? 1 : 0, inDevRoom_.load(std::memory_order_acquire) ? 1 : 0, IsActive() ? 1 : 0);
}

void DevRangeController::SetFreezeDummies(bool on) {
    freezeDummies_.store(on, std::memory_order_release);
    LogInfo("[DEV_RANGE] freezeDummies=%d", on ? 1 : 0);
}

void DevRangeController::SetImmortalDummies(bool v) {
    bool prev = immortalDummies_.exchange(v, std::memory_order_acq_rel);
    if (prev == v) return;
    LogInfo("[DEV_RANGE] immortalDummies=%d", v ? 1 : 0);
}

void DevRangeController::SetDummiesFightBack(bool on) {
    bool prev = dummiesFightBack_.exchange(on, std::memory_order_acq_rel);
    if (prev == on) return;
    LogInfo("[DEV_RANGE] dummiesFightBack=%d", on ? 1 : 0);
}

void DevRangeController::SetBallisticDebugEnabled(bool v) {
    bool prev = ballisticDebugEnabled_.exchange(v, std::memory_order_acq_rel);
    if (prev == v) return;
    LogInfo("[DEV_RANGE] ballisticDebugEnabled=%d", v ? 1 : 0);
}

BallisticSessionStats DevRangeController::GetBallisticStats() const {
    std::lock_guard<std::mutex> lock(telemetryMutex_);
    return ballisticStats_;
}

void DevRangeController::ResetBallisticStats() {
    std::lock_guard<std::mutex> lock(telemetryMutex_);
    shots_.clear();
    dummyHitCallouts_.clear();
    recentlyStruckChars_.clear();
    ballisticStats_ = {};
    errSumCm_ = 0.0;
    nextShotId_ = 1;
}

void DevRangeController::RecordShotFired(
    const Vec3& muzzlePos,
    const Vec3& aimWorldPos,
    const Vec3& eyePos,
    const Vec3& aimDir,
    const Vec3& camRight,
    const Vec3& camUp,
    void* aimedChar,
    int aimedLimbPart,
    const char* weaponName,
    const char* opticName,
    bool isAds,
    float spreadDeg,
    float targetDistM)
{
    BallisticShotRecord rec{};
    rec.status = ShotStatus::InFlight;
    rec.ageSec = 0.0f;
    rec.resolvedAgeSec = 0.0f;
    rec.muzzlePos = muzzlePos.IsFinite() ? muzzlePos : eyePos;
    rec.aimWorldPos = aimWorldPos;
    rec.eyePos = eyePos;

    Vec3 fwd{}, right{}, up{};
    BuildOrthonormalTargetBasis(aimDir, eyePos, aimWorldPos, camRight, camUp, fwd, right, up);
    rec.aimDir = fwd;
    rec.camRight = right;
    rec.camUp = up;

    rec.aimedChar = aimedChar;
    rec.aimedLimbPart = aimedLimbPart;
    rec.weaponName = (weaponName && *weaponName) ? weaponName : "Crossbow";
    rec.opticName = (opticName && *opticName) ? opticName : "Iron";
    rec.isAds = isAds;
    rec.spreadDeg = std::isfinite(spreadDeg) ? std::max(0.0f, spreadDeg) : 0.0f;

    float safeDistM = targetDistM;
    if (!std::isfinite(safeDistM) || safeDistM <= 0.0f) {
        if (aimWorldPos.IsFinite() && eyePos.IsFinite()) {
            safeDistM = (aimWorldPos - eyePos).Length() * 0.1f;
        } else {
            safeDistM = 15.0f;
        }
    }
    rec.targetDistM = std::clamp(safeDistM, 0.5f, 500.0f);
    rec.timeoutSec = std::max(1.5f, rec.targetDistM / 18.0f);
    rec.poaPlanePos = aimWorldPos;

    {
        std::lock_guard<std::mutex> lock(telemetryMutex_);
        rec.shotId = nextShotId_++;
        if (shots_.size() >= kMaxTelemetryShots) {
            shots_.pop_front();
        }
        shots_.push_back(std::move(rec));
    }
}

void DevRangeController::RecordShotImpact(
    void* victimChar,
    int struckPart,
    const char* limbName,
    const Vec3& impactWorldPos,
    float damageDealt)
{
    const std::string limbStr = (limbName && *limbName) ? limbName : "Body";
    const std::string upperLimb = ToUpperLimbTag(limbStr.c_str());
    const float safeDmg = std::isfinite(damageDealt) ? std::max(0.0f, damageDealt) : 0.0f;

    bool matched = false;
    BallisticShotRecord loggedShot{};
    BallisticSessionStats statsSnap{};

    {
        std::lock_guard<std::mutex> lock(telemetryMutex_);

        if (victimChar != nullptr) {
            recentlyStruckChars_.push_back(victimChar);
        }

        // Priority 1: oldest in-flight shot within 2.5s whose aimedChar == victimChar (FIFO for rapid bursts)
        BallisticShotRecord* best = nullptr;
        if (victimChar != nullptr) {
            for (auto& s : shots_) {
                if (s.status == ShotStatus::InFlight &&
                    s.ageSec <= kImpactMatchWindowSec &&
                    s.aimedChar == victimChar) {
                    best = &s;
                    break;
                }
            }
        }
        // Priority 2: most recent in-flight shot within 2.5s
        if (!best) {
            for (auto it = shots_.rbegin(); it != shots_.rend(); ++it) {
                if (it->status == ShotStatus::InFlight && it->ageSec <= kImpactMatchWindowSec) {
                    best = &(*it);
                    break;
                }
            }
        }

        if (best) {
            matched = true;
            best->status = ShotStatus::Hit;
            best->resolvedAgeSec = 0.0f;
            best->victimChar = victimChar;
            best->struckPart = struckPart;
            best->limbName = limbStr;
            best->impactWorldPos = impactWorldPos.IsFinite() ? impactWorldPos : best->aimWorldPos;
            best->damageDealt = safeDmg;

            // Compute exact POA point in the target plane
            Vec3 poaPos = best->aimWorldPos;
            if (!poaPos.IsFinite() || (best->aimedChar != victimChar && best->eyePos.IsFinite())) {
                float depthU = std::max(1.0f, (best->impactWorldPos - best->eyePos).Dot(best->aimDir));
                poaPos = best->eyePos + best->aimDir * depthU;
            }
            best->poaPlanePos = poaPos;

            Vec3 delta = best->impactWorldPos - poaPos;
            float horizErrU = delta.Dot(best->camRight);
            float vertErrU  = delta.Dot(best->camUp);
            if (!std::isfinite(horizErrU)) horizErrU = 0.0f;
            if (!std::isfinite(vertErrU))  vertErrU  = 0.0f;

            // 1.0 Kenshi world unit = 0.1m = 10.0cm
            best->horizErrCm = horizErrU * 10.0f;
            best->vertErrCm  = vertErrU * 10.0f;
            best->radialErrCm = std::hypot(best->horizErrCm, best->vertErrCm);

            float distM = best->targetDistM;
            if (best->eyePos.IsFinite() && best->impactWorldPos.IsFinite()) {
                float dU = (best->impactWorldPos - best->eyePos).Length();
                if (dU > 1.0f) distM = dU * 0.1f;
            }
            distM = std::max(0.1f, distM);
            best->angularErrMrad = std::atan2(best->radialErrCm * 0.01f, distM) * 1000.0f;

            best->limbMatch = (best->aimedChar != nullptr &&
                               best->aimedChar == victimChar &&
                               best->aimedLimbPart >= 0 &&
                               best->aimedLimbPart == struckPart);

            ballisticStats_.totalShots += 1;
            ballisticStats_.totalHits += 1;
            if (best->limbMatch) {
                ballisticStats_.limbMatches += 1;
            }
            errSumCm_ += static_cast<double>(best->radialErrCm);
            ballisticStats_.meanErrCm = static_cast<float>(errSumCm_ / static_cast<double>(ballisticStats_.totalHits));
            ballisticStats_.lastErrCm = best->radialErrCm;
            ballisticStats_.lastErrMrad = best->angularErrMrad;

            if (victimChar != nullptr) {
                char callout[96];
                if (safeDmg > 0.0f) {
                    std::snprintf(callout, sizeof(callout), "%s -%.0fhp (d%.1fcm)",
                                  upperLimb.c_str(), safeDmg, best->radialErrCm);
                } else {
                    std::snprintf(callout, sizeof(callout), "%s (d%.1fcm)",
                                  upperLimb.c_str(), best->radialErrCm);
                }
                DummyHitCallout hc{};
                hc.text = callout;
                hc.remainingSec = kHitCalloutDurationSec;
                hc.limbMatch = best->limbMatch;
                hc.headshot = (struckPart == PART_HEAD);
                dummyHitCallouts_[victimChar] = std::move(hc);
            }

            loggedShot = *best;
            statsSnap = ballisticStats_;
        } else if (victimChar != nullptr) {
            char callout[64];
            if (safeDmg > 0.0f) {
                std::snprintf(callout, sizeof(callout), "%s -%.0fhp", upperLimb.c_str(), safeDmg);
            } else {
                std::snprintf(callout, sizeof(callout), "%s HIT", upperLimb.c_str());
            }
            DummyHitCallout hc{};
            hc.text = callout;
            hc.remainingSec = kHitCalloutDurationSec;
            hc.limbMatch = false;
            hc.headshot = (struckPart == PART_HEAD);
            dummyHitCallouts_[victimChar] = std::move(hc);
        }
    }

    if (matched) {
        LogInfo("[RANGE_TELEMETRY] HIT shot=%llu weap=\"%s\" optic=\"%s\" ads=%d dist=%.1fm spread=%.2fdeg "
                "aimPart=%d hitPart=%d limb=\"%s\" limbMatch=%d dmg=%.1f "
                "errH=%+.1fcm errV=%+.1fcm errR=%.1fcm errMrad=%.2f "
                "session=(shots=%d hits=%d limbMatches=%d meanErr=%.1fcm)",
                static_cast<unsigned long long>(loggedShot.shotId),
                loggedShot.weaponName.c_str(),
                loggedShot.opticName.c_str(),
                loggedShot.isAds ? 1 : 0,
                loggedShot.targetDistM,
                loggedShot.spreadDeg,
                loggedShot.aimedLimbPart,
                loggedShot.struckPart,
                loggedShot.limbName.c_str(),
                loggedShot.limbMatch ? 1 : 0,
                loggedShot.damageDealt,
                loggedShot.horizErrCm,
                loggedShot.vertErrCm,
                loggedShot.radialErrCm,
                loggedShot.angularErrMrad,
                statsSnap.totalShots,
                statsSnap.totalHits,
                statsSnap.limbMatches,
                statsSnap.meanErrCm);
    } else {
        LogInfo("[RANGE_TELEMETRY] IMPACT_UNMATCHED hitPart=%d limb=\"%s\" dmg=%.1f pos=(%.1f,%.1f,%.1f)",
                struckPart, limbStr.c_str(), safeDmg,
                impactWorldPos.x, impactWorldPos.y, impactWorldPos.z);
    }
}

void DevRangeController::TickBallisticTelemetry(float dt) {
    std::vector<std::pair<BallisticShotRecord, BallisticSessionStats>> newlyMissed;

    {
        std::lock_guard<std::mutex> lock(telemetryMutex_);

        for (auto& s : shots_) {
            s.ageSec += dt;
            if (s.status == ShotStatus::InFlight) {
                if (s.ageSec >= s.timeoutSec) {
                    s.status = ShotStatus::Miss;
                    s.resolvedAgeSec = 0.0f;
                    ballisticStats_.totalShots += 1;
                    ballisticStats_.totalMisses += 1;
                    newlyMissed.emplace_back(s, ballisticStats_);
                }
            } else {
                s.resolvedAgeSec += dt;
            }
        }

        for (auto it = dummyHitCallouts_.begin(); it != dummyHitCallouts_.end(); ) {
            it->second.remainingSec -= dt;
            if (it->second.remainingSec <= 0.0f) {
                it = dummyHitCallouts_.erase(it);
            } else {
                ++it;
            }
        }
    }

    for (const auto& entry : newlyMissed) {
        const auto& s = entry.first;
        const auto& st = entry.second;
        LogInfo("[RANGE_TELEMETRY] MISS shot=%llu weap=\"%s\" optic=\"%s\" ads=%d dist=%.1fm spread=%.2fdeg "
                "aimPart=%d timeout=%.2fs session=(shots=%d hits=%d misses=%d limbMatches=%d meanErr=%.1fcm)",
                static_cast<unsigned long long>(s.shotId),
                s.weaponName.c_str(),
                s.opticName.c_str(),
                s.isAds ? 1 : 0,
                s.targetDistM,
                s.spreadDeg,
                s.aimedLimbPart,
                s.timeoutSec,
                st.totalShots,
                st.totalHits,
                st.totalMisses,
                st.limbMatches,
                st.meanErrCm);
    }
}

void DevRangeController::ApplyDummyOrders(void* npc, bool passiveAndHold) const {
    auto& kenshi = GetKenshi();
    if (!IsValidPtr(npc) || kenshi.IsCharacterDead(npc)) return;
    if (kenshi.GetStandingOrder(npc, kOrderHold) != passiveAndHold) {
        kenshi.SetStandingOrder(npc, kOrderHold, passiveAndHold);
    }
    if (kenshi.GetStandingOrder(npc, kOrderPassive) != passiveAndHold) {
        kenshi.SetStandingOrder(npc, kOrderPassive, passiveAndHold);
    }
}

void DevRangeController::PreventDummyDeathOrKoInternal(void* ch) const {
    auto& kenshi = GetKenshi();
    if (!IsValidPtr(ch)) return;

    void* med = kenshi.GetMedicalSystem(ch);
    if (!IsValidPtr(med)) return;

    // Keep lethal limbs slightly above 0 so the player still sees the severe HP drop during the 1.5s window
    // without the dummy collapsing unconscious, bleeding out, or dying.
    auto parts = kenshi.GetHealthParts(ch);
    for (const auto& hp : parts) {
        if (!IsValidPtr(hp.partPtr)) continue;
        float effMax = ComputeEffectiveLimbMax(hp);
        float minFloor = std::min(5.0f, effMax * 0.1f);
        float flesh = hp.flesh;
        float stun  = hp.stun;
        if (!std::isfinite(flesh) || flesh < minFloor) {
            flesh = minFloor;
            WriteField<float>(hp.partPtr, Off::HPS_FLESH, flesh);
        }
        if (!std::isfinite(stun) || (flesh - stun) < 1.0f) {
            float clampedStun = std::max(0.0f, flesh - 1.0f);
            WriteField<float>(hp.partPtr, Off::HPS_FLESH_STUN, clampedStun);
        }
    }

    float blood = ReadField<float>(med, Off::MED_BLOOD, 100.0f);
    if (!std::isfinite(blood) || blood < 35.0f) {
        WriteField<float>(med, Off::MED_BLOOD, 35.0f);
    }
    if (ReadField<uint8_t>(med, Off::MED_DEAD, 0) != 0) {
        WriteField<uint8_t>(med, Off::MED_DEAD, 0);
    }
    if (ReadField<uint8_t>(med, Off::MED_UNCONSCIOUS, 0) != 0) {
        WriteField<uint8_t>(med, Off::MED_UNCONSCIOUS, 0);
        WriteField<uint8_t>(ch, Off::CHAR_WANTS_GETUP, 1);
    }
    if (ReadField<uint8_t>(med, Off::MED_CRIPPLED, 0) != 0) {
        WriteField<uint8_t>(med, Off::MED_CRIPPLED, 0);
    }
}

bool DevRangeController::HealCharacterInternal(void* ch, bool healHunger, const DummyAnchor* snapAnchor) const {
    auto& kenshi = GetKenshi();
    if (!IsValidPtr(ch)) return false;

    void* med = kenshi.GetMedicalSystem(ch);
    if (!IsValidPtr(med)) return false;

    // Restore all 7 limbs (flesh = effectiveMax matching ReadEffectiveLimbHealth, zero stun & wear damage)
    auto parts = kenshi.GetHealthParts(ch);
    for (const auto& hp : parts) {
        if (!IsValidPtr(hp.partPtr)) continue;
        float effMax = ComputeEffectiveLimbMax(hp);
        WriteField<float>(hp.partPtr, Off::HPS_FLESH, effMax);
        WriteField<float>(hp.partPtr, Off::HPS_FLESH_STUN, 0.0f);
        WriteField<float>(hp.partPtr, Off::HPS_WEAR_DAMAGE, 0.0f);
    }

    // Restore blood, clear dead/unconscious/crippled, and trigger clean stand-up
    WriteField<float>(med, Off::MED_BLOOD, 100.0f);
    WriteField<uint8_t>(med, Off::MED_DEAD, 0);
    WriteField<uint8_t>(med, Off::MED_UNCONSCIOUS, 0);
    WriteField<uint8_t>(med, Off::MED_CRIPPLED, 0);
    if (healHunger) {
        WriteField<float>(med, kMedHungerOffset, 300.0f);
    }

    WriteField<uint8_t>(ch, Off::CHAR_WANTS_GETUP, 1);
    kenshi.ClearCombatMovementLock(ch);

    if (snapAnchor && snapAnchor->pos.IsFinite()) {
        kenshi.TeleportCharacter(ch, snapAnchor->pos, snapAnchor->facing);
        kenshi.SetDirectMovement(ch, Vec3{0.0f, 0.0f, 0.0f}, 0.0f);
    }
    return true;
}

int DevRangeController::HealAllDummies() {
    auto& kenshi = GetKenshi();
    if (kenshi.IsWorldTransitioning() || kenshi.IsInCharacterEditor()) return 0;

    void* player = kenshi.GetControlledCharacter();
    Vec3 playerPos = IsValidPtr(player) ? kenshi.GetCharacterPosition(player) : kDevRoomOrigin;
    if (!playerPos.IsFinite()) playerPos = kDevRoomOrigin;

    const bool inDevRoomNow = inDevRoom_.load(std::memory_order_acquire);
    const float searchRadius = inDevRoomNow ? kDevRoomSearchRadius : kManualSearchRadius;
    const Vec3 searchCenter  = inDevRoomNow ? kDevRoomOrigin : playerPos;
    auto nearby = kenshi.GetNearbyCharacters(searchCenter, searchRadius, player);

    int healedCount = 0;
    const bool shouldPin = freezeDummies_.load(std::memory_order_acquire) &&
                           !dummiesFightBack_.load(std::memory_order_acquire);
    const bool immortalNow = immortalDummies_.load(std::memory_order_acquire);

    for (void* npc : nearby) {
        if (!IsValidPtr(npc) || npc == player) continue;
        if (kenshi.IsPlayerCharacter(npc) || kenshi.AreSameFaction(npc, player)) continue;

        auto it = anchors_.find(npc);
        const bool isTracked = (it != anchors_.end());
        if (kenshi.IsCharacterDead(npc) && !(immortalNow && isTracked)) continue;

        DummyAnchor* anchorPtr = isTracked ? &it->second : nullptr;

        if (HealCharacterInternal(npc, false, shouldPin ? anchorPtr : nullptr)) {
            if (anchorPtr) {
                anchorPtr->damaged = false;
                anchorPtr->autoHealTimerSec = 0.0f;
                anchorPtr->lastObservedHpSum = -1.0f;
            }
            if (shouldPin) {
                ApplyDummyOrders(npc, true);
            }
            ++healedCount;
        }
    }

    LogInfo("[DEV_RANGE] HealAllDummies: healed & reset %d dummies", healedCount);
#ifndef BEEPFP_HEADLESS_TEST
    if (healedCount > 0) {
        char msg[96];
        std::snprintf(msg, sizeof(msg), "[DEV RANGE] Healed & reset %d range %s",
                      healedCount, healedCount == 1 ? "dummy" : "dummies");
        GetManualCombat().PushFeed(msg, 0xFF70D888);
    }
#endif
    return healedCount;
}

bool DevRangeController::HealPlayer() {
    auto& kenshi = GetKenshi();
    if (kenshi.IsWorldTransitioning() || kenshi.IsInCharacterEditor()) return false;
    void* player = kenshi.GetControlledCharacter();
    if (!IsValidPtr(player) || kenshi.IsCharacterDead(player)) return false;

    bool ok = HealCharacterInternal(player, true, nullptr);
    if (ok) {
        LogInfo("[DEV_RANGE] HealPlayer: restored player \"%s\" to 100%% HP & blood",
                kenshi.GetCharacterName(player));
#ifndef BEEPFP_HEADLESS_TEST
        GetManualCombat().PushFeed("[DEV RANGE] Player healed to 100%", 0xFF70D888);
#endif
    }
    return ok;
}

void DevRangeController::Update(float dt) {
    auto& kenshi = GetKenshi();
    if (kenshi.IsWorldTransitioning() || kenshi.IsInCharacterEditor()) {
        return;
    }

    if (!std::isfinite(dt) || dt < 0.0f || dt > 0.5f) dt = 0.016f;
    ++frameCounter_;
    if (healHotkeyCooldown_ > 0.0f) {
        healHotkeyCooldown_ = std::max(0.0f, healHotkeyCooldown_ - dt);
    }

    // Always advance ballistic telemetry timers (so shots fired anywhere resolve cleanly)
    TickBallisticTelemetry(dt);

    // Drain any F10 ImGui Present-thread heal button clicks safely on the main game thread!
    if (pendingHealDummies_.exchange(false, std::memory_order_acq_rel)) {
        HealAllDummies();
    }
    if (pendingHealPlayer_.exchange(false, std::memory_order_acq_rel)) {
        HealPlayer();
    }

    void* player = kenshi.GetControlledCharacter();
    if (!IsValidPtr(player)) {
        PublishMarkersSnapshot({});
        return;
    }

    Vec3 playerPos = kenshi.GetCharacterPosition(player);
    if (!playerPos.IsFinite()) return;

    // Auto-detect Dev Room with hysteresis: enter at <= 350u (35m), stay active up to 1300u (130m)
    // so walking downrange past the 85m sniper dummies stays seamlessly active!
    bool wasInDevRoom = inDevRoom_.load(std::memory_order_acquire);
    bool inDevRoomNow = !wasInDevRoom
        ? IsPointNearDevRoom(playerPos, kAutoDetectEnterRadius)
        : IsPointNearDevRoom(playerPos, kAutoDetectExitRadius);
    inDevRoom_.store(inDevRoomNow, std::memory_order_release);
    if (inDevRoomNow != wasInDevRoom) {
        LogInfo("[DEV_RANGE] Dev Room zone %s (player=(%.1f,%.1f,%.1f))",
                inDevRoomNow ? "ENTERED" : "EXITED", playerPos.x, playerPos.y, playerPos.z);
        if (inDevRoomNow && !hasManualOverride_.load(std::memory_order_acquire)) {
            enabled_.store(true, std::memory_order_release);
        }
    }
    UpdateActiveFlag();

    if (!IsActive()) {
        if (wasActive_) {
            for (const auto& kv : anchors_) {
                void* npc = kv.first;
                if (!IsValidPtr(npc) || kenshi.IsCharacterDead(npc)) continue;
                ApplyDummyOrders(npc, false);
            }
            anchors_.clear();
            wasActive_ = false;
        }
        {
            std::lock_guard<std::mutex> lock(markersMutex_);
            if (!markersSnapshot_.empty()) {
                markersSnapshot_.clear();
            }
        }
        trackedDummyCount_.store(0, std::memory_order_release);
        return;
    }
    wasActive_ = true;

#ifndef BEEPFP_HEADLESS_TEST
    // [F6] quick-heal & reset all range dummies (debounce 0.35s)
    if (healHotkeyCooldown_ <= 0.0f && GetInput().WasKeyPressed(VK_F6)) {
        HealAllDummies();
        healHotkeyCooldown_ = 0.35f;
    }
#endif

    // Drain recently struck character notifications for immortal auto-heal arming
    std::vector<void*> struckBatch;
    std::unordered_map<void*, DummyHitCallout> calloutsCopy;
    {
        std::lock_guard<std::mutex> lock(telemetryMutex_);
        struckBatch.swap(recentlyStruckChars_);
        calloutsCopy = dummyHitCallouts_;
    }

    const float searchRadius = inDevRoomNow ? kDevRoomSearchRadius : kManualSearchRadius;
    const Vec3 searchCenter  = inDevRoomNow ? kDevRoomOrigin : playerPos;
    auto nearby = kenshi.GetNearbyCharacters(searchCenter, searchRadius, player);

    const bool freezeNow    = freezeDummies_.load(std::memory_order_acquire);
    const bool fightBackNow = dummiesFightBack_.load(std::memory_order_acquire);
    const bool immortalNow  = immortalDummies_.load(std::memory_order_acquire) && !fightBackNow;
    const bool pinMode      = freezeNow && !fightBackNow;
    const bool ordersToggleChanged = (fightBackNow != prevFightBack_) || (freezeNow != prevFreezeDummies_);
    prevFightBack_ = fightBackNow;
    prevFreezeDummies_ = freezeNow;

    orderRefreshTimer_ -= dt;
    const bool shouldRefreshOrders = (orderRefreshTimer_ <= 0.0f) || ordersToggleChanged;
    if (orderRefreshTimer_ <= 0.0f) {
        orderRefreshTimer_ = 0.50f;
    }

    std::vector<DevRangeMarker> markers;
    markers.reserve(nearby.size());

    for (void* npc : nearby) {
        if (!IsValidPtr(npc) || npc == player) continue;
        if (kenshi.IsPlayerCharacter(npc) || kenshi.AreSameFaction(npc, player)) continue;

        auto existingIt = anchors_.find(npc);
        const bool wasTracked = (existingIt != anchors_.end());
        const bool isDeadNow = kenshi.IsCharacterDead(npc);
        if (isDeadNow && !(immortalNow && wasTracked)) continue;

        const char* rawName = kenshi.GetCharacterName(npc);
        const bool tagged = IsTaggedRangeDummyName(rawName);
        Vec3 npcPos = kenshi.GetCharacterPosition(npc);
        if (!npcPos.IsFinite()) continue;

        // If outside Dev Room, restrict strictly to 250u around player (unless explicitly tagged)
        if (!inDevRoomNow && !tagged) {
            if ((npcPos - playerPos).LengthSq() > (kManualSearchRadius * kManualSearchRadius)) {
                continue;
            }
        }

        auto& anchor = anchors_[npc];
        if (anchor.lastSeenFrame == 0) {
            anchor.pos = npcPos;
            anchor.facing = MakeFacingYawQuat(npcPos, inDevRoomNow ? kDevRoomOrigin : playerPos);
            anchor.name = (rawName && *rawName) ? rawName : "Target Dummy";
            anchor.shortTag = ExtractShortTagFromDummyName(rawName);
            anchor.nominalRangeM = ParseNominalRangeMeters(rawName);
            anchor.isTaggedDummy = tagged;
            anchor.snapCooldownSec = 0.0f;
            anchor.autoHealTimerSec = 0.0f;
            anchor.lastObservedHpSum = -1.0f;
            anchor.damaged = false;
        }
        anchor.lastSeenFrame = frameCounter_;
        if (anchor.snapCooldownSec > 0.0f) {
            anchor.snapCooldownSec = std::max(0.0f, anchor.snapCooldownSec - dt);
        }

        // Immortal / Auto-Reset Target Dummy mode:
        // Prevent KO/bleedout/death immediately so dummies stay upright during ballistic sweeps,
        // and auto-heal limbs back to 100% 1.5s after taking damage (so HP drop & telemetry are visible!).
        auto parts = kenshi.GetHealthParts(npc);
        if (immortalNow) {
            void* med = kenshi.GetMedicalSystem(npc);
            bool anyLimbDamaged = false;
            float hpSum = ComputeEffectiveLimbHpSum(parts, anyLimbDamaged);
            float blood = IsValidPtr(med) ? ReadField<float>(med, Off::MED_BLOOD, 100.0f) : 100.0f;
            bool isMedInjured = anyLimbDamaged || (blood < 99.5f) ||
                                isDeadNow || kenshi.IsCharacterUnconsciousOrDead(npc);

            bool newlyStruck = std::find(struckBatch.begin(), struckBatch.end(), npc) != struckBatch.end();
            bool hpDropped = (anchor.lastObservedHpSum >= 0.0f) && (hpSum < anchor.lastObservedHpSum - 0.5f);

            if (isMedInjured) {
                PreventDummyDeathOrKoInternal(npc);
                if (!anchor.damaged || newlyStruck || hpDropped) {
                    anchor.damaged = true;
                    anchor.autoHealTimerSec = kImmortalAutoHealDelaySec;
                } else {
                    anchor.autoHealTimerSec -= dt;
                    if (anchor.autoHealTimerSec <= 0.0f) {
                        HealCharacterInternal(npc, false, pinMode ? &anchor : nullptr);
                        anchor.damaged = false;
                        anchor.autoHealTimerSec = 0.0f;
                        parts = kenshi.GetHealthParts(npc);
                        hpSum = ComputeEffectiveLimbHpSum(parts, anyLimbDamaged);
                    }
                }
            } else {
                anchor.damaged = false;
                anchor.autoHealTimerSec = 0.0f;
            }
            anchor.lastObservedHpSum = hpSum;
        } else {
            anchor.damaged = false;
            anchor.autoHealTimerSec = 0.0f;
            anchor.lastObservedHpSum = -1.0f;
        }

        const bool ko      = kenshi.IsCharacterUnconsciousOrDead(npc);
        const bool ragdoll = kenshi.IsCharacterRagdolled(npc);
        const bool stumble = kenshi.IsCharacterStumbling(npc);

        if (shouldRefreshOrders) {
            ApplyDummyOrders(npc, pinMode);
        }

        if (pinMode && !ko && !ragdoll) {
            // Keep completely stationary at firing-lane post
            kenshi.SetDirectMovement(npc, Vec3{0.0f, 0.0f, 0.0f}, 0.0f);

            if (!stumble) {
                float dx = npcPos.x - anchor.pos.x;
                float dz = npcPos.z - anchor.pos.z;
                float driftSq = dx * dx + dz * dz;
                if (driftSq > (kAnchorDriftThreshold * kAnchorDriftThreshold) && anchor.snapCooldownSec <= 0.0f) {
                    kenshi.TeleportCharacter(npc, anchor.pos, anchor.facing);
                    anchor.snapCooldownSec = 0.30f;
                    npcPos = anchor.pos;
                } else {
                    Vec3 faceDir = (inDevRoomNow ? kDevRoomOrigin : playerPos) - npcPos;
                    faceDir.y = 0.0f;
                    if (faceDir.LengthSq() > 1.0f) {
                        kenshi.FaceDirection(npc, faceDir.Normalized());
                    }
                }
            }
        }

        // Dynamic head marker anchor via Bip01 HeadNub + (0, 3.5, 0) so pills sit cleanly above
        // Hivers, Humans, Shek, Skeletons, and Heavy Boss dummies (fallback worldPos + (0, 21.5, 0)).
        DevRangeMarker m{};
        m.worldPos = npcPos;
        Vec3 headPos{};
        if (kenshi.GetBoneWorldPosition(npc, "Bip01 HeadNub", headPos) &&
            headPos.IsFinite() &&
            (headPos - npcPos).LengthSq() < 4000.0f) {
            m.headAnchorPos = headPos + Vec3{0.0f, 3.5f, 0.0f};
            m.hasHeadAnchor = true;
        } else {
            m.headAnchorPos = npcPos + Vec3{0.0f, 21.5f, 0.0f};
            m.hasHeadAnchor = true;
        }

        m.name = anchor.name;
        m.distanceM = (npcPos - playerPos).Length() * 0.1f;
        m.unconscious = ko;
        m.fightingBack = fightBackNow;
        m.hpFrac = ComputeAverageLimbHpFrac(parts);

        char lbl[48];
        if (anchor.nominalRangeM > 0.0f) {
            if (!anchor.shortTag.empty()) {
                std::snprintf(lbl, sizeof(lbl), "%.0fm %s", anchor.nominalRangeM, anchor.shortTag.c_str());
            } else {
                std::snprintf(lbl, sizeof(lbl), "%.0fm", anchor.nominalRangeM);
            }
        } else {
            std::snprintf(lbl, sizeof(lbl), "%.0fm", m.distanceM);
        }
        m.label = lbl;

        auto hitIt = calloutsCopy.find(npc);
        if (hitIt != calloutsCopy.end() && hitIt->second.remainingSec > 0.0f) {
            m.lastHitCallout = hitIt->second.text;
            m.lastHitAlpha = std::clamp(hitIt->second.remainingSec / 1.0f, 0.0f, 1.0f);
            m.lastHitLimbMatch = hitIt->second.limbMatch;
            m.lastHitHeadshot = hitIt->second.headshot;
        }

        markers.push_back(std::move(m));
    }

    // Prune stale anchor entries not seen for > 180 frames (~3s)
    for (auto it = anchors_.begin(); it != anchors_.end(); ) {
        if (frameCounter_ > it->second.lastSeenFrame + 180) {
            it = anchors_.erase(it);
        } else {
            ++it;
        }
    }

    trackedDummyCount_.store(static_cast<int>(markers.size()), std::memory_order_release);
    PublishMarkersSnapshot(markers);
}

void DevRangeController::PublishMarkersSnapshot(const std::vector<DevRangeMarker>& markers) {
    std::lock_guard<std::mutex> lock(markersMutex_);
    markersSnapshot_ = markers;
}

std::vector<DevRangeMarker> DevRangeController::GetMarkersSnapshot() const {
    std::lock_guard<std::mutex> lock(markersMutex_);
    return markersSnapshot_;
}

void DevRangeController::ResetOnWorldUnload() {
    anchors_.clear();
    inDevRoom_.store(false, std::memory_order_release);
    hasManualOverride_.store(false, std::memory_order_release);
    enabled_.store(false, std::memory_order_release);
    dummiesFightBack_.store(false, std::memory_order_release);
    prevFightBack_ = false;
    prevFreezeDummies_ = freezeDummies_.load(std::memory_order_acquire);
    wasActive_ = false;
    frameCounter_ = 0;
    orderRefreshTimer_ = 0.0f;
    healHotkeyCooldown_ = 0.0f;
    activeAtomic_.store(false, std::memory_order_release);
    trackedDummyCount_.store(0, std::memory_order_release);
    pendingHealDummies_.store(false, std::memory_order_release);
    pendingHealPlayer_.store(false, std::memory_order_release);
    ResetBallisticStats();
    PublishMarkersSnapshot({});
}

#ifndef BEEPFP_HEADLESS_TEST
void DevRangeController::DrawRangeMarkers(
    ImDrawList* dl,
    float sw,
    float sh,
    const CombatRenderSnapshot& snap) const
{
    if (!dl || !IsActive() || !snap.viewProjValid || snap.hideFpHudForUi) {
        return;
    }

    std::vector<DevRangeMarker> markers = GetMarkersSnapshot();
    if (markers.empty()) return;

    // Minimalist Kenshi Desert-Bronze x Elden Ring Obsidian palette
    constexpr ImU32 kBgFill       = IM_COL32(14, 13, 12, 186);
    constexpr ImU32 kBorderFrozen = IM_COL32(168, 134, 82, 215);
    constexpr ImU32 kBorderSpar   = IM_COL32(218, 92, 66, 225);
    constexpr ImU32 kBorderKo     = IM_COL32(124, 114, 102, 175);
    constexpr ImU32 kTextGold     = IM_COL32(238, 212, 154, 245);
    constexpr ImU32 kTextKo       = IM_COL32(180, 165, 146, 210);
    constexpr ImU32 kTextShadow   = IM_COL32(0, 0, 0, 170);
    constexpr ImU32 kBarTrack     = IM_COL32(28, 25, 22, 220);

    ImFont* font = ImGui::GetFont();
    const float fontSize = 13.0f;
    const float calloutFontSize = 11.5f;

    for (const auto& m : markers) {
        Vec3 headAnchor = m.hasHeadAnchor ? m.headAnchorPos : (m.worldPos + Vec3{0.0f, 21.5f, 0.0f});
        float sx = 0.0f, sy = 0.0f;
        if (!snap.viewProj.ProjectPoint(headAnchor, sw, sh, sx, sy)) {
            continue;
        }
        if (sx < -80.0f || sx > sw + 80.0f || sy < -50.0f || sy > sh + 50.0f) {
            continue;
        }

        char pillText[56];
        if (m.unconscious) {
            std::snprintf(pillText, sizeof(pillText), "%s KO", m.label.c_str());
        } else if (m.fightingBack) {
            std::snprintf(pillText, sizeof(pillText), "%s SPAR", m.label.c_str());
        } else {
            std::snprintf(pillText, sizeof(pillText), "%s", m.label.c_str());
        }

        ImVec2 txtSz = font ? font->CalcTextSizeA(fontSize, 220.0f, 0.0f, pillText)
                            : ImGui::CalcTextSize(pillText);
        const float padX = 7.0f;
        const float padY = 3.0f;
        const float barH = 2.0f;
        const float pillW = std::max(36.0f, txtSz.x + padX * 2.0f);
        const float pillH = txtSz.y + padY * 2.0f + barH + 2.0f;

        ImVec2 pMin(std::floor(sx - pillW * 0.5f), std::floor(sy - pillH - 6.0f));
        ImVec2 pMax(pMin.x + pillW, pMin.y + pillH);

        ImU32 borderCol = m.unconscious ? kBorderKo : (m.fightingBack ? kBorderSpar : kBorderFrozen);
        ImU32 textCol   = m.unconscious ? kTextKo : kTextGold;

        // Subtle outer drop shadow + obsidian pill + bronze border
        dl->AddRectFilled(ImVec2(pMin.x - 1.0f, pMin.y - 1.0f),
                          ImVec2(pMax.x + 1.0f, pMax.y + 2.0f),
                          IM_COL32(0, 0, 0, 105), 3.0f);
        dl->AddRectFilled(pMin, pMax, kBgFill, 2.5f);
        dl->AddRect(pMin, pMax, borderCol, 2.5f, 1.1f);

        // Centered distance label with crisp drop shadow
        ImVec2 txtPos(std::floor(sx - txtSz.x * 0.5f), pMin.y + padY - 0.5f);
        if (font) {
            dl->AddText(font, fontSize, ImVec2(txtPos.x + 1.0f, txtPos.y + 1.0f), kTextShadow, pillText);
            dl->AddText(font, fontSize, txtPos, textCol, pillText);
        } else {
            dl->AddText(ImVec2(txtPos.x + 1.0f, txtPos.y + 1.0f), kTextShadow, pillText);
            dl->AddText(txtPos, textCol, pillText);
        }

        // Sleek 2px health bar along the bottom edge of the pill
        float barX0 = pMin.x + 3.0f;
        float barX1 = pMax.x - 3.0f;
        float barY0 = pMax.y - barH - 2.0f;
        float barY1 = barY0 + barH;
        dl->AddRectFilled(ImVec2(barX0, barY0), ImVec2(barX1, barY1), kBarTrack, 1.0f);

        float frac = std::clamp(m.hpFrac, 0.0f, 1.0f);
        if (frac > 0.01f) {
            ImU32 hpCol = (frac > 0.55f)
                ? IM_COL32(94, 196, 114, 230)
                : (frac > 0.25f ? IM_COL32(230, 172, 54, 235) : IM_COL32(220, 62, 54, 240));
            dl->AddRectFilled(ImVec2(barX0, barY0),
                              ImVec2(barX0 + (barX1 - barX0) * frac, barY1),
                              hpCol, 1.0f);
        }

        // Tiny downward desert-bronze chevron pointer toward target head
        float tipY = pMax.y + 4.5f;
        dl->AddTriangleFilled(
            ImVec2(sx - 3.5f, pMax.y),
            ImVec2(sx + 3.5f, pMax.y),
            ImVec2(sx, tipY),
            borderCol);

        // 5.0s per-dummy last-hit ballistic callout right under the overhead pill
        if (!m.lastHitCallout.empty() && m.lastHitAlpha > 0.02f) {
            const float a = std::clamp(m.lastHitAlpha, 0.0f, 1.0f);
            const int bgA  = static_cast<int>(190.0f * a);
            const int txtA = static_cast<int>(248.0f * a);
            const int bdrA = static_cast<int>(210.0f * a);
            const char* cStr = m.lastHitCallout.c_str();

            ImVec2 cSz = font ? font->CalcTextSizeA(calloutFontSize, 260.0f, 0.0f, cStr)
                              : ImGui::CalcTextSize(cStr);
            const float cPadX = 6.0f;
            const float cPadY = 2.0f;
            const float cW = cSz.x + cPadX * 2.0f;
            const float cH = cSz.y + cPadY * 2.0f;
            ImVec2 cMin(std::floor(sx - cW * 0.5f), std::floor(tipY + 2.5f));
            ImVec2 cMax(cMin.x + cW, cMin.y + cH);

            ImU32 cBorder = m.lastHitHeadshot
                ? IM_COL32(245, 96, 82, bdrA)
                : (m.lastHitLimbMatch ? IM_COL32(82, 224, 134, bdrA) : IM_COL32(232, 184, 78, bdrA));
            ImU32 cText = m.lastHitHeadshot
                ? IM_COL32(255, 168, 152, txtA)
                : (m.lastHitLimbMatch ? IM_COL32(150, 250, 185, txtA) : IM_COL32(248, 224, 148, txtA));

            dl->AddRectFilled(cMin, cMax, IM_COL32(12, 12, 14, bgA), 2.0f);
            dl->AddRect(cMin, cMax, cBorder, 2.0f, 1.0f);

            ImVec2 cPos(std::floor(sx - cSz.x * 0.5f), cMin.y + cPadY);
            ImU32 cShad = IM_COL32(0, 0, 0, static_cast<int>(165.0f * a));
            if (font) {
                dl->AddText(font, calloutFontSize, ImVec2(cPos.x + 1.0f, cPos.y + 1.0f), cShad, cStr);
                dl->AddText(font, calloutFontSize, cPos, cText, cStr);
            } else {
                dl->AddText(ImVec2(cPos.x + 1.0f, cPos.y + 1.0f), cShad, cStr);
                dl->AddText(cPos, cText, cStr);
            }
        }
    }
}

void DevRangeController::DrawBallisticDebug3D(
    ImDrawList* dl,
    const float viewProj[16],
    float screenW,
    float screenH)
{
    if (!dl || !viewProj || screenW <= 1.0f || screenH <= 1.0f || !IsBallisticDebugEnabled()) {
        return;
    }

    Mat4 vp{};
    std::memcpy(&vp.m[0][0], viewProj, sizeof(float) * 16);

    std::vector<BallisticShotRecord> snapShots;
    {
        std::lock_guard<std::mutex> lock(telemetryMutex_);
        if (shots_.empty()) return;
        snapShots.assign(shots_.begin(), shots_.end());
    }

    ImFont* font = ImGui::GetFont();
    constexpr float kTagFontSize = 11.0f;

    for (size_t i = 0; i < snapShots.size(); ++i) {
        const auto& s = snapShots[i];
        float alpha = 1.0f;
        if (s.status != ShotStatus::InFlight) {
            if (s.resolvedAgeSec >= kTracerFadeDurationSec) continue;
            float fadeStart = kTracerFadeDurationSec * 0.5f;
            if (s.resolvedAgeSec > fadeStart) {
                alpha = 1.0f - (s.resolvedAgeSec - fadeStart) / (kTracerFadeDurationSec - fadeStart);
            }
        }
        alpha = std::clamp(alpha, 0.0f, 1.0f);
        if (alpha <= 0.02f) continue;

        const int aLine = static_cast<int>(215.0f * alpha);
        const int aFull = static_cast<int>(245.0f * alpha);
        const int aOutl = static_cast<int>(150.0f * alpha);

        const Vec3 endPos = (s.status == ShotStatus::Hit && s.impactWorldPos.IsFinite())
            ? s.impactWorldPos
            : s.aimWorldPos;
        const Vec3 poaPos = (s.status == ShotStatus::Hit && s.poaPlanePos.IsFinite())
            ? s.poaPlanePos
            : s.aimWorldPos;

        // 1. Fading 3D tracer line: muzzlePos -> impactPos (or aimWorldPos)
        if (s.muzzlePos.IsFinite() && endPos.IsFinite()) {
            float mx = 0.0f, my = 0.0f;
            float ex = 0.0f, ey = 0.0f;
            bool okEnd = vp.ProjectPoint(endPos, screenW, screenH, ex, ey);
            bool okStart = vp.ProjectPoint(s.muzzlePos, screenW, screenH, mx, my);
            if (!okStart && okEnd) {
                // If muzzle is slightly behind near plane, step 12% toward target so tracer stays visible
                Vec3 clippedStart = s.muzzlePos + (endPos - s.muzzlePos) * 0.12f;
                okStart = vp.ProjectPoint(clippedStart, screenW, screenH, mx, my);
            }
            if (okStart && okEnd) {
                ImU32 tracerCol = IM_COL32(130, 235, 255, aLine);
                if (s.status == ShotStatus::Hit) {
                    tracerCol = s.limbMatch
                        ? IM_COL32(84, 240, 152, aLine)
                        : IM_COL32(248, 192, 72, aLine);
                } else if (s.status == ShotStatus::Miss) {
                    tracerCol = IM_COL32(220, 82, 82, static_cast<int>(160.0f * alpha));
                }
                dl->AddLine(ImVec2(mx, my), ImVec2(ex, ey), IM_COL32(0, 0, 0, aOutl), 3.0f);
                dl->AddLine(ImVec2(mx, my), ImVec2(ex, ey), tracerCol, 1.5f);
            }
        }

        // 2. Cyan diamond at POA
        float poaX = 0.0f, poaY = 0.0f;
        bool okPoa = poaPos.IsFinite() && vp.ProjectPoint(poaPos, screenW, screenH, poaX, poaY);
        if (okPoa) {
            constexpr float r = 5.5f;
            ImVec2 dTop(poaX, poaY - r);
            ImVec2 dRight(poaX + r, poaY);
            ImVec2 dBot(poaX, poaY + r);
            ImVec2 dLeft(poaX - r, poaY);
            dl->AddQuadFilled(dTop, dRight, dBot, dLeft, IM_COL32(48, 228, 255, static_cast<int>(135.0f * alpha)));
            dl->AddQuad(dTop, dRight, dBot, dLeft, IM_COL32(0, 0, 0, aOutl), 2.5f);
            dl->AddQuad(dTop, dRight, dBot, dLeft, IM_COL32(90, 245, 255, aFull), 1.4f);
        }

        // 3. Green / crimson dot at POI + yellow error bar connecting POA <-> POI
        if (s.status == ShotStatus::Hit && s.impactWorldPos.IsFinite()) {
            float poiX = 0.0f, poiY = 0.0f;
            bool okPoi = vp.ProjectPoint(s.impactWorldPos, screenW, screenH, poiX, poiY);
            if (okPoa && okPoi) {
                dl->AddLine(ImVec2(poaX, poaY), ImVec2(poiX, poiY), IM_COL32(0, 0, 0, aOutl), 3.4f);
                dl->AddLine(ImVec2(poaX, poaY), ImVec2(poiX, poiY), IM_COL32(255, 228, 68, aFull), 1.9f);

                float segLenPx = std::hypot(poiX - poaX, poiY - poaY);
                if (segLenPx >= 10.0f || (i + 1 == snapShots.size())) {
                    char errTag[32];
                    std::snprintf(errTag, sizeof(errTag), "d%.1fcm", s.radialErrCm);
                    float tx = (poaX + poiX) * 0.5f + 6.0f;
                    float ty = (poaY + poiY) * 0.5f - 8.0f;
                    ImU32 tagShad = IM_COL32(0, 0, 0, aOutl);
                    ImU32 tagCol  = IM_COL32(255, 236, 120, aFull);
                    if (font) {
                        dl->AddText(font, kTagFontSize, ImVec2(tx + 1.0f, ty + 1.0f), tagShad, errTag);
                        dl->AddText(font, kTagFontSize, ImVec2(tx, ty), tagCol, errTag);
                    } else {
                        dl->AddText(ImVec2(tx + 1.0f, ty + 1.0f), tagShad, errTag);
                        dl->AddText(ImVec2(tx, ty), tagCol, errTag);
                    }
                }
            }
            if (okPoi) {
                const bool goodHit = s.limbMatch || (s.radialErrCm <= 10.0f);
                ImU32 poiFill = goodHit
                    ? IM_COL32(72, 240, 122, aFull)
                    : IM_COL32(242, 68, 72, aFull);
                dl->AddCircleFilled(ImVec2(poiX, poiY), 4.6f, IM_COL32(0, 0, 0, aOutl), 14);
                dl->AddCircleFilled(ImVec2(poiX, poiY), 3.6f, poiFill, 14);
            }
        }
    }
}
#else
void DevRangeController::DrawBallisticDebug3D(
    ImDrawList* dl,
    const float viewProj[16],
    float screenW,
    float screenH)
{
    (void)dl;
    (void)viewProj;
    (void)screenW;
    (void)screenH;
}
#endif

} // namespace bfp
