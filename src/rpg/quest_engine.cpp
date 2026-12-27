#include "rpg/quest_engine.h"
#include "rpg/quest_builder_helpers.h"

#ifndef BEEPFP_HEADLESS_TEST
#include "combat/manual_combat.h"
#include "core/log.h"
#include "rpg/dev_range.h"
#include "rpg/fp_interact.h"
#include "rpg/fp_notifications.h"
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace bfp {

namespace {

// Runtime-only tracking of captive initial positions for >120u carry-escape checks.
// Always cleared on ResetOnWorldUnload() and ResetAllProgress().
std::unordered_map<void*, Vec3> g_captiveStartPos;

std::string ToLowerAscii(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

bool ContainsCI(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    if (haystack.size() < needle.size()) return false;
    std::string h = ToLowerAscii(haystack);
    std::string n = ToLowerAscii(needle);
    return h.find(n) != std::string::npos;
}

std::string TrimAscii(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return s.substr(b, e - b);
}

std::string EscapeSaveValue(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '|':  out += "\\p";  break;
            case '=':  out += "\\e";  break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

std::string UnescapeSaveValue(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char next = s[++i];
            switch (next) {
                case '\\': out.push_back('\\'); break;
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case 'p':  out.push_back('|');  break;
                case 'e':  out.push_back('=');  break;
                default:   out.push_back(next); break;
            }
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

std::vector<std::string> SplitUnescaped(const std::string& s, char delim) {
    std::vector<std::string> parts;
    std::string cur;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            cur.push_back(s[i]);
            cur.push_back(s[i + 1]);
            ++i;
        } else if (s[i] == delim) {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(s[i]);
        }
    }
    parts.push_back(cur);
    return parts;
}

bool ParseIntSafe(const std::string& s, int& outVal) {
    if (s.empty()) return false;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    if (!end || *end != '\0') return false;
    outVal = static_cast<int>(v);
    return true;
}

bool ParseDoubleSafe(const std::string& s, double& outVal) {
    if (s.empty()) return false;
    char* end = nullptr;
    double v = std::strtod(s.c_str(), &end);
    if (!end || *end != '\0' || !std::isfinite(v)) return false;
    outVal = v;
    return true;
}

bool ParseUint32Safe(const std::string& s, uint32_t& outVal) {
    if (s.empty()) return false;
    char* end = nullptr;
    unsigned long v = std::strtoul(s.c_str(), &end, 10);
    if (!end || *end != '\0') return false;
    outVal = static_cast<uint32_t>(v);
    return true;
}

const char* SkillDisplayName(SkillStatId stat) {
    switch (stat) {
        case SKILL_STRENGTH:      return "Strength";
        case SKILL_DEXTERITY:     return "Dexterity";
        case SKILL_PERCEPTION:    return "Perception";
        case SKILL_TOUGHNESS:     return "Toughness";
        case SKILL_ATHLETICS:     return "Athletics";
        case SKILL_MEDIC:         return "Field Medic";
        case SKILL_STEALTH:       return "Stealth";
        case SKILL_THIEVING:      return "Thievery";
        case SKILL_LOCKPICKING:   return "Lockpicking";
        case SKILL_ASSASSINATION: return "Assassination";
        case SKILL_SCIENCE:       return "Science";
        case SKILL_WEAPON_SMITH:  return "Weapon Smithing";
        case SKILL_ARMOUR_SMITH:  return "Armour Smithing";
        case SKILL_ROBOTICS:      return "Robotics";
        case SKILL_DODGE:         return "Dodge";
        case SKILL_KATANAS:       return "Katanas";
        case SKILL_SABRES:        return "Sabres";
        case SKILL_HACKERS:       return "Hackers";
        case SKILL_BLUNT:         return "Blunt";
        case SKILL_HEAVY:         return "Heavy Weapons";
        case SKILL_MARTIAL_ARTS:  return "Martial Arts";
        case SKILL_CROSSBOWS:     return "Crossbows";
        case SKILL_POLEARMS:      return "Polearms";
        case SKILL_MELEE_ATTACK:  return "Melee Attack";
        case SKILL_MELEE_DEFENCE: return "Melee Defence";
        default:                  return "Skill";
    }
}

const QuestStageDef* FindNextStageDef(const QuestDef& q, int currentStageIndex) {
    const QuestStageDef* cur = QuestEngine::FindStageDef(q, currentStageIndex);
    if (cur && cur->nextStage >= 0) {
        return QuestEngine::FindStageDef(q, cur->nextStage);
    }
    for (size_t i = 0; i < q.stages.size(); ++i) {
        if (q.stages[i].stageIndex == currentStageIndex) {
            if (i + 1 < q.stages.size()) return &q.stages[i + 1];
            return nullptr;
        }
    }
    return QuestEngine::FindStageDef(q, currentStageIndex + 1);
}

std::vector<FrontierTownDef> BuildDefaultFrontierTowns() {
    std::vector<FrontierTownDef> out;
    out.reserve(24);
    auto addTown = [&](const char* id, const char* name, const char* region, const char* desc,
                       Vec3 pos, QuestFactionId fac, bool isNew, bool disc, int prosp) {
        FrontierTownDef t{};
        t.id = id;
        t.name = name;
        t.region = region;
        t.description = desc;
        t.worldPos = pos;
        t.controllerFaction = fac;
        t.isNewTown = isNew;
        t.playerOwned = false;
        t.discovered = disc;
        t.prosperity = prosp;
        out.push_back(std::move(t));
    };

    // 10 BRAND-NEW FRONTIER SETTLEMENTS & STRONGHOLDS (unified with qbuild::kPos*)
    addTown("ironwatch_bastion", "Ironwatch Bastion", "Border Canyon",
            "A fortified cliffside stronghold held by ex-Paladins and Skeleton free-companies.",
            qbuild::kPosIronwatchBastion, QuestFactionId::IronVanguard, true, false, 3);
    addTown("cinder_spire", "Cinder Spire Monastery", "Deadlands Ridge",
            "Volcanic ridge monastery where Ashborn Grandmasters forge bare-handed martial legends.",
            qbuild::kPosCinderSpire, QuestFactionId::AshbornOrder, true, false, 3);
    addTown("rusthull_haven", "Rusthull Haven", "Great Desert Coast",
            "A bustling outlaw port built inside the tilted ribs of a pre-collapse sky-tanker.",
            qbuild::kPosRusthullHaven, QuestFactionId::RedSandsCorsairs, true, false, 3);
    addTown("new_hivehaven", "New Hivehaven", "Vain Border",
            "The Unbound Hive's sanctuary for exiled Hivers and cybernetic rebels — Beep's spiritual homeland.",
            qbuild::kPosNewHivehaven, QuestFactionId::HiveExiles, true, false, 2);
    addTown("glass_market", "Glass Market", "Eye-Rim Bazaar",
            "A nocturnal obsidian-glass bazaar run by the Gilded Conclave's spymasters and brokers.",
            qbuild::kPosGlassMarket, QuestFactionId::GildedConclave, true, false, 4);
    addTown("emerald_oasis", "Emerald Oasis", "Southern Wetlands",
            "Hidden hydroponic dome and bio-alchemy sanctuary guarded by Leviathan hunters.",
            qbuild::kPosEmeraldOasis, QuestFactionId::VerdantCovenant, true, false, 3);
    addTown("shatterglass_crossing", "Shatterglass Crossing", "Border Zone",
            "Contested trade crossroads where drifter sheriffs and bandit kings clash nightly.",
            qbuild::kPosShatterglassCross, QuestFactionId::BorderFreeholders, true, true, 2);
    addTown("saltbone_prison", "Saltbone Penal Colony", "Skimsands",
            "Notorious Traders Guild desert prison and underground gladiator pits.",
            qbuild::kPosSaltbonePrison, QuestFactionId::TradersGuild, true, false, 2);
    addTown("kiln_of_ancients", "Kiln of the Ancients", "Ashland Fringe",
            "Forbidden Second Empire foundry humming with dormant AI Cores and Meitou furnaces.",
            qbuild::kPosKilnOfAncients, QuestFactionId::TechHunters, true, false, 2);
    addTown("crimson_citadel", "Crimson Arena Citadel", "Stenn Desert",
            "Colosseum-fortress where weapon-school grandmasters test challengers in steel duels.",
            qbuild::kPosCrimsonCitadel, QuestFactionId::ShekWarriors, true, false, 4);

    // 14 CLASSIC KENSHI CITIES (unified with qbuild::kPos*)
    addTown("the_hub", "The Hub", "Border Zone", "Ruined free-town of drifters, outlaws, and Shinobi.",
            qbuild::kPosHub, QuestFactionId::BorderFreeholders, false, true, 2);
    addTown("squin", "Squin", "Stenn Desert", "Proud Shek fortress town of warriors and weapon smiths.",
            qbuild::kPosSquin, QuestFactionId::ShekWarriors, false, true, 3);
    addTown("shark", "Shark", "The Swamp", "Stilt-built smuggling capital ruled by rival Swamp gangs.",
            qbuild::kPosShark, QuestFactionId::SwampSyndicate, false, false, 3);
    addTown("mongrel", "Mongrel", "Fog Islands", "Misty hilltop refuge surrounded by Fogmen — home of Beep.",
            qbuild::kPosMongrel, QuestFactionId::BorderFreeholders, false, false, 3);
    addTown("blister_hill", "Blister Hill", "Okran's Pride", "Paladin capital of the Holy Nation.",
            qbuild::kPosBlisterHill, QuestFactionId::TradersGuild, false, false, 4);
    addTown("black_desert_city", "Black Desert City", "Deadlands", "Acid-swept Skeleton refuge and Scrapmaster forge.",
            qbuild::kPosBlackDesertCity, QuestFactionId::TechHunters, false, false, 3);
    addTown("heng", "Heng", "Heng", "Opulent Traders Guild banking capital of the Great Desert.",
            qbuild::kPosHeng, QuestFactionId::TradersGuild, false, false, 4);
    addTown("sho_battai", "Sho-Battai", "Great Desert", "Sand-swept United Cities trading stronghold.",
            qbuild::kPosShoBattai, QuestFactionId::TradersGuild, false, false, 3);
    addTown("worlds_end", "World's End", "Arm of Okran", "High-altitude Tech Hunter university and archives.",
            qbuild::kPosWorldsEnd, QuestFactionId::TechHunters, false, false, 4);
    addTown("spring", "Spring", "Stobe's Gamble", "Tinfist's mountain bastion of the Anti-Slavers.",
            qbuild::kPosSpring, QuestFactionId::AntiSlavers, false, false, 3);
    addTown("mourn", "Mourn", "Bonefields", "Haunted frontier town besieged by Beak Things.",
            qbuild::kPosMourn, QuestFactionId::BorderFreeholders, false, false, 1);
    addTown("catun", "Catun", "Bonefields", "Mesa weaponsmith fortress famous for Catun blades.",
            qbuild::kPosCatun, QuestFactionId::TradersGuild, false, false, 3);
    addTown("flats_lagoon", "Flats Lagoon", "Flats Lagoon", "Neutral Tech Hunter lake-platform trading hub.",
            qbuild::kPosFlatsLagoon, QuestFactionId::TechHunters, false, false, 3);
    addTown("rebirth_road", "Rebirth Road", "Okran's Valley", "Infamous slaver highway leading to Rebirth.",
            qbuild::kPosRebirthRoad, QuestFactionId::AntiSlavers, false, false, 1);
    return out;
}

std::string FormatHourWindow(int startHour, int endHour) {
    if (startHour < 0 || endHour < 0) return "Any Time";
    int s = ((startHour % 24) + 24) % 24;
    int e = ((endHour % 24) + 24) % 24;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%02d:00 - %02d:00", s, e);
    return std::string(buf);
}

NpcMarkerKind ComputePersonaMarker(
    const QuestPersonaDef& persona,
    const std::vector<QuestDef>& quests,
    const std::unordered_map<std::string, ActiveQuestState>& states,
    const std::unordered_map<std::string, int>& flags)
{
    // 1. Active quest targeting this persona takes highest priority
    for (const auto& q : quests) {
        auto stIt = states.find(q.id);
        if (stIt == states.end() || stIt->second.status != QuestStatus::Active) continue;
        const QuestStageDef* stage = QuestEngine::FindStageDef(q, stIt->second.currentStage);
        if (!stage) continue;
        if (stage->targetPersonaId == persona.id) {
            switch (stage->type) {
                case ObjectiveType::WinDuel:           return NpcMarkerKind::DuelChampion;
                case ObjectiveType::AssassinateTarget: return NpcMarkerKind::AssassinationTarget;
                case ObjectiveType::FreeSlave:         return NpcMarkerKind::EnslavedCaptive;
                default:                               return NpcMarkerKind::QuestTurnIn;
            }
        }
    }

    // 2. Available quest given by this persona
    for (const auto& q : quests) {
        auto stIt = states.find(q.id);
        if (stIt == states.end() || stIt->second.status != QuestStatus::Available) continue;
        if (q.giverPersonaId == persona.id) {
            return (persona.defaultMarker != NpcMarkerKind::None)
                ? persona.defaultMarker
                : NpcMarkerKind::QuestAvailable;
        }
    }

    // 3. Recruitable companion candidate not yet recruited
    if (persona.canRecruit) {
        auto fit = flags.find("recruited_" + persona.id);
        if (fit == flags.end() || fit->second == 0) {
            return NpcMarkerKind::CompanionCandidate;
        }
    }

    return persona.defaultMarker;
}

#ifndef BEEPFP_HEADLESS_TEST
float ComputeCharHpFrac(void* ch) {
    if (!IsValidPtr(ch)) return 0.0f;
    auto& k = GetKenshi();
    if (k.IsCharacterDead(ch)) return 0.0f;
    auto parts = k.GetHealthParts(ch);
    if (parts.empty()) return 1.0f;
    float sum = 0.0f;
    int count = 0;
    for (const auto& p : parts) {
        float maxH = std::max(1.0f, p.maxHealth);
        float eff = std::clamp((p.flesh - std::max(0.0f, p.stun)) / maxH, 0.0f, 1.0f);
        sum += eff;
        ++count;
    }
    return (count > 0) ? std::clamp(sum / static_cast<float>(count), 0.0f, 1.0f) : 1.0f;
}

void EmitToast(NotificationCategory cat, const std::string& msg, uint32_t rgba = 0) {
    GetFPNotifications().PushToast(cat, msg, rgba);
}

void EmitFeed(const std::string& msg, uint32_t rgba = 0xFFFFFFFFu) {
    GetManualCombat().PushFeed(msg, rgba);
}

void EmitChime(bool major) {
    GetKenshi().PlayQuestChime(major);
}
#else
enum class DummyNotifCat { Discovery, Trade, Combat, Crime, System, XP };
inline void EmitToast(DummyNotifCat, const std::string&, uint32_t = 0) {}
inline void EmitFeed(const std::string&, uint32_t = 0xFFFFFFFFu) {}
inline void EmitChime(bool) {}
#endif

} // namespace

#ifdef BEEPFP_HEADLESS_TEST
using NotifCat = DummyNotifCat;
#else
using NotifCat = NotificationCategory;
#endif

// ============================================================================
// Singleton
// ============================================================================
QuestEngine& GetQuestEngine() {
    static QuestEngine instance;
    return instance;
}

const QuestStageDef* QuestEngine::FindStageDef(const QuestDef& q, int stageIndex) {
    for (const auto& s : q.stages) {
        if (s.stageIndex == stageIndex) return &s;
    }
    if (stageIndex >= 0 && static_cast<size_t>(stageIndex) < q.stages.size()) {
        return &q.stages[static_cast<size_t>(stageIndex)];
    }
    return nullptr;
}

// ============================================================================
// Lifecycle
// ============================================================================
void QuestEngine::Init() {
    std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);
    if (initialized_) return;

    personas_.clear();
    quests_.clear();
    states_.clear();
    worldFlags_.clear();
    satchel_.clear();
    scheduledEvents_.clear();
    personaToNpc_.clear();
    npcToPersona_.clear();
    observedEnslavedNpcs_.clear();
    radiantMeta_.clear();
    g_captiveStartPos.clear();

    for (int i = 0; i < static_cast<int>(QuestFactionId::COUNT); ++i) {
        factionRep_[i] = 0;
    }
    alignmentScore_ = 0;
    gameClockHours_ = 8.5;
    radiantSeed_ = 0xB33F2026u;
    radiantCounter_ = 0;
    duel_ = {};
    dlgOpen_ = false;
    dlgRewardMode_ = false;
    dlgPersonaId_.clear();
    dlgQuestId_.clear();
    dlgNodeId_.clear();
    saveLoaded_ = false;
    bindScanTimer_ = 0.0f;

    PopulateAllWorldContent();
    InitFrontierTowns();

    for (const auto& q : quests_) {
        ActiveQuestState st;
        st.questId = q.id;
        st.status = QuestStatus::Available;
        st.currentStage = q.stages.empty() ? 0 : q.stages[0].stageIndex;
        st.progressCount = 0;
        st.progressMax = (!q.stages.empty() && q.stages[0].reqItemCount > 0)
            ? q.stages[0].reqItemCount
            : 1;
        states_[q.id] = std::move(st);
    }

    // Seed 4 initial procedural Radiant Contracts
    for (int i = 0; i < 4; ++i) {
        const uint32_t seedBefore = radiantSeed_;
        const int serial = ++radiantCounter_;
        QuestDef rq = GenerateRadiantContract(radiantSeed_, serial, 12);
        rq.isRadiant = true;
        if (!rq.id.empty() && states_.find(rq.id) == states_.end()) {
            ActiveQuestState st;
            st.questId = rq.id;
            st.status = QuestStatus::Available;
            st.currentStage = rq.stages.empty() ? 0 : rq.stages[0].stageIndex;
            st.progressCount = 0;
            st.progressMax = (!rq.stages.empty() && rq.stages[0].reqItemCount > 0)
                ? rq.stages[0].reqItemCount
                : 1;
            states_[rq.id] = std::move(st);
            radiantMeta_[rq.id] = {serial, seedBefore, 12};
            quests_.push_back(std::move(rq));
        }
    }

    if (FindQuestDef("chain1_shattered_crown") != nullptr) {
        trackedQuestId_ = "chain1_shattered_crown";
    } else if (!quests_.empty()) {
        trackedQuestId_ = quests_[0].id;
    }

    initialized_ = true;

#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        if (LoadStateFromFile("BeepFP_quests.sav")) {
            LogInfo("[QUEST] Loaded persisted state from BeepFP_quests.sav (Day %d %02d:00)",
                    GetCurrentDay(), GetCurrentHourOfDay());
        } else {
            LogInfo("[QUEST] Initialized BeepFP Chronicles (%zu personas, %zu quests)",
                    personas_.size(), quests_.size());
        }
    }
