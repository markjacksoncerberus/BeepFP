#pragma once
#include "core/math.h"
#include "engine/kenshi_api.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace bfp {

// ============================================================================
// BEEPFP CHRONICLES — Fallout New Vegas x Mass Effect Dynamic Quest Engine
//
// Features:
//  - 5 massive interlocking multi-act cross-zone quest chains + infinite radiant contracts
//  - Live Kenshi NPC persona binding with overhead 3D markers (! / ? / DUEL / TARGET / CAPTIVE)
//  - Branching dialogues with real CharStats skill checks, Cats bribes, item turn-ins,
//    Paragon/Renegade alignment gates, time-of-day windows, and cross-quest world-state memory
//  - Real Kenshi engine mutations: Cats, permanent Skill Upgrades, Item Turn-Ins,
//    Companion Recruitment (PlayerInterface::recruit), Weapon Forging / Relic Mods,
//    and Town/Outpost Building Ownership Deeds (RootObjectBase::setFaction)!
//  - Persistent save/load (`BeepFP_quests.sav`) & 100% headless-testable (BEEPFP_HEADLESS_TEST)
// ============================================================================

enum class QuestFactionId : int {
    BorderFreeholders = 0, // The Hub / Shatterglass Crossing / Independent Drifters
    ShekWarriors      = 1, // Squin / Admag / Crimson Arena Citadel
    AntiSlavers       = 2, // Spring / Underground Railroad / Liberators
    TradersGuild      = 3, // Heng / Sho-Battai / Saltbone Penal Colony
    TechHunters       = 4, // World's End / Black Desert City / Kiln of the Ancients
    SwampSyndicate    = 5, // Shark / Smugglers / Shadow Brokers
    IronVanguard      = 6, // NEW: Ironwatch Bastion — Ex-Paladin & Skeleton Free-Company
    AshbornOrder      = 7, // NEW: Cinder Spire Monastery — Martial Arts Monks & Relic Guardians
    RedSandsCorsairs  = 8, // NEW: Rusthull Haven — Sky-Ship Salvagers & Desert Outlaw Gunners
    HiveExiles        = 9, // NEW: New Hivehaven — The Unbound Hive (Cyborg-Hiver Collective!)
    GildedConclave    = 10,// NEW: Glass Market — Shadow Aristocrats & Nocturnal Spymasters
    VerdantCovenant   = 11,// NEW: Emerald Oasis — Bio-Alchemists & Leviathan Hunters
    COUNT             = 12
};

struct FrontierTownDef {
    std::string    id;
    std::string    name;
    std::string    region;
    std::string    description;
    Vec3           worldPos{};
    QuestFactionId controllerFaction = QuestFactionId::BorderFreeholders;
    bool           isNewTown         = false;
    bool           playerOwned       = false;
    bool           discovered        = false;
    int            prosperity        = 2; // 1=Ruined, 2=Outpost, 3=Thriving, 4=Citadel
};

enum class QuestStatus : int {
    Locked = 0,
    Available,
    Active,
    Completed,
    Failed
};

enum class ObjectiveType : int {
    TalkToNpc = 0,      // Speak with a named Quest Persona
    TurnInItems,        // Collect & turn in X of Y real Kenshi inventory item
    WinDuel,            // Beat bound Duelist in 1v1 FP/3P combat (yield OR lethal!)
    AssassinateTarget,  // Eliminate or stealth-KO/capture marked target (or warn/double-cross!)
    FreeSlave,          // Liberate captive NPC from slavers/shackles/cage (stealth, combat, or ransom!)
    TravelToZone,       // Reach a Kenshi city/region or waypoint
    WaitForTimeWindow,  // Meet / act during a specific time-of-day window (e.g. Night 22:00-05:00)
    AcquireQuestRelic,  // Obtain a cross-zone Quest Satchel relic / cipher shard
    ChooseReward        // Pick from multi-reward endings (Cats / Skill / Relic / Companion / Building Deed!)
};

enum class NpcMarkerKind : int {
    None = 0,
    QuestAvailable,     // Gold [!]
    QuestTurnIn,        // Bright Gold [?]
    DuelChampion,       // Crimson-Amber [DUEL]
    AssassinationTarget,// Blood-Red [TARGET]
    EnslavedCaptive,    // Cyan [CAPTIVE]
    RelicBroker,        // Violet [RELIC]
    CompanionCandidate  // Emerald [ALLY]
};

