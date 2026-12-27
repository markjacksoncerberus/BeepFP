#pragma once
#include "rpg/quest_engine.h"
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace bfp {
namespace qbuild {

// Verified Kenshi Continent + 10 Brand-New Frontier Settlement Coordinates
inline const Vec3 kPosHub                {-50979.0f,  45.0f,    2932.0f};
inline const Vec3 kPosSquin              {-56800.0f,  52.0f,   14800.0f};
inline const Vec3 kPosShark              {-36400.0f,  14.0f,   29200.0f};
inline const Vec3 kPosMongrel            {-64200.0f, 180.0f,  -28400.0f};
inline const Vec3 kPosBlisterHill        {-31200.0f, 110.0f,  -42600.0f};
inline const Vec3 kPosBlackDesertCity    {  4600.0f,  85.0f,   -6400.0f};
inline const Vec3 kPosHeng               { 29400.0f,  42.0f,   -9200.0f};
inline const Vec3 kPosShoBattai          { 25800.0f,  28.0f,  -46800.0f};
inline const Vec3 kPosWorldsEnd          {  2800.0f, 220.0f,  -68400.0f};
inline const Vec3 kPosSpring             { 43800.0f, 140.0f,   19600.0f};
inline const Vec3 kPosMourn              {  8400.0f,  55.0f,   44800.0f};
inline const Vec3 kPosCatun              { -8200.0f,  36.0f,   56200.0f};
inline const Vec3 kPosFlatsLagoon        {  6800.0f,  32.0f,   28400.0f};
inline const Vec3 kPosRebirthRoad        {-29800.0f, 125.0f,  -55200.0f};
inline const Vec3 kPosAdmag              {-67500.0f,  64.0f,   16200.0f};

// 10 Brand-New Frontier Settlements & Strongholds!
inline const Vec3 kPosIronwatchBastion   {-42800.0f,  92.0f,  -12400.0f};
inline const Vec3 kPosCinderSpire        { 14200.0f, 168.0f,    8400.0f};
inline const Vec3 kPosRusthullHaven      { 36400.0f,  34.0f,  -32800.0f};
inline const Vec3 kPosNewHivehaven       {-72400.0f,  68.0f,   -6200.0f};
inline const Vec3 kPosGlassMarket        { 21600.0f,  50.0f,   14200.0f};
inline const Vec3 kPosEmeraldOasis       {-19400.0f,  38.0f,   36800.0f};
inline const Vec3 kPosShatterglassCross  {-44200.0f,  56.0f,   11200.0f};
inline const Vec3 kPosSaltbonePrison     { 18800.0f,  48.0f,  -24600.0f};
inline const Vec3 kPosKilnOfAncients     { 28400.0f,  96.0f,   49200.0f};
inline const Vec3 kPosCrimsonCitadel     {-61400.0f,  74.0f,   24600.0f};

inline Vec3 DevOffsetRing(int index, float radiusMeters = 26.0f) {
    float ang = static_cast<float>(index) * 0.61803398875f * 6.2831853f;
    float r = (14.0f + std::fmod(radiusMeters + static_cast<float>(index % 7) * 5.0f, 38.0f)) * 10.0f;
    return { std::cos(ang) * r, 0.0f, std::sin(ang) * r };
}

inline void AddNode(QuestDef& q, DialogueNode node) {
    std::string id = node.id;
    q.dialogueNodes[std::move(id)] = std::move(node);
}

inline DialogueOption MakeLeaveOpt(const std::string& text = "Step back for now.") {
    DialogueOption o{};
    o.text = text;
    o.nextNodeId = "";
    return o;
}

inline DialogueOption MakeVanillaOpt(const std::string& text = "[Standard Trade / Vanilla Dialogue]") {
    DialogueOption o{};
    o.text = text;
    o.tagLabel = "[TRADE]";
    o.nextNodeId = "";
    o.effect.openVanillaDialogue = true;
    return o;
}

inline RewardChoice MakeCatsReward(
    const std::string& id, const std::string& title, const std::string& desc,
    int cats, QuestFactionId fac, int rep = 10, int paragon = 0, const std::string& flag = "")
{
    RewardChoice r{};
    r.id = id;
    r.title = title;
    r.description = desc;
    r.kind = RewardKind::Cats;
    r.amount = cats;
    r.faction = fac;
    r.factionRep = rep;
    r.paragonDelta = paragon;
    r.setsFlag = flag;
    return r;
}

inline RewardChoice MakeSkillReward(
    const std::string& id, const std::string& title, const std::string& desc,
    SkillStatId s1, float d1, SkillStatId s2, float d2,
    QuestFactionId fac, int rep = 12, int paragon = 5, const std::string& flag = "")
{
    RewardChoice r{};
    r.id = id;
    r.title = title;
    r.description = desc;
    r.kind = RewardKind::SkillUpgrade;
    r.skillStat = s1;
    r.skillDelta = d1;
    r.skillStat2 = s2;
    r.skillDelta2 = d2;
    r.faction = fac;
    r.factionRep = rep;
    r.paragonDelta = paragon;
    r.setsFlag = flag;
    return r;
}

inline RewardChoice MakeForgeReward(
    const std::string& id, const std::string& title, const std::string& desc,
    float cutBonus, float bluntBonus, int bonusCats,
    QuestFactionId fac, int rep = 10, const std::string& flag = "")
{
    RewardChoice r{};
    r.id = id;
    r.title = title;
    r.description = desc;
    r.kind = RewardKind::WeaponForgeUpgrade;
    r.cutBonus = cutBonus;
    r.bluntBonus = bluntBonus;
    r.amount = bonusCats;
    r.faction = fac;
    r.factionRep = rep;
    r.setsFlag = flag;
    return r;
}

inline RewardChoice MakeRecruitReward(
    const std::string& id, const std::string& title, const std::string& desc,
    const std::string& personaId, QuestFactionId fac, int rep = 15, int paragon = 8, const std::string& flag = "")
{
    RewardChoice r{};
    r.id = id;
    r.title = title;
    r.description = desc;
    r.kind = RewardKind::RecruitCompanion;
    r.companionPersonaId = personaId;
    r.faction = fac;
    r.factionRep = rep;
    r.paragonDelta = paragon;
    r.setsFlag = flag;
    return r;
}

inline RewardChoice MakeDeedReward(
    const std::string& id, const std::string& title, const std::string& desc,
    const std::string& townId, int fallbackCats,
    QuestFactionId fac, int rep = 18, int paragon = 5, const std::string& flag = "")
{
    RewardChoice r{};
    r.id = id;
    r.title = title;
    r.description = desc;
    r.kind = RewardKind::BuildingOwnershipDeed;
    r.townId = townId;
    r.amount = fallbackCats;
    r.faction = fac;
    r.factionRep = rep;
    r.paragonDelta = paragon;
    r.setsFlag = flag;
    return r;
}

inline RewardChoice MakeRelicReward(
    const std::string& id, const std::string& title, const std::string& desc,
    const std::string& relicId, const std::string& relicName,
    QuestFactionId fac, int rep = 15, const std::string& flag = "")
{
    RewardChoice r{};
    r.id = id;
    r.title = title;
    r.description = desc;
    r.kind = RewardKind::QuestRelicItem;
    r.relicItemId = relicId;
    r.relicItemName = relicName;
    r.faction = fac;
    r.factionRep = rep;
    r.setsFlag = flag;
    return r;
}

// Compact high-craft multi-act chain spec for authoring deeply distinct, rich FNV x Mass Effect chains!
struct RichChainSpec {
    std::string    id;
    std::string    sagaName;
    std::string    regionName;
    std::string    townId;
    std::string    title;
    std::string    summary;
    QuestFactionId faction = QuestFactionId::BorderFreeholders;
    int            level   = 15;
    Vec3           townPos{};
    int            ringIdx = 0;

    // Quest Giver NPC
    std::string    giverId;
    std::string    giverName;
    std::string    giverRole;
    NpcMarkerKind  giverMarker = NpcMarkerKind::QuestAvailable;

    // Secondary Counterpart NPC (Duelist / Assassination Target / Enslaved Captive / Broker / Ally!)
    std::string    otherId;
    std::string    otherName;
    std::string    otherRole;
    QuestFactionId otherFaction = QuestFactionId::TradersGuild;
    NpcMarkerKind  otherMarker  = NpcMarkerKind::DuelChampion;
    bool           otherIsDuelist = false;
    bool           otherIsTarget  = false;
    bool           otherIsCaptive = false;
    bool           otherCanRecruit = false;

    // Act Mechanics
    ObjectiveType  act1Type = ObjectiveType::TurnInItems;
    std::string    act1Title;
    std::string    act1Obj;
    std::string    turnInItem;
    int            turnInCount = 2;
    int            windowStart = -1; // e.g. 22 for Night
    int            windowEnd   = -1; // e.g. 5
    float          deadlineHours = 0.0f;
    std::string    timeoutText;

    // Branching Skill Check, World Flag Reactivity & Relic
    SkillStatId    skillCheck    = SKILL_MARTIAL_ARTS;
    int            skillReq      = 20;
    std::string    skillTag;
    SkillStatId    altSkillCheck = SKILL_STEALTH;
    int            altSkillReq   = 20;
    std::string    altSkillTag;
    int            bribeCats     = 2500;
    std::string    relicId;
    std::string    relicName;
    std::string    relicDesc;
    std::string    reactsToFlag;     // Optional earlier chain flag for FNV cross-chain reactivity!
    std::string    reactsToLine;
    std::string    paragonFlag;
    std::string    renegadeFlag;
    std::string    delayedEventId;
    float          delayedEventHours = 6.0f;

    // Narrative Dialogue Bodies (100% custom prose per chain!)
    std::string    giverPitch;
    std::string    giverActiveReminder;
    std::string    otherIntro;
    std::string    paragonPitch;
    std::string    renegadePitch;
    std::string    skillSuccessLine;
    std::string    climaxIntro;

    // 4-Choice Reward Picker
    std::vector<RewardChoice> rewards;
};

// Compiles a RichChainSpec into 2 live Named Personas + a 4-Stage (or 5-Stage with Timeout)
// Branching Multi-Node Fallout New Vegas x Mass Effect Quest Chain!
inline void EmitRichChain(
    const RichChainSpec& s,
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    auto addPersonaUnique = [&](QuestPersonaDef p) {
        for (const auto& ex : outPersonas) {
            if (ex.id == p.id) return;
        }
        outPersonas.push_back(std::move(p));
    };

    const std::string giverRoot  = s.id + "_giver_root";
    const std::string giverBrief = s.id + "_giver_brief";
    const std::string otherRoot  = s.id + "_other_root";
    const std::string otherSkill = s.id + "_other_skill";
    const std::string otherPara  = s.id + "_other_para";
    const std::string otherRene  = s.id + "_other_rene";
    const std::string climaxNode = s.id + "_climax";

    // Register Giver Persona
    {
        QuestPersonaDef gp{};
        gp.id = s.giverId;
        gp.displayName = s.giverName;
        gp.roleTitle = s.giverRole;
        gp.faction = s.faction;
        gp.homeTown = s.regionName;
        gp.anchorWorld = s.townPos;
        gp.devRoomLocalOffset = DevOffsetRing(s.ringIdx * 2, 18.0f);
        gp.rootDialogueNodeId = giverRoot;
        gp.defaultMarker = s.giverMarker;
        gp.canRecruit = true;
        addPersonaUnique(std::move(gp));
    }
    // Register Counterpart Persona (Duelist / Target / Captive / Broker)
    {
        QuestPersonaDef op{};
        op.id = s.otherId;
        op.displayName = s.otherName;
        op.roleTitle = s.otherRole;
        op.faction = s.otherFaction;
        op.homeTown = s.regionName;
        op.anchorWorld = s.townPos + Vec3{280.0f, 0.0f, -190.0f};
        op.devRoomLocalOffset = DevOffsetRing(s.ringIdx * 2 + 1, 28.0f);
        op.rootDialogueNodeId = otherRoot;
        op.defaultMarker = s.otherMarker;
        op.isDuelist = s.otherIsDuelist;
        op.isTarget  = s.otherIsTarget;
        op.isCaptive = s.otherIsCaptive;
        op.canRecruit = s.otherCanRecruit;
        op.duelSkillTier = s.level;
        addPersonaUnique(std::move(op));
    }

    QuestDef q{};
    q.id = s.id;
    q.sagaName = s.sagaName;
    q.regionName = s.regionName;
    q.chainName = s.sagaName + " — " + s.regionName;
    q.title = s.title;
    q.summary = s.summary;
    q.primaryFaction = s.faction;
    q.recommendedLevel = s.level;
    q.isRadiant = false;
    q.giverPersonaId = s.giverId;

    // Stage 0: Briefing / Initial Contract
    {
        QuestStageDef st{};
        st.stageIndex = 0;
        st.title = "Act I: " + s.giverName + "'s Commission";
        st.objectiveText = "Speak with " + s.giverName + " in " + s.regionName + " to begin \"" + s.title + "\".";
        st.type = ObjectiveType::TalkToNpc;
        st.targetPersonaId = s.giverId;
        st.targetZoneName = s.regionName;
        st.waypointWorld = s.townPos;
        st.hasWaypoint = true;
        q.stages.push_back(std::move(st));
    }
    // Stage 1: Main Active Operation (Duel / Assassination / Slave Rescue / Turn-In / Night Op / Timed Race!)
    {
        QuestStageDef st{};
        st.stageIndex = 1;
        st.title = "Act II: " + s.act1Title;
        st.objectiveText = s.act1Obj;
        st.type = s.act1Type;
        st.targetPersonaId = s.otherId;
        st.targetZoneName = s.regionName;
        st.waypointWorld = s.townPos + Vec3{280.0f, 0.0f, -190.0f};
        st.hasWaypoint = true;
        st.reqItemName = s.turnInItem;
        st.reqItemCount = s.turnInCount;
        st.reqRelicId = s.relicId;
        st.windowStartHour = s.windowStart;
        st.windowEndHour = s.windowEnd;
        st.deadlineHours = s.deadlineHours;
        if (s.deadlineHours > 0.0f) {
            st.timeoutStage = 3;
            st.timeoutSummary = s.timeoutText.empty()
                ? ("The deadline expired! Escalation forces arrived in " + s.regionName + " — resolve it the hard way.")
                : s.timeoutText;
        }
        q.stages.push_back(std::move(st));
    }
    // Stage 2: Climax & Reward Choice Picker
    {
        QuestStageDef st{};
        st.stageIndex = 2;
        st.title = "Act III: Reckoning & Claim Reward";
        st.objectiveText = "Return to " + s.giverName + " in " + s.regionName + " to decide the aftermath and claim your chosen reward.";
        st.type = ObjectiveType::ChooseReward;
        st.targetPersonaId = s.giverId;
        st.targetZoneName = s.regionName;
        st.waypointWorld = s.townPos;
        st.hasWaypoint = true;
        q.stages.push_back(std::move(st));
    }
    // Optional Stage 3: Alternate Timeout Fallout Branch (never dead-ends!)
    if (s.deadlineHours > 0.0f) {
        QuestStageDef st{};
        st.stageIndex = 3;
        st.nextStage = 2;
        st.title = "Act II (FALLOUT): Escalation in " + s.regionName;
        st.objectiveText = "Time ran out! Confront " + s.otherName + " directly or cut a desperate deal with " + s.giverName + ".";
        st.type = ObjectiveType::TalkToNpc;
        st.targetPersonaId = s.otherId;
        st.targetZoneName = s.regionName;
        st.waypointWorld = s.townPos + Vec3{280.0f, 0.0f, -190.0f};
        st.hasWaypoint = true;
        q.stages.push_back(std::move(st));
    }

    q.rewardChoices = s.rewards;

    // ---- Dialogue Node 1: Giver Root ----
    {
        DialogueNode n{};
        n.id = giverRoot;
        n.speakerName = s.giverName;
        n.speakerTitle = s.giverRole;
        n.speakerFaction = s.faction;
        n.bodyText = s.giverPitch;

        // Option A: Start Quest / Advance to Act II
        {
            DialogueOption o{};
            o.text = "Tell me the full terms. I'm listening.";
            o.tagLabel = "[BEGIN CHAIN]";
            o.nextNodeId = giverBrief;
            o.cond.forbidFlag = s.id + "_started";
            o.hideIfFailed = true;
            o.isSpecial = true;
            o.effect.advanceQuestId = s.id;
            o.effect.startQuest = true;
            o.effect.setQuestStage = 1;
            o.effect.setFlag = s.id + "_started";
            n.options.push_back(std::move(o));
        }
        // Option B: Cross-Quest World-State Reactive Branch (if player finished earlier chain!)
        if (!s.reactsToFlag.empty()) {
            DialogueOption o{};
            o.text = s.reactsToLine;
            o.tagLabel = "[WORLD MEMORY]";
            o.nextNodeId = climaxNode;
            o.cond.reqFlag = s.reactsToFlag;
            o.cond.forbidFlag = s.id + "_resolved";
            o.hideIfFailed = true;
            o.isSpecial = true;
            o.effect.advanceQuestId = s.id;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = s.id + "_resolved";
            o.effect.repFaction = s.faction;
            o.effect.repDelta = 15;
            if (!s.relicId.empty()) {
                o.effect.giveQuestItemId = s.relicId;
                o.effect.giveQuestItemName = s.relicName;
                o.effect.giveQuestItemDesc = s.relicDesc;
            }
            n.options.push_back(std::move(o));
        }
        // Option C: Direct Item Turn-In (if Act 1 is TurnInItems!)
        if (s.act1Type == ObjectiveType::TurnInItems && !s.turnInItem.empty()) {
            DialogueOption o{};
            o.text = "I brought the " + std::to_string(s.turnInCount) + "x " + s.turnInItem + " you asked for.";
            o.tagLabel = "[" + std::to_string(s.turnInCount) + "x " + s.turnInItem + "]";
            o.nextNodeId = climaxNode;
            o.cond.reqFlag = s.id + "_started";
            o.cond.forbidFlag = s.id + "_resolved";
            o.cond.reqRealItemName = s.turnInItem;
            o.cond.reqRealItemCount = s.turnInCount;
            o.effect.advanceQuestId = s.id;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = s.id + "_resolved";
            o.effect.consumeRealItemName = s.turnInItem;
            o.effect.consumeRealItemCount = s.turnInCount;
            o.effect.repFaction = s.faction;
            o.effect.repDelta = 12;
            n.options.push_back(std::move(o));
        }
        // Option D: Report Victory / Open Climax Reward Picker once resolved!
        {
            DialogueOption o{};
            o.text = "It's done. Let's settle our account and choose my reward.";
            o.tagLabel = "[CLAIM REWARD]";
            o.nextNodeId = climaxNode;
            o.cond.reqFlag = s.id + "_resolved";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        // Option E: Report Duel / Kill / Slave Rescue if completed live in-world!
        {
            DialogueOption o{};
            o.text = "I settled things with " + s.otherName + " personally. Ready for my cut.";
            o.tagLabel = "[FIELD VICTORY]";
            o.nextNodeId = climaxNode;
            o.cond.reqFlag = s.otherIsCaptive
                ? ("freed_" + s.otherId)
                : (s.otherIsTarget ? ("target_killed_" + s.id) : ("duel_won_" + s.otherId));
            o.cond.forbidFlag = s.id + "_resolved";
            o.hideIfFailed = true;
            o.isSpecial = true;
            o.effect.advanceQuestId = s.id;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = s.id + "_resolved";
            n.options.push_back(std::move(o));
        }
        if (s.otherIsTarget) {
            DialogueOption o{};
            o.text = "I subdued " + s.otherName + " alive in the field. Ready to settle our deal.";
            o.tagLabel = "[TARGET SUBDUED]";
            o.nextNodeId = climaxNode;
            o.cond.reqFlag = "target_captured_" + s.id;
            o.cond.forbidFlag = s.id + "_resolved";
            o.hideIfFailed = true;
            o.isSpecial = true;
            o.effect.advanceQuestId = s.id;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = s.id + "_resolved";
            n.options.push_back(std::move(o));
        }
        // Option F: Quick Field Check-In / Confront Counterpart via Holo-Comm
        {
            DialogueOption o{};
            o.text = "Patch me straight to " + s.otherName + "'s position (" + s.act1Title + ").";
            o.tagLabel = "[CONFRONT TARGET]";
            o.nextNodeId = otherRoot;
            o.cond.reqFlag = s.id + "_started";
            o.cond.forbidFlag = s.id + "_resolved";
            o.hideIfFailed = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeVanillaOpt());
        n.options.push_back(MakeLeaveOpt());
        AddNode(q, std::move(n));
    }

    // ---- Dialogue Node 2: Briefing ----
    {
        DialogueNode n{};
        n.id = giverBrief;
        n.speakerName = s.giverName;
        n.speakerTitle = s.giverRole;
        n.speakerFaction = s.faction;
        n.bodyText = s.giverActiveReminder;
        {
            DialogueOption o{};
            o.text = "Move out to confront " + s.otherName + " now.";
            o.tagLabel = "[PROCEED]";
            o.nextNodeId = otherRoot;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOpt("I'll handle this on my own terms."));
        AddNode(q, std::move(n));
    }

    // ---- Dialogue Node 3: Counterpart Confrontation (Skill Checks + Duel/Slave/Assassinate + Paragon/Renegade!) ----
    {
        DialogueNode n{};
        n.id = otherRoot;
        n.speakerName = s.otherName;
        n.speakerTitle = s.otherRole;
        n.speakerFaction = s.otherFaction;
        n.bodyText = s.otherIntro;

        // 1) Primary Skill Check Resolution (FNV style!)
        {
            DialogueOption o{};
            o.text = s.skillSuccessLine;
            o.tagLabel = "[" + s.skillTag + " " + std::to_string(s.skillReq) + "]";
            o.nextNodeId = otherSkill;
            o.cond.reqSkill = s.skillCheck;
            o.cond.reqSkillLevel = s.skillReq;
            o.isSpecial = true;
            o.effect.advanceQuestId = s.id;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = s.id + "_resolved";
            o.effect.alignmentDelta = 10;
            o.effect.repFaction = s.faction;
            o.effect.repDelta = 15;
            if (s.otherIsCaptive) o.effect.freeSlavePersonaId = s.otherId;
            if (!s.relicId.empty()) {
                o.effect.giveQuestItemId = s.relicId;
                o.effect.giveQuestItemName = s.relicName;
                o.effect.giveQuestItemDesc = s.relicDesc;
            }
            n.options.push_back(std::move(o));
        }
        // 2) Secondary Skill Check or Time-Window Infiltration!
        {
            DialogueOption o{};
            bool hasWin = (s.windowStart >= 0 && s.windowEnd >= 0);
            o.text = hasWin
                ? ("Strike under cover of the timed window while " + s.otherName + "'s guard is blind.")
                : ("Outmaneuver " + s.otherName + " with precision technique.");
            o.tagLabel = hasWin
                ? ("[" + s.altSkillTag + " " + std::to_string(s.altSkillReq) + " / WINDOW]")
                : ("[" + s.altSkillTag + " " + std::to_string(s.altSkillReq) + "]");
            o.nextNodeId = otherSkill;
            o.cond.reqSkill = s.altSkillCheck;
            o.cond.reqSkillLevel = s.altSkillReq;
            if (hasWin) {
                o.cond.timeStartHour = s.windowStart;
                o.cond.timeEndHour   = s.windowEnd;
            }
            o.isSpecial = true;
            o.effect.advanceQuestId = s.id;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = s.id + "_resolved";
            if (s.otherIsCaptive) o.effect.freeSlavePersonaId = s.otherId;
            if (!s.relicId.empty()) {
                o.effect.giveQuestItemId = s.relicId;
                o.effect.giveQuestItemName = s.relicName;
                o.effect.giveQuestItemDesc = s.relicDesc;
            }
            n.options.push_back(std::move(o));
        }
        // 3) Live FP Combat Duel / Assassination / Jailbreak!
        {
            DialogueOption o{};
            o.text = s.otherIsDuelist
                ? ("Draw steel! Beat me in a 1-on-1 honor duel right here, " + s.otherName + "!")
                : (s.otherIsCaptive
                    ? ("Break the chains by force and fight off the wardens!")
                    : ("No deals. Draw your weapon — I'm ending this in blood!"));
            o.tagLabel = s.otherIsDuelist ? "[1V1 HONOR DUEL]" : "[COMBAT ENGAGE]";
            o.nextNodeId = "";
            o.isRenegade = !s.otherIsDuelist && !s.otherIsCaptive;
            o.effect.startDuelPersonaId = s.otherId;
            if (s.otherIsCaptive) o.effect.freeSlavePersonaId = s.otherId;
            n.options.push_back(std::move(o));
        }
        // 4) Paragon / Diplomatic / Ransom Cats Resolution
        {
            DialogueOption o{};
            o.text = s.paragonPitch;
            o.tagLabel = "[PARAGON / " + std::to_string(s.bribeCats) + " CATS]";
            o.nextNodeId = otherPara;
            o.cond.reqCats = s.bribeCats;
            o.isParagon = true;
            o.effect.catsDelta = -s.bribeCats;
            o.effect.advanceQuestId = s.id;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = s.paragonFlag.empty() ? (s.id + "_paragon") : s.paragonFlag;
            o.effect.alignmentDelta = 18;
            o.effect.repFaction = s.faction;
            o.effect.repDelta = 18;
            if (s.otherIsCaptive) o.effect.freeSlavePersonaId = s.otherId;
            if (!s.relicId.empty()) {
                o.effect.giveQuestItemId = s.relicId;
                o.effect.giveQuestItemName = s.relicName;
                o.effect.giveQuestItemDesc = s.relicDesc;
            }
            n.options.push_back(std::move(o));
        }
        // 5) Renegade Double-Cross / Ruthless Extortion Resolution (Schedules Delayed Fallout Event!)
        {
            DialogueOption o{};
            o.text = s.renegadePitch;
            o.tagLabel = "[RENEGADE / DOUBLE-CROSS]";
            o.nextNodeId = otherRene;
            o.isRenegade = true;
            o.effect.advanceQuestId = s.id;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = s.renegadeFlag.empty() ? (s.id + "_renegade") : s.renegadeFlag;
            o.effect.alignmentDelta = -22;
            o.effect.catsDelta = s.bribeCats + 1200;
            o.effect.repFaction = s.otherFaction;
            o.effect.repDelta = 15;
            if (!s.delayedEventId.empty()) {
                o.effect.scheduleEventId = s.delayedEventId;
                o.effect.scheduleDelayHours = s.delayedEventHours;
                o.effect.outcomeSummary = "Fallout from " + s.title + " erupts across " + s.regionName + "!";
            }
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOpt("Back off and plan my move."));
        AddNode(q, std::move(n));
    }

    // ---- Nodes 4/5/6: Branching Resolution Cutscenes leading into Climax Reward Picker ----
    auto addResNode = [&](const std::string& nid, const std::string& body, const std::string& extraFlag) {
        DialogueNode n{};
        n.id = nid;
        n.speakerName = s.otherName;
        n.speakerTitle = s.otherRole;
        n.speakerFaction = s.otherFaction;
        n.bodyText = body;
        {
            DialogueOption o{};
            o.text = "Return to " + s.giverName + " and claim my reward.";
            o.tagLabel = "[TO CLIMAX]";
            o.nextNodeId = climaxNode;
            o.isSpecial = true;
            o.effect.setFlag = extraFlag;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOpt("Carry the news back later."));
        AddNode(q, std::move(n));
    };

    addResNode(otherSkill,
               s.otherName + " stares in stunned silence as your mastery dismantles their leverage completely. "
               "\"Take what you came for. Word of this will travel from " + s.regionName + " to the border.\"",
               s.id + "_resolved");
    addResNode(otherPara,
               "Coin and honor settle what blades could have ruined. " + s.otherName + " inclines their head: "
               "\"Rare to meet someone on this continent who keeps their word. " + s.regionName + " remembers.\"",
               s.id + "_resolved");
    addResNode(otherRene,
               s.otherName + " grins coldly as the blood-money changes hands. \"Smart choice. " + s.giverName +
               " will be furious — expect hunters on the road within hours, but you're already richer for it.\"",
               s.id + "_resolved");

    // ---- Node 7: Climax & Multi-Reward Picker (Cats / Skill / Forge / Companion / Town-Building Deed!) ----
    {
        DialogueNode n{};
        n.id = climaxNode;
        n.speakerName = s.giverName;
        n.speakerTitle = s.giverRole;
        n.speakerFaction = s.faction;
        n.bodyText = s.climaxIntro;
        {
            DialogueOption o{};
            o.text = "Open the Reward Ledger — I'll pick my payment.";
            o.tagLabel = "[CHOOSE REWARD]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.advanceQuestId = s.id;
            o.effect.openRewardPicker = true;
            if (!s.townId.empty()) {
                o.effect.claimTownId = s.townId;
                o.effect.claimTownFaction = s.faction;
            }
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOpt("I'll claim my reward later."));
        AddNode(q, std::move(n));
    }

    outQuests.push_back(std::move(q));
}

} // namespace qbuild
} // namespace bfp