#endif

    PublishSnapshots(nullptr);
}

void QuestEngine::ResetOnWorldUnload() {
    std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);
    personaToNpc_.clear();
    npcToPersona_.clear();
    observedEnslavedNpcs_.clear();
    g_captiveStartPos.clear();
    dlgSpeakerNpc_ = nullptr;
    dlgSpeakerSavedHold_ = false;
    duel_.opponentPtr = nullptr;
    duel_.active = false;
    bindScanTimer_ = 0.0f;
    CloseDialogue();
    PublishSnapshots(nullptr);
}

void QuestEngine::ResetAllProgress() {
    std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);
    personaToNpc_.clear();
    npcToPersona_.clear();
    observedEnslavedNpcs_.clear();
    radiantMeta_.clear();
    g_captiveStartPos.clear();
    dlgSpeakerNpc_ = nullptr;
    dlgSpeakerSavedHold_ = false;
    duel_ = {};
    dlgOpen_ = false;
    dlgRewardMode_ = false;
    dlgPersonaId_.clear();
    dlgQuestId_.clear();
    dlgNodeId_.clear();
    journalOpen_.store(false);
    saveLoaded_ = false;
    bindScanTimer_ = 0.0f;
    initialized_ = false;
    customWaypointActive_ = false;
    customWaypointLabel_.clear();
    customWaypointPos_ = {};

    {
        std::lock_guard<std::mutex> qlock(queueMutex_);
        pendingOptionIdx_ = -2;
        pendingRewardIdx_ = -2;
        pendingCloseDlg_ = false;
        pendingOpenPersona_.clear();
        pendingTrackQuest_.clear();
        pendingAcceptRadiant_.clear();
        pendingRefreshRadiant_ = false;
        pendingSave_ = false;
        pendingAdvanceHours_ = 0.0f;
        pendingTownWaypoint_.clear();
    }

    // Re-initialize cleanly without auto-loading stale save file
    personas_.clear();
    quests_.clear();
    states_.clear();
    worldFlags_.clear();
    satchel_.clear();
    scheduledEvents_.clear();
    for (int i = 0; i < static_cast<int>(QuestFactionId::COUNT); ++i) {
        factionRep_[i] = 0;
    }
    alignmentScore_ = 0;
    gameClockHours_ = 8.5;
    radiantSeed_ = 0xB33F2026u;
    radiantCounter_ = 0;

    PopulateAllWorldContent();
    InitFrontierTowns();
    for (const auto& q : quests_) {
        ActiveQuestState st;
        st.questId = q.id;
        st.status = QuestStatus::Available;
        st.currentStage = q.stages.empty() ? 0 : q.stages[0].stageIndex;
        st.progressMax = (!q.stages.empty() && q.stages[0].reqItemCount > 0)
            ? q.stages[0].reqItemCount
            : 1;
        states_[q.id] = std::move(st);
    }
    for (int i = 0; i < 4; ++i) {
        const uint32_t seedBefore = radiantSeed_;
        const int serial = ++radiantCounter_;
        QuestDef rq = GenerateRadiantContract(radiantSeed_, serial, 12);
        rq.isRadiant = true;
        if (!rq.id.empty() && states_.find(rq.id) == states_.end()) {
            ActiveQuestState st;
            st.questId = rq.id;
            st.status = QuestStatus::Available;
            st.currentStage = rq.stages.empty() ? 0 : rq.stages[0].stageIndex;
            st.progressMax = (!rq.stages.empty() && rq.stages[0].reqItemCount > 0)
                ? rq.stages[0].reqItemCount
                : 1;
            states_[rq.id] = std::move(st);
            radiantMeta_[rq.id] = {serial, seedBefore, 12};
            quests_.push_back(std::move(rq));
        }
    }

    if (FindQuestDef("chain1_shattered_crown") != nullptr) {
        trackedQuestId_ = "chain1_shattered_crown";
    } else if (!quests_.empty()) {
        trackedQuestId_ = quests_[0].id;
    } else {
        trackedQuestId_.clear();
    }

    initialized_ = true;
    PublishSnapshots(nullptr);
}

// ============================================================================
// Main Frame Tick
// ============================================================================
void QuestEngine::Update(float dt) {
    std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);
    if (!initialized_) {
        Init();
    }

    if (!std::isfinite(dt) || dt < 0.0f) dt = 0.0f;
    dt = std::clamp(dt, 0.0f, 0.25f);

    DrainPendingUiActions();

    void* playerChar = nullptr;
    bool paused = false;
    float speedMult = 1.0f;

#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        auto& k = GetKenshi();
        if (k.IsWorldTransitioning() || k.IsInCharacterEditor()) {
            return;
        }
        playerChar = k.GetControlledCharacter();
        paused = k.IsGamePaused();
        speedMult = std::clamp(k.GetFrameSpeedMult(), 0.0f, 20.0f);
    }
#endif

    // Advance in-game clock (150 real seconds = 1 Kenshi hour at 1x speed)
    if (!paused && dt > 0.0f) {
        gameClockHours_ += static_cast<double>(dt) * (1.0 / 150.0) * static_cast<double>(speedMult);
        TickScheduledEvents();
    TickTownDiscovery(playerChar);
    }

    // Periodic live NPC persona binding
    bindScanTimer_ -= dt;
    if (bindScanTimer_ <= 0.0f) {
        bindScanTimer_ = 0.75f;
        RefreshPersonaBindings(playerChar);
    }

    // Live objective progression, duel monitoring & timed deadlines
    TickActiveObjectives(playerChar, dt);

    // Keep the active quest dialogue speaker halted & facing the player so they NEVER wander off mid-chat!
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled && dlgOpen_ && IsValidPtr(playerChar) && IsValidPtr(dlgSpeakerNpc_) &&
        npcToPersona_.find(dlgSpeakerNpc_) != npcToPersona_.end()) {
        auto& k = GetKenshi();
        if (!k.IsCharacterDead(dlgSpeakerNpc_) && !k.IsCharacterUnconsciousOrDead(dlgSpeakerNpc_)) {
            k.SetDirectMovement(dlgSpeakerNpc_, {0.0f, 0.0f, 0.0f}, 0.0f);
            Vec3 pPos = k.GetCharacterPosition(playerChar);
            Vec3 nPos = k.GetCharacterPosition(dlgSpeakerNpc_);
            Vec3 toPlayer{pPos.x - nPos.x, 0.0f, pPos.z - nPos.z};
            if (toPlayer.LengthSq() > 0.04f) {
                k.FaceDirection(dlgSpeakerNpc_, toPlayer.Normalized());
            }
        }
    }
#endif

    // Publish thread-safe HUD & Dialogue snapshots
    PublishSnapshots(playerChar);
}

// ============================================================================
// UI Action Queue (D3D11 Render Thread -> Main Thread)
// ============================================================================
void QuestEngine::QueueDialogueOption(int idx) {
    std::lock_guard<std::mutex> lock(queueMutex_);
    pendingOptionIdx_ = idx;
}

void QuestEngine::QueueRewardChoice(int idx) {
    std::lock_guard<std::mutex> lock(queueMutex_);
    pendingRewardIdx_ = idx;
}

void QuestEngine::QueueCloseDialogue() {
    std::lock_guard<std::mutex> lock(queueMutex_);
    pendingCloseDlg_ = true;
}

void QuestEngine::QueueOpenPersona(const std::string& personaId) {
    std::lock_guard<std::mutex> lock(queueMutex_);
    pendingOpenPersona_ = personaId;
}

void QuestEngine::QueueTrackQuest(const std::string& questId) {
    std::lock_guard<std::mutex> lock(queueMutex_);
    pendingTrackQuest_ = questId;
}

void QuestEngine::QueueAcceptRadiant(const std::string& questId) {
    std::lock_guard<std::mutex> lock(queueMutex_);
    pendingAcceptRadiant_ = questId;
}

void QuestEngine::QueueRefreshRadiant() {
    std::lock_guard<std::mutex> lock(queueMutex_);
    pendingRefreshRadiant_ = true;
}

void QuestEngine::QueueSaveProgress() {
    std::lock_guard<std::mutex> lock(queueMutex_);
    pendingSave_ = true;
}

void QuestEngine::QueueAdvanceHours(float hours) {
    std::lock_guard<std::mutex> lock(queueMutex_);
    if (std::isfinite(hours) && hours > 0.0f) {
        pendingAdvanceHours_ += hours;
    }
}

void QuestEngine::DrainPendingUiActions() {
    std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);
    int optIdx = -2;
    int rewIdx = -2;
    bool closeDlg = false;
    std::string openPersona;
    std::string trackQuest;
    std::string acceptRadiant;
    bool refreshRadiant = false;
    bool doSave = false;
    float advHours = 0.0f;
    std::string townWp;

    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        optIdx = pendingOptionIdx_;
        pendingOptionIdx_ = -2;
        rewIdx = pendingRewardIdx_;
        pendingRewardIdx_ = -2;
        closeDlg = pendingCloseDlg_;
        pendingCloseDlg_ = false;
        openPersona.swap(pendingOpenPersona_);
        trackQuest.swap(pendingTrackQuest_);
        acceptRadiant.swap(pendingAcceptRadiant_);
        refreshRadiant = pendingRefreshRadiant_;
        pendingRefreshRadiant_ = false;
        doSave = pendingSave_;
        pendingSave_ = false;
        advHours = pendingAdvanceHours_;
        pendingAdvanceHours_ = 0.0f;
        townWp.swap(pendingTownWaypoint_);
    }

    if (closeDlg) {
        CloseDialogue();
    }
    if (!openPersona.empty()) {
        OpenDialogueWithPersona(openPersona);
        journalOpen_.store(false);
    }
    if (optIdx >= 0) {
        SelectDialogueOption(optIdx);
    }
    if (rewIdx >= 0) {
        ClaimRewardChoice(rewIdx);
    }
    if (!trackQuest.empty()) {
        SetTrackedQuest(trackQuest);
    }
    if (!acceptRadiant.empty()) {
        AcceptRadiantContract(acceptRadiant);
    }
    if (refreshRadiant) {
        RefreshRadiantBoard();
    }
    if (advHours > 0.0f) {
        AdvanceGameClockHours(static_cast<double>(advHours));
    }
    if (!townWp.empty()) {
        if (FrontierTownDef* t = FindTown(townWp)) {
            SetCustomWaypoint(t->name, t->worldPos);
        }
    }
    if (doSave) {
        SaveStateToFile("BeepFP_quests.sav");
    }
}

// ============================================================================
// Live NPC Persona Binding
// ============================================================================
void QuestEngine::RefreshPersonaBindings(void* playerChar) {
#ifdef BEEPFP_HEADLESS_TEST
    (void)playerChar;
    return;
#else
    if (mock_.enabled || !IsValidPtr(playerChar)) return;

    auto& k = GetKenshi();
    Vec3 playerPos = k.GetCharacterPosition(playerChar);
    if (!playerPos.IsFinite()) return;

    auto nearby = k.GetNearbyCharacters(playerPos, 750.0f, playerChar);
    std::unordered_set<void*> validNearby(nearby.begin(), nearby.end());

    // 1. Prune stale, out-of-range, dead, or newly recruited NPCs safely
    for (auto it = personaToNpc_.begin(); it != personaToNpc_.end(); ) {
        void* npc = it->second;
        bool invalid = !IsValidPtr(npc) ||
                       (validNearby.find(npc) == validNearby.end()) ||
                       k.IsPlayerCharacter(npc);
        bool dead = !invalid && k.IsCharacterDead(npc);

        if (dead) {
            // Notify assassination/duel objectives before dropping pointer
            OnCombatHit(npc, playerChar, 0.0f, true, true);
            const QuestPersonaDef* pDef = FindPersonaDef(it->first);
            if (pDef && pDef->isCaptive && GetWorldFlag("freed_" + pDef->id) == 0) {
                SetWorldFlag("captive_dead_" + pDef->id, 1);
            }
        }

        if (invalid || dead) {
            if (dlgSpeakerNpc_ == npc) {
                dlgSpeakerNpc_ = nullptr;
                dlgSpeakerSavedHold_ = false;
            }
            if (duel_.opponentPtr == npc) {
                duel_.opponentPtr = nullptr;
                if (duel_.active && !duel_.victoryTriggered) {
                    duel_.active = false;
                }
            }
            npcToPersona_.erase(npc);
            observedEnslavedNpcs_.erase(npc);
            g_captiveStartPos.erase(npc);
            it = personaToNpc_.erase(it);
        } else {
            ++it;
        }
    }

    // 2. Collect unbound, living, non-player human NPCs nearby
    std::vector<void*> freeNpcs;
    freeNpcs.reserve(nearby.size());
    for (void* ch : nearby) {
        if (!IsValidPtr(ch)) continue;
        if (k.IsPlayerCharacter(ch)) continue;
        if (k.IsCharacterDead(ch)) continue;
        if (!k.IsCharacterHuman(ch)) continue;
        if (npcToPersona_.find(ch) != npcToPersona_.end()) continue;
        freeNpcs.push_back(ch);
    }
    if (freeNpcs.empty()) return;

    const bool devRoomActive = GetDevRange().IsActive() || GetDevRange().IsInDevRoom();
    const bool localSandbox = sandboxLocalMode_.load() || devRoomActive;
    const std::string playerTown = k.GetCharacterTownName(playerChar);

    // Build set of personas currently needed by Active quests
    std::unordered_set<std::string> activeTargetPersonas;
    std::string trackedTargetPersona;
    for (const auto& q : quests_) {
        auto stIt = states_.find(q.id);
        if (stIt == states_.end() || stIt->second.status != QuestStatus::Active) continue;
        const QuestStageDef* stg = FindStageDef(q, stIt->second.currentStage);
        if (stg && !stg->targetPersonaId.empty()) {
            activeTargetPersonas.insert(stg->targetPersonaId);
            if (q.id == trackedQuestId_) trackedTargetPersona = stg->targetPersonaId;
        }
        if (!q.giverPersonaId.empty()) {
            activeTargetPersonas.insert(q.giverPersonaId);
        }
    }

    // Rank unbound personas so tracked / active / town-matching personas claim NPCs first
    struct PersonaCand {
        const QuestPersonaDef* def;
        int priority;
    };
    std::vector<PersonaCand> toBind;
    toBind.reserve(personas_.size());

    for (const auto& p : personas_) {
        if (personaToNpc_.find(p.id) != personaToNpc_.end()) continue;
        // Skip personas already recruited into player squad
        if (GetWorldFlag("recruited_" + p.id) > 0) continue;

        bool isTracked = (p.id == trackedTargetPersona);
        bool isActiveTarget = (activeTargetPersonas.find(p.id) != activeTargetPersonas.end());
        bool townMatch = !p.homeTown.empty() && !playerTown.empty() &&
                         ContainsCI(playerTown, p.homeTown);
        bool nearAnchor = (p.anchorWorld.LengthSq() > 1.0f) &&
                          ((p.anchorWorld - playerPos).LengthSq() <= 750.0f * 750.0f);
        bool genericHome = p.homeTown.empty() || ContainsCI(p.homeTown, "Any") ||
                           ContainsCI(p.homeTown, "Drifter") || ContainsCI(p.homeTown, "Wasteland");

        int prio = -1;
        if (isTracked && (localSandbox || townMatch || nearAnchor || genericHome)) {
            prio = 0;
        } else if (isActiveTarget && (localSandbox || townMatch || nearAnchor || genericHome)) {
            prio = 1;
        } else if (townMatch || nearAnchor) {
            prio = 2;
        } else if (localSandbox) {
            prio = 3;
        } else if (isTracked || isActiveTarget) {
            // Allow active targets to bind if player is in a populated area when no anchor set
            if (p.anchorWorld.LengthSq() <= 1.0f) prio = 4;
        }

        if (prio >= 0) {
            toBind.push_back({&p, prio});
        }
    }

    std::stable_sort(toBind.begin(), toBind.end(),
        [](const PersonaCand& a, const PersonaCand& b) { return a.priority < b.priority; });

    // Count how many passive/ambient (non-active-quest) personas are already bound nearby so we don't
    // flood every single patron in The Hub with quest icons — keep discovery organic!
    constexpr int kMaxAmbientTownGivers = 5;
    int ambientBoundCount = 0;
    for (const auto& kv : personaToNpc_) {
        if (activeTargetPersonas.find(kv.first) == activeTargetPersonas.end()) {
            ++ambientBoundCount;
        }
    }

    // Build quest-pair co-location map: if a quest's giver is already bound in the SAME homeTown,
    // bind its counterpart/duelist near the giver (within 20..160u) so multi-character town quests
    // stay naturally grouped in the same neighborhood instead of scattered across 750u!
    std::unordered_map<std::string, Vec3> coLocateAnchor;
    for (const auto& q : quests_) {
        if (q.giverPersonaId.empty()) continue;
        auto gIt = personaToNpc_.find(q.giverPersonaId);
        if (gIt == personaToNpc_.end() || !IsValidPtr(gIt->second)) continue;
        const QuestPersonaDef* gp = FindPersonaDef(q.giverPersonaId);
        Vec3 gPos = k.GetCharacterPosition(gIt->second);
        if (!gp || !gPos.IsFinite()) continue;
        for (const auto& stg : q.stages) {
            if (stg.targetPersonaId.empty() || stg.targetPersonaId == q.giverPersonaId) continue;
            const QuestPersonaDef* tp = FindPersonaDef(stg.targetPersonaId);
            if (tp && !tp->homeTown.empty() && !gp->homeTown.empty() && ContainsCI(tp->homeTown, gp->homeTown)) {
                coLocateAnchor[tp->id] = gPos;
            }
        }
    }

    for (const auto& item : toBind) {
        if (freeNpcs.empty()) break;
        const QuestPersonaDef& p = *item.def;

        // Always bind tracked/active quest targets (priority 0-1); cap ambient undiscovered givers!
        if (item.priority >= 2 && !devRoomActive) {
            if (ambientBoundCount >= kMaxAmbientTownGivers) continue;
        }

        Vec3 desiredPos = playerPos;
        auto coIt = coLocateAnchor.find(p.id);
        if (devRoomActive && p.devRoomLocalOffset.LengthSq() > 0.01f) {
            desiredPos = DevRangeController::kDevRoomOrigin + p.devRoomLocalOffset;
        } else if (coIt != coLocateAnchor.end()) {
            desiredPos = coIt->second;
        } else if (!localSandbox && p.anchorWorld.LengthSq() > 1.0f) {
            desiredPos = p.anchorWorld;
        }

        size_t bestIdx = 0;
        float bestScore = -1e18f;
        for (size_t i = 0; i < freeNpcs.size(); ++i) {
            void* ch = freeNpcs[i];
            Vec3 cPos = k.GetCharacterPosition(ch);
            if (!cPos.IsFinite()) continue;

            float dist = (cPos - desiredPos).Length();
            float score = -dist * 0.1f;

            CharRpgState rs = k.GetCharRpgState(ch);
            bool ko = k.IsCharacterUnconsciousOrDead(ch);

            if (p.isCaptive) {
                if (rs.slaveState != 0 || rs.inCage || rs.isChained) score += 500.0f;
            } else {
                if (!ko && !rs.inCage && !rs.isBeingCarried) score += 120.0f;
            }

            if (p.isDuelist) {
                float combatSk = k.GetCharacterSkill(ch, SKILL_MELEE_ATTACK) +
                                 k.GetCharacterSkill(ch, SKILL_MARTIAL_ARTS);
                score += combatSk * 1.5f;
            }

            if (!p.homeTown.empty()) {
                std::string cTown = k.GetCharacterTownName(ch);
                if (!cTown.empty() && ContainsCI(cTown, p.homeTown)) {
                    score += 180.0f;
                }
            }

            if (score > bestScore) {
                bestScore = score;
                bestIdx = i;
            }
        }

        void* chosen = freeNpcs[bestIdx];
        freeNpcs.erase(freeNpcs.begin() + static_cast<ptrdiff_t>(bestIdx));

        personaToNpc_[p.id] = chosen;
        npcToPersona_[chosen] = p.id;
        if (item.priority >= 2) {
            ++ambientBoundCount;
        }
        if (p.isCaptive) {
            Vec3 cPos = k.GetCharacterPosition(chosen);
            if (cPos.IsFinite()) g_captiveStartPos[chosen] = cPos;
            CharRpgState crs = k.GetCharRpgState(chosen);
            if (crs.slaveState != 0 || crs.inCage || crs.isChained) {
                observedEnslavedNpcs_.insert(chosen);
            }
        }

        // If a duel was started while opponent wasn't bound yet, wire opponentPtr immediately
        if (duel_.active && duel_.personaId == p.id && !IsValidPtr(duel_.opponentPtr)) {
            duel_.opponentPtr = chosen;
            k.SetNpcDuelMode(chosen, true);
        }
    }
#endif
}

