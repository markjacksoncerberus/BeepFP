#pragma once

#ifndef BEEPFP_HEADLESS_TEST

#include "combat/manual_combat.h"
#include "rpg/quest_engine.h"
#include <atomic>
#include <string>

struct ImDrawList;

namespace bfp {

class QuestUI {
public:
    void DrawHudAndMarkers(ImDrawList* dl, float sw, float sh, const CombatRenderSnapshot& combatSnap);
    void DrawDialogueWindow();
    void DrawJournalWindow();
    void DrawCompassWaypointPip(ImDrawList* dl, float sw, float camYawRad) const;
    float GetTrackerBottomY() const { return trackerBottomY_.load(std::memory_order_relaxed); }

private:
    void DrawOverheadMarkers(ImDrawList* dl, float sw, float sh, const CombatRenderSnapshot& combatSnap, const QuestHudSnapshot& hudSnap) const;
    void DrawActiveQuestTracker(ImDrawList* dl, float sw, const QuestHudSnapshot& hudSnap) const;
    void DrawHonorDuelBanner(ImDrawList* dl, float sw, const QuestHudSnapshot& hudSnap) const;

    void DrawJournalQuestsTab(const QuestHudSnapshot& hudSnap);
    void DrawJournalWorldStateTab(const QuestHudSnapshot& hudSnap);
    void DrawJournalSatchelTab();
    void DrawJournalRadiantTab(const QuestHudSnapshot& hudSnap);

    std::string selectedJournalQuestId_;
    int         journalFilterMode_ = 0; // 0=All, 1=Active, 2=Available, 3=Archive
    bool        prevDlgKeyDown_[7]{};   // Rising-edge guard for keys '1'..'6' + ESC
    float       saveToastTimer_    = 0.0f;
    mutable std::atomic<float> trackerBottomY_{0.0f};
};

QuestUI& GetQuestUI();

} // namespace bfp

#endif // BEEPFP_HEADLESS_TEST