enum class RewardKind : int {
    Cats = 0,               // Direct Kenshi Cats deposit
    SkillUpgrade,           // Permanent CharStats skill boost (+delta)
    WeaponForgeUpgrade,     // Permanent cut/blunt master-forge on equipped weapon + optional relic mod
    RecruitCompanion,       // Recruit bound NPC directly into playable squad!
    BuildingOwnershipDeed,  // Transfer nearest town/outpost building ownership to Player Faction!
    QuestRelicItem,         // Grant rare Quest Satchel relic / key item
    FactionReputation       // Major faction standing boost
};

struct RewardChoice {
    std::string  id;
    std::string  title;
    std::string  description;
    RewardKind   kind          = RewardKind::Cats;
    int          amount        = 0;                       // Cats or Rep delta
    SkillStatId  skillStat     = SKILL_MARTIAL_ARTS;      // Primary skill stat
    float        skillDelta    = 0.0f;                    // Primary skill boost
    SkillStatId  skillStat2    = SKILL_STAT_COUNT;        // Optional secondary skill
    float        skillDelta2   = 0.0f;
    float        cutBonus      = 0.0f;                    // Weapon forge cut bonus
    float        bluntBonus    = 0.0f;                    // Weapon forge blunt bonus
    std::string  relicItemId;                             // Quest satchel item id
    std::string  relicItemName;
    std::string  companionPersonaId;                      // Persona to recruit
    std::string  townId;                                  // Optional FrontierTownDef id claimed on BuildingOwnershipDeed!
    QuestFactionId faction     = QuestFactionId::BorderFreeholders;
    int          factionRep    = 0;
    int          paragonDelta  = 0;                       // +Paragon / -Renegade
    std::string  setsFlag;                                // Optional world-state flag set on claim
};

struct DialogueCondition {
    SkillStatId  reqSkill      = SKILL_STAT_COUNT; // SKILL_STAT_COUNT = none
    int          reqSkillLevel = 0;
    int          reqCats       = 0;
    std::string  reqRealItemName;                  // Real Kenshi inventory item substring
    int          reqRealItemCount = 0;
    std::string  reqQuestItemId;                   // Quest satchel relic id
    std::string  reqFlag;                          // World-state flag must be >= reqFlagMin
    int          reqFlagMin    = 1;
    std::string  forbidFlag;                       // World-state flag must be == 0
    int          reqParagonMin = -9999;            // Minimum alignment (-100..+100)
    int          reqRenegadeMax = 9999;            // Max alignment (e.g. <= -15 for Ruthless!)
    QuestFactionId reqFaction  = QuestFactionId::COUNT;
    int          reqFactionRep = -999;
    int          timeStartHour = -1;               // -1 = any time; 0..23 inclusive window
    int          timeEndHour   = -1;
};

struct DialogueEffect {
    std::string  advanceQuestId;
    int          setQuestStage     = -1;           // >=0 moves quest to stage
    bool         startQuest        = false;
    bool         completeQuest     = false;
    bool         failQuest         = false;
    std::string  outcomeSummary;
    std::string  setFlag;
    int          setFlagValue      = 1;
    std::string  giveQuestItemId;
    std::string  giveQuestItemName;
    std::string  giveQuestItemDesc;
    std::string  consumeQuestItemId;
    std::string  consumeRealItemName;
    int          consumeRealItemCount = 0;
    int          catsDelta         = 0;
    SkillStatId  grantSkill        = SKILL_STAT_COUNT;
    float        grantSkillDelta   = 0.0f;
    QuestFactionId repFaction      = QuestFactionId::COUNT;
    int          repDelta          = 0;
    int          alignmentDelta    = 0;            // + = Paragon/Liberator, - = Renegade/Ruthless
    std::string  startDuelPersonaId;               // Immediately start 1v1 FP honor duel!
    std::string  freeSlavePersonaId;               // Immediately liberate bound captive NPC!
    std::string  recruitPersonaId;                 // Immediately recruit bound NPC to squad!
    bool         transferBuildingDeed = false;     // Transfer nearest building ownership!
    std::string  claimTownId;                      // Optional FrontierTownDef id to flip ownership/sovereignty!
    QuestFactionId claimTownFaction = QuestFactionId::COUNT; // COUNT = player owned
    std::string  scheduleEventId;                  // Schedule delayed world event!
    float        scheduleDelayHours = 0.0f;
    bool         openRewardPicker  = false;        // Present quest's RewardChoice picker!
    bool         openVanillaDialogue = false;      // Hand off cleanly to vanilla Kenshi talk/trade
};