// ============================================================================
// Active Objective Progression, Duel Monitoring & Timed Deadlines
// ============================================================================
void QuestEngine::TickActiveObjectives(void* playerChar, float dt) {
    (void)playerChar;
    (void)dt;

    // 1. Check timed deadlines & objective progress on every Active quest
    for (const auto& q : quests_) {
        auto stIt = states_.find(q.id);
        if (stIt == states_.end()) continue;
        ActiveQuestState& st = stIt->second;
        if (st.status != QuestStatus::Active) continue;

        const QuestStageDef* stage = FindStageDef(q, st.currentStage);
        if (!stage) continue;

        // Timed deadline check
        if (st.stageDeadlineHour > 0.0 && gameClockHours_ >= st.stageDeadlineHour) {
            if (stage->timeoutStage >= 0) {
                SetWorldFlag("timeout_" + q.id, 1);
                std::string msg = stage->timeoutSummary.empty()
                    ? "Deadline passed — events shifted into an alternate outcome."
                    : stage->timeoutSummary;
                AdvanceQuestStage(q.id, stage->timeoutStage, msg);
            } else {
                std::string msg = stage->timeoutSummary.empty()
                    ? "Failed to meet the deadline."
                    : stage->timeoutSummary;
                FailQuest(q.id, msg);
            }
            continue;
        }

        switch (stage->type) {
            case ObjectiveType::TurnInItems: {
                st.progressMax = std::max(1, stage->reqItemCount);
                st.progressCount = QuerySquadItemCount(stage->reqItemName.c_str());
                break;
            }
            case ObjectiveType::AcquireQuestRelic: {
                st.progressMax = 1;
                st.progressCount = HasQuestItem(stage->reqRelicId) ? 1 : 0;
                break;
            }
            case ObjectiveType::WaitForTimeWindow: {
                st.progressMax = 1;
                st.progressCount = IsTimeInWindow(stage->windowStartHour, stage->windowEndHour) ? 1 : 0;
                break;
            }
            case ObjectiveType::TravelToZone: {
                st.progressMax = 1;
                std::string curTown;
                Vec3 playerPos{};
                bool hasPos = false;
                if (mock_.enabled) {
                    curTown = mock_.currentTown;
                    playerPos = mock_.pos;
                    hasPos = true;
                }
#ifndef BEEPFP_HEADLESS_TEST
                else if (IsValidPtr(playerChar)) {
                    curTown = GetKenshi().GetCharacterTownName(playerChar);
                    playerPos = GetKenshi().GetCharacterPosition(playerChar);
                    hasPos = playerPos.IsFinite();
                }
#endif
                bool townMatch = !stage->targetZoneName.empty() && !curTown.empty() &&
                                 ContainsCI(curTown, stage->targetZoneName);
                bool distMatch = stage->hasWaypoint && hasPos &&
                                 ((playerPos - stage->waypointWorld).Length() < 220.0f);
                if (townMatch || distMatch) {
                    st.progressCount = 1;
                    const QuestStageDef* nextStg = FindNextStageDef(q, st.currentStage);
                    if (nextStg) {
                        std::string zoneLabel = !stage->targetZoneName.empty() ? stage->targetZoneName : curTown;
                        AdvanceQuestStage(q.id, nextStg->stageIndex, "Arrived at " + zoneLabel + ".");
                    }
                }
                break;
            }
            case ObjectiveType::FreeSlave: {
                st.progressMax = 1;
                bool liberated = (!stage->targetPersonaId.empty() &&
                                  GetWorldFlag("freed_" + stage->targetPersonaId) > 0);
                bool captiveDead = (!liberated && !stage->targetPersonaId.empty() &&
                                    GetWorldFlag("captive_dead_" + stage->targetPersonaId) > 0);
#ifndef BEEPFP_HEADLESS_TEST
                if (!liberated && !captiveDead && !mock_.enabled && !stage->targetPersonaId.empty()) {
                    auto pIt = personaToNpc_.find(stage->targetPersonaId);
                    if (pIt != personaToNpc_.end() && IsValidPtr(pIt->second)) {
                        void* captive = pIt->second;
                        auto& k = GetKenshi();
                        if (k.IsCharacterDead(captive)) {
                            captiveDead = true;
                            SetWorldFlag("captive_dead_" + stage->targetPersonaId, 1);
                        } else {
                            CharRpgState rs = k.GetCharRpgState(captive);
                            bool isCurrentlyEnslaved = (rs.slaveState != 0 || rs.inCage || rs.isChained);
                            if (isCurrentlyEnslaved) {
                                observedEnslavedNpcs_.insert(captive);
                            }
                            bool freeOfShackles = !isCurrentlyEnslaved;
                            bool wasObservedEnslaved =
                                (observedEnslavedNpcs_.find(captive) != observedEnslavedNpcs_.end());
                            bool carriedFar = false;
                            auto spIt = g_captiveStartPos.find(captive);
                            Vec3 curPos = k.GetCharacterPosition(captive);
                            if (spIt != g_captiveStartPos.end() && curPos.IsFinite()) {
                                carriedFar = ((curPos - spIt->second).Length() > 120.0f);
                            }
                            if ((!sandboxLocalMode_.load() && wasObservedEnslaved && freeOfShackles) || carriedFar) {
                                liberated = true;
                            }
                        }
                    }
                }
#endif
                if (captiveDead) {
                    FailQuest(q.id, "The captive died before they could be freed.");
                } else if (liberated) {
                    if (!stage->targetPersonaId.empty()) {
                        SetWorldFlag("freed_" + stage->targetPersonaId, 1);
                    }
                    st.progressCount = 1;
                    EmitToast(NotifCat::Discovery, "CAPTIVE LIBERATED: " + q.title);
                    EmitFeed("CAPTIVE FREED: " + q.title, 0xFF66EECCu);
                    EmitChime(true);
                    const QuestStageDef* nextStg = FindNextStageDef(q, st.currentStage);
                    if (nextStg) {
                        AdvanceQuestStage(q.id, nextStg->stageIndex, "Captive liberated safely.");
                    }
                }
                break;
            }
            case ObjectiveType::AssassinateTarget: {
                st.progressMax = 1;
                bool killed = (GetWorldFlag("target_killed_" + q.id) > 0);
                bool captured = (GetWorldFlag("target_captured_" + q.id) > 0);
#ifndef BEEPFP_HEADLESS_TEST
                if (!killed && !captured && !mock_.enabled && !stage->targetPersonaId.empty()) {
                    auto pIt = personaToNpc_.find(stage->targetPersonaId);
                    if (pIt != personaToNpc_.end() && IsValidPtr(pIt->second)) {
                        void* target = pIt->second;
                        auto& k = GetKenshi();
                        if (k.IsCharacterDead(target)) {
                            killed = true;
                            SetWorldFlag("target_killed_" + q.id, 1);
                        } else {
                            CharRpgState rs = k.GetCharRpgState(target);
                            if (k.IsCharacterUnconsciousOrDead(target) || rs.isBeingCarried) {
                                captured = true;
                                SetWorldFlag("target_captured_" + q.id, 1);
                            }
                        }
                    }
                }
#endif
                if (killed || captured) {
                    st.progressCount = 1;
                    const QuestStageDef* nextStg = FindNextStageDef(q, st.currentStage);
                    if (nextStg) {
                        AdvanceQuestStage(q.id, nextStg->stageIndex,
                            killed ? "Target eliminated." : "Target subdued and captured alive.");
                    }
                }
                break;
            }
            case ObjectiveType::WinDuel: {
                st.progressMax = 1;
                if (!stage->targetPersonaId.empty() &&
                    GetWorldFlag("duel_won_" + stage->targetPersonaId) > 0) {
                    st.progressCount = 1;
                    const QuestStageDef* nextStg = FindNextStageDef(q, st.currentStage);
                    if (nextStg) {
                        AdvanceQuestStage(q.id, nextStg->stageIndex, "Honor duel won.");
                    }
                }
                break;
            }
            case ObjectiveType::TalkToNpc:
            case ObjectiveType::ChooseReward:
            default:
                break;
        }
    }

    // 2. Live 1v1 Duel HP monitoring
#ifndef BEEPFP_HEADLESS_TEST
    if (duel_.active && !mock_.enabled) {
        auto& k = GetKenshi();
        if (IsValidPtr(playerChar)) {
            duel_.playerHpFrac = ComputeCharHpFrac(playerChar);
            if (k.IsCharacterUnconsciousOrDead(playerChar)) {
                if (IsValidPtr(duel_.opponentPtr)) {
                    k.SetNpcDuelMode(duel_.opponentPtr, false);
                }
                duel_.active = false;
                SetWorldFlag("duel_lost_" + duel_.personaId, 1);
                EmitToast(NotifCat::Combat, "DUEL DEFEAT: Bested by " + duel_.opponentName);
                EmitFeed("DUEL DEFEAT vs " + duel_.opponentName, 0xFF5555FFu);
                return;
            }
        }

        if (IsValidPtr(duel_.opponentPtr)) {
            bool oppDead = k.IsCharacterDead(duel_.opponentPtr);
            bool oppKo = k.IsCharacterUnconsciousOrDead(duel_.opponentPtr);
            duel_.opponentHpFrac = oppDead ? 0.0f : ComputeCharHpFrac(duel_.opponentPtr);

            if (!duel_.victoryTriggered && (oppDead || oppKo || duel_.opponentHpFrac < 0.22f)) {
                OnCombatHit(duel_.opponentPtr, playerChar, 0.0f, oppDead, oppKo || duel_.opponentHpFrac < 0.22f);
            }
        }
    }
#endif
}

void QuestEngine::TickScheduledEvents() {
    for (auto& ev : scheduledEvents_) {
        if (ev.fired) continue;
        if (gameClockHours_ < ev.triggerAtGameHour) continue;

        ev.fired = true;
        if (!ev.setFlag.empty()) {
            SetWorldFlag(ev.setFlag, 1);
        }
        if (ev.repDelta != 0 && ev.faction != QuestFactionId::COUNT) {
            ModifyFactionRep(ev.faction, ev.repDelta);
        }
        if (ev.catsDelta != 0) {
            MutatePlayerCats(ev.catsDelta);
        }
        if (!ev.unlockQuestId.empty()) {
            if (auto* st = GetQuestState(ev.unlockQuestId)) {
                if (st->status == QuestStatus::Locked) {
                    st->status = QuestStatus::Available;
                }
            }
        }

        std::string banner = "WORLD EVENT: " + ev.title;
        if (!ev.description.empty()) {
            banner += " — " + ev.description;
        }
        EmitToast(NotifCat::Discovery, banner);
        EmitFeed(banner, 0xFF66DDFFu);
        EmitChime(true);
    }
}

// ============================================================================
// Combat Hit Hook (Duel Victory & Assassination Target Detection)
// ============================================================================
void QuestEngine::OnCombatHit(void* victim, void* attacker, float totalDmg,
                              bool victimDead, bool victimUnconscious) {
    (void)attacker;
    if (!victim) return;

    bool resolvedDuelVictory = false;
    std::string resolvedDuelPersonaId;
    std::string duelAdvancedQuestId;

    // 1. Check Active 1v1 Duel
    if (duel_.active && !duel_.victoryTriggered &&
        (victim == duel_.opponentPtr || (mock_.enabled && duel_.opponentPtr == nullptr))) {
        if (mock_.enabled) {
            float dmgFrac = std::max(0.0f, totalDmg) / std::max(1.0f, duel_.opponentStartHp);
            duel_.opponentHpFrac = victimDead ? 0.0f : std::clamp(duel_.opponentHpFrac - dmgFrac, 0.0f, 1.0f);
        }
#ifndef BEEPFP_HEADLESS_TEST
        else if (IsValidPtr(victim)) {
            duel_.opponentHpFrac = victimDead ? 0.0f : ComputeCharHpFrac(victim);
        }
#endif

        if (victimDead || victimUnconscious || duel_.opponentHpFrac < 0.22f) {
            duel_.victoryTriggered = true;
            duel_.lethalFinish = victimDead;
            duel_.active = false;
            resolvedDuelVictory = true;
            resolvedDuelPersonaId = duel_.personaId;

#ifndef BEEPFP_HEADLESS_TEST
            if (!mock_.enabled && IsValidPtr(victim)) {
                GetKenshi().SetNpcDuelMode(victim, false);
                if (!victimDead) {
                    GetKenshi().HealCharacterFull(victim);
                }
            }
#endif

            SetWorldFlag("duel_won_" + duel_.personaId, 1);
            if (victimDead) {
                SetWorldFlag("duel_lethal_" + duel_.personaId, 1);
                ModifyAlignment(-10);
            } else {
                SetWorldFlag("duel_yield_" + duel_.personaId, 1);
                ModifyAlignment(5);
            }

            if (duel_.wagerCats > 0) {
                MutatePlayerCats(duel_.wagerCats);
            }

            // Advance active duel quest stage (and mark target_killed_ if it was an AssassinateTarget stage!)
            std::string wonQuestId = duel_.questId;
            if (!wonQuestId.empty()) {
                if (const QuestDef* q = FindQuestDef(wonQuestId)) {
                    if (ActiveQuestState* st = GetQuestState(wonQuestId)) {
                        if (st->status == QuestStatus::Active) {
                            const QuestStageDef* curStg = FindStageDef(*q, st->currentStage);
                            if (curStg && curStg->type == ObjectiveType::AssassinateTarget &&
                                curStg->targetPersonaId == duel_.personaId) {
                                SetWorldFlag("target_killed_" + wonQuestId, 1);
                            }
                            const QuestStageDef* nextStg = FindNextStageDef(*q, st->currentStage);
                            if (nextStg) {
                                duelAdvancedQuestId = wonQuestId;
                                AdvanceQuestStage(wonQuestId, nextStg->stageIndex,
                                    victimDead
                                        ? ("Executed " + duel_.opponentName + " in single combat.")
                                        : ("Defeated " + duel_.opponentName + " in an honor duel."));
                            }
                        }
                    }
                }
            }

            std::string msg = victimDead
                ? ("DUEL VICTORY (LETHAL): " + duel_.opponentName + " slain!")
                : ("HONOR DUEL VICTORY: " + duel_.opponentName + " yields!");
            EmitToast(NotifCat::Discovery, msg);
            EmitFeed(msg, 0xFF44DDFFu);
            EmitChime(true);

            // Open follow-up victory dialogue if authored for this duelist
            const std::string victoryNode = duel_.personaId + "_duel_won";
            for (const auto& q : quests_) {
                if (q.dialogueNodes.find(victoryNode) != q.dialogueNodes.end()) {
                    OpenDialogueWithPersona(duel_.personaId, victoryNode);
                    break;
                }
            }
        }
    }

    // 2. Check Assassination Target Kill / Knockout (also covers targets defeated via [COMBAT ENGAGE]!)
    std::string personaId;
    auto pIt = npcToPersona_.find(victim);
    if (pIt != npcToPersona_.end()) {
        personaId = pIt->second;
    } else if (resolvedDuelVictory && !resolvedDuelPersonaId.empty()) {
        personaId = resolvedDuelPersonaId;
    }

    if (!personaId.empty() && (victimDead || victimUnconscious || resolvedDuelVictory)) {
        for (const auto& q : quests_) {
            if (q.id == duelAdvancedQuestId) continue;
            auto stIt = states_.find(q.id);
            if (stIt == states_.end() || stIt->second.status != QuestStatus::Active) continue;
            const QuestStageDef* stage = FindStageDef(q, stIt->second.currentStage);
            if (!stage || stage->type != ObjectiveType::AssassinateTarget) continue;
            if (stage->targetPersonaId != personaId) continue;

            if ((victimDead || resolvedDuelVictory) && GetWorldFlag("target_killed_" + q.id) == 0) {
                SetWorldFlag("target_killed_" + q.id, 1);
                stIt->second.progressCount = 1;
                EmitToast(NotifCat::Combat, "TARGET ELIMINATED: " + q.title);
                EmitFeed("TARGET ELIMINATED: " + q.title, 0xFF4444FFu);
                EmitChime(true);
                if (const QuestStageDef* nextStg = FindNextStageDef(q, stIt->second.currentStage)) {
                    AdvanceQuestStage(q.id, nextStg->stageIndex, "Target eliminated.");
                }
            } else if (!victimDead && victimUnconscious &&
                       GetWorldFlag("target_captured_" + q.id) == 0 &&
                       GetWorldFlag("target_killed_" + q.id) == 0) {
                SetWorldFlag("target_captured_" + q.id, 1);
                stIt->second.progressCount = 1;
                EmitToast(NotifCat::Discovery, "TARGET SUBDUED (NON-LETHAL): " + q.title);
                EmitFeed("TARGET SUBDUED: " + q.title, 0xFF66EECCu);
                EmitChime(true);
                if (const QuestStageDef* nextStg = FindNextStageDef(q, stIt->second.currentStage)) {
                    AdvanceQuestStage(q.id, nextStg->stageIndex, "Target knocked unconscious for capture.");
                }
            }
        }
    }
}

