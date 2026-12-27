#pragma once
#include "core/math.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace bfp {

// TaskType values verified from Kenshi 1.0.68 docs/ref_headers/Enums.h
enum InteractTaskType : int {
    INTERACT_TASK_NONE                 = 0,
    INTERACT_TASK_BUILD                = 2,
    INTERACT_TASK_PICKUP               = 3,
    INTERACT_TASK_PLAYER_TALK_TO       = 12,
    INTERACT_TASK_FIRST_AID_ORDER      = 25,
    INTERACT_TASK_LOOT_TARGET          = 26,
    INTERACT_TASK_FOLLOW_PLAYER_ORDER  = 44,
    INTERACT_TASK_PUT_DOWN_OBJECT      = 69,
    INTERACT_TASK_OPEN_DOOR            = 72,
    INTERACT_TASK_CLOSE_DOOR           = 73,
    INTERACT_TASK_PICK_LOCK            = 76,
    INTERACT_TASK_OPERATE_MACHINERY    = 87,
    INTERACT_TASK_USE_TRAINING_DUMMY   = 97,
    INTERACT_TASK_PUT_SOMEONE_IN_BED   = 99,
    INTERACT_TASK_PUT_IN_CAGE          = 108,
    INTERACT_TASK_RELEASE_PRISONER     = 110,
    INTERACT_TASK_GET_OUT_OF_BED       = 116,
    INTERACT_TASK_OPEN_GATE            = 122,
    INTERACT_TASK_OPERATE_STORAGE      = 124,
    INTERACT_TASK_USE_TURRET           = 145,
    INTERACT_TASK_PICK_SHACKLES        = 201,
    INTERACT_TASK_ESCAPE_CAGE          = 208,
    INTERACT_TASK_LIFT_PERSON          = 227,
    INTERACT_TASK_STEALTH_KO           = 230,
    INTERACT_TASK_ESCAPE_KIDNAP        = 251,
    INTERACT_TASK_USE_BED_ORDER        = 258,
    INTERACT_TASK_SIT_AROUND           = 276,
    INTERACT_TASK_LOOT_CONTAINER       = 286
};

enum class InteractTargetKind : int {
    None = 0,
    Npc,
    Squadmate,
    GroundItem,
    Building,
    SelfRestraint
};

struct InteractTarget {
    bool               valid               = false;
    InteractTargetKind kind                = InteractTargetKind::None;
    void*              charPtr             = nullptr; // RootObject* (Character*, Item*, or Building*)
    std::string        name;
    float              distance            = 0.0f;    // Kenshi units (10 units = 1m)
    bool               isUnconsciousOrDead = false;
    bool               isFriendly          = false;
    bool               isEnemy             = false;
    bool               isStealing          = false;
    bool               hasDialogue         = false;
    bool               canAssignJob        = false;
    int                taskType            = INTERACT_TASK_NONE;
    int                jobTaskType         = INTERACT_TASK_NONE;
    std::string        promptLabel;                   // Primary "[E] ..." prompt
    std::string        secondaryHint;                 // Optional "[Shift+E] Job | [G] Carry | [Hold E] Menu"
};

struct DialogueChoice {
    int         index   = 0;                 // 0-based index into Kenshi's reply list
    std::string text;                        // Clean UTF-8 text (MyGUI #RRGGBB color tags stripped)
    void*       widget  = nullptr;           // MyGUI::Widget* for fallback click dispatch
    int         absLeft = 0;
    int         absTop  = 0;
    int         width   = 0;
    int         height  = 0;
};

struct DialogueSnapshot {
    bool                        active           = false;
    std::string                 npcName;
    std::string                 playerName;
    std::string                 moneyText;
    std::string                 npcText;
    std::vector<DialogueChoice> choices;
    bool                        hideVanillaPanel = true;
};

class FPInteract {
public:
    // Called once per game frame from HookedMainLoop (main thread).
    void Update(float dt);

    // Thread-safe snapshot of the closest interactable NPC under the FP crosshair.
    InteractTarget GetTarget() const;

    // Thread-safe snapshot of the live dialogue state (speaker, text, choices).
    DialogueSnapshot GetDialogueSnapshot() const;

    // Fast lock-free check: true while Kenshi's ConversationPanel is active/visible
    // so FP camera look, WASD, and manual combat cleanly yield while chatting.
    bool IsInDialogue() const { return inDialogue_.load(std::memory_order_acquire); }

    // Called from D3D11 Present overlay (render thread):
    // Renders the custom First-Person Dialogue Overlay when a conversation is active.
    void DrawDialogueOverlay();

    // Optional helper for HUD rendering: draws the "[E] Talk to ..." / "[E] Loot ..."
    // crosshair prompt when in First-Person mode and not in dialogue.
    void DrawInteractPrompt();

    // Queue selecting a dialogue reply (0-based index, or -1 to continue/close on 0-choice screens).
    // Safe to call from render thread (ImGui click) or main thread (keyboard 1..9).
    void QueueSelectReply(int choiceIndex);

    // Toggle whether Kenshi's vanilla ConversationPanel is hidden (alpha=0) while our FP overlay is shown.
    void SetHideVanillaDialogue(bool hide) { hideVanillaDialogue_.store(hide, std::memory_order_release); }
    bool GetHideVanillaDialogue() const { return hideVanillaDialogue_.load(std::memory_order_acquire); }

    // Configure interaction range (Kenshi units, default 35.0f = ~3.5m).
    void  SetMaxInteractDistance(float units) { maxInteractDist_ = units; }
    float GetMaxInteractDistance() const { return maxInteractDist_; }

    // Clear cached MyGUI/dialogue pointers safely before save reload / scene teardown (zero UAF!)
    void ResetOnWorldUnload();

    // Restore Kenshi's vanilla ConversationPanel alpha to 1.0 (e.g. before unload/shutdown).
    void RestoreVanillaAlpha();

private:
    bool InitBindings();
    void UpdateTargetScan(void* playerChar);
    void DispatchInteract(void* playerChar, const InteractTarget& target);
    void UpdateDialogueState(float dt, bool fpEnabled);
    void ExecuteQueuedReply(void* activeConv, const DialogueSnapshot& snap, int choiceIndex);

    bool initialized_ = false;
    bool bindingsAttempted_ = false;

    float maxInteractDist_ = 40.0f; // ~4.0 meters in Kenshi units
    float interactCooldown_ = 0.0f;
    float replyCooldown_ = 0.0f;
    float eHoldTimer_ = 0.0f;
    bool  eHoldTriggered_ = false;
    bool  prevEKeyDown_ = false;

    std::atomic<bool> inDialogue_{false};
    std::atomic<bool> hideVanillaDialogue_{true};
    bool              prevInDialogue_ = false;
    bool              cursorReleasedForDialogue_ = false;

    // Vanilla ConversationPanel widget alpha tracking so we always restore cleanly
    void* fadedVanillaRoot_ = nullptr;
    bool  vanillaAlphaHidden_ = false;

    // Thread-safe snapshots shared between main thread (Update) and render thread (ImGui)
    mutable std::mutex targetMutex_;
    InteractTarget     target_;

    mutable std::mutex dialogueMutex_;
    DialogueSnapshot   dialogue_;

    // Pending reply selection queued from ImGui click or hotkey (-2 = none, -1 = continue, >=0 = reply index)
    std::atomic<int> pendingReplyIdx_{-2};

    // Mouse button edge tracking for render-thread ImGui click fallback
    bool prevRenderLmb_ = false;
};

FPInteract& GetFPInteract();

} // namespace bfp