struct DialogueOption {
    std::string       text;
    std::string       tagLabel;        // e.g. "[MARTIAL ARTS 35]", "[PARAGON]", "[NIGHT ONLY]", "[3x IRON PLATES]"
    std::string       nextNodeId;      // "" = close dialogue
    DialogueCondition cond;
    DialogueEffect    effect;
    bool              hideIfFailed = false; // If false, shown grayed/red like Fallout New Vegas skill checks!
    bool              isParagon    = false;
    bool              isRenegade   = false;
    bool              isSpecial    = false;
};

struct DialogueNode {
    std::string                 id;
    std::string                 speakerName;
    std::string                 speakerTitle;
    QuestFactionId              speakerFaction = QuestFactionId::BorderFreeholders;
    std::string                 bodyText;
    std::vector<DialogueOption> options;
};

struct QuestStageDef {
    int           stageIndex    = 0;
    std::string   title;
    std::string   objectiveText;
    ObjectiveType type          = ObjectiveType::TalkToNpc;
    std::string   targetPersonaId;       // NPC persona involved in this stage
    std::string   targetZoneName;        // Real Kenshi town/region name (e.g. "The Hub", "Squin", "Shark")
    Vec3          waypointWorld{};       // Real Kenshi map coords for compass/3D marker
    bool          hasWaypoint   = false;
    std::string   reqItemName;           // Real Kenshi inventory item name for TurnInItems
    int           reqItemCount  = 0;
    std::string   reqRelicId;            // Quest Satchel relic id for AcquireQuestRelic
    int           windowStartHour = -1;  // Time-of-day gate (e.g. 22..5 for Night)
    int           windowEndHour   = -1;
    float         deadlineHours   = 0.0f;// >0 = ticking in-game hour deadline!
    int           timeoutStage    = -1;  // Alternate stage on timeout (or -1 = fail quest)
    int           nextStage       = -1;  // Explicit next stage index (or -1 = next element in stages)
    std::string   timeoutSummary;
};

struct QuestPersonaDef {
    std::string    id;
    std::string    displayName;
    std::string    roleTitle;
    QuestFactionId faction        = QuestFactionId::BorderFreeholders;
    std::string    homeTown;             // e.g. "The Hub", "Squin", "Shark", "Black Desert City"
    Vec3           anchorWorld{};        // Kenshi world coords (or DevRoom offset in sandbox mode)
    Vec3           devRoomLocalOffset{}; // Offset from DevRoom origin for instant local testing!
    std::string    rootDialogueNodeId;
    NpcMarkerKind  defaultMarker  = NpcMarkerKind::QuestAvailable;
    bool           isDuelist      = false;
    bool           isTarget       = false;
    bool           isCaptive      = false;
    bool           canRecruit     = false;
    int            duelSkillTier  = 15;
};

struct QuestDef {
    std::string                id;
    std::string                sagaName;       // e.g. "Iron Vanguard Saga", "Order of the Ashborn"
    std::string                regionName;     // e.g. "Ironwatch Bastion", "New Hivehaven"
    std::string                chainName;
    std::string                title;
    std::string                summary;
    QuestFactionId             primaryFaction = QuestFactionId::BorderFreeholders;
    int                        recommendedLevel = 1;
    bool                       isRadiant      = false;
    std::string                giverPersonaId;
    std::vector<QuestStageDef> stages;
    std::vector<RewardChoice>  rewardChoices;
    std::unordered_map<std::string, DialogueNode> dialogueNodes;
};

struct QuestSatchelItem {
    std::string id;
    std::string name;
    std::string description;
    std::string originQuest;
    int         quantity = 1;
};

struct ScheduledWorldEvent {
    std::string id;
    std::string title;
    std::string description;
    double      triggerAtGameHour = 0.0;
    bool        fired = false;
    QuestFactionId faction = QuestFactionId::BorderFreeholders;
    int         repDelta = 0;
    int         catsDelta = 0;
    std::string setFlag;
    std::string unlockQuestId;
};

struct ActiveDuelState {
    bool        active           = false;
    std::string personaId;
    std::string questId;
    void*       opponentPtr      = nullptr;
    std::string opponentName;
    float       opponentStartHp  = 100.0f;
    float       opponentHpFrac   = 1.0f;
    float       playerHpFrac     = 1.0f;
    int         wagerCats        = 0;
    bool        victoryTriggered = false;
    bool        lethalFinish     = false;
};