// ============================================================================
// NPC Interaction Hooks
// ============================================================================
bool QuestEngine::GetNpcQuestPrompt(void* npcPtr, std::string& outPrompt, std::string& outSubHint) const {
    if (!npcPtr) return false;
    auto it = npcToPersona_.find(npcPtr);
    if (it == npcToPersona_.end()) return false;

    const QuestPersonaDef* p = FindPersonaDef(it->second);
    if (!p) return false;

    NpcMarkerKind mk = ComputePersonaMarker(*p, quests_, states_, worldFlags_);
    switch (mk) {
        case NpcMarkerKind::DuelChampion:
            outPrompt = "[E] Challenge " + p->displayName + " [DUEL]";
            outSubHint = p->roleTitle + "  |  " + GetFactionName(p->faction);
            break;
        case NpcMarkerKind::QuestTurnIn:
            outPrompt = "[E] Talk to " + p->displayName + " (Turn-In)";
            outSubHint = p->roleTitle + "  |  Objective Ready";
            break;
        case NpcMarkerKind::AssassinationTarget:
            outPrompt = "[E] Confront " + p->displayName + " [TARGET]";
            outSubHint = p->roleTitle + "  |  " + GetFactionName(p->faction);
            break;
        case NpcMarkerKind::EnslavedCaptive:
            outPrompt = "[E] Speak to " + p->displayName + " [CAPTIVE]";
            outSubHint = p->roleTitle + "  |  Liberate / Ransom";
            break;
        case NpcMarkerKind::RelicBroker:
            outPrompt = "[E] Trade Secrets with " + p->displayName + " [RELIC]";
            outSubHint = p->roleTitle + "  |  " + GetFactionName(p->faction);
            break;
        case NpcMarkerKind::CompanionCandidate:
            outPrompt = "[E] Speak to " + p->displayName + " [ALLY]";
            outSubHint = p->roleTitle + "  |  Potential Companion";
            break;
        default:
            outPrompt = "[E] Talk to " + p->displayName + " (Quest)";
            outSubHint = p->roleTitle + "  |  " + GetFactionName(p->faction);
            break;
    }
    return true;
}

bool QuestEngine::TryOpenQuestDialogueForNpc(void* npcPtr) {
    if (!npcPtr) return false;
    auto it = npcToPersona_.find(npcPtr);
    if (it == npcToPersona_.end()) return false;

    OpenDialogueWithPersona(it->second);
    return dlgOpen_;
}

// ============================================================================
// Branching Dialogue & Reward Picker
// ============================================================================
void QuestEngine::OpenDialogueWithPersona(const std::string& personaId, const std::string& overrideNodeId) {
    const QuestPersonaDef* persona = FindPersonaDef(personaId);
    if (!persona) return;

    // In SandboxLocalMode, talking to a persona satisfies any active TravelToZone objective targeting them
    if (sandboxLocalMode_.load()) {
        for (const auto& q : quests_) {
            auto stIt = states_.find(q.id);
            if (stIt == states_.end() || stIt->second.status != QuestStatus::Active) continue;
            const QuestStageDef* stg = FindStageDef(q, stIt->second.currentStage);
            if (stg && stg->type == ObjectiveType::TravelToZone &&
                (stg->targetPersonaId.empty() || stg->targetPersonaId == personaId)) {
                stIt->second.progressCount = 1;
                if (const QuestStageDef* nextStg = FindNextStageDef(q, stIt->second.currentStage)) {
                    AdvanceQuestStage(q.id, nextStg->stageIndex,
                        "Sandbox arrival at " + (stg->targetZoneName.empty() ? persona->homeTown : stg->targetZoneName) + ".");
                }
            }
        }
    }

    std::string chosenQuestId;
    std::string chosenNodeId;
    bool openRewardImmediately = false;

    auto findNodeInQuest = [](const QuestDef& q, const std::string& nid) -> bool {
        return !nid.empty() && q.dialogueNodes.find(nid) != q.dialogueNodes.end();
    };

    auto findAnyRootNodeInQuest = [](const QuestDef& q) -> std::string {
        const std::string suffix = "_root";
        std::string best;
        for (const auto& kv : q.dialogueNodes) {
            if (kv.first.size() >= suffix.size() &&
                kv.first.compare(kv.first.size() - suffix.size(), suffix.size(), suffix) == 0) {
                if (best.empty() || kv.first < best) best = kv.first;
            }
        }
        return best;
    };

    auto pickRootNodeForQuest = [&](const QuestDef& q) -> std::string {
        if (findNodeInQuest(q, q.id + "_root")) return q.id + "_root";
        if (findNodeInQuest(q, persona->rootDialogueNodeId)) return persona->rootDialogueNodeId;
        std::string anyRoot = findAnyRootNodeInQuest(q);
        if (!anyRoot.empty()) return anyRoot;
        if (!q.dialogueNodes.empty()) return q.dialogueNodes.begin()->first;
        return {};
    };

    auto trySelectActiveQuest = [&](const QuestDef& q) -> bool {
        auto stIt = states_.find(q.id);
        if (stIt == states_.end() || stIt->second.status != QuestStatus::Active) return false;
        const QuestStageDef* stg = FindStageDef(q, stIt->second.currentStage);
        bool matchesTarget = (stg && stg->targetPersonaId == personaId);
        bool matchesGiver = (q.giverPersonaId == personaId);
        if (!matchesTarget && !matchesGiver) return false;

        // Check stage-specific node conventions first
        std::string stageSpecific1 = personaId + "_stage_" + std::to_string(stIt->second.currentStage);
        std::string stageSpecific2 = "stage_" + std::to_string(stIt->second.currentStage);
        if (findNodeInQuest(q, stageSpecific1)) {
            chosenQuestId = q.id;
            chosenNodeId = stageSpecific1;
            return true;
        }
        if (findNodeInQuest(q, stageSpecific2)) {
            chosenQuestId = q.id;
            chosenNodeId = stageSpecific2;
            return true;
        }
        if (stg && stg->type == ObjectiveType::ChooseReward &&
            !stIt->second.rewardClaimed && !q.rewardChoices.empty()) {
            chosenQuestId = q.id;
            openRewardImmediately = true;
            return true;
        }
        std::string rootNid = pickRootNodeForQuest(q);
        if (!rootNid.empty()) {
            chosenQuestId = q.id;
            chosenNodeId = rootNid;
            return true;
        }
        return false;
    };

    if (!overrideNodeId.empty()) {
        // Prefer active quest containing overrideNodeId, then any quest
        for (const auto& q : quests_) {
            auto stIt = states_.find(q.id);
            if (stIt != states_.end() && stIt->second.status == QuestStatus::Active &&
                findNodeInQuest(q, overrideNodeId)) {
                chosenQuestId = q.id;
                chosenNodeId = overrideNodeId;
                break;
            }
        }
        if (chosenNodeId.empty()) {
            for (const auto& q : quests_) {
                if (findNodeInQuest(q, overrideNodeId)) {
                    chosenQuestId = q.id;
                    chosenNodeId = overrideNodeId;
                    break;
                }
            }
        }
    }

    if (chosenNodeId.empty() && !openRewardImmediately) {
        // 1. Check Active quests — prioritize trackedQuestId_ first so an active radiant contract
        //    on a shared giver (e.g. Tomas) is never permanently shadowed by an active core chain!
        bool matched = false;
        if (!trackedQuestId_.empty()) {
            if (const QuestDef* tq = FindQuestDef(trackedQuestId_)) {
                matched = trySelectActiveQuest(*tq);
            }
        }
        if (!matched) {
            for (const auto& q : quests_) {
                if (q.id == trackedQuestId_) continue;
                if (trySelectActiveQuest(q)) break;
            }
        }
    }

    if (chosenNodeId.empty() && !openRewardImmediately) {
        // 2. Check Available quests given by this persona (tracked quest first)
        auto trySelectAvailable = [&](const QuestDef& q) -> bool {
            auto stIt = states_.find(q.id);
            if (stIt == states_.end() || stIt->second.status != QuestStatus::Available) return false;
            if (q.giverPersonaId != personaId) return false;
            std::string rootNid = pickRootNodeForQuest(q);
            if (!rootNid.empty()) {
                chosenQuestId = q.id;
                chosenNodeId = rootNid;
                return true;
            }
            return false;
        };

        bool matched = false;
        if (!trackedQuestId_.empty()) {
            if (const QuestDef* tq = FindQuestDef(trackedQuestId_)) {
                matched = trySelectAvailable(*tq);
            }
        }
        if (!matched) {
            for (const auto& q : quests_) {
                if (q.id == trackedQuestId_) continue;
                if (trySelectAvailable(q)) break;
            }
        }
    }

    if (chosenNodeId.empty() && !openRewardImmediately) {
        // 3. Fallback: any quest containing persona->rootDialogueNodeId
        for (const auto& q : quests_) {
            if (findNodeInQuest(q, persona->rootDialogueNodeId)) {
                chosenQuestId = q.id;
                chosenNodeId = persona->rootDialogueNodeId;
                break;
            }
        }
    }

    if (chosenNodeId.empty() && !openRewardImmediately) return;

    // Release any previously halted speaker before binding the new speaker
    if (IsValidPtr(dlgSpeakerNpc_)) {
#ifndef BEEPFP_HEADLESS_TEST
        if (!mock_.enabled && npcToPersona_.find(dlgSpeakerNpc_) != npcToPersona_.end()) {
            GetKenshi().SetStandingOrder(dlgSpeakerNpc_, 12 /* HOLD */, dlgSpeakerSavedHold_);
        }
#endif
        dlgSpeakerNpc_ = nullptr;
        dlgSpeakerSavedHold_ = false;
    }

    dlgOpen_ = true;
    dlgRewardMode_ = openRewardImmediately;
    dlgPersonaId_ = personaId;
    dlgQuestId_ = chosenQuestId;
    dlgNodeId_ = chosenNodeId;

    void* playerChar = nullptr;
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        auto& k = GetKenshi();
        playerChar = k.GetControlledCharacter();
        auto spIt = personaToNpc_.find(personaId);
        if (spIt != personaToNpc_.end() && IsValidPtr(spIt->second) &&
            !k.IsCharacterDead(spIt->second) && !k.IsCharacterUnconsciousOrDead(spIt->second)) {
            dlgSpeakerNpc_ = spIt->second;
            dlgSpeakerSavedHold_ = k.GetStandingOrder(dlgSpeakerNpc_, 12 /* HOLD */);
            k.SetStandingOrder(dlgSpeakerNpc_, 12 /* HOLD */, true);
            k.SetDirectMovement(dlgSpeakerNpc_, {0.0f, 0.0f, 0.0f}, 0.0f);
            if (IsValidPtr(playerChar)) {
                Vec3 pPos = k.GetCharacterPosition(playerChar);
                Vec3 nPos = k.GetCharacterPosition(dlgSpeakerNpc_);
                Vec3 toPlayer{pPos.x - nPos.x, 0.0f, pPos.z - nPos.z};
                if (toPlayer.LengthSq() > 0.04f) {
                    k.FaceDirection(dlgSpeakerNpc_, toPlayer.Normalized());
                }
            }
        }
    }
#endif
    {
        std::lock_guard<std::mutex> lock(snapMutex_);
        BuildDialogueStateLocked(playerChar);
    }
}

void QuestEngine::CloseDialogue() {
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled && IsValidPtr(dlgSpeakerNpc_)) {
        if (npcToPersona_.find(dlgSpeakerNpc_) != npcToPersona_.end()) {
            GetKenshi().SetStandingOrder(dlgSpeakerNpc_, 12 /* HOLD */, dlgSpeakerSavedHold_);
        }
    }
#endif
    dlgSpeakerNpc_ = nullptr;
    dlgSpeakerSavedHold_ = false;
    dlgOpen_ = false;
    dlgRewardMode_ = false;
    dlgPersonaId_.clear();
    dlgQuestId_.clear();
    dlgNodeId_.clear();
    {
        std::lock_guard<std::mutex> lock(snapMutex_);
        dlgSnap_ = {};
    }
}

bool QuestEngine::IsDialogueOpen() const {
    std::lock_guard<std::mutex> lock(snapMutex_);
    return dlgSnap_.open;
}

void QuestEngine::SelectDialogueOption(int optionIdx) {
    if (!dlgOpen_ || dlgRewardMode_) return;

    const QuestDef* q = FindQuestDef(dlgQuestId_);
    if (!q) {
        CloseDialogue();
        return;
    }
    auto nIt = q->dialogueNodes.find(dlgNodeId_);
    if (nIt == q->dialogueNodes.end()) {
        CloseDialogue();
        return;
    }
    const DialogueNode& node = nIt->second;
    if (optionIdx < 0 || static_cast<size_t>(optionIdx) >= node.options.size()) {
        return;
    }

    void* playerChar = nullptr;
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        playerChar = GetKenshi().GetControlledCharacter();
    }
#endif

    // Copy option fields before executing effects that could mutate state
    const DialogueOption opt = node.options[static_cast<size_t>(optionIdx)];
    if (!EvaluateCondition(opt.cond, playerChar)) {
        EmitFeed("Requirement not met: " + opt.tagLabel, 0xFF6666FFu);
        return;
    }

    const std::string prevPersonaId = dlgPersonaId_;
    const std::string prevQuestId = dlgQuestId_;

    ExecuteEffect(opt.effect, playerChar);

    if (opt.effect.openVanillaDialogue) {
        CloseDialogue();
#ifndef BEEPFP_HEADLESS_TEST
        if (!mock_.enabled && IsValidPtr(playerChar)) {
            auto pIt = personaToNpc_.find(prevPersonaId);
            if (pIt != personaToNpc_.end() && IsValidPtr(pIt->second)) {
                Vec3 npcPos = GetKenshi().GetCharacterPosition(pIt->second);
                GetKenshi().AddJob(playerChar, INTERACT_TASK_PLAYER_TALK_TO, pIt->second, false, false, npcPos);
            }
        }
#endif
        return;
    }

    if (opt.effect.openRewardPicker) {
        std::string rewardQid = !opt.effect.advanceQuestId.empty() ? opt.effect.advanceQuestId : prevQuestId;
        const QuestDef* rq = FindQuestDef(rewardQid);
        ActiveQuestState* rst = GetQuestState(rewardQid);
        if (rq && rst && !rq->rewardChoices.empty() && !rst->rewardClaimed) {
            dlgQuestId_ = rewardQid;
            dlgRewardMode_ = true;
            dlgOpen_ = true;
            {
                std::lock_guard<std::mutex> lock(snapMutex_);
                BuildDialogueStateLocked(playerChar);
            }
            return;
        }
    }

    if (!opt.nextNodeId.empty()) {
        // Resolve nextNodeId in current quest first, then across all quests
        const QuestDef* curQ = FindQuestDef(dlgQuestId_);
        if (curQ && curQ->dialogueNodes.find(opt.nextNodeId) != curQ->dialogueNodes.end()) {
            dlgNodeId_ = opt.nextNodeId;
        } else {
            bool found = false;
            for (const auto& candidateQ : quests_) {
                if (candidateQ.dialogueNodes.find(opt.nextNodeId) != candidateQ.dialogueNodes.end()) {
                    dlgQuestId_ = candidateQ.id;
                    dlgNodeId_ = opt.nextNodeId;
                    found = true;
                    break;
                }
            }
            if (!found) {
                CloseDialogue();
                return;
            }
        }
        {
            std::lock_guard<std::mutex> lock(snapMutex_);
            BuildDialogueStateLocked(playerChar);
        }
    } else {
        CloseDialogue();
    }
}

