#pragma once
#include "engine/offsets.h"
#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace bfp {

// ============================================================================
// Notification categories (color-coded accent bar & vector badge)
//   Gold  : Discovery / Trade
//   Red   : Combat / Crime
//   Cyan  : Parry / System
//   Green : XP / Heal
// ============================================================================
enum class NotificationCategory : uint8_t {
    Discovery = 0,
    Trade     = 1,
    Combat    = 2,
    Crime     = 3,
    Parry     = 4,
    System    = 5,
    XP        = 6,
    Heal      = 7
};

struct ToastItem {
    NotificationCategory category = NotificationCategory::System;
    std::string text;
    uint32_t    accentRGBA = 0;   // ImGui IM_COL32 (0xAABBGGRR); 0 = category default
    float       ageSec = 0.0f;
    float       durationSec = 4.2f;
    bool        queued = false;
};

struct SubtitleItem {
    std::string speaker;
    std::string text;
    float       distanceMeters = -1.0f; // < 0 if unknown/self
    float       ageSec = 0.0f;
    float       durationSec = 4.5f;
    float       lastLiveRefreshSec = 0.0f;
};

// ============================================================================
// FPNotifications — First-Person RPG Notification Toasts & NPC Subtitles
//
// Verified Kenshi 1.0.68 ("Newland" Steam x64) RVAs:
//   - MessageRoller::showMessage(const std::string& msg, bool queued)
//       RVA = 0x724530 (505-byte MinHook-safe prologue; called by BOTH
//       GameWorld::showPlayerAMessage [0x724A00] and
//       GameWorld::showPlayerAMessage_withLog [0x724A20]!)
//   - GameWorld::showPlayerAMessage(const std::string& msg, bool queued)
//       RVA = 0x724A00 (12-byte tail jump -> 0x724530, 95 callers)
//   - GameWorld::showPlayerAMessage_withLog(const std::string& msg, bool queued)
//       RVA = 0x724A20 (calls 0x724530 + appends to dialogue log, 33 callers)
//   - GameWorld::showPlayerAMessageD(const std::string& msg, bool queued)
//       RVA = 0x7212C0 (compiled to 3-byte Release NO-OP `ret 0` [C2 00 00];
//       NOT hookable with MinHook!)
// ============================================================================
class FPNotifications {
public:
    // Verified 1.0.68 RVAs
    static constexpr uintptr_t kRvaMessageRollerShowMessage   = 0x724530;
    static constexpr uintptr_t kRvaShowPlayerAMessage         = 0x724A00;
    static constexpr uintptr_t kRvaShowPlayerAMessageWithLog  = 0x724A20;
    static constexpr uintptr_t kRvaShowPlayerAMessageD        = 0x7212C0; // Release NO-OP (`ret 0`)

    // Recommended MinHook target RVA for dllmain.cpp:
    // Signature: void (*Fn)(void* messageRoller, const MsvcString* msg, bool queued)
    // Intercepts ALL showPlayerAMessage + showPlayerAMessage_withLog calls in one hook.
    static constexpr uintptr_t GetShowMessageRVA() { return kRvaMessageRollerShowMessage; }
    static constexpr uintptr_t GetShowMessageDirectRVA() { return kRvaShowPlayerAMessage; }
    static constexpr uintptr_t GetShowMessageWithLogRVA() { return kRvaShowPlayerAMessageWithLog; }

    // Lazy MyGUI export binding (safe to call repeatedly; auto-called by Update)
    bool Init();
    bool IsMyGuiReady() const { return myguiReady_; }

    // Hook entry points (called from MinHook detour on GameWorld/MessageRoller)
    void OnShowPlayerMessage(const char* text, bool queued);
    void OnShowPlayerMessage(const MsvcString* msg, bool queued);

    // Subsystem API for emitting styled toasts & cinematic subtitles
    // rgba uses ImGui IM_COL32 (0xAABBGGRR); pass 0 to use the category palette color.
    void PushToast(NotificationCategory category, const char* text, uint32_t rgba = 0);
    void PushToast(NotificationCategory category, const std::string& text, uint32_t rgba = 0);

    void PushSubtitle(const char* text, const char* speaker = nullptr,
                      float distanceMeters = -1.0f, float durationSec = 4.5f);

    // Clear all active toasts/subtitles (e.g. on save load or reset)
    void Clear();
    void ResetOnWorldUnload() { Clear(); }

    // Main-thread tick: ages/fades active items and polls MyGUI SpeechPanel / MessagePanel
    void Update(float dt);

    // D3D11 ImGui overlay renderer (thread-safe snapshot read)
    void DrawOverlay(float screenW, float screenH);

    // Runtime diagnostics
    size_t GetActiveToastCount() const;
    size_t GetActiveSubtitleCount() const;

private:
    struct PolledSpeech {
        std::string text;
        std::string speaker;
        float       distanceMeters = -1.0f;
    };

    void PollMyGuiPanels();
    bool TryReadWidgetText(void* widget, std::string& outRaw) const;
    bool ResolveSpeakerFromScreenPos(float screenX, float screenY,
                                     std::string& outSpeaker, float& outDistMeters) const;

    bool IsDuplicateLocked(std::unordered_map<std::string, double>& table,
                           const std::string& key, double nowSec, bool recordIfNew);
    void PruneDedupTablesLocked(double nowSec);

    void PushToastInternal(NotificationCategory category, const std::string& cleanText,
                           uint32_t rgba, bool queued, float durationSec);
    void PushOrRefreshSubtitleInternal(const std::string& cleanText, const std::string& speaker,
                                       float distanceMeters, float durationSec, bool fromLivePoll);

    static std::string SanitizeMyGuiText(const char* raw, uint32_t* outColorHintRGBA = nullptr);
    static NotificationCategory ClassifyMessage(const std::string& text, uint32_t colorHintRGBA);
    static uint32_t DefaultCategoryColor(NotificationCategory cat);
    static const char* CategoryTag(NotificationCategory cat);

    bool   myguiReady_ = false;
    bool   initAttempted_ = false;
    double elapsedSec_ = 0.0;
    float  pollAccumSec_ = 0.0f;
    std::atomic<float> lastScreenW_{1920.0f};
    std::atomic<float> lastScreenH_{1080.0f};

    mutable std::mutex mutex_;
    std::deque<ToastItem>    toasts_;
    std::deque<SubtitleItem> subtitles_;
    std::unordered_map<std::string, double> toastDedup_;
    std::unordered_map<std::string, double> subtitleDedup_;
};

FPNotifications& GetFPNotifications();

} // namespace bfp