struct ActiveQuestState {
    std::string              questId;
    QuestStatus              status          = QuestStatus::Available;
    int                      currentStage    = 0;
    double                   startedGameHour = 0.0;
    double                   stageDeadlineHour = -1.0; // <0 = no deadline
    int                      progressCount   = 0;      // Live count (e.g. 2/3 Iron Plates, kills, distance)
    int                      progressMax     = 1;
    bool                     rewardClaimed   = false;
    std::string              chosenRewardTitle;
    std::string              outcomeNotes;
    std::vector<std::string> journalLog;
};

// Thread-safe render snapshots published to D3D11 Quest UI & FP HUD!
struct QuestMarkerRenderInfo {
    std::string   personaId;
    std::string   displayName;
    std::string   roleTitle;
    NpcMarkerKind markerKind = NpcMarkerKind::None;
    Vec3          worldPos{};
    float         distanceMeters = 0.0f;
    bool          isTrackedTarget = false;
};

struct QuestDialogueOptionView {
    int         optionIndex = 0;
    std::string text;
    std::string tagLabel;
    bool        passedCond  = true;
    bool        isParagon   = false;
    bool        isRenegade  = false;
    bool        isSpecial   = false;
};

struct QuestDialogueRenderState {
    bool        open           = false;
    bool        inRewardPicker = false;
    std::string questId;
    std::string personaId;
    std::string speakerName;
    std::string speakerTitle;
    std::string factionLabel;
    int         factionRep     = 0;
    std::string bodyText;
    std::string timeWindowHint;
    std::vector<QuestDialogueOptionView> options;
    std::vector<RewardChoice>            rewardChoices;
};

struct QuestHudSnapshot {
    bool        hasTrackedQuest = false;
    std::string trackedQuestId;
    std::string trackedTitle;
    std::string trackedChain;
    std::string trackedObjective;
    std::string trackedProgressText;
    std::string trackedTimerText;
    bool        timerUrgent     = false;
    bool        hasWaypoint     = false;
    Vec3        waypointWorld{};
    float       waypointDistMeters = 0.0f;
    float       waypointYawRad  = 0.0f;
    int         gameDay         = 1;
    int         gameHour        = 8;
    int         gameMinute      = 0;
    bool        isNightWindow   = false;
    int         alignmentScore  = 0; // -100 (Ruthless) .. +100 (Liberator)
    int         playerCats      = 0;
    ActiveDuelState duel{};
    std::vector<QuestMarkerRenderInfo> markers;
};

// ============================================================================
// QuestEngine Singleton
// ============================================================================
class QuestEngine {
public:
    void Init();
    void Update(float dt);
    void ResetOnWorldUnload();

    // Hook callbacks from ManualCombat / FPInteract / DllMain
    bool TryOpenQuestDialogueForNpc(void* npcPtr);
    bool GetNpcQuestPrompt(void* npcPtr, std::string& outPrompt, std::string& outSubHint) const;
    void OnCombatHit(void* victim, void* attacker, float totalDmg, bool victimDead, bool victimUnconscious);

    // Dialogue & Journal actions (thread-safe queues or direct calls for headless tests)
    void OpenDialogueWithPersona(const std::string& personaId, const std::string& overrideNodeId = "");
    void CloseDialogue();
    void SelectDialogueOption(int optionIdx);
    void ClaimRewardChoice(int rewardIdx);
    bool IsDialogueOpen() const;

    // Journal & Radiant Contract Controls
    bool IsJournalOpen() const { return journalOpen_.load(); }
    void SetJournalOpen(bool open);
    void ToggleJournal() { SetJournalOpen(!journalOpen_.load()); }
    void SetTrackedQuest(const std::string& questId);
    void AcceptRadiantContract(const std::string& questId);
    void RefreshRadiantBoard();
    void SetSandboxLocalMode(bool on) { sandboxLocalMode_.store(on); }
    bool IsSandboxLocalMode() const { return sandboxLocalMode_.load(); }

    // World-State, Faction, Alignment, Satchel & Clock Accessors
    double GetGameClockHours() const { return gameClockHours_; }
    void   AdvanceGameClockHours(double deltaHours); // Also used for timed-event testing!
    int    GetCurrentHourOfDay() const {
        if (!std::isfinite(gameClockHours_)) return 0;
        double safeH = std::max(0.0, gameClockHours_);
        int h = static_cast<int>(std::fmod(safeH, 24.0));
        return std::clamp(h, 0, 23);
    }
    int    GetCurrentDay() const {
        if (!std::isfinite(gameClockHours_)) return 1;
        double safeH = std::max(0.0, gameClockHours_);
        double days = std::floor(safeH / 24.0);
        if (days > 1000000000.0) days = 1000000000.0;
        return 1 + static_cast<int>(days);
    }
    bool   IsTimeInWindow(int startHour, int endHour) const;