void QuestEngine::ClaimRewardChoice(int rewardIdx) {
    if (!dlgOpen_) return;

    const QuestDef* q = FindQuestDef(dlgQuestId_);
    ActiveQuestState* st = GetQuestState(dlgQuestId_);
    if (!q || !st) {
        CloseDialogue();
        return;
    }
    if (st->rewardClaimed) {
        CloseDialogue();
        return;
    }
    if (rewardIdx < 0 || static_cast<size_t>(rewardIdx) >= q->rewardChoices.size()) {
        return;
    }

    void* playerChar = nullptr;
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        playerChar = GetKenshi().GetControlledCharacter();
    }
#endif

    const RewardChoice rc = q->rewardChoices[static_cast<size_t>(rewardIdx)];
    st->rewardClaimed = true;
    st->chosenRewardTitle = rc.title;

    ExecuteReward(rc, playerChar);

    if (st->status != QuestStatus::Completed) {
        CompleteQuest(dlgQuestId_, "Reward claimed: " + rc.title);
    } else {
        st->journalLog.push_back("Reward claimed: " + rc.title);
    }

    CloseDialogue();
    PublishSnapshots(playerChar);
}

void QuestEngine::ExecuteEffect(const DialogueEffect& eff, void* playerChar) {
    const std::string targetQid = !eff.advanceQuestId.empty() ? eff.advanceQuestId : dlgQuestId_;

    // 1. Item / Satchel / Cats mutations
    if (!eff.consumeQuestItemId.empty()) {
        ConsumeQuestItem(eff.consumeQuestItemId);
    }
    if (!eff.consumeRealItemName.empty() && eff.consumeRealItemCount > 0) {
        if (ConsumeSquadItems(eff.consumeRealItemName.c_str(), eff.consumeRealItemCount)) {
            EmitFeed("Turned in " + std::to_string(eff.consumeRealItemCount) + "x " + eff.consumeRealItemName, 0xFF88DDFFu);
        }
    }
    if (eff.catsDelta != 0) {
        if (MutatePlayerCats(eff.catsDelta)) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%+d Cats", eff.catsDelta);
            EmitToast(NotifCat::Trade, buf);
            EmitFeed(buf, eff.catsDelta > 0 ? 0xFF44EEFFu : 0xFF88AAFFu);
        }
    }

    // 2. Grant quest satchel item
    if (!eff.giveQuestItemId.empty()) {
        GiveQuestItem(
            eff.giveQuestItemId,
            eff.giveQuestItemName.empty() ? eff.giveQuestItemId : eff.giveQuestItemName,
            eff.giveQuestItemDesc,
            targetQid);
    }

    // 3. Permanent skill grant
    if (eff.grantSkill != SKILL_STAT_COUNT && std::fabs(eff.grantSkillDelta) > 0.001f) {
        if (MutatePlayerSkill(playerChar, eff.grantSkill, eff.grantSkillDelta)) {
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%+.1f %s", eff.grantSkillDelta, SkillDisplayName(eff.grantSkill));
            EmitToast(NotifCat::XP, buf);
            EmitFeed(buf, 0xFF66FF88u);
        }
    }

    // 4. World-state flag
    if (!eff.setFlag.empty()) {
        SetWorldFlag(eff.setFlag, eff.setFlagValue);
    }

    // 5. Faction reputation & Alignment
    if (eff.repFaction != QuestFactionId::COUNT && eff.repDelta != 0) {
        ModifyFactionRep(eff.repFaction, eff.repDelta);
    }
    if (eff.alignmentDelta != 0) {
        ModifyAlignment(eff.alignmentDelta);
    }

    // 6. Quest state transitions
    if (!targetQid.empty()) {
        if (eff.startQuest) {
            StartQuest(targetQid);
        }
        if (eff.setQuestStage >= 0) {
            AdvanceQuestStage(targetQid, eff.setQuestStage, eff.outcomeSummary);
        }
        if (eff.completeQuest) {
            CompleteQuest(targetQid, eff.outcomeSummary);
        }
        if (eff.failQuest) {
            FailQuest(targetQid, eff.outcomeSummary);
        }
    }

    // 7. Real Kenshi world mutations
    if (!eff.startDuelPersonaId.empty()) {
        const QuestPersonaDef* dp = FindPersonaDef(eff.startDuelPersonaId);
        const std::string oppName = dp ? dp->displayName : eff.startDuelPersonaId;
        void* opponentNpc = nullptr;
        bool opponentNearby = true;

        auto pIt = personaToNpc_.find(eff.startDuelPersonaId);
        if (pIt != personaToNpc_.end()) {
            opponentNpc = pIt->second;
        }

#ifndef BEEPFP_HEADLESS_TEST
        if (!mock_.enabled && IsValidPtr(playerChar)) {
            auto& k = GetKenshi();
            Vec3 pPos = k.GetCharacterPosition(playerChar);
            constexpr float kMaxDuelStartDist = 95.0f; // 9.5m — opponent must actually be present!
            auto isLiveNear = [&](void* npc) -> bool {
                if (!IsValidPtr(npc) || k.IsCharacterDead(npc)) return false;
                Vec3 nPos = k.GetCharacterPosition(npc);
                return nPos.IsFinite() && (nPos - pPos).Length() <= kMaxDuelStartDist;
            };

            if (!isLiveNear(opponentNpc)) {
                // Only bind a nearby bystander if the target persona actually belongs in this town/zone!
                std::string curTown = k.GetCharacterTownName(playerChar);
                bool townMatches = !dp || dp->homeTown.empty() ||
                                   ContainsCI(dp->homeTown, "Any") ||
                                   (!curTown.empty() && ContainsCI(curTown, dp->homeTown)) ||
                                   sandboxLocalMode_.load() ||
                                   GetDevRange().IsActive() || GetDevRange().IsInDevRoom();
                opponentNpc = nullptr;
                if (townMatches) {
                    auto nearChars = k.GetNearbyCharacters(pPos, 65.0f, playerChar);
                    float bestD = 1e9f;
                    for (void* c : nearChars) {
                        if (!IsValidPtr(c) || k.IsPlayerCharacter(c) || k.IsCharacterDead(c) || !k.IsCharacterHuman(c)) continue;
                        if (npcToPersona_.find(c) != npcToPersona_.end()) continue;
                        if (k.IsCharacterUnconsciousOrDead(c)) continue;
                        float d = (k.GetCharacterPosition(c) - pPos).Length();
                        if (d < bestD) { bestD = d; opponentNpc = c; }
                    }
                    if (IsValidPtr(opponentNpc)) {
                        // Rebind persona cleanly to the nearby live rival!
                        auto oldIt = personaToNpc_.find(eff.startDuelPersonaId);
                        if (oldIt != personaToNpc_.end()) npcToPersona_.erase(oldIt->second);
                        personaToNpc_[eff.startDuelPersonaId] = opponentNpc;
                        npcToPersona_[opponentNpc] = eff.startDuelPersonaId;
                    }
                }
            }
            opponentNearby = isLiveNear(opponentNpc);
        }
#endif

        if (!opponentNearby) {
            // Never launch a phantom duel with an absent NPC across the map — track & guide the player!
            if (!targetQid.empty()) {
                trackedQuestId_ = targetQid;
            }
            EmitToast(NotifCat::Discovery, oppName + " isn't here — follow your compass to confront them!");
            EmitFeed("TRACKING: Locate " + oppName + " to duel", 0xFFE8C87Au);
        } else {
            duel_ = {};
            duel_.active = true;
            duel_.personaId = eff.startDuelPersonaId;
            duel_.questId = targetQid;
            duel_.opponentName = oppName;
            duel_.opponentStartHp = 100.0f;
            duel_.opponentHpFrac = 1.0f;
            duel_.playerHpFrac = 1.0f;
            duel_.opponentPtr = opponentNpc;

#ifndef BEEPFP_HEADLESS_TEST
            if (!mock_.enabled && IsValidPtr(duel_.opponentPtr)) {
                auto& k = GetKenshi();
                // Release dialogue HOLD immediately if dueling the speaker!
                if (dlgSpeakerNpc_ == duel_.opponentPtr) {
                    k.SetStandingOrder(dlgSpeakerNpc_, 12 /* HOLD */, false);
                    dlgSpeakerNpc_ = nullptr;
                    dlgSpeakerSavedHold_ = false;
                }
                k.HealCharacterFull(duel_.opponentPtr);
                k.SetNpcDuelMode(duel_.opponentPtr, true);
                duel_.opponentHpFrac = ComputeCharHpFrac(duel_.opponentPtr);
            }
#endif
            EmitToast(NotifCat::Combat, "HONOR DUEL BEGUN vs " + duel_.opponentName + "!");
            EmitFeed("DUEL STARTED vs " + duel_.opponentName, 0xFF4488FFu);
            EmitChime(true);
        }
    }

    if (!eff.freeSlavePersonaId.empty()) {
        SetWorldFlag("freed_" + eff.freeSlavePersonaId, 1);
#ifndef BEEPFP_HEADLESS_TEST
        if (!mock_.enabled) {
            auto pIt = personaToNpc_.find(eff.freeSlavePersonaId);
            if (pIt != personaToNpc_.end() && IsValidPtr(pIt->second)) {
                GetKenshi().FreeNpcFromSlavery(pIt->second);
                GetKenshi().HealCharacterFull(pIt->second);
            }
        }
#endif
        EmitToast(NotifCat::Discovery, "CAPTIVE LIBERATED!");
        EmitChime(true);
    }

    if (!eff.recruitPersonaId.empty()) {
        SetWorldFlag("recruited_" + eff.recruitPersonaId, 1);
        if (mock_.enabled) {
            mock_.recruitedCount++;
        }
#ifndef BEEPFP_HEADLESS_TEST
        else {
            auto pIt = personaToNpc_.find(eff.recruitPersonaId);
            if (pIt != personaToNpc_.end() && IsValidPtr(pIt->second)) {
                void* npc = pIt->second;
                if (GetKenshi().RecruitCharacterToSquad(npc)) {
                    npcToPersona_.erase(npc);
                    observedEnslavedNpcs_.erase(npc);
                    personaToNpc_.erase(pIt);
                    g_captiveStartPos.erase(npc);
                }
            }
        }
#endif
        const QuestPersonaDef* rp = FindPersonaDef(eff.recruitPersonaId);
        EmitToast(NotifCat::Discovery, "COMPANION JOINED SQUAD: " + (rp ? rp->displayName : eff.recruitPersonaId));
        EmitChime(true);
    }

    if (eff.transferBuildingDeed) {
        if (mock_.enabled) {
            mock_.buildingsOwned++;
            SetWorldFlag("owns_deeded_building", 1);
        }
#ifndef BEEPFP_HEADLESS_TEST
        else if (IsValidPtr(playerChar)) {
            std::string bName;
            Vec3 pos = GetKenshi().GetCharacterPosition(playerChar);
            if (GetKenshi().TransferNearestBuildingToPlayer(pos, 650.0f, bName)) {
                SetWorldFlag("owns_deeded_building", 1);
                EmitToast(NotifCat::Discovery, "BUILDING OWNERSHIP GRANTED: " + bName);
                EmitFeed("BUILDING DEED: " + bName, 0xFF44EEAAu);
            } else {
                EmitToast(NotifCat::Trade, "Building Deed registered — no unclaimed building within 65m.");
            }
        }
#endif
        EmitChime(true);
    }

    if (!eff.claimTownId.empty()) {
        bool isPlayer = (eff.claimTownFaction == QuestFactionId::COUNT);
        SetTownController(eff.claimTownId,
                          isPlayer ? QuestFactionId::BorderFreeholders : eff.claimTownFaction,
                          isPlayer);
    }

    if (!eff.scheduleEventId.empty()) {
        ScheduledWorldEvent ev;
        ev.id = eff.scheduleEventId;
        ev.title = !eff.outcomeSummary.empty() ? eff.outcomeSummary : eff.scheduleEventId;
        ev.description = "The wasteland reacts to your decision.";
        ev.triggerAtGameHour = gameClockHours_ + std::max(0.25, static_cast<double>(eff.scheduleDelayHours));
        ev.fired = false;
        ev.faction = eff.repFaction;
        ev.setFlag = "event_fired_" + eff.scheduleEventId;
        ScheduleWorldEvent(ev);
    }
}

void QuestEngine::ExecuteReward(const RewardChoice& rc, void* playerChar) {
    switch (rc.kind) {
        case RewardKind::Cats: {
            if (rc.amount != 0) {
                MutatePlayerCats(rc.amount);
                EmitToast(NotifCat::Trade, "REWARD: +" + std::to_string(rc.amount) + " Cats");
                EmitFeed("REWARD: +" + std::to_string(rc.amount) + " Cats", 0xFF44EEFFu);
            }
            break;
        }
        case RewardKind::SkillUpgrade: {
            if (rc.skillStat != SKILL_STAT_COUNT && std::fabs(rc.skillDelta) > 0.001f) {
                MutatePlayerSkill(playerChar, rc.skillStat, rc.skillDelta);
            }
            if (rc.skillStat2 != SKILL_STAT_COUNT && std::fabs(rc.skillDelta2) > 0.001f) {
                MutatePlayerSkill(playerChar, rc.skillStat2, rc.skillDelta2);
            }
            EmitToast(NotifCat::XP, "REWARD: " + rc.title);
            EmitFeed("SKILL TRAINING: " + rc.title, 0xFF66FF88u);
            break;
        }
        case RewardKind::WeaponForgeUpgrade: {
            if (mock_.enabled) {
                mock_.weaponForges++;
            }
#ifndef BEEPFP_HEADLESS_TEST
            else if (IsValidPtr(playerChar)) {
                std::string wName;
                if (GetKenshi().UpgradeEquippedWeaponStats(playerChar, rc.cutBonus, rc.bluntBonus, wName)) {
                    EmitToast(NotifCat::Discovery, "MASTER-FORGED: " + wName);
                    EmitFeed("WEAPON FORGED: " + wName, 0xFF44CCFFu);
                } else {
                    MutatePlayerSkill(playerChar, SKILL_MARTIAL_ARTS, 3.0f);
                    EmitToast(NotifCat::XP, "NO WEAPON EQUIPPED: +3.0 Martial Arts instead!");
                }
            }
#endif
            if (rc.amount > 0) {
                MutatePlayerCats(rc.amount);
            }
            break;
        }
        case RewardKind::RecruitCompanion: {
            if (mock_.enabled) {
                mock_.recruitedCount++;
            }
#ifndef BEEPFP_HEADLESS_TEST
            else if (!rc.companionPersonaId.empty()) {
                auto pIt = personaToNpc_.find(rc.companionPersonaId);
                if (pIt != personaToNpc_.end() && IsValidPtr(pIt->second)) {
                    void* npc = pIt->second;
                    if (GetKenshi().RecruitCharacterToSquad(npc)) {
                        npcToPersona_.erase(npc);
                        personaToNpc_.erase(pIt);
                        g_captiveStartPos.erase(npc);
                    }
                }
            }
#endif
            if (!rc.companionPersonaId.empty()) {
                SetWorldFlag("recruited_" + rc.companionPersonaId, 1);
            }
            EmitToast(NotifCat::Discovery, "COMPANION RECRUITED: " + rc.title);
            EmitFeed("NEW SQUADMATE: " + rc.title, 0xFF66FFAAu);
            break;
        }
        case RewardKind::BuildingOwnershipDeed: {
            if (mock_.enabled) {
                mock_.buildingsOwned++;
            }
#ifndef BEEPFP_HEADLESS_TEST
            else if (IsValidPtr(playerChar)) {
                std::string bName;
                Vec3 pos = GetKenshi().GetCharacterPosition(playerChar);
                if (GetKenshi().TransferNearestBuildingToPlayer(pos, 650.0f, bName)) {
                    EmitToast(NotifCat::Discovery, "OWNERSHIP DEED: " + bName + " is now yours!");
                    EmitFeed("BUILDING OWNED: " + bName, 0xFF55EEAAu);
                } else {
                    int stipend = (rc.amount > 0) ? rc.amount : 4000;
                    MutatePlayerCats(stipend);
                    EmitToast(NotifCat::Trade, "No unclaimed building nearby — +" + std::to_string(stipend) + " Cats deed stipend!");
                }
            }
#endif
            if (!rc.townId.empty()) {
                SetTownController(rc.townId, rc.faction, true);
            }
            SetWorldFlag("owns_deeded_building", 1);
            break;
        }
        case RewardKind::QuestRelicItem: {
            if (!rc.relicItemId.empty()) {
                GiveQuestItem(rc.relicItemId,
                              rc.relicItemName.empty() ? rc.title : rc.relicItemName,
                              rc.description,
                              dlgQuestId_);
            }
            break;
        }
        case RewardKind::FactionReputation: {
            if (rc.amount != 0 && rc.faction != QuestFactionId::COUNT) {
                ModifyFactionRep(rc.faction, rc.amount);
            }
            break;
        }
    }

    // Secondary accompanying bonuses on any reward choice
    if (rc.kind != RewardKind::Cats &&
        rc.kind != RewardKind::FactionReputation &&
        rc.kind != RewardKind::WeaponForgeUpgrade &&
        rc.kind != RewardKind::BuildingOwnershipDeed &&
        rc.amount > 0) {
        MutatePlayerCats(rc.amount);
    }
    if (rc.factionRep != 0 && rc.faction != QuestFactionId::COUNT) {
        ModifyFactionRep(rc.faction, rc.factionRep);
    }
    if (rc.paragonDelta != 0) {
        ModifyAlignment(rc.paragonDelta);
    }
    if (!rc.setsFlag.empty()) {
        SetWorldFlag(rc.setsFlag, 1);
    }
    if (rc.kind != RewardKind::QuestRelicItem && !rc.relicItemId.empty()) {
        GiveQuestItem(rc.relicItemId,
                      rc.relicItemName.empty() ? rc.title : rc.relicItemName,
                      rc.description,
                      dlgQuestId_);
    }
    if (rc.kind != RewardKind::SkillUpgrade &&
        rc.skillStat != SKILL_STAT_COUNT && std::fabs(rc.skillDelta) > 0.001f) {
        MutatePlayerSkill(playerChar, rc.skillStat, rc.skillDelta);
    }

    EmitChime(true);
}

