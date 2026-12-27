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
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace bfp {

namespace {

constexpr int kOrderHold    = 12; // StandingOrder::HOLD
constexpr int kOrderPassive = 13; // StandingOrder::PASSIVE
constexpr uintptr_t kMedHungerOffset = 0x60; // MedicalSystem::hunger (float)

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

void DevRangeController::SetDummiesFightBack(bool on) {
    bool prev = dummiesFightBack_.exchange(on, std::memory_order_acq_rel);
    if (prev == on) return;
    LogInfo("[DEV_RANGE] dummiesFightBack=%d", on ? 1 : 0);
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

bool DevRangeController::HealCharacterInternal(void* ch, bool healHunger, const DummyAnchor* snapAnchor) const {
    auto& kenshi = GetKenshi();
    if (!IsValidPtr(ch)) return false;

    void* med = kenshi.GetMedicalSystem(ch);
    if (!IsValidPtr(med)) return false;

    // Restore all 7 limbs (flesh = effectiveMax matching ReadEffectiveLimbHealth, zero stun & wear damage)
    auto parts = kenshi.GetHealthParts(ch);
    for (const auto& hp : parts) {
        if (!IsValidPtr(hp.partPtr)) continue;
        float rawMax = ReadField<float>(hp.partPtr, Off::HPS_MAX_HEALTH, 100.0f);
        float age    = ReadField<float>(hp.partPtr, 0x58, 1.0f); // HealthPartStatus::age
        float hpMult = ReadField<float>(hp.partPtr, 0x5C, 1.0f); // HealthPartStatus::HPMult
        if (!std::isfinite(rawMax) || rawMax < 10.0f || rawMax > 5000.0f) rawMax = 100.0f;
        if (!std::isfinite(age) || age <= 0.01f || age > 20.0f) age = 1.0f;
        if (!std::isfinite(hpMult) || hpMult <= 0.01f || hpMult > 20.0f) hpMult = 1.0f;
        float effMax = rawMax * age * hpMult;
        if (!std::isfinite(effMax) || effMax < 10.0f || effMax > 10000.0f) effMax = rawMax;
        WriteField<float>(hp.partPtr, Off::HPS_FLESH, effMax);
        WriteField<float>(hp.partPtr, Off::HPS_FLESH_STUN, 0.0f);
        WriteField<float>(hp.partPtr, Off::HPS_WEAR_DAMAGE, 0.0f);
    }

    // Restore blood, clear unconscious/crippled, and trigger clean stand-up
    WriteField<float>(med, Off::MED_BLOOD, 100.0f);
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

    for (void* npc : nearby) {
        if (!IsValidPtr(npc) || npc == player) continue;
        if (kenshi.IsPlayerCharacter(npc) || kenshi.AreSameFaction(npc, player)) continue;
        if (kenshi.IsCharacterDead(npc)) continue;

        auto it = anchors_.find(npc);
        const DummyAnchor* anchorPtr = (it != anchors_.end()) ? &it->second : nullptr;

        if (HealCharacterInternal(npc, false, shouldPin ? anchorPtr : nullptr)) {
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

    // Auto-detect Dev Room with hysteresis: enter at <= 350u, stay active up to 900u so walking to 60m dummy stays active!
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

    const float searchRadius = inDevRoomNow ? kDevRoomSearchRadius : kManualSearchRadius;
    const Vec3 searchCenter  = inDevRoomNow ? kDevRoomOrigin : playerPos;
    auto nearby = kenshi.GetNearbyCharacters(searchCenter, searchRadius, player);

    const bool freezeNow = freezeDummies_.load(std::memory_order_acquire);
    const bool fightBackNow = dummiesFightBack_.load(std::memory_order_acquire);
    const bool pinMode = freezeNow && !fightBackNow;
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
        if (kenshi.IsCharacterDead(npc)) continue;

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
            anchor.nominalRangeM = ParseNominalRangeMeters(rawName);
            anchor.isTaggedDummy = tagged;
            anchor.snapCooldownSec = 0.0f;
        }
        anchor.lastSeenFrame = frameCounter_;
        if (anchor.snapCooldownSec > 0.0f) {
            anchor.snapCooldownSec = std::max(0.0f, anchor.snapCooldownSec - dt);
        }

        const bool ko       = kenshi.IsCharacterUnconsciousOrDead(npc);
        const bool ragdoll  = kenshi.IsCharacterRagdolled(npc);
        const bool stumble  = kenshi.IsCharacterStumbling(npc);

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

        // Build HUD range marker entry
        DevRangeMarker m{};
        m.worldPos = npcPos;
        m.name = anchor.name;
        m.distanceM = (npcPos - playerPos).Length() * 0.1f;
        m.unconscious = ko;
        m.fightingBack = fightBackNow;
        m.hpFrac = ComputeAverageLimbHpFrac(kenshi.GetHealthParts(npc));

        char lbl[32];
        if (anchor.nominalRangeM > 0.0f) {
            std::snprintf(lbl, sizeof(lbl), "%.0fm", anchor.nominalRangeM);
        } else {
            std::snprintf(lbl, sizeof(lbl), "%.0fm", m.distanceM);
        }
        m.label = lbl;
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

    // Minimalist Kenshi Desert-Bronze × Elden Ring Obsidian palette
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

    for (const auto& m : markers) {
        // Hover cleanly above head (~2.15m = 21.5u)
        Vec3 headAnchor = m.worldPos + Vec3{0.0f, 21.5f, 0.0f};
        float sx = 0.0f, sy = 0.0f;
        if (!snap.viewProj.ProjectPoint(headAnchor, sw, sh, sx, sy)) {
            continue;
        }
        if (sx < -60.0f || sx > sw + 60.0f || sy < -40.0f || sy > sh + 40.0f) {
            continue;
        }

        char pillText[40];
        if (m.unconscious) {
            std::snprintf(pillText, sizeof(pillText), "%s KO", m.label.c_str());
        } else if (m.fightingBack) {
            std::snprintf(pillText, sizeof(pillText), "%s SPAR", m.label.c_str());
        } else {
            std::snprintf(pillText, sizeof(pillText), "%s", m.label.c_str());
        }

        ImVec2 txtSz = font ? font->CalcTextSizeA(fontSize, 200.0f, 0.0f, pillText)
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
    }
}
#endif

} // namespace bfp