    int  GetWorldFlag(const std::string& key) const;
    void SetWorldFlag(const std::string& key, int val);
    int  GetFactionRep(QuestFactionId fac) const;
    void ModifyFactionRep(QuestFactionId fac, int delta);
    static const char* GetFactionName(QuestFactionId fac);
    static const char* GetFactionStandingLabel(int rep);
    int  GetAlignmentScore() const { return alignmentScore_; }
    static const char* GetAlignmentTitle(int score);
    void ModifyAlignment(int delta);

    bool HasQuestItem(const std::string& itemId) const;
    void GiveQuestItem(const std::string& itemId, const std::string& name, const std::string& desc, const std::string& originQuest);
    bool ConsumeQuestItem(const std::string& itemId);
    const std::vector<QuestSatchelItem>& GetSatchel() const { return satchel_; }

    static const QuestStageDef* FindStageDef(const QuestDef& q, int stageIndex);
    const QuestDef*         FindQuestDef(const std::string& questId) const;
    const QuestPersonaDef*  FindPersonaDef(const std::string& personaId) const;
    std::recursive_mutex&   GetStateMutex() const { return stateMutex_; }
    ActiveQuestState*       GetQuestState(const std::string& questId);
    const ActiveQuestState* GetQuestState(const std::string& questId) const;
    const std::vector<QuestDef>& GetAllQuests() const { return quests_; }
    const std::vector<QuestPersonaDef>& GetAllPersonas() const { return personas_; }
    const std::vector<FrontierTownDef>& GetAllTowns() const { return towns_; }
    FrontierTownDef* FindTown(const std::string& townId);
    bool SetTownController(const std::string& townId, QuestFactionId newFac, bool playerOwned = false);
    void SetCustomWaypoint(const std::string& label, const Vec3& worldPos);
    void ClearCustomWaypoint();
    const std::unordered_map<std::string, int>& GetAllWorldFlags() const { return worldFlags_; }
    const std::vector<ScheduledWorldEvent>& GetScheduledEvents() const { return scheduledEvents_; }

    bool EvaluateCondition(const DialogueCondition& cond, void* playerChar = nullptr) const;
    bool StartQuest(const std::string& questId);
    bool AdvanceQuestStage(const std::string& questId, int newStage, const std::string& note = "");
    bool CompleteQuest(const std::string& questId, const std::string& outcome = "");
    bool FailQuest(const std::string& questId, const std::string& reason = "");
    void ScheduleWorldEvent(const ScheduledWorldEvent& ev);

    // Persistence (BeepFP_quests.sav)
    bool SaveStateToFile(const char* path = "BeepFP_quests.sav") const;
    bool LoadStateFromFile(const char* path = "BeepFP_quests.sav");
    void ResetAllProgress();

    // Thread-safe UI Snapshots
    QuestHudSnapshot         CaptureHudSnapshot() const;
    QuestDialogueRenderState CaptureDialogueState() const;

    // UI -> Main-thread action queues (safe from D3D11 Present thread!)
    void QueueDialogueOption(int idx);
    void QueueRewardChoice(int idx);
    void QueueCloseDialogue();
    void QueueOpenPersona(const std::string& personaId);
    void QueueTrackQuest(const std::string& questId);
    void QueueAcceptRadiant(const std::string& questId);
    void QueueRefreshRadiant();
    void QueueSaveProgress();
    void QueueAdvanceHours(float hours);
    void QueueSetTownWaypoint(const std::string& townId);

    // Headless test helpers (BEEPFP_HEADLESS_TEST overrides for skills/cats/items)
    struct HeadlessPlayerMock {
        bool enabled = false;
        int  cats = 5000;
        float skills[SKILL_STAT_COUNT]{};
        std::unordered_map<std::string, int> realItems;
        std::string currentTown = "The Hub";
        Vec3 pos{};
        int recruitedCount = 0;
        int buildingsOwned = 0;
        int weaponForges   = 0;
    };
    HeadlessPlayerMock& GetHeadlessMock() { return mock_; }

private:
    void PopulateAllWorldContent();
    void InitFrontierTowns();
    void TickTownDiscovery(void* playerChar);
    void DrainPendingUiActions();
    void RefreshPersonaBindings(void* playerChar);
    void TickActiveObjectives(void* playerChar, float dt);
    void TickScheduledEvents();
    void ExecuteEffect(const DialogueEffect& eff, void* playerChar);
    void ExecuteReward(const RewardChoice& rc, void* playerChar);
    void PublishSnapshots(void* playerChar);
    void BuildDialogueStateLocked(void* playerChar);
    int  QueryPlayerCats(void* playerChar) const;
    bool MutatePlayerCats(int delta) const;
    float QueryPlayerSkill(void* playerChar, SkillStatId stat) const;
    bool  MutatePlayerSkill(void* playerChar, SkillStatId stat, float delta) const;
    int  QuerySquadItemCount(const char* itemName) const;
    bool ConsumeSquadItems(const char* itemName, int count) const;