// ============================================================================
// Condition Evaluation
// ============================================================================
bool QuestEngine::EvaluateCondition(const DialogueCondition& cond, void* playerChar) const {
#ifndef BEEPFP_HEADLESS_TEST
    if (!playerChar && !mock_.enabled) {
        playerChar = GetKenshi().GetControlledCharacter();
    }
#endif

    if (cond.reqSkill != SKILL_STAT_COUNT &&
        static_cast<int>(cond.reqSkill) >= 0 &&
        static_cast<int>(cond.reqSkill) < static_cast<int>(SKILL_STAT_COUNT) &&
        cond.reqSkillLevel > 0) {
        float lvl = QueryPlayerSkill(playerChar, cond.reqSkill);
        if (lvl + 0.001f < static_cast<float>(cond.reqSkillLevel)) return false;
    }

    if (cond.reqCats > 0) {
        if (QueryPlayerCats(playerChar) < cond.reqCats) return false;
    }

    if (!cond.reqRealItemName.empty() && cond.reqRealItemCount > 0) {
        if (QuerySquadItemCount(cond.reqRealItemName.c_str()) < cond.reqRealItemCount) return false;
    }

    if (!cond.reqQuestItemId.empty()) {
        if (!HasQuestItem(cond.reqQuestItemId)) return false;
    }

    if (!cond.reqFlag.empty()) {
        int fv = GetWorldFlag(cond.reqFlag);
        if (fv < cond.reqFlagMin) {
            if (!(cond.reqFlagMin <= 1 && fv == 0 && HasQuestItem(cond.reqFlag))) {
                return false;
            }
        }
    }

    if (!cond.forbidFlag.empty()) {
        if (GetWorldFlag(cond.forbidFlag) != 0) return false;
    }

    if (cond.reqParagonMin > -9000) {
        if (alignmentScore_ < cond.reqParagonMin) return false;
    }

    if (cond.reqRenegadeMax < 9000) {
        if (alignmentScore_ > cond.reqRenegadeMax) return false;
    }

    if (cond.reqFaction != QuestFactionId::COUNT && cond.reqFactionRep > -900) {
        if (GetFactionRep(cond.reqFaction) < cond.reqFactionRep) return false;
    }

    if (cond.timeStartHour >= 0 && cond.timeEndHour >= 0) {
        if (!IsTimeInWindow(cond.timeStartHour, cond.timeEndHour)) return false;
    }

    return true;
}

// ============================================================================
// Quest State Machine & Radiant Board
// ============================================================================
void QuestEngine::SetJournalOpen(bool open) {
    journalOpen_.store(open);
}

void QuestEngine::SetTrackedQuest(const std::string& questId) {
    if (questId.empty() || FindQuestDef(questId) != nullptr) {
        trackedQuestId_ = questId;
    }
}

void QuestEngine::AcceptRadiantContract(const std::string& questId) {
    if (!FindQuestDef(questId)) return;
    if (StartQuest(questId)) {
        SetTrackedQuest(questId);
    }
}

void QuestEngine::RefreshRadiantBoard() {
    // Keep all non-radiant quests AND any currently Active radiant contracts
    std::vector<QuestDef> kept;
    kept.reserve(quests_.size());
    int availableRadiants = 0;

    for (auto& q : quests_) {
        if (!q.isRadiant) {
            kept.push_back(std::move(q));
            continue;
        }
        auto stIt = states_.find(q.id);
        bool keepActive = (stIt != states_.end() && stIt->second.status == QuestStatus::Active);
        if (keepActive) {
            kept.push_back(std::move(q));
        } else {
            states_.erase(q.id);
            radiantMeta_.erase(q.id);
        }
    }
    quests_.swap(kept);

    // Estimate average player skill level for contract scaling
    void* playerChar = nullptr;
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) playerChar = GetKenshi().GetControlledCharacter();
#endif
    float avg = (QueryPlayerSkill(playerChar, SKILL_MELEE_ATTACK) +
                 QueryPlayerSkill(playerChar, SKILL_MARTIAL_ARTS) +
                 QueryPlayerSkill(playerChar, SKILL_TOUGHNESS) +
                 QueryPlayerSkill(playerChar, SKILL_ATHLETICS)) * 0.25f;
    int avgLvl = std::clamp(static_cast<int>(std::round(avg)), 5, 80);

    int guard = 0;
    while (availableRadiants < 4 && guard < 16) {
        ++guard;
        const uint32_t seedBefore = radiantSeed_;
        const int serial = ++radiantCounter_;
        QuestDef rq = GenerateRadiantContract(radiantSeed_, serial, avgLvl);
        rq.isRadiant = true;
        if (rq.id.empty() || states_.find(rq.id) != states_.end()) continue;

        ActiveQuestState st;
        st.questId = rq.id;
        st.status = QuestStatus::Available;
        st.currentStage = rq.stages.empty() ? 0 : rq.stages[0].stageIndex;
        st.progressCount = 0;
        st.progressMax = (!rq.stages.empty() && rq.stages[0].reqItemCount > 0)
            ? rq.stages[0].reqItemCount
            : 1;
        states_[rq.id] = std::move(st);
        radiantMeta_[rq.id] = {serial, seedBefore, avgLvl};
        quests_.push_back(std::move(rq));
        ++availableRadiants;
    }

    EmitToast(NotifCat::Trade, "Radiant Contract Board refreshed (4 new contracts).");
}

bool QuestEngine::StartQuest(const std::string& questId) {
    const QuestDef* q = FindQuestDef(questId);
    ActiveQuestState* st = GetQuestState(questId);
    if (!q || !st) return false;
    if (st->status == QuestStatus::Active || st->status == QuestStatus::Completed) return false;

    st->status = QuestStatus::Active;
    st->startedGameHour = gameClockHours_;
    st->progressCount = 0;
    st->progressMax = 1;
    st->stageDeadlineHour = -1.0;

    if (!q->stages.empty()) {
        const QuestStageDef& s0 = q->stages[0];
        st->currentStage = s0.stageIndex;
        if (s0.reqItemCount > 0) st->progressMax = s0.reqItemCount;
        if (s0.deadlineHours > 0.0f) {
            st->stageDeadlineHour = gameClockHours_ + static_cast<double>(s0.deadlineHours);
        }
        st->journalLog.push_back("Started: " + s0.objectiveText);
    } else {
        st->currentStage = 0;
        st->journalLog.push_back("Started: " + q->title);
    }

    trackedQuestId_ = questId;
    EmitToast(NotifCat::Discovery, "QUEST STARTED: " + q->title);
    EmitFeed("QUEST STARTED: " + q->title, 0xFF44DDFFu);
    EmitChime(true);
    return true;
}

bool QuestEngine::AdvanceQuestStage(const std::string& questId, int newStage, const std::string& note) {
    const QuestDef* q = FindQuestDef(questId);
    ActiveQuestState* st = GetQuestState(questId);
    if (!q || !st) return false;
    if (st->status == QuestStatus::Completed || st->status == QuestStatus::Failed) return false;

    const QuestStageDef* stageDef = FindStageDef(*q, newStage);
    if (!stageDef) return false;

    if (st->status != QuestStatus::Active) {
        st->status = QuestStatus::Active;
        st->startedGameHour = gameClockHours_;
    }

    st->currentStage = stageDef->stageIndex;
    st->progressCount = 0;
    st->progressMax = (stageDef->reqItemCount > 0) ? stageDef->reqItemCount : 1;
    if (stageDef->deadlineHours > 0.0f) {
        st->stageDeadlineHour = gameClockHours_ + static_cast<double>(stageDef->deadlineHours);
    } else {
        st->stageDeadlineHour = -1.0;
    }

    if (!note.empty()) {
        st->journalLog.push_back(note);
    } else if (!stageDef->objectiveText.empty()) {
        st->journalLog.push_back(stageDef->title + ": " + stageDef->objectiveText);
    }

    EmitToast(NotifCat::Discovery, "OBJECTIVE UPDATED: " + stageDef->title);
    EmitFeed("QUEST STAGE: " + stageDef->title, 0xFF66EEFFu);
    EmitChime(false);
    return true;
}

bool QuestEngine::CompleteQuest(const std::string& questId, const std::string& outcome) {
    const QuestDef* q = FindQuestDef(questId);
    ActiveQuestState* st = GetQuestState(questId);
    if (!q || !st) return false;
    if (st->status == QuestStatus::Completed) return false;

    st->status = QuestStatus::Completed;
    st->stageDeadlineHour = -1.0;
    st->progressCount = st->progressMax;
    if (!outcome.empty()) {
        st->outcomeNotes = outcome;
        st->journalLog.push_back("Completed: " + outcome);
    } else {
        st->journalLog.push_back("Quest Completed.");
    }

    SetWorldFlag("completed_" + questId, 1);

    // Auto-switch tracked quest to another Active quest if one exists
    if (trackedQuestId_ == questId) {
        trackedQuestId_.clear();
        for (const auto& other : quests_) {
            auto oIt = states_.find(other.id);
            if (oIt != states_.end() && oIt->second.status == QuestStatus::Active) {
                trackedQuestId_ = other.id;
                break;
            }
        }
    }

    EmitToast(NotifCat::Discovery, "QUEST COMPLETED: " + q->title);
    EmitFeed("QUEST COMPLETED: " + q->title, 0xFF44FF88u);
    EmitChime(true);

#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        SaveStateToFile("BeepFP_quests.sav");
    }
#endif
    return true;
}

bool QuestEngine::FailQuest(const std::string& questId, const std::string& reason) {
    const QuestDef* q = FindQuestDef(questId);
    ActiveQuestState* st = GetQuestState(questId);
    if (!q || !st) return false;
    if (st->status == QuestStatus::Failed || st->status == QuestStatus::Completed) return false;

    st->status = QuestStatus::Failed;
    st->stageDeadlineHour = -1.0;
    if (!reason.empty()) {
        st->outcomeNotes = reason;
        st->journalLog.push_back("Failed: " + reason);
    } else {
        st->journalLog.push_back("Quest Failed.");
    }

    SetWorldFlag("failed_" + questId, 1);

    EmitToast(NotifCat::Crime, "QUEST FAILED: " + q->title + (reason.empty() ? "" : (" — " + reason)));
    EmitFeed("QUEST FAILED: " + q->title, 0xFF5555FFu);
    return true;
}

void QuestEngine::ScheduleWorldEvent(const ScheduledWorldEvent& ev) {
    if (ev.id.empty()) return;
    for (auto& existing : scheduledEvents_) {
        if (!existing.fired && existing.id == ev.id) {
            existing = ev;
            return;
        }
    }
    scheduledEvents_.push_back(ev);
}

// ============================================================================
// World-State, Clock, Factions, Alignment & Satchel
// ============================================================================
void QuestEngine::AdvanceGameClockHours(double deltaHours) {
    if (!std::isfinite(deltaHours) || deltaHours <= 0.0) return;
    if (!std::isfinite(gameClockHours_) || gameClockHours_ < 0.0) gameClockHours_ = 0.0;
    gameClockHours_ = std::min(gameClockHours_ + deltaHours, 1e12);
    TickScheduledEvents();

    void* playerChar = nullptr;
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) playerChar = GetKenshi().GetControlledCharacter();
#endif
    TickTownDiscovery(playerChar);
    TickActiveObjectives(playerChar, 0.0f);
    PublishSnapshots(playerChar);
}

bool QuestEngine::IsTimeInWindow(int startHour, int endHour) const {
    if (startHour < 0 || endHour < 0) return true;
    int s = ((startHour % 24) + 24) % 24;
    int e = ((endHour % 24) + 24) % 24;
    int h = GetCurrentHourOfDay();

    if (s <= e) {
        return (h >= s && h <= e);
    }
    // Midnight wrap-around (e.g. 22..5)
    return (h >= s || h <= e);
}

int QuestEngine::GetWorldFlag(const std::string& key) const {
    auto it = worldFlags_.find(key);
    return (it != worldFlags_.end()) ? it->second : 0;
}

void QuestEngine::SetWorldFlag(const std::string& key, int val) {
    if (key.empty()) return;
    worldFlags_[key] = val;
}

int QuestEngine::GetFactionRep(QuestFactionId fac) const {
    int idx = static_cast<int>(fac);
    if (idx < 0 || idx >= static_cast<int>(QuestFactionId::COUNT)) return 0;
    return factionRep_[idx];
}

void QuestEngine::ModifyFactionRep(QuestFactionId fac, int delta) {
    int idx = static_cast<int>(fac);
    if (idx < 0 || idx >= static_cast<int>(QuestFactionId::COUNT) || delta == 0) return;
    factionRep_[idx] = std::clamp(factionRep_[idx] + delta, -100, 100);

    char buf[128];
    std::snprintf(buf, sizeof(buf), "%s %+d (%s)",
                  GetFactionName(fac), delta, GetFactionStandingLabel(factionRep_[idx]));
    EmitToast(delta > 0 ? NotifCat::Discovery : NotifCat::Crime, buf);
    EmitFeed(buf, delta > 0 ? 0xFF66EEAAu : 0xFF6666FFu);
}

const char* QuestEngine::GetFactionName(QuestFactionId fac) {
    switch (fac) {
        case QuestFactionId::BorderFreeholders: return "Border Freeholders";
        case QuestFactionId::ShekWarriors:      return "Shek Warriors";
        case QuestFactionId::AntiSlavers:       return "Anti-Slavers";
        case QuestFactionId::TradersGuild:      return "Traders Guild";
        case QuestFactionId::TechHunters:       return "Tech Hunters";
        case QuestFactionId::SwampSyndicate:    return "Swamp Syndicate";
        case QuestFactionId::IronVanguard:      return "The Iron Vanguard";
        case QuestFactionId::AshbornOrder:      return "Order of the Ashborn";
        case QuestFactionId::RedSandsCorsairs:  return "Red Sands Corsairs";
        case QuestFactionId::HiveExiles:        return "The Unbound Hive";
        case QuestFactionId::GildedConclave:    return "The Gilded Conclave";
        case QuestFactionId::VerdantCovenant:   return "The Verdant Covenant";
        default:                                return "Independent";
    }
}

void QuestEngine::PopulateAllWorldContent() {
    PopulateChroniclesContent(personas_, quests_);
    for (auto& q : quests_) {
        if (q.sagaName.empty()) q.sagaName = "Core Chronicles";
        if (q.regionName.empty()) q.regionName = "Kenshi Continent";
    }
    PopulateSaga1_IronVanguard(personas_, quests_);
    PopulateSaga2_AshbornOrder(personas_, quests_);
    PopulateSaga3_RedSandsCorsairs(personas_, quests_);
    PopulateSaga4_UnboundHive(personas_, quests_);
    PopulateSaga5_GildedConclave(personas_, quests_);
    PopulateSaga6_VerdantCovenant(personas_, quests_);
    PopulateSaga7_Borderlands(personas_, quests_);
    PopulateSaga8_SaltboneSlaverWars(personas_, quests_);
    PopulateSaga9_KilnOfAncients(personas_, quests_);
    PopulateSaga10_CrimsonLegends(personas_, quests_);
}

void QuestEngine::InitFrontierTowns() {
    towns_ = BuildDefaultFrontierTowns();
}

FrontierTownDef* QuestEngine::FindTown(const std::string& townId) {
    for (auto& t : towns_) {
        if (t.id == townId) return &t;
    }
    return nullptr;
}

bool QuestEngine::SetTownController(const std::string& townId, QuestFactionId newFac, bool playerOwned) {
    FrontierTownDef* t = FindTown(townId);
    if (!t) return false;
    t->discovered = true;
    if (t->playerOwned && !playerOwned) {
        // Preserve player sovereignty — never silently strip ownership when another saga chain resolves here!
        t->playerOwned = true;
        SetWorldFlag("town_owned_" + townId, 1);
        return true;
    }
    t->playerOwned = playerOwned;
    if (newFac != QuestFactionId::COUNT) {
        t->controllerFaction = newFac;
    }
    if (playerOwned && t->prosperity < 4) {
        t->prosperity = std::min(4, t->prosperity + 1);
    }
    SetWorldFlag("town_owned_" + townId, playerOwned ? 1 : 0);
    std::string msg = playerOwned
        ? ("TOWN CLAIMED: " + t->name + " is now under YOUR banner!")
        : (t->name + " sovereignty shifted -> " + GetFactionName(t->controllerFaction));
    EmitToast(NotifCat::Discovery, msg);
    EmitFeed(msg, 0xFF55FFCCu);
    EmitChime(true);
    return true;
}

void QuestEngine::SetCustomWaypoint(const std::string& label, const Vec3& worldPos) {
    customWaypointActive_ = true;
    customWaypointLabel_ = label;
    customWaypointPos_ = worldPos;
    EmitFeed("GPS WAYPOINT SET: " + label, 0xFF88EEFFu);
}

void QuestEngine::ClearCustomWaypoint() {
    customWaypointActive_ = false;
    customWaypointLabel_.clear();
}

void QuestEngine::QueueSetTownWaypoint(const std::string& townId) {
    std::lock_guard<std::mutex> lk(queueMutex_);
    pendingTownWaypoint_ = townId;
}

void QuestEngine::TickTownDiscovery(void* playerChar) {
    (void)playerChar;
    Vec3 pPos{};
    if (mock_.enabled) {
        pPos = mock_.pos;
    }
#ifndef BEEPFP_HEADLESS_TEST
    else if (IsValidPtr(playerChar)) {
        pPos = GetKenshi().GetCharacterPosition(playerChar);
    }
#endif
    else {
        return;
    }
    if (!pPos.IsFinite()) return;

    for (auto& t : towns_) {
        if (t.discovered) continue;
        float dx = pPos.x - t.worldPos.x;
        float dz = pPos.z - t.worldPos.z;
        if (dx * dx + dz * dz <= 1800.0f * 1800.0f) {
            t.discovered = true;
            SetWorldFlag("discovered_" + t.id, 1);
            EmitToast(NotifCat::Discovery, std::string(t.isNewTown ? "NEW FRONTIER TOWN DISCOVERED: " : "DISCOVERED: ") + t.name);
            EmitFeed("DISCOVERED: " + t.name + " (" + t.region + ")", 0xFF66EEFFu);
            EmitChime(false);
        }
    }
}

const char* QuestEngine::GetFactionStandingLabel(int rep) {
    if (rep >= 75)  return "Idolized";
    if (rep >= 40)  return "Allied";
    if (rep >= 15)  return "Liked";
    if (rep > -15)  return "Neutral";
    if (rep > -40)  return "Shunned";
    if (rep > -75)  return "Vilified";
    return "Blood Enemy";
}

const char* QuestEngine::GetAlignmentTitle(int score) {
    if (score >= 60)  return "Paragon Liberator";
    if (score >= 20)  return "Wasteland Protector";
    if (score > -20)  return "Drifter Pragmatist";
    if (score > -60)  return "Ruthless Opportunist";
    return "Apex Warlord";
}

void QuestEngine::ModifyAlignment(int delta) {
    if (delta == 0) return;
    alignmentScore_ = std::clamp(alignmentScore_ + delta, -100, 100);
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s %+d (%s)",
                  delta > 0 ? "Paragon" : "Renegade",
                  delta,
                  GetAlignmentTitle(alignmentScore_));
    EmitFeed(buf, delta > 0 ? 0xFFFFCC66u : 0xFF6666FFu);
}

bool QuestEngine::HasQuestItem(const std::string& itemId) const {
    if (itemId.empty()) return false;
    for (const auto& it : satchel_) {
        if (it.id == itemId && it.quantity > 0) return true;
    }
    return false;
}

void QuestEngine::GiveQuestItem(const std::string& itemId, const std::string& name,
                                const std::string& desc, const std::string& originQuest) {
    if (itemId.empty()) return;
    for (auto& it : satchel_) {
        if (it.id == itemId) {
            it.quantity += 1;
            if (!name.empty()) it.name = name;
            if (!desc.empty()) it.description = desc;
            EmitToast(NotifCat::Discovery, "QUEST RELIC: " + it.name);
            EmitChime(false);
            return;
        }
    }
    QuestSatchelItem item;
    item.id = itemId;
    item.name = name.empty() ? itemId : name;
    item.description = desc;
    item.originQuest = originQuest;
    item.quantity = 1;
    satchel_.push_back(item);
    EmitToast(NotifCat::Discovery, "QUEST RELIC ACQUIRED: " + item.name);
    EmitFeed("RELIC: " + item.name, 0xFFEE88FFu);
    EmitChime(false);
}

bool QuestEngine::ConsumeQuestItem(const std::string& itemId) {
    if (itemId.empty()) return false;
    for (auto it = satchel_.begin(); it != satchel_.end(); ++it) {
        if (it->id == itemId && it->quantity > 0) {
            it->quantity -= 1;
            if (it->quantity <= 0) {
                satchel_.erase(it);
            }
            return true;
        }
    }
    return false;
}

const QuestDef* QuestEngine::FindQuestDef(const std::string& questId) const {
    for (const auto& q : quests_) {
        if (q.id == questId) return &q;
    }
    return nullptr;
}

const QuestPersonaDef* QuestEngine::FindPersonaDef(const std::string& personaId) const {
    for (const auto& p : personas_) {
        if (p.id == personaId) return &p;
    }
    return nullptr;
}

ActiveQuestState* QuestEngine::GetQuestState(const std::string& questId) {
    auto it = states_.find(questId);
    return (it != states_.end()) ? &it->second : nullptr;
}

const ActiveQuestState* QuestEngine::GetQuestState(const std::string& questId) const {
    auto it = states_.find(questId);
    return (it != states_.end()) ? &it->second : nullptr;
}

// ============================================================================
// Runtime / Headless Query & Mutation Helpers
// ============================================================================
int QuestEngine::QueryPlayerCats(void* playerChar) const {
    (void)playerChar;
#ifdef BEEPFP_HEADLESS_TEST
    return mock_.cats;
#else
    if (mock_.enabled) return mock_.cats;
    return GetKenshi().GetPlayerMoney();
#endif
}

bool QuestEngine::MutatePlayerCats(int delta) const {
    if (delta == 0) return true;
#ifdef BEEPFP_HEADLESS_TEST
    auto& m = const_cast<HeadlessPlayerMock&>(mock_);
    int64_t next = static_cast<int64_t>(m.cats) + static_cast<int64_t>(delta);
    if (next < 0) return false;
    m.cats = static_cast<int>(std::min<int64_t>(next, 2000000000LL));
    return true;
#else
    if (mock_.enabled) {
        auto& m = const_cast<HeadlessPlayerMock&>(mock_);
        int64_t next = static_cast<int64_t>(m.cats) + static_cast<int64_t>(delta);
        if (next < 0) return false;
        m.cats = static_cast<int>(std::min<int64_t>(next, 2000000000LL));
        return true;
    }
    return GetKenshi().AddPlayerMoney(delta);
#endif
}

float QuestEngine::QueryPlayerSkill(void* playerChar, SkillStatId stat) const {
    if (static_cast<int>(stat) < 0 || static_cast<int>(stat) >= static_cast<int>(SKILL_STAT_COUNT)) {
        return 0.0f;
    }
#ifdef BEEPFP_HEADLESS_TEST
    (void)playerChar;
    return mock_.skills[stat];
#else
    if (mock_.enabled) return mock_.skills[stat];
    return IsValidPtr(playerChar) ? GetKenshi().GetCharacterSkill(playerChar, stat) : 0.0f;
#endif
}

bool QuestEngine::MutatePlayerSkill(void* playerChar, SkillStatId stat, float delta) const {
    if (static_cast<int>(stat) < 0 || static_cast<int>(stat) >= static_cast<int>(SKILL_STAT_COUNT) ||
        !std::isfinite(delta)) {
        return false;
    }
#ifdef BEEPFP_HEADLESS_TEST
    (void)playerChar;
    auto& m = const_cast<HeadlessPlayerMock&>(mock_);
    m.skills[stat] = std::clamp(m.skills[stat] + delta, 0.0f, 100.0f);
    return true;
#else
    if (mock_.enabled) {
        auto& m = const_cast<HeadlessPlayerMock&>(mock_);
        m.skills[stat] = std::clamp(m.skills[stat] + delta, 0.0f, 100.0f);
        return true;
    }
    return IsValidPtr(playerChar) ? GetKenshi().AddCharacterSkill(playerChar, stat, delta) : false;
#endif
}

int QuestEngine::QuerySquadItemCount(const char* itemName) const {
    if (!itemName || !*itemName) return 0;
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        return GetKenshi().CountSquadItemsByName(itemName);
    }
#endif
    int total = 0;
    const std::string needle(itemName);
    for (const auto& kv : mock_.realItems) {
        if (kv.second > 0 && ContainsCI(kv.first, needle)) {
            total += kv.second;
        }
    }
    return total;
}

bool QuestEngine::ConsumeSquadItems(const char* itemName, int count) const {
    if (!itemName || !*itemName || count <= 0) return false;
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        return GetKenshi().ConsumeSquadItemsByName(itemName, count);
    }
#endif
    if (QuerySquadItemCount(itemName) < count) return false;
    auto& m = const_cast<HeadlessPlayerMock&>(mock_);
    const std::string needle(itemName);
    int remaining = count;
    for (auto it = m.realItems.begin(); it != m.realItems.end() && remaining > 0; ) {
        if (it->second > 0 && ContainsCI(it->first, needle)) {
            int take = std::min(remaining, it->second);
            it->second -= take;
            remaining -= take;
            if (it->second <= 0) {
                it = m.realItems.erase(it);
                continue;
            }
        }
        ++it;
    }
    return (remaining == 0);
}

// ============================================================================
// Persistence (BeepFP_quests.sav)
// ============================================================================
bool QuestEngine::SaveStateToFile(const char* path) const {
    std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);
    if (!path || !*path) return false;
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out.is_open()) return false;

    out << std::setprecision(15);
    out << "# BeepFP Chronicles Save v1\n";
    out << "version=1\n";
    out << "clock=" << gameClockHours_ << "\n";
    out << "alignment=" << alignmentScore_ << "\n";
    out << "tracked=" << EscapeSaveValue(trackedQuestId_) << "\n";
    out << "radiant_seed=" << radiantSeed_ << "\n";
    out << "radiant_counter=" << radiantCounter_ << "\n";
    out << "custom_wp="
        << (customWaypointActive_ ? 1 : 0) << "|"
        << EscapeSaveValue(customWaypointLabel_) << "|"
        << customWaypointPos_.x << "|"
        << customWaypointPos_.y << "|"
        << customWaypointPos_.z << "\n";

    for (const auto& q : quests_) {
        if (!q.isRadiant) continue;
        auto stIt = states_.find(q.id);
        if (stIt == states_.end() || stIt->second.status != QuestStatus::Active) continue;
        auto mIt = radiantMeta_.find(q.id);
        if (mIt != radiantMeta_.end()) {
            out << "radiant_active="
                << mIt->second.serial << "|"
                << mIt->second.seedBefore << "|"
                << mIt->second.avgLevel << "\n";
        }
    }

    for (int i = 0; i < static_cast<int>(QuestFactionId::COUNT); ++i) {
        out << "rep." << i << "=" << factionRep_[i] << "\n";
    }

    // Sorted flag keys for deterministic human-readable output
    std::map<std::string, int> sortedFlags(worldFlags_.begin(), worldFlags_.end());
    for (const auto& kv : sortedFlags) {
        out << "flag." << EscapeSaveValue(kv.first) << "=" << kv.second << "\n";
    }

    for (const auto& item : satchel_) {
        out << "satchel="
            << EscapeSaveValue(item.id) << "|"
            << EscapeSaveValue(item.name) << "|"
            << EscapeSaveValue(item.description) << "|"
            << EscapeSaveValue(item.originQuest) << "|"
            << item.quantity << "\n";
    }

    for (const auto& ev : scheduledEvents_) {
        out << "event="
            << EscapeSaveValue(ev.id) << "|"
            << EscapeSaveValue(ev.title) << "|"
            << EscapeSaveValue(ev.description) << "|"
            << ev.triggerAtGameHour << "|"
            << (ev.fired ? 1 : 0) << "|"
            << static_cast<int>(ev.faction) << "|"
            << ev.repDelta << "|"
            << ev.catsDelta << "|"
            << EscapeSaveValue(ev.setFlag) << "|"
            << EscapeSaveValue(ev.unlockQuestId) << "\n";
    }

    std::map<std::string, const ActiveQuestState*> sortedStates;
    for (const auto& kv : states_) {
        sortedStates[kv.first] = &kv.second;
    }
    for (const auto& kv : sortedStates) {
        const ActiveQuestState& st = *kv.second;
        out << "quest="
            << EscapeSaveValue(st.questId) << "|"
            << static_cast<int>(st.status) << "|"
            << st.currentStage << "|"
            << st.startedGameHour << "|"
            << st.stageDeadlineHour << "|"
            << st.progressCount << "|"
            << st.progressMax << "|"
            << (st.rewardClaimed ? 1 : 0) << "|"
            << EscapeSaveValue(st.chosenRewardTitle) << "|"
            << EscapeSaveValue(st.outcomeNotes) << "\n";

        for (const auto& entry : st.journalLog) {
            out << "qlog=" << EscapeSaveValue(st.questId) << "|" << EscapeSaveValue(entry) << "\n";
        }
    }

    for (const auto& t : towns_) {
        out << "town="
            << EscapeSaveValue(t.id) << "|"
            << static_cast<int>(t.controllerFaction) << "|"
            << (t.playerOwned ? 1 : 0) << "|"
            << (t.discovered ? 1 : 0) << "|"
            << t.prosperity << "\n";
    }

    out.flush();
    return out.good();
}

bool QuestEngine::LoadStateFromFile(const char* path) {
    std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);
    if (!path || !*path) return false;
    std::ifstream in(path);
    if (!in.is_open()) return false;

    double loadedClock = gameClockHours_;
    int loadedAlignment = 0;
    std::string loadedTracked = trackedQuestId_;
    uint32_t loadedSeed = radiantSeed_;
    int loadedRadCounter = radiantCounter_;
    bool loadedCustomWpActive = false;
    std::string loadedCustomWpLabel;
    Vec3 loadedCustomWpPos{};
    int loadedRep[static_cast<int>(QuestFactionId::COUNT)]{};
    std::unordered_map<std::string, int> loadedFlags;
    std::vector<QuestSatchelItem> loadedSatchel;
    std::vector<ScheduledWorldEvent> loadedEvents;
    std::vector<FrontierTownDef> loadedTowns = BuildDefaultFrontierTowns();
    std::vector<RadiantContractMeta> loadedRadiantMetas;
    std::unordered_map<std::string, ActiveQuestState> loadedStates = states_;

    for (auto& kv : loadedStates) {
        kv.second.journalLog.clear();
    }

    std::string rawLine;
    bool sawAnyKey = false;
    while (std::getline(in, rawLine)) {
        std::string line = TrimAscii(rawLine);
        if (line.empty() || line[0] == '#') continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        sawAnyKey = true;

        if (key == "clock") {
            double c = 8.5;
            if (ParseDoubleSafe(val, c) && c >= 0.0) loadedClock = std::min(c, 1e12);
        } else if (key == "alignment") {
            int a = 0;
            if (ParseIntSafe(val, a)) loadedAlignment = std::clamp(a, -100, 100);
        } else if (key == "tracked") {
            loadedTracked = UnescapeSaveValue(val);
        } else if (key == "radiant_seed") {
            uint32_t s = 0;
            if (ParseUint32Safe(val, s) && s != 0) loadedSeed = s;
        } else if (key == "radiant_counter") {
            int rc = 0;
            if (ParseIntSafe(val, rc) && rc >= 0) loadedRadCounter = rc;
        } else if (key == "custom_wp") {
            auto parts = SplitUnescaped(val, '|');
            if (parts.size() >= 5) {
                int act = 0;
                double x = 0.0, y = 0.0, z = 0.0;
                if (ParseIntSafe(parts[0], act) &&
                    ParseDoubleSafe(parts[2], x) &&
                    ParseDoubleSafe(parts[3], y) &&
                    ParseDoubleSafe(parts[4], z)) {
                    loadedCustomWpActive = (act != 0);
                    loadedCustomWpLabel = UnescapeSaveValue(parts[1]);
                    loadedCustomWpPos = {
                        static_cast<float>(x),
                        static_cast<float>(y),
                        static_cast<float>(z)
                    };
                }
            }
        } else if (key == "radiant_active") {
            auto parts = SplitUnescaped(val, '|');
            if (parts.size() >= 3) {
                RadiantContractMeta rm{};
                if (ParseIntSafe(parts[0], rm.serial) && rm.serial >= 0 &&
                    ParseUint32Safe(parts[1], rm.seedBefore) &&
                    ParseIntSafe(parts[2], rm.avgLevel)) {
                    rm.avgLevel = std::clamp(rm.avgLevel, 1, 100);
                    loadedRadiantMetas.push_back(rm);
                }
            }
        } else if (key.rfind("rep.", 0) == 0) {
            int idx = -1;
            int r = 0;
            if (ParseIntSafe(key.substr(4), idx) &&
                idx >= 0 && idx < static_cast<int>(QuestFactionId::COUNT) &&
                ParseIntSafe(val, r)) {
                loadedRep[idx] = std::clamp(r, -100, 100);
            }
        } else if (key.rfind("flag.", 0) == 0) {
            std::string flagKey = UnescapeSaveValue(key.substr(5));
            int fv = 0;
            if (!flagKey.empty() && ParseIntSafe(val, fv)) {
                loadedFlags[flagKey] = fv;
            }
        } else if (key == "town") {
            auto parts = SplitUnescaped(val, '|');
            if (parts.size() >= 5) {
                std::string tid = UnescapeSaveValue(parts[0]);
                for (auto& t : loadedTowns) {
                    if (t.id == tid) {
                        int facI = 0, ownI = 0, discI = 0, prosp = 2;
                        if (ParseIntSafe(parts[1], facI) && facI >= 0 && facI < static_cast<int>(QuestFactionId::COUNT))
                            t.controllerFaction = static_cast<QuestFactionId>(facI);
                        if (ParseIntSafe(parts[2], ownI)) t.playerOwned = (ownI != 0);
                        if (ParseIntSafe(parts[3], discI)) t.discovered = (discI != 0);
                        if (ParseIntSafe(parts[4], prosp)) t.prosperity = std::clamp(prosp, 1, 4);
                        break;
                    }
                }
            }
        } else if (key == "satchel") {
            auto parts = SplitUnescaped(val, '|');
            if (parts.size() >= 5) {
                QuestSatchelItem item;
                item.id = UnescapeSaveValue(parts[0]);
                item.name = UnescapeSaveValue(parts[1]);
                item.description = UnescapeSaveValue(parts[2]);
                item.originQuest = UnescapeSaveValue(parts[3]);
                int qty = 1;
                if (ParseIntSafe(parts[4], qty)) item.quantity = std::max(1, qty);
                if (!item.id.empty()) loadedSatchel.push_back(std::move(item));
            }
        } else if (key == "event") {
            auto parts = SplitUnescaped(val, '|');
            if (parts.size() >= 10) {
                ScheduledWorldEvent ev;
                ev.id = UnescapeSaveValue(parts[0]);
                ev.title = UnescapeSaveValue(parts[1]);
                ev.description = UnescapeSaveValue(parts[2]);
                ParseDoubleSafe(parts[3], ev.triggerAtGameHour);
                int firedInt = 0;
                if (ParseIntSafe(parts[4], firedInt)) ev.fired = (firedInt != 0);
                int facInt = 0;
                if (ParseIntSafe(parts[5], facInt) &&
                    facInt >= 0 && facInt <= static_cast<int>(QuestFactionId::COUNT)) {
                    ev.faction = static_cast<QuestFactionId>(facInt);
                }
                ParseIntSafe(parts[6], ev.repDelta);
                ParseIntSafe(parts[7], ev.catsDelta);
                ev.setFlag = UnescapeSaveValue(parts[8]);
                ev.unlockQuestId = UnescapeSaveValue(parts[9]);
                if (!ev.id.empty()) loadedEvents.push_back(std::move(ev));
            }
        } else if (key == "quest") {
            auto parts = SplitUnescaped(val, '|');
            if (parts.size() >= 10) {
                ActiveQuestState st;
                st.questId = UnescapeSaveValue(parts[0]);
                int statusInt = 1;
                if (ParseIntSafe(parts[1], statusInt) &&
                    statusInt >= static_cast<int>(QuestStatus::Locked) &&
                    statusInt <= static_cast<int>(QuestStatus::Failed)) {
                    st.status = static_cast<QuestStatus>(statusInt);
                }
                ParseIntSafe(parts[2], st.currentStage);
                ParseDoubleSafe(parts[3], st.startedGameHour);
                ParseDoubleSafe(parts[4], st.stageDeadlineHour);
                ParseIntSafe(parts[5], st.progressCount);
                if (!ParseIntSafe(parts[6], st.progressMax) || st.progressMax < 1) st.progressMax = 1;
                int rcInt = 0;
                if (ParseIntSafe(parts[7], rcInt)) st.rewardClaimed = (rcInt != 0);
                st.chosenRewardTitle = UnescapeSaveValue(parts[8]);
                st.outcomeNotes = UnescapeSaveValue(parts[9]);
                if (!st.questId.empty()) {
                    // Preserve any journal entries already parsed for this quest
                    auto existing = loadedStates.find(st.questId);
                    if (existing != loadedStates.end()) {
                        st.journalLog = std::move(existing->second.journalLog);
                    }
                    loadedStates[st.questId] = std::move(st);
                }
            }
        } else if (key == "qlog") {
            auto parts = SplitUnescaped(val, '|');
            if (parts.size() >= 2) {
                std::string qid = UnescapeSaveValue(parts[0]);
                std::string entry = UnescapeSaveValue(parts[1]);
                if (!qid.empty() && !entry.empty()) {
                    auto& st = loadedStates[qid];
                    if (st.questId.empty()) st.questId = qid;
                    st.journalLog.push_back(std::move(entry));
                }
            }
        }
    }

    if (!sawAnyKey) return false;

    gameClockHours_ = loadedClock;
    alignmentScore_ = loadedAlignment;
    trackedQuestId_ = loadedTracked;
    radiantSeed_ = loadedSeed;
    radiantCounter_ = loadedRadCounter;
    customWaypointActive_ = loadedCustomWpActive;
    customWaypointLabel_ = std::move(loadedCustomWpLabel);
    customWaypointPos_ = loadedCustomWpPos;
    for (int i = 0; i < static_cast<int>(QuestFactionId::COUNT); ++i) {
        factionRep_[i] = loadedRep[i];
    }
    worldFlags_.swap(loadedFlags);
    satchel_.swap(loadedSatchel);
    scheduledEvents_.swap(loadedEvents);
    towns_.swap(loadedTowns);
    states_.swap(loadedStates);

    // Regenerate any active radiant contracts so their QuestDefs & dialogue graphs are restored!
    for (const auto& rm : loadedRadiantMetas) {
        uint32_t tmpSeed = rm.seedBefore;
        QuestDef rq = GenerateRadiantContract(tmpSeed, rm.serial, rm.avgLevel);
        rq.isRadiant = true;
        if (rq.id.empty()) continue;
        radiantMeta_[rq.id] = rm;
        bool replaced = false;
        for (auto& existingQ : quests_) {
            if (existingQ.id == rq.id && existingQ.isRadiant) {
                existingQ = std::move(rq);
                replaced = true;
                break;
            }
        }
        if (!replaced && FindQuestDef(rq.id) == nullptr) {
            quests_.push_back(std::move(rq));
        }
    }

    saveLoaded_ = true;

    PublishSnapshots(nullptr);
    return true;
}