    bool initialized_ = false;
    std::atomic<bool> journalOpen_{false};
    std::atomic<bool> sandboxLocalMode_{false};
    bool saveLoaded_ = false;
    mutable std::recursive_mutex stateMutex_;
    double gameClockHours_ = 8.5; // Starts Day 1, 08:30
    int alignmentScore_ = 0;      // -100 Ruthless .. +100 Liberator
    int factionRep_[static_cast<int>(QuestFactionId::COUNT)]{};
    uint32_t radiantSeed_ = 0xB33F2026u;
    int radiantCounter_ = 0;

    struct RadiantContractMeta {
        int      serial = 0;
        uint32_t seedBefore = 0;
        int      avgLevel = 12;
    };
    std::unordered_map<std::string, RadiantContractMeta> radiantMeta_;

    std::vector<QuestPersonaDef> personas_;
    std::vector<QuestDef>        quests_;
    std::vector<FrontierTownDef> towns_;
    std::unordered_map<std::string, ActiveQuestState> states_;
    std::unordered_map<std::string, int>              worldFlags_;
    std::vector<QuestSatchelItem>                     satchel_;
    std::vector<ScheduledWorldEvent>                  scheduledEvents_;

    // Live Kenshi runtime bindings (personaId -> live Character* ptr, safely invalidated on unload/death)
    std::unordered_map<std::string, void*> personaToNpc_;
    std::unordered_map<void*, std::string> npcToPersona_;
    std::unordered_set<void*>              observedEnslavedNpcs_;
    float bindScanTimer_ = 0.0f;

    std::string trackedQuestId_;
    bool        customWaypointActive_ = false;
    std::string customWaypointLabel_;
    Vec3        customWaypointPos_{};
    ActiveDuelState duel_{};

    // Active branching dialogue session
    bool        dlgOpen_ = false;
    bool        dlgRewardMode_ = false;
    std::string dlgPersonaId_;
    std::string dlgQuestId_;
    std::string dlgNodeId_;
    void*       dlgSpeakerNpc_ = nullptr;
    bool        dlgSpeakerSavedHold_ = false;

    // Pending actions from D3D11 overlay thread
    mutable std::mutex queueMutex_;
    int         pendingOptionIdx_  = -2;
    int         pendingRewardIdx_  = -2;
    bool        pendingCloseDlg_   = false;
    std::string pendingOpenPersona_;
    std::string pendingTrackQuest_;
    std::string pendingAcceptRadiant_;
    bool        pendingRefreshRadiant_ = false;
    bool        pendingSave_           = false;
    float       pendingAdvanceHours_   = 0.0f;
    std::string pendingTownWaypoint_;

    // Published render snapshots
    mutable std::mutex snapMutex_;
    QuestHudSnapshot         hudSnap_{};
    QuestDialogueRenderState dlgSnap_{};

    HeadlessPlayerMock mock_{};
};

QuestEngine& GetQuestEngine();

// Content registration entry points (Core + 10 Regional & Faction Saga Packs = 105+ Real Chains!)
void PopulateChroniclesContent(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests);

void PopulateSaga1_IronVanguard(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga2_AshbornOrder(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga3_RedSandsCorsairs(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga4_UnboundHive(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga5_GildedConclave(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga6_VerdantCovenant(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga7_Borderlands(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga8_SaltboneSlaverWars(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga9_KilnOfAncients(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);
void PopulateSaga10_CrimsonLegends(std::vector<QuestPersonaDef>& outPersonas, std::vector<QuestDef>& outQuests);

// Infinite procedural radiant contract generator implemented in src/rpg/quest_content.cpp
QuestDef GenerateRadiantContract(uint32_t& rngState, int serialNum, int playerAvgLevel);

} // namespace bfp