// ============================================================================
// Thread-Safe Render Snapshots
// ============================================================================
QuestHudSnapshot QuestEngine::CaptureHudSnapshot() const {
    std::lock_guard<std::mutex> lock(snapMutex_);
    return hudSnap_;
}

QuestDialogueRenderState QuestEngine::CaptureDialogueState() const {
    std::lock_guard<std::mutex> lock(snapMutex_);
    return dlgSnap_;
}

void QuestEngine::PublishSnapshots(void* playerChar) {
    QuestHudSnapshot snap{};

    const double totalH = std::isfinite(gameClockHours_) ? std::max(0.0, gameClockHours_) : 0.0;
    snap.gameDay = GetCurrentDay();
    const double hourInDay = std::fmod(totalH, 24.0);
    snap.gameHour = std::clamp(static_cast<int>(hourInDay), 0, 23);
    snap.gameMinute = std::clamp(static_cast<int>((hourInDay - snap.gameHour) * 60.0), 0, 59);
    snap.isNightWindow = IsTimeInWindow(22, 5);
    snap.alignmentScore = alignmentScore_;
    snap.playerCats = QueryPlayerCats(playerChar);
    snap.duel = duel_;

    Vec3 playerPos{};
    bool hasPlayerPos = false;
    if (mock_.enabled) {
        playerPos = mock_.pos;
        hasPlayerPos = true;
    }
#ifndef BEEPFP_HEADLESS_TEST
    else if (IsValidPtr(playerChar)) {
        playerPos = GetKenshi().GetCharacterPosition(playerChar);
        hasPlayerPos = playerPos.IsFinite();
    }
#endif

    // Resolve tracked quest (fallback to first Active quest if tracked is empty or finished)
    const QuestDef* trackedDef = FindQuestDef(trackedQuestId_);
    const ActiveQuestState* trackedSt = trackedDef ? GetQuestState(trackedDef->id) : nullptr;
    if (!trackedDef || !trackedSt ||
        (trackedSt->status != QuestStatus::Active && trackedSt->status != QuestStatus::Available)) {
        trackedDef = nullptr;
        trackedSt = nullptr;
        for (const auto& q : quests_) {
            const ActiveQuestState* st = GetQuestState(q.id);
            if (st && st->status == QuestStatus::Active) {
                trackedDef = &q;
                trackedSt = st;
                break;
            }
        }
    }

    std::string trackedTargetPersona;
    if (trackedDef && trackedSt) {
        snap.hasTrackedQuest = true;
        snap.trackedQuestId = trackedDef->id;
        snap.trackedTitle = trackedDef->title;
        snap.trackedChain = trackedDef->chainName;

        const QuestStageDef* stage = FindStageDef(*trackedDef, trackedSt->currentStage);
        if (stage) {
            snap.trackedObjective = stage->objectiveText;
            trackedTargetPersona = stage->targetPersonaId;

            if (stage->type == ObjectiveType::TurnInItems && !stage->reqItemName.empty()) {
                snap.trackedProgressText = std::to_string(trackedSt->progressCount) + " / " +
                                           std::to_string(std::max(1, stage->reqItemCount)) + " " +
                                           stage->reqItemName;
            } else if (stage->type == ObjectiveType::WaitForTimeWindow) {
                snap.trackedProgressText = (trackedSt->progressCount > 0)
                    ? "Window ACTIVE (" + FormatHourWindow(stage->windowStartHour, stage->windowEndHour) + ")"
                    : "Wait for " + FormatHourWindow(stage->windowStartHour, stage->windowEndHour);
            } else if (stage->type == ObjectiveType::AcquireQuestRelic) {
                snap.trackedProgressText = (trackedSt->progressCount > 0) ? "Relic Secured (1/1)" : "0 / 1 Relic";
            } else if (trackedSt->progressMax > 1) {
                snap.trackedProgressText = std::to_string(trackedSt->progressCount) + " / " +
                                           std::to_string(trackedSt->progressMax);
            }

            if (trackedSt->status == QuestStatus::Active && trackedSt->stageDeadlineHour > 0.0) {
                double rem = std::max(0.0, trackedSt->stageDeadlineHour - gameClockHours_);
                char tbuf[48];
                std::snprintf(tbuf, sizeof(tbuf), "%.1fh left", rem);
                snap.trackedTimerText = tbuf;
                snap.timerUrgent = (rem < 4.0);
            }

            // Waypoint resolution: prefer live bound persona position, else static stage waypoint
#ifndef BEEPFP_HEADLESS_TEST
            if (!mock_.enabled && !stage->targetPersonaId.empty()) {
                auto pIt = personaToNpc_.find(stage->targetPersonaId);
                if (pIt != personaToNpc_.end() && IsValidPtr(pIt->second)) {
                    Vec3 npcPos = GetKenshi().GetCharacterPosition(pIt->second);
                    if (npcPos.IsFinite()) {
                        snap.hasWaypoint = true;
                        snap.waypointWorld = npcPos;
                    }
                }
            }
#endif
            if (!snap.hasWaypoint && stage->hasWaypoint) {
                snap.hasWaypoint = true;
                snap.waypointWorld = stage->waypointWorld;
            }
            if (snap.hasWaypoint && hasPlayerPos) {
                Vec3 delta = snap.waypointWorld - playerPos;
                snap.waypointDistMeters = delta.Length() * 0.1f; // 10 Kenshi units = 1m
                snap.waypointYawRad = std::atan2(-delta.x, -delta.z);
            }
        }
    }
    if (customWaypointActive_) {
        snap.hasWaypoint = true;
        snap.waypointWorld = customWaypointPos_;
        if (hasPlayerPos) {
            Vec3 delta = snap.waypointWorld - playerPos;
            snap.waypointDistMeters = delta.Length() * 0.1f;
            snap.waypointYawRad = std::atan2(-delta.x, -delta.z);
        }
        if (!snap.hasTrackedQuest) {
            snap.hasTrackedQuest = true;
            snap.trackedTitle = "GPS: " + customWaypointLabel_;
            snap.trackedChain = "World Atlas Waypoint";
            snap.trackedObjective = "Travel toward " + customWaypointLabel_;
        }
    }

    // Populate live 3D overhead markers with natural discovery proximity & Line-Of-Sight filtering
    // (no omniscient wallhack icon spam across towns!)
#ifndef BEEPFP_HEADLESS_TEST
    if (!mock_.enabled) {
        auto& k = GetKenshi();
        std::vector<QuestMarkerRenderInfo> candidates;
        candidates.reserve(personaToNpc_.size());
        constexpr uint32_t kSolidLosMask = 0xFFE04u;

        for (const auto& kv : personaToNpc_) {
            void* npc = kv.second;
            if (!IsValidPtr(npc) || k.IsCharacterDead(npc)) continue;
            const QuestPersonaDef* p = FindPersonaDef(kv.first);
            if (!p) continue;
            NpcMarkerKind mk = ComputePersonaMarker(*p, quests_, states_, worldFlags_);
            if (mk == NpcMarkerKind::None) continue;
            Vec3 pos = k.GetCharacterPosition(npc);
            if (!pos.IsFinite()) continue;

            const bool isTracked = (!trackedTargetPersona.empty() && trackedTargetPersona == p->id) ||
                                   (duel_.active && duel_.personaId == p->id);
            const float distM = hasPlayerPos ? ((pos - playerPos).Length() * 0.1f) : 0.0f;

            // Strict proximity caps: tracked targets up to 28m, active turn-ins up to 20m,
            // undiscovered ambient NPCs ONLY within 11.5m AND unobstructed Line-of-Sight!
            const float maxM = isTracked ? 28.0f : (mk == NpcMarkerKind::QuestTurnIn ? 20.0f : 11.5f);
            if (hasPlayerPos && distM > maxM) continue;

            if (!isTracked && hasPlayerPos && distM > 2.2f) {
                Vec3 eyeFrom = playerPos + Vec3{0.0f, 16.5f, 0.0f};
                Vec3 headTo  = pos + Vec3{0.0f, 16.5f, 0.0f};
                Vec3 ray = headTo - eyeFrom;
                float rayLen = ray.Length();
                if (rayLen > 2.0f) {
                    Vec3 hitPos{};
                    if (k.RaycastWorld(eyeFrom, ray / rayLen, hitPos, kSolidLosMask)) {
                        if ((hitPos - eyeFrom).Length() < rayLen - 3.5f) {
                            continue; // Blocked by wall/building — keep discovery organic!
                        }
                    }
                }
            }

            QuestMarkerRenderInfo mi;
            mi.personaId = p->id;
            mi.displayName = p->displayName;
            mi.roleTitle = p->roleTitle;
            mi.markerKind = mk;
            mi.worldPos = pos;
            mi.distanceMeters = distM;
            mi.isTrackedTarget = isTracked;
            candidates.push_back(std::move(mi));
        }

        // Prioritize tracked targets first, then closest visible NPCs; cap non-tracked ambient markers to 3!
        std::sort(candidates.begin(), candidates.end(), [](const QuestMarkerRenderInfo& a, const QuestMarkerRenderInfo& b) {
            if (a.isTrackedTarget != b.isTrackedTarget) return a.isTrackedTarget > b.isTrackedTarget;
            return a.distanceMeters < b.distanceMeters;
        });
        int ambientEmitted = 0;
        snap.markers.reserve(std::min<size_t>(candidates.size(), 6));
        for (auto& c : candidates) {
            if (!c.isTrackedTarget && c.markerKind != NpcMarkerKind::QuestTurnIn) {
                if (ambientEmitted >= 3) continue;
                ++ambientEmitted;
            }
            snap.markers.push_back(std::move(c));
        }
    }
#endif

    std::lock_guard<std::mutex> lock(snapMutex_);
    hudSnap_ = std::move(snap);
    BuildDialogueStateLocked(playerChar);
}

void QuestEngine::BuildDialogueStateLocked(void* playerChar) {
    dlgSnap_ = {};
    if (!dlgOpen_) return;

    const QuestDef* q = FindQuestDef(dlgQuestId_);
    const QuestPersonaDef* p = FindPersonaDef(dlgPersonaId_);
    if (!q) {
        dlgOpen_ = false;
        return;
    }

    dlgSnap_.open = true;
    dlgSnap_.inRewardPicker = dlgRewardMode_;
    dlgSnap_.questId = dlgQuestId_;
    dlgSnap_.personaId = dlgPersonaId_;

    QuestFactionId speakerFac = p ? p->faction : q->primaryFaction;
    dlgSnap_.speakerName = p ? p->displayName : q->title;
    dlgSnap_.speakerTitle = p ? p->roleTitle : q->chainName;

    char clockBuf[64];
    const double safeClockH = std::isfinite(gameClockHours_) ? std::max(0.0, gameClockHours_) : 0.0;
    const double hourInDay = std::fmod(safeClockH, 24.0);
    int h = std::clamp(static_cast<int>(hourInDay), 0, 23);
    int m = std::clamp(static_cast<int>((hourInDay - h) * 60.0), 0, 59);
    std::snprintf(clockBuf, sizeof(clockBuf), "Day %d  %02d:%02d  (%s)",
                  GetCurrentDay(), h, m, IsTimeInWindow(22, 5) ? "Night" : "Daylight");
    dlgSnap_.timeWindowHint = clockBuf;

    if (dlgRewardMode_) {
        dlgSnap_.factionLabel = GetFactionName(speakerFac);
        dlgSnap_.factionRep = GetFactionRep(speakerFac);
        dlgSnap_.bodyText = "Select your reward for \"" + q->title + "\":";
        dlgSnap_.rewardChoices = q->rewardChoices;
        return;
    }

    auto nIt = q->dialogueNodes.find(dlgNodeId_);
    if (nIt == q->dialogueNodes.end()) {
        dlgSnap_.open = false;
        dlgOpen_ = false;
        return;
    }

    const DialogueNode& node = nIt->second;
    if (!node.speakerName.empty()) dlgSnap_.speakerName = node.speakerName;
    if (!node.speakerTitle.empty()) dlgSnap_.speakerTitle = node.speakerTitle;
    speakerFac = node.speakerFaction;
    dlgSnap_.factionLabel = GetFactionName(speakerFac);
    dlgSnap_.factionRep = GetFactionRep(speakerFac);
    dlgSnap_.bodyText = node.bodyText;

    dlgSnap_.options.reserve(node.options.size());
    for (size_t i = 0; i < node.options.size(); ++i) {
        const DialogueOption& opt = node.options[i];
        bool passed = EvaluateCondition(opt.cond, playerChar);
        if (!passed && opt.hideIfFailed) continue;

        QuestDialogueOptionView view;
        view.optionIndex = static_cast<int>(i);
        view.text = opt.text;
        view.tagLabel = opt.tagLabel;
        view.passedCond = passed;
        view.isParagon = opt.isParagon;
        view.isRenegade = opt.isRenegade;
        view.isSpecial = opt.isSpecial;
        dlgSnap_.options.push_back(std::move(view));
    }
}

} // namespace bfp
