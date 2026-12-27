#include "rpg/quest_engine.h"
#include "rpg/quest_builder_helpers.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace bfp {
namespace {

// ============================================================================
// Helper Builders — keeps dialogue graphs crystal-clear, warning-free, and
// 100% type-checked against quest_engine.h
// ============================================================================

inline void AddNode(QuestDef& q, DialogueNode node) {
    std::string key = node.id;
    q.dialogueNodes.emplace(std::move(key), std::move(node));
}

inline DialogueOption MakeLeaveOption(const char* text = "Step back. We will talk later.") {
    DialogueOption opt{};
    opt.text = text;
    opt.nextNodeId = "";
    return opt;
}

inline DialogueOption MakeVanillaOption(const char* text = "[TRADE / VANILLA] Let's talk regular business.") {
    DialogueOption opt{};
    opt.text = text;
    opt.tagLabel = "[VANILLA]";
    opt.nextNodeId = "";
    opt.effect.openVanillaDialogue = true;
    return opt;
}

// Deterministic xorshift32 PRNG (never traps at 0)
inline uint32_t NextRng(uint32_t& state) {
    uint32_t x = (state != 0u) ? state : 0xB33F2026u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
}

// Verified Kenshi town anchors (unified with qbuild::kPos* coordinates)
const Vec3 kTownHub              = qbuild::kPosHub;
const Vec3 kTownSquin            = qbuild::kPosSquin;
const Vec3 kTownShark            = qbuild::kPosShark;
const Vec3 kTownHeng             = qbuild::kPosHeng;
const Vec3 kTownBlackDesertCity  = qbuild::kPosBlackDesertCity;
const Vec3 kTownRebirthRoad      = qbuild::kPosRebirthRoad;
const Vec3 kTownAdmag            = qbuild::kPosAdmag;
const Vec3 kTownWorldsEnd        = qbuild::kPosWorldsEnd;

// ============================================================================
// CHAIN 1: "The Shattered Crown of the Second Empire" (5-Act Relic Mega-Chain)
// ============================================================================
QuestDef BuildChain1ShatteredCrown() {
    QuestDef q{};
    q.id = "chain1_shattered_crown";
    q.chainName = "Relic Saga — Acts I-V";
    q.title = "The Shattered Crown of the Second Empire";
    q.summary =
        "Rogue Tech Hunter Archivist Vex has traced three Second Empire Cipher Shards "
        "scattered across The Hub, Squin, and Shark. Reassembling them will triangulate "
        "Cat-Lon's hidden Relic Forge in the Black Desert — unless Traders Guild Overseer "
        "Kess intercepts the signal first.";
    q.primaryFaction = QuestFactionId::TechHunters;
    q.recommendedLevel = 15;
    q.isRadiant = false;
    q.giverPersonaId = "vex";

    // --- Stages 0..4 + Alternate Timeout Stage 5 ---
    {
        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Act I: The Broken Frequency";
        s.objectiveText =
            "Recover Cipher Shard I for Archivist Vex at The Hub: hit the Night Dead-Drop "
            "(22:00-05:00), or crack Vex's encrypted receiver early with [SCIENCE 20] or [STEALTH 20].";
        s.type = ObjectiveType::WaitForTimeWindow;
        s.targetPersonaId = "vex";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        s.reqRelicId = "cipher_shard_1";
        s.windowStartHour = 22;
        s.windowEndHour = 5;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 1;
        s.title = "Act II: Iron & Horns in Squin";
        s.objectiveText =
            "Confront Warlord Krag the Unbroken in Squin for Cipher Shard II. Beat him in a 1v1 "
            "Honor Duel, prove your might ([STRENGTH 35] / [MARTIAL ARTS 30]), or buy the shard for 5,000 Cats.";
        s.type = ObjectiveType::WinDuel;
        s.targetPersonaId = "krag";
        s.targetZoneName = "Squin";
        s.waypointWorld = kTownSquin;
        s.hasWaypoint = true;
        s.reqRelicId = "cipher_shard_2";
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 2;
        s.title = "Act III: Smoke Over Shark";
        s.objectiveText =
            "Infiltrate Silas the Swamp Broker in Shark for Cipher Shard III and the Syndicate "
            "Black-Ledger. Deliver 3x Hashish or 2x Grog, intimidate him ([ASSASSINATION 25]), or pay 4,000 Cats.";
        s.type = ObjectiveType::TurnInItems;
        s.targetPersonaId = "silas";
        s.targetZoneName = "Shark";
        s.waypointWorld = kTownShark;
        s.hasWaypoint = true;
        s.reqItemName = "Hashish";
        s.reqItemCount = 3;
        s.reqRelicId = "cipher_shard_3";
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 3;
        s.title = "Act IV: 18-Hour Race to the Relic Forge";
        s.objectiveText =
            "Overseer Kess intercepted the triangulated Second Empire pulse! Reach Black Desert City "
            "within 18 in-game hours to break Kess's blockade — or betray Vex and sell all three shards to the Guild.";
        s.type = ObjectiveType::TravelToZone;
        s.targetPersonaId = "kess";
        s.targetZoneName = "Black Desert City";
        s.waypointWorld = kTownBlackDesertCity;
        s.hasWaypoint = true;
        s.deadlineHours = 18.0f;
        s.timeoutStage = 5;
        s.timeoutSummary =
            "Time ran out! Traders Guild heavy mercenaries fortified Cat-Lon's Relic Forge. "
            "Confront Overseer Kess to break the lockdown by force or technical override.";
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 4;
        s.title = "Act V: The Shattered Crown";
        s.objectiveText =
            "The Relic Forge vault doors stand open. Speak with Archivist Vex to decide the fate of "
            "the Second Empire archive and claim one of five legendary rewards.";
        s.type = ObjectiveType::ChooseReward;
        s.targetPersonaId = "vex";
        s.targetZoneName = "Black Desert City";
        s.waypointWorld = kTownBlackDesertCity;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 5;
        s.nextStage = 4;
        s.title = "Act IV-B: Siege of the Fortified Vault";
        s.objectiveText =
            "The 18-hour race expired and Guild mercenaries sealed the Relic Forge! Confront Overseer Kess: "
            "defeat her in combat, crack the lockdown ([SCIENCE 35]), or strike a ruthless Guild bargain.";
        s.type = ObjectiveType::WinDuel;
        s.targetPersonaId = "kess";
        s.targetZoneName = "Black Desert City";
        s.waypointWorld = kTownBlackDesertCity;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }

    // --- 5-Choice Legendary Reward Picker ---
    {
        RewardChoice r{};
        r.id = "crown_treasury";
        r.title = "Second Empire Treasury (35,000 Cats)";
        r.description = "Liquidate the vault's mint-grade Skeleton alloy ingots for 35,000 Cats.";
        r.kind = RewardKind::Cats;
        r.amount = 35000;
        r.faction = QuestFactionId::TechHunters;
        r.factionRep = 15;
        r.setsFlag = "crown_reward_treasury";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "crown_neural_overclock";
        r.title = "Cat-Lon's Neural Overclock (+12 Martial Arts & +10 Katanas)";
        r.description = "Imprint a Second Empire combat reflex cartridge directly into your nervous system.";
        r.kind = RewardKind::SkillUpgrade;
        r.skillStat = SKILL_MARTIAL_ARTS;
        r.skillDelta = 12.0f;
        r.skillStat2 = SKILL_KATANAS;
        r.skillDelta2 = 10.0f;
        r.faction = QuestFactionId::TechHunters;
        r.factionRep = 15;
        r.setsFlag = "crown_neural_installed";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "crown_meitou_forge";
        r.title = "Meitou Relic Edge Forge (+0.85 Cut & +0.45 Blunt)";
        r.description = "Temper your equipped weapon in the Second Empire's plasma-quench crucible.";
        r.kind = RewardKind::WeaponForgeUpgrade;
        r.cutBonus = 0.85f;
        r.bluntBonus = 0.45f;
        r.faction = QuestFactionId::TechHunters;
        r.factionRep = 15;
        r.setsFlag = "crown_meitou_forged";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "crown_recruit_vex";
        r.title = "Recruit Archivist Vex (Permanent Companion)";
        r.description = "Archivist Vex swears her blade, maps, and Second Empire schematics to your squad permanently.";
        r.kind = RewardKind::RecruitCompanion;
        r.companionPersonaId = "vex";
        r.faction = QuestFactionId::TechHunters;
        r.factionRep = 25;
        r.paragonDelta = 15;
        r.setsFlag = "vex_recruited";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "crown_imperial_deed";
        r.title = "Imperial Charter Deed (Building Ownership Transfer)";
        r.description = "Use an authenticated Second Empire municipal charter to seize ownership of the nearest town/outpost building.";
        r.kind = RewardKind::BuildingOwnershipDeed;
        r.faction = QuestFactionId::BorderFreeholders;
        r.factionRep = 20;
        r.setsFlag = "crown_building_deed";
        q.rewardChoices.push_back(std::move(r));
    }

    // --- Dialogue Graph: Archivist Vex ---
    {
        DialogueNode n{};
        n.id = "vex_root";
        n.speakerName = "Archivist Vex";
        n.speakerTitle = "Rogue Tech Hunter";
        n.speakerFaction = QuestFactionId::TechHunters;
        n.bodyText =
            "Keep your voice low and your hand off your hilt. The Machinists think this brass "
            "receiver is dead scrap, but at midnight it hums on a Second Empire command band. "
            "Three Cipher Shards. One sealed Relic Forge left behind by Cat-Lon's engineers. "
            "Interested in changing who owns the wasteland, drifter?";

        {
            DialogueOption o{};
            o.text = "Tell me about the Shattered Crown and these three Cipher Shards.";
            o.tagLabel = "[BEGIN SAGA]";
            o.nextNodeId = "vex_briefing";
            o.cond.forbidFlag = "crown_started";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Wait for the dead of night and sweep The Hub's ruins for Cipher Shard I.";
            o.tagLabel = "[NIGHT 22:00-05:00]";
            o.nextNodeId = "vex_shard1_done";
            o.cond.reqFlag = "crown_started";
            o.cond.forbidFlag = "crown_shard1";
            o.cond.timeStartHour = 22;
            o.cond.timeEndHour = 5;
            o.hideIfFailed = false;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "crown_shard1";
            o.effect.giveQuestItemId = "cipher_shard_1";
            o.effect.giveQuestItemName = "Cipher Shard I (Hub Harmonic)";
            o.effect.giveQuestItemDesc = "First fractured tuning key of Cat-Lon's Second Empire vault.";
            o.effect.repFaction = QuestFactionId::TechHunters;
            o.effect.repDelta = 10;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Hand me the receiver. I can phase-lock the harmonic carrier right now without waiting for dark.";
            o.tagLabel = "[SCIENCE 20]";
            o.nextNodeId = "vex_shard1_science";
            o.cond.reqSkill = SKILL_SCIENCE;
            o.cond.reqSkillLevel = 20;
            o.cond.forbidFlag = "crown_shard1";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "crown_shard1";
            o.effect.giveQuestItemId = "cipher_shard_1";
            o.effect.giveQuestItemName = "Cipher Shard I (Decoded Early)";
            o.effect.giveQuestItemDesc = "Triangulated ahead of schedule using Second Empire frequency math.";
            o.effect.grantSkill = SKILL_SCIENCE;
            o.effect.grantSkillDelta = 2.0f;
            o.effect.repFaction = QuestFactionId::TechHunters;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "I already spotted your dead-drop cache in the rubble. Let me ghost in and lift it in daylight.";
            o.tagLabel = "[STEALTH 20]";
            o.nextNodeId = "vex_shard1_stealth";
            o.cond.reqSkill = SKILL_STEALTH;
            o.cond.reqSkillLevel = 20;
            o.cond.forbidFlag = "crown_shard1";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "crown_shard1";
            o.effect.giveQuestItemId = "cipher_shard_1";
            o.effect.giveQuestItemName = "Cipher Shard I (Shadow Lift)";
            o.effect.giveQuestItemDesc = "Lifted clean from beneath the dust-bandit lookouts.";
            o.effect.grantSkill = SKILL_STEALTH;
            o.effect.grantSkillDelta = 2.0f;
            o.effect.repFaction = QuestFactionId::TechHunters;
            o.effect.repDelta = 10;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Kess's blockade is broken and the Relic Forge stands open. Time to decide the Crown's fate.";
            o.tagLabel = "[ACT V CLIMAX]";
            o.nextNodeId = "vex_vault_climax";
            o.cond.reqFlag = "crown_vault_open";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "I sold the Cipher Shards to Overseer Kess, Vex. Business is business.";
            o.tagLabel = "[BETRAYED VEX]";
            o.nextNodeId = "vex_betrayed_confront";
            o.cond.reqFlag = "betrayed_vex_to_guild";
            o.hideIfFailed = true;
            o.isRenegade = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeVanillaOption());
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vex_briefing";
        n.speakerName = "Archivist Vex";
        n.speakerTitle = "Rogue Tech Hunter";
        n.speakerFaction = QuestFactionId::TechHunters;
        n.bodyText =
            "Shard I is buried in a Hub dead-drop that only beacons between 22:00 and 05:00 — "
            "unless you have the science or stealth to bypass the window. Shard II sits on the belt "
            "of Warlord Krag in Squin, who only respects steel or heavy coin. Shard III disappeared "
            "into Silas's smuggling ledger in Shark. Bring all three together and we crack the vault.";

        {
            DialogueOption o{};
            o.text = "I'm in. Mark the dead-drop and let's hunt the Shattered Crown.";
            o.tagLabel = "[START QUEST]";
            o.nextNodeId = "vex_root";
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 0;
            o.effect.setFlag = "crown_started";
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption("Give me a moment to prepare."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vex_shard1_done";
        n.speakerName = "Archivist Vex";
        n.speakerTitle = "Rogue Tech Hunter";
        n.speakerFaction = QuestFactionId::TechHunters;
        n.bodyText =
            "Clean midnight sweep. Feel that cold thrum in the alloy? That's genuine Second Empire "
            "resonance. Next stop is Squin — Warlord Krag wears Shard II like a war trophy. "
            "Don't blink when he draws.";
        n.options.push_back(MakeLeaveOption("Heading for Squin."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vex_shard1_science";
        n.speakerName = "Archivist Vex";
        n.speakerTitle = "Rogue Tech Hunter";
        n.speakerFaction = QuestFactionId::TechHunters;
        n.bodyText =
            "By Stobe's rusting ribs — you inverted the carrier phase in thirty seconds! Most "
            "Machinists in World's End couldn't pull that off with a full lab. Shard I is ours. "
            "Next stop: Warlord Krag in Squin for Shard II.";
        n.options.push_back(MakeLeaveOption("On my way to Squin."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vex_shard1_stealth";
        n.speakerName = "Archivist Vex";
        n.speakerTitle = "Rogue Tech Hunter";
        n.speakerFaction = QuestFactionId::TechHunters;
        n.bodyText =
            "Not a single dust-rat even turned their head. You move like a shadow off a dune. "
            "Shard I is secured. Now head south-west to Squin and pry Shard II from Warlord Krag.";
        n.options.push_back(MakeLeaveOption("Krag is next."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vex_vault_climax";
        n.speakerName = "Archivist Vex";
        n.speakerTitle = "Rogue Tech Hunter";
        n.speakerFaction = QuestFactionId::TechHunters;
        n.bodyText =
            "Look at it... rows of pristine Second Empire neural cores, Meitou quenching baths, "
            "and forgotten city charters untouched since Cat-Lon fell into madness. The console is "
            "waiting on your command key. Who inherits the Second Empire's fire?";

        {
            DialogueOption o{};
            o.text = "[PARAGON] Broadcast the schematics to every free border town. No faction hoards the future.";
            o.tagLabel = "[PARAGON]";
            o.nextNodeId = "";
            o.isParagon = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "crown_ending_open_knowledge";
            o.effect.alignmentDelta = 25;
            o.effect.repFaction = QuestFactionId::BorderFreeholders;
            o.effect.repDelta = 25;
            o.effect.scheduleEventId = "event_crown_free_broadcast";
            o.effect.scheduleDelayHours = 8.0f;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[TECH HUNTERS] Seal the archive under Tech Hunter stewardship so it never fuels another war.";
            o.tagLabel = "[TECH HUNTERS]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "crown_ending_machinists";
            o.effect.alignmentDelta = 10;
            o.effect.repFaction = QuestFactionId::TechHunters;
            o.effect.repDelta = 30;
            o.effect.scheduleEventId = "event_crown_machinist_grant";
            o.effect.scheduleDelayHours = 8.0f;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[RENEGADE] Overclock the forge for war-profiteering and lock down the trade lanes.";
            o.tagLabel = "[RENEGADE]";
            o.nextNodeId = "";
            o.isRenegade = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "crown_ending_weaponized";
            o.effect.alignmentDelta = -25;
            o.effect.repFaction = QuestFactionId::TradersGuild;
            o.effect.repDelta = 20;
            o.effect.scheduleEventId = "event_crown_war_profiteers";
            o.effect.scheduleDelayHours = 8.0f;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[PARAGON / DESTROY] Purge the Crown core after taking our spoil — no tyrant rises again.";
            o.tagLabel = "[PURGE CORE]";
            o.nextNodeId = "";
            o.isParagon = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "crown_ending_destroyed";
            o.effect.alignmentDelta = 20;
            o.effect.repFaction = QuestFactionId::AntiSlavers;
            o.effect.repDelta = 25;
            o.effect.scheduleEventId = "event_crown_ash_silence";
            o.effect.scheduleDelayHours = 8.0f;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vex_betrayed_confront";
        n.speakerName = "Archivist Vex";
        n.speakerTitle = "Rogue Tech Hunter";
        n.speakerFaction = QuestFactionId::TechHunters;
        n.bodyText =
            "You handed Cat-Lon's key to the slaver-lords of Heng for a sack of blood-stained Cats. "
            "Take your guild silver and walk out of my sight before I test a prototype bolt on your spine.";
        n.options.push_back(MakeLeaveOption("Say nothing and walk away."));
        AddNode(q, std::move(n));
    }

    // --- Dialogue Graph: Warlord Krag the Unbroken (Act II) ---
    {
        DialogueNode n{};
        n.id = "krag_root";
        n.speakerName = "Warlord Krag the Unbroken";
        n.speakerTitle = "Shek Champion Duelist";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "Flatskin — or whatever bone-thin wanderer stands before me — you stare at the metal "
            "shard on my belt as if wishing could unbuckle it. My horns are uncut because nobody "
            "in Squin has taken what is mine. Speak fast: steel, strength, or coin?";

        {
            DialogueOption o{};
            o.text = "You know my name from the Iron Arena, Krag. Give a Grand Champion his due.";
            o.tagLabel = "[ARENA CHAMPION]";
            o.nextNodeId = "krag_arena_respect";
            o.cond.reqFlag = "arena_champion";
            o.cond.forbidFlag = "crown_shard2";
            o.hideIfFailed = true;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "crown_shard2";
            o.effect.giveQuestItemId = "cipher_shard_2";
            o.effect.giveQuestItemName = "Cipher Shard II (Shek Trophy)";
            o.effect.giveQuestItemDesc = "Relinquished with warrior's respect by Warlord Krag.";
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 20;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Draw your blade, Krag. I challenge you to a 1v1 Honor Duel for Cipher Shard II!";
            o.tagLabel = "[HONOR DUEL]";
            o.nextNodeId = "krag_duel_start";
            o.cond.forbidFlag = "crown_shard2";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.startDuelPersonaId = "krag";
            o.effect.setFlag = "krag_duel_challenged";
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "The duel is over, Krag. You yielded — hand over Cipher Shard II.";
            o.tagLabel = "[CLAIM SHARD II]";
            o.nextNodeId = "krag_duel_victory";
            o.cond.reqFlag = "krag_duel_challenged";
            o.cond.forbidFlag = "crown_shard2";
            o.hideIfFailed = true;
            o.isParagon = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "crown_shard2";
            o.effect.giveQuestItemId = "cipher_shard_2";
            o.effect.giveQuestItemName = "Cipher Shard II (Won in Duel)";
            o.effect.giveQuestItemDesc = "Won cleanly in an Iron Honor Duel against Warlord Krag.";
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 20;
            o.effect.alignmentDelta = 10;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Heft his Fragment Axe one-handed and slam the haft into the stone. \"Still think I'm soft?\"";
            o.tagLabel = "[STRENGTH 35]";
            o.nextNodeId = "krag_respect_win";
            o.cond.reqSkill = SKILL_STRENGTH;
            o.cond.reqSkillLevel = 35;
            o.cond.forbidFlag = "crown_shard2";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "crown_shard2";
            o.effect.giveQuestItemId = "cipher_shard_2";
            o.effect.giveQuestItemName = "Cipher Shard II (Iron Respect)";
            o.effect.giveQuestItemDesc = "Earned through a display of raw Shek-worthy strength.";
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Step inside his guard bare-handed and stop a palm strike a hair from his jaw.";
            o.tagLabel = "[MARTIAL ARTS 30]";
            o.nextNodeId = "krag_respect_win";
            o.cond.reqSkill = SKILL_MARTIAL_ARTS;
            o.cond.reqSkillLevel = 30;
            o.cond.forbidFlag = "crown_shard2";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "crown_shard2";
            o.effect.giveQuestItemId = "cipher_shard_2";
            o.effect.giveQuestItemName = "Cipher Shard II (Unarmed Mastery)";
            o.effect.giveQuestItemDesc = "Krag respected the discipline of an empty-hand master.";
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Keep your blood inside your veins. Here is 5,000 Cats for the shard.";
            o.tagLabel = "[5,000 CATS]";
            o.nextNodeId = "krag_buyout_win";
            o.cond.reqCats = 5000;
            o.cond.forbidFlag = "crown_shard2";
            o.hideIfFailed = false;
            o.effect.catsDelta = -5000;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "crown_shard2";
            o.effect.giveQuestItemId = "cipher_shard_2";
            o.effect.giveQuestItemName = "Cipher Shard II (Bought)";
            o.effect.giveQuestItemDesc = "Purchased from Warlord Krag with heavy coin.";
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeVanillaOption());
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "krag_duel_start";
        n.speakerName = "Warlord Krag the Unbroken";
        n.speakerTitle = "Shek Champion Duelist";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "HA! Now you speak the tongue of Kral! Clear the dust and raise your guard — "
            "if you beat me into the dirt, the shard is yours!";
        n.options.push_back(MakeLeaveOption("[FIGHT DUEL]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "krag_duel_victory";
        n.speakerName = "Warlord Krag the Unbroken";
        n.speakerTitle = "Shek Champion Duelist";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "A clean strike... my ribs will sing of that bout for a season. Take Cipher Shard II, "
            "warrior. Tell that swamp rat Silas in Shark that Krag's debt is paid in steel.";
        n.options.push_back(MakeLeaveOption("Next stop: Shark."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "krag_respect_win";
        n.speakerName = "Warlord Krag the Unbroken";
        n.speakerTitle = "Shek Champion Duelist";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "Hah! Not many wanderers can match my stance without flinching. Take the shard — "
            "it was only weighing down my belt. Seek Silas in Shark for the third piece.";
        n.options.push_back(MakeLeaveOption("I'll find Silas in Shark."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "krag_arena_respect";
        n.speakerName = "Warlord Krag the Unbroken";
        n.speakerTitle = "Shek Champion Duelist";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "You defeated General Varn himself? Then I will not waste your edge on a tavern squabble. "
            "Take Cipher Shard II with the salute of Squin. Silas in Shark holds the last piece.";
        n.options.push_back(MakeLeaveOption("Honor to you, Krag."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "krag_buyout_win";
        n.speakerName = "Warlord Krag the Unbroken";
        n.speakerTitle = "Shek Champion Duelist";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "A merchant's answer... though five thousand Cats buys good sake and fresh armor plates. "
            "Take your shiny scrap. Silas in Shark has the last shard.";
        n.options.push_back(MakeLeaveOption("Heading to Shark."));
        AddNode(q, std::move(n));
    }

    // --- Dialogue Graph: Silas the Swamp Broker (Act III -> Cross-links to Chain IV!) ---
    {
        DialogueNode n{};
        n.id = "silas_root";
        n.speakerName = "Silas the Swamp Broker";
        n.speakerTitle = "Swamp Syndicate Fixer";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "Easy on the boardwalks, friend — Shark's mud swallows people who ask too loudly "
            "about Second Empire toys. Yes, I've got Cipher Shard III locked beside a little "
            "Syndicate Black-Ledger nobody in Heng wants read aloud. What are you bringing to my table?";

        {
            DialogueOption o{};
            o.text = "Three bricks of prime Swamp Hashish. Hand over Shard III and the ledger.";
            o.tagLabel = "[3x HASHISH]";
            o.nextNodeId = "silas_deal_complete";
            o.cond.reqRealItemName = "Hashish";
            o.cond.reqRealItemCount = 3;
            o.cond.forbidFlag = "crown_shard3";
            o.hideIfFailed = false;
            o.effect.consumeRealItemName = "Hashish";
            o.effect.consumeRealItemCount = 3;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 3;
            o.effect.setFlag = "crown_shard3";
            o.effect.giveQuestItemId = "black_ledger";
            o.effect.giveQuestItemName = "Syndicate Black-Ledger";
            o.effect.giveQuestItemDesc =
                "Cipher Shard III plus encrypted Heng bribery records linking Broker Vane to The Whisper.";
            o.effect.repFaction = QuestFactionId::SwampSyndicate;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Two jugs of top-shelf Grog. Dry throats pay higher in the Swamp.";
            o.tagLabel = "[2x GROG]";
            o.nextNodeId = "silas_deal_complete";
            o.cond.reqRealItemName = "Grog";
            o.cond.reqRealItemCount = 2;
            o.cond.forbidFlag = "crown_shard3";
            o.hideIfFailed = false;
            o.effect.consumeRealItemName = "Grog";
            o.effect.consumeRealItemCount = 2;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 3;
            o.effect.setFlag = "crown_shard3";
            o.effect.giveQuestItemId = "black_ledger";
            o.effect.giveQuestItemName = "Syndicate Black-Ledger";
            o.effect.giveQuestItemDesc =
                "Cipher Shard III plus encrypted Heng bribery records linking Broker Vane to The Whisper.";
            o.effect.repFaction = QuestFactionId::SwampSyndicate;
            o.effect.repDelta = 10;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Press a cold knuckle to his carotid nerve. \"You'll sleep forever if that box isn't open in three seconds.\"";
            o.tagLabel = "[ASSASSINATION 25]";
            o.nextNodeId = "silas_intimidated";
            o.cond.reqSkill = SKILL_ASSASSINATION;
            o.cond.reqSkillLevel = 25;
            o.cond.forbidFlag = "crown_shard3";
            o.hideIfFailed = false;
            o.isRenegade = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 3;
            o.effect.setFlag = "crown_shard3";
            o.effect.giveQuestItemId = "black_ledger";
            o.effect.giveQuestItemName = "Syndicate Black-Ledger";
            o.effect.giveQuestItemDesc =
                "Cipher Shard III and the Syndicate Black-Ledger, taken at knifepoint from Silas.";
            o.effect.alignmentDelta = -10;
            o.effect.repFaction = QuestFactionId::SwampSyndicate;
            o.effect.repDelta = -5;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Four thousand Cats, counted on the barrel. No questions.";
            o.tagLabel = "[4,000 CATS]";
            o.nextNodeId = "silas_deal_complete";
            o.cond.reqCats = 4000;
            o.cond.forbidFlag = "crown_shard3";
            o.hideIfFailed = false;
            o.effect.catsDelta = -4000;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 3;
            o.effect.setFlag = "crown_shard3";
            o.effect.giveQuestItemId = "black_ledger";
            o.effect.giveQuestItemName = "Syndicate Black-Ledger";
            o.effect.giveQuestItemDesc =
                "Cipher Shard III plus encrypted Heng bribery records linking Broker Vane to The Whisper.";
            o.effect.repFaction = QuestFactionId::SwampSyndicate;
            o.effect.repDelta = 10;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeVanillaOption());
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "silas_deal_complete";
        n.speakerName = "Silas the Swamp Broker";
        n.speakerTitle = "Swamp Syndicate Fixer";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "Pleasure doing business. Here's Cipher Shard III — and take the Black-Ledger too; "
            "show it to The Whisper after sundown if you want real shadow work. Wait — hear that "
            "whine?! All three shards just pinged! Traders Guild Overseer Kess is already racing "
            "to Black Desert City. You've got 18 hours before she locks the Relic Forge!";
        n.options.push_back(MakeLeaveOption("18 hours... I'm moving now!"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "silas_intimidated";
        n.speakerName = "Silas the Swamp Broker";
        n.speakerTitle = "Swamp Syndicate Fixer";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "Ghk — easy! Take the damn Shard AND the Black-Ledger! Just know you tripped the "
            "triangulation pulse by snapping them together — Overseer Kess's Guild relay in Heng "
            "just lit up! You've got 18 hours before her heavies fortify the Black Desert vault!";
        n.options.push_back(MakeLeaveOption("Keep your mouth shut, Silas."));
        AddNode(q, std::move(n));
    }

    // --- Dialogue Graph: Overseer Kess (Act IV Timed Race / Stage 5 Siege / Betrayal) ---
    {
        DialogueNode n{};
        n.id = "kess_root";
        n.speakerName = "Overseer Kess";
        n.speakerTitle = "Traders Guild Envoy";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Ah, Archivist Vex's errand-runner. How punctual — or perhaps a few hours too slow. "
            "My Guild listening posts triangulated your Second Empire frequency the moment the "
            "third shard sang. Be sensible: hand over the shards for 20,000 Cats in clean Guild "
            "promissory coin, or bleed on the acid iron of the Black Desert.";

        {
            DialogueOption o{};
            o.text = "Not a chance, Kess. Draw steel — I'm breaking your blockade right here!";
            o.tagLabel = "[CONTEST VAULT / DUEL]";
            o.nextNodeId = "kess_duel_open";
            o.cond.forbidFlag = "crown_vault_open";
            o.hideIfFailed = false;
            o.isParagon = true;
            o.effect.startDuelPersonaId = "kess";
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "crown_vault_open";
            o.effect.alignmentDelta = 10;
            o.effect.repFaction = QuestFactionId::TechHunters;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Splice the three shards into the Guild relay and invert Kess's perimeter lock remotely.";
            o.tagLabel = "[SCIENCE 35]";
            o.nextNodeId = "kess_science_outplay";
            o.cond.reqSkill = SKILL_SCIENCE;
            o.cond.reqSkillLevel = 35;
            o.cond.forbidFlag = "crown_vault_open";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "crown_vault_open";
            o.effect.alignmentDelta = 15;
            o.effect.grantSkill = SKILL_SCIENCE;
            o.effect.grantSkillDelta = 3.0f;
            o.effect.repFaction = QuestFactionId::TechHunters;
            o.effect.repDelta = 20;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[RENEGADE: Betray Vex] Deal. All three Cipher Shards are yours — pay me the 20,000 Cats now.";
            o.tagLabel = "[RENEGADE BETRAYAL]";
            o.nextNodeId = "kess_betrayal_done";
            o.cond.forbidFlag = "betrayed_vex_to_guild";
            o.hideIfFailed = false;
            o.isRenegade = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "betrayed_vex_to_guild";
            o.effect.catsDelta = 20000;
            o.effect.alignmentDelta = -30;
            o.effect.repFaction = QuestFactionId::TradersGuild;
            o.effect.repDelta = 30;
            o.effect.scheduleEventId = "event_guild_monopoly_tax";
            o.effect.scheduleDelayHours = 8.0f;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Let's finalize my cut of the vault spoils from our Guild deal.";
            o.tagLabel = "[CLAIM GUILD SPOILS]";
            o.nextNodeId = "kess_betrayal_done";
            o.cond.reqFlag = "betrayed_vex_to_guild";
            o.cond.forbidFlag = "completed_chain1_shattered_crown";
            o.hideIfFailed = true;
            o.isRenegade = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeVanillaOption());
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "kess_duel_open";
        n.speakerName = "Overseer Kess";
        n.speakerTitle = "Traders Guild Envoy";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Idealism is the most expensive luxury in Kenshi. Guards — step back! I will carve "
            "those shards off this drifter's corpse myself! (Defeat Kess and return to Vex at the vault!)";
        n.options.push_back(MakeLeaveOption("[FIGHT OVERSEER KESS]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "kess_science_outplay";
        n.speakerName = "Overseer Kess";
        n.speakerTitle = "Traders Guild Envoy";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "What—?! You just overloaded my Guild cipher-scramblers and popped the inner vault seal! "
            "Blast you, Tech Hunter! The Traders Guild will remember this humiliation.";
        n.options.push_back(MakeLeaveOption("Return to Vex inside the Relic Forge."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "kess_betrayal_done";
        n.speakerName = "Overseer Kess";
        n.speakerTitle = "Traders Guild Envoy";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Magnificent pragmatism. Twenty thousand Cats transferred straight to your pouch, "
            "plus your pick of the vault's inner spoils. The Traders Guild always rewards partners "
            "who understand the true price of loyalty.";
        {
            DialogueOption o{};
            o.text = "Claim the spoils.";
            o.tagLabel = "[CHOOSE REWARD]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain1_shattered_crown";
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    return q;
}

// ============================================================================
// CHAIN 2: "Chains of the Rebirth Road" (3-Act Slave Liberation Chain)
// ============================================================================
QuestDef BuildChain2ChainsOfRebirth() {
    QuestDef q{};
    q.id = "chain2_chains_of_rebirth";
    q.chainName = "Liberation Chronicle — Acts I-III";
    q.title = "Chains of the Rebirth Road";
    q.summary =
        "Renn the Broken begs you to rescue his friend Mira of the Iron Palm before Warden Voss's "
        "slave caravan marches her into Rebirth within 24 hours. Free her by stealth, ransom, "
        "violent jailbreak — or betray Renn to the slavers for cold Guild coin.";
    q.primaryFaction = QuestFactionId::AntiSlavers;
    q.recommendedLevel = 10;
    q.isRadiant = false;
    q.giverPersonaId = "renn";

    // --- Stages 0..2 + Alternate Timeout Stage 3 ---
    {
        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Act I: Before the Caravan Marches (24h Deadline!)";
        s.objectiveText =
            "Reach the Rebirth Road Slaver Camp within 24 in-game hours before Warden Voss breaks camp "
            "with Mira of the Iron Palm.";
        s.type = ObjectiveType::FreeSlave;
        s.targetPersonaId = "mira";
        s.targetZoneName = "Rebirth Road";
        s.waypointWorld = kTownRebirthRoad;
        s.hasWaypoint = true;
        s.deadlineHours = 24.0f;
        s.timeoutStage = 3;
        s.timeoutSummary =
            "The 24-hour deadline expired! Warden Voss marched Mira onto the Rebirth Road under double guard.";
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 1;
        s.title = "Act II: Break the Iron Collar";
        s.objectiveText =
            "Decide Mira's fate at the Slaver Camp: Stealth-lockpick her shackles ([LOCKPICKING 20] or "
            "Night 21:00-05:00), ransom her from Warden Voss (3,500 Cats or [TOUGHNESS 25] for 1,500 Cats), "
            "start a jailbreak duel, or betray Renn to Voss.";
        s.type = ObjectiveType::FreeSlave;
        s.targetPersonaId = "mira";
        s.targetZoneName = "Rebirth Road";
        s.waypointWorld = kTownRebirthRoad;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 2;
        s.title = "Act III: Unchained";
        s.objectiveText =
            "Mira of the Iron Palm is free! Speak with Mira or Renn to choose your reward: recruit Mira, "
            "learn the Iron Palm Secret Kata, claim Renn's stash, or take a Safehouse Ownership Deed.";
        s.type = ObjectiveType::ChooseReward;
        s.targetPersonaId = "mira";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 3;
        s.nextStage = 2;
        s.title = "Act I-B: Intercept the Forced March";
        s.objectiveText =
            "The caravan already departed! Confront Warden Voss on the Rebirth Road — defeat him in a "
            "lethal jailbreak or pay an emergency 5,500 Cats buyout.";
        s.type = ObjectiveType::WinDuel;
        s.targetPersonaId = "warden_voss";
        s.targetZoneName = "Rebirth Road";
        s.waypointWorld = kTownRebirthRoad;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }

    // --- 4-Choice Multi-Reward Picker ---
    {
        RewardChoice r{};
        r.id = "rebirth_recruit_mira";
        r.title = "Recruit Mira of the Iron Palm (Permanent Companion)";
        r.description = "Mira joins your squad permanently, bringing deadly Martial Arts prowess.";
        r.kind = RewardKind::RecruitCompanion;
        r.companionPersonaId = "mira";
        r.faction = QuestFactionId::AntiSlavers;
        r.factionRep = 25;
        r.paragonDelta = 15;
        r.setsFlag = "mira_recruited";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "rebirth_iron_palm_kata";
        r.title = "Iron Palm Secret Kata (+12 Martial Arts & +8 Dodge)";
        r.description = "Mira drills you in the forbidden Anti-Slaver palm-break kata, unlocking high-tier MA moves immediately.";
        r.kind = RewardKind::SkillUpgrade;
        r.skillStat = SKILL_MARTIAL_ARTS;
        r.skillDelta = 12.0f;
        r.skillStat2 = SKILL_DODGE;
        r.skillDelta2 = 8.0f;
        r.faction = QuestFactionId::AntiSlavers;
        r.factionRep = 15;
        r.setsFlag = "learned_iron_palm";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "rebirth_renn_stash";
        r.title = "Renn's Smuggled Stash (9,500 Cats)";
        r.description = "Claim the buried emergency pouch Renn saved for bribing border guards.";
        r.kind = RewardKind::Cats;
        r.amount = 9500;
        r.faction = QuestFactionId::BorderFreeholders;
        r.factionRep = 10;
        r.setsFlag = "took_renn_stash";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "rebirth_safehouse_deed";
        r.title = "Underground Safehouse Deed (Building Ownership)";
        r.description = "Receive the Anti-Slaver underground deed transferring the nearest town building to your faction.";
        r.kind = RewardKind::BuildingOwnershipDeed;
        r.faction = QuestFactionId::AntiSlavers;
        r.factionRep = 20;
        r.setsFlag = "rebirth_safehouse_owned";
        q.rewardChoices.push_back(std::move(r));
    }

    // --- Dialogue Graph: Renn the Broken ---
    {
        DialogueNode n{};
        n.id = "renn_root";
        n.speakerName = "Renn the Broken";
        n.speakerTitle = "Desperate Drifter";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "Please — stop! Don't walk past me like the rest of The Hub! Warden Voss's manhunters "
            "jumped our camp last night and put iron shackles on Mira. She broke two slavers' ribs "
            "just buying me time to crawl away. Their caravan marches for Rebirth in 24 hours!";

        {
            DialogueOption o{};
            o.text = "Hold together, Renn. Tell me where Voss camped — I'll get Mira out.";
            o.tagLabel = "[ACCEPT — 24H DEADLINE]";
            o.nextNodeId = "renn_accepted";
            o.cond.forbidFlag = "rebirth_started";
            o.hideIfFailed = true;
            o.isParagon = true;
            o.effect.advanceQuestId = "chain2_chains_of_rebirth";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 0;
            o.effect.setFlag = "rebirth_started";
            o.effect.alignmentDelta = 5;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Mira is free, Renn. No chains left on her wrists.";
            o.tagLabel = "[CLAIM REWARD]";
            o.nextNodeId = "renn_reunited";
            o.cond.reqFlag = "freed_mira_stealth";
            o.hideIfFailed = true;
            o.isParagon = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "I bought Mira's freedom from Voss. She's safe.";
            o.tagLabel = "[CLAIM REWARD]";
            o.nextNodeId = "renn_reunited";
            o.cond.reqFlag = "freed_mira_ransom";
            o.hideIfFailed = true;
            o.isParagon = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "I tore through Voss's camp and shattered Mira's chains myself.";
            o.tagLabel = "[CLAIM REWARD]";
            o.nextNodeId = "renn_reunited";
            o.cond.reqFlag = "freed_mira_jailbreak";
            o.hideIfFailed = true;
            o.isParagon = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Voss paid well for your hiding spot, Renn. Watch your back.";
            o.tagLabel = "[BETRAYED RENN]";
            o.nextNodeId = "renn_betrayed";
            o.cond.reqFlag = "betrayed_renn_to_slavers";
            o.hideIfFailed = true;
            o.isRenegade = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "renn_accepted";
        n.speakerName = "Renn the Broken";
        n.speakerTitle = "Desperate Drifter";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "Thank the dust — thank you! Voss's cage-wagons are parked along the Rebirth Road. "
            "His guards get sloppy after 21:00 if you have lockpicks, or you can bargain with Voss — "
            "just don't let her see the inside of Rebirth's mines!";
        n.options.push_back(MakeLeaveOption("I'm on the road."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "renn_reunited";
        n.speakerName = "Renn the Broken";
        n.speakerTitle = "Desperate Drifter";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "You actually did it! Mira is breathing free air again! Everything we have — her Iron "
            "Palm training, my hidden stash, even our Anti-Slaver safehouse deed — take your pick!";
        {
            DialogueOption o{};
            o.text = "Let's settle the reward.";
            o.tagLabel = "[CHOOSE REWARD]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "renn_betrayed";
        n.speakerName = "Renn the Broken";
        n.speakerTitle = "Desperate Drifter";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "You... you sold me out to Voss?! The Whisper's spies hear everything on the Hub wind — "
            "every shadow broker from here to Shark will know what kind of snake wears your boots!";
        n.options.push_back(MakeLeaveOption("Leave him in the dust."));
        AddNode(q, std::move(n));
    }

    // --- Dialogue Graph: Mira of the Iron Palm (Captive -> Freed Companion) ---
    {
        DialogueNode n{};
        n.id = "mira_root";
        n.speakerName = "Mira of the Iron Palm";
        n.speakerTitle = "Enslaved Martial Artist";
        n.speakerFaction = QuestFactionId::AntiSlavers;
        n.bodyText =
            "Shh... crouch by the cage bars. These iron cuffs weigh thirty pounds, and Voss keeps "
            "two crossbows aimed at my back by daylight. Did Renn send you? If you can pop this "
            "lock — or wait for the 21:00 shift change — I'll break every chain between here and Spring.";

        {
            DialogueOption o{};
            o.text = "Hold still. Let me pick the shackle tumbler silently right under their noses.";
            o.tagLabel = "[LOCKPICKING 20]";
            o.nextNodeId = "mira_freed_thanks";
            o.cond.reqSkill = SKILL_LOCKPICKING;
            o.cond.reqSkillLevel = 20;
            o.cond.forbidFlag = "freed_mira_stealth";
            o.hideIfFailed = false;
            o.isParagon = true;
            o.effect.advanceQuestId = "chain2_chains_of_rebirth";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "freed_mira_stealth";
            o.effect.freeSlavePersonaId = "mira";
            o.effect.grantSkill = SKILL_LOCKPICKING;
            o.effect.grantSkillDelta = 2.0f;
            o.effect.alignmentDelta = 20;
            o.effect.repFaction = QuestFactionId::AntiSlavers;
            o.effect.repDelta = 25;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "The torches are low and the slavers are drunk. Slip the shackles under cover of night!";
            o.tagLabel = "[NIGHT 21:00-05:00]";
            o.nextNodeId = "mira_freed_thanks";
            o.cond.timeStartHour = 21;
            o.cond.timeEndHour = 5;
            o.cond.forbidFlag = "freed_mira_stealth";
            o.hideIfFailed = false;
            o.isParagon = true;
            o.effect.advanceQuestId = "chain2_chains_of_rebirth";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "freed_mira_stealth";
            o.effect.freeSlavePersonaId = "mira";
            o.effect.alignmentDelta = 15;
            o.effect.repFaction = QuestFactionId::AntiSlavers;
            o.effect.repDelta = 20;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Your collar is off, Mira. Let's talk about what comes next.";
            o.tagLabel = "[CHOOSE REWARD]";
            o.nextNodeId = "mira_freed_thanks";
            o.cond.reqFlag = "freed_mira_ransom";
            o.hideIfFailed = true;
            o.isParagon = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Voss is down and the cage is open. You're free, Mira!";
            o.tagLabel = "[CHOOSE REWARD]";
            o.nextNodeId = "mira_freed_thanks";
            o.cond.reqFlag = "freed_mira_jailbreak";
            o.hideIfFailed = true;
            o.isParagon = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption("Stay low — I'll deal with Warden Voss first."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "mira_freed_thanks";
        n.speakerName = "Mira of the Iron Palm";
        n.speakerTitle = "Liberated Martial Artist";
        n.speakerFaction = QuestFactionId::AntiSlavers;
        n.bodyText =
            "The iron falls away... my wrists feel light as desert wind! You risked your skin to "
            "keep me out of Rebirth. Name your boon, liberator — my fists in your squad, the "
            "Iron Palm Secret Kata, Renn's stashed coin, or our underground safehouse deed!";
        {
            DialogueOption o{};
            o.text = "Choose my reward.";
            o.tagLabel = "[4-WAY REWARD PICKER]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    // --- Dialogue Graph: Warden Voss (Ransom / Intimidate / Jailbreak / Betrayal) ---
    {
        DialogueNode n{};
        n.id = "voss_root";
        n.speakerName = "Warden Voss";
        n.speakerTitle = "Slaver Caravan Master";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Step back from the cages unless you're buying labor or wearing a collar yourself. "
            "That martial artist? Prime stock — Rebirth pays top marks for fighters with unbroken "
            "legs. State your business before my hounds lose patience.";

        {
            DialogueOption o{};
            o.text = "Here is 3,500 Cats. Unlock Mira's collar and walk away.";
            o.tagLabel = "[3,500 CATS — RANSOM]";
            o.nextNodeId = "voss_ransom_done";
            o.cond.reqCats = 3500;
            o.cond.forbidFlag = "freed_mira_ransom";
            o.hideIfFailed = false;
            o.isParagon = true;
            o.effect.catsDelta = -3500;
            o.effect.advanceQuestId = "chain2_chains_of_rebirth";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "freed_mira_ransom";
            o.effect.freeSlavePersonaId = "mira";
            o.effect.alignmentDelta = 10;
            o.effect.repFaction = QuestFactionId::AntiSlavers;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Step straight into his baton's arc without flinching. \"You'll take 1,500 Cats — or eat that iron yourself.\"";
            o.tagLabel = "[TOUGHNESS 25 + 1,500 CATS]";
            o.nextNodeId = "voss_ransom_done";
            o.cond.reqSkill = SKILL_TOUGHNESS;
            o.cond.reqSkillLevel = 25;
            o.cond.reqCats = 1500;
            o.cond.forbidFlag = "freed_mira_ransom";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.catsDelta = -1500;
            o.effect.advanceQuestId = "chain2_chains_of_rebirth";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "freed_mira_ransom";
            o.effect.freeSlavePersonaId = "mira";
            o.effect.alignmentDelta = 12;
            o.effect.repFaction = QuestFactionId::AntiSlavers;
            o.effect.repDelta = 18;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "No coin for slavers. Draw your weapon — I'm tearing this camp open!";
            o.tagLabel = "[VIOLENT JAILBREAK]";
            o.nextNodeId = "voss_jailbreak_fight";
            o.cond.forbidFlag = "freed_mira_jailbreak";
            o.hideIfFailed = false;
            o.isParagon = true;
            o.effect.startDuelPersonaId = "warden_voss";
            o.effect.advanceQuestId = "chain2_chains_of_rebirth";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "freed_mira_jailbreak";
            o.effect.freeSlavePersonaId = "mira";
            o.effect.alignmentDelta = 25;
            o.effect.repFaction = QuestFactionId::AntiSlavers;
            o.effect.repDelta = 35;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[RENEGADE] Keep her. Her friend Renn is hiding in The Hub — 6,000 Cats and he's yours too.";
            o.tagLabel = "[RENEGADE: +6,000 CATS]";
            o.nextNodeId = "voss_betray_complete";
            o.cond.forbidFlag = "betrayed_renn_to_slavers";
            o.hideIfFailed = false;
            o.isRenegade = true;
            o.effect.catsDelta = 6000;
            o.effect.advanceQuestId = "chain2_chains_of_rebirth";
            o.effect.completeQuest = true;
            o.effect.outcomeSummary =
                "Betrayed Renn's location to Warden Voss for 6,000 Cats. Mira remained in chains.";
            o.effect.setFlag = "betrayed_renn_to_slavers";
            o.effect.alignmentDelta = -35;
            o.effect.repFaction = QuestFactionId::TradersGuild;
            o.effect.repDelta = 30;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "voss_ransom_done";
        n.speakerName = "Warden Voss";
        n.speakerTitle = "Slaver Caravan Master";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Hmph. Coin spends cleaner than blood. Catch the key — unlock her yourself and get "
            "both of your necks off my road before sundown.";
        n.options.push_back(MakeLeaveOption("Speak with Mira to claim your reward."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "voss_jailbreak_fight";
        n.speakerName = "Warden Voss";
        n.speakerTitle = "Slaver Caravan Master";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Anti-Slaver scum! I'll fit you with an iron collar right beside her! "
            "(Break Warden Voss and speak with freed Mira!)";
        n.options.push_back(MakeLeaveOption("[FIGHT WARDEN VOSS]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "voss_betray_complete";
        n.speakerName = "Warden Voss";
        n.speakerTitle = "Slaver Caravan Master";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Now THAT is a face with business sense! Six thousand Cats, heavy and fresh from "
            "Heng's mint. My runners will scoop up Renn before midnight. Pleasure doing business.";
        n.options.push_back(MakeLeaveOption("Pocket the Cats and walk away."));
        AddNode(q, std::move(n));
    }

    return q;
}

// ============================================================================
// CHAIN 3: "Blood on the Iron Arena" (4-Tier Duelist Championship Ladder)
// ============================================================================
QuestDef BuildChain3IronArena() {
    QuestDef q{};
    q.id = "chain3_iron_arena";
    q.chainName = "Iron Arena Ladder — Tiers I-IV";
    q.title = "Blood on the Iron Arena";
    q.summary =
        "Ascend the four-tier Kenshi combat circuit: Kael the Scrapper, Blademaster Soryu, "
        "Iron-Fist Dax, and General Varn the Undefeated. Spare defeated rivals to build an "
        "Honorable legend and unlock companions — or execute them for ruthless blood trophies.";
    q.primaryFaction = QuestFactionId::ShekWarriors;
    q.recommendedLevel = 12;
    q.isRadiant = false;
    q.giverPersonaId = "kael";

    // --- Stages 0..4 ---
    {
        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Tier I: Kael the Scrapper";
        s.objectiveText = "Defeat Kael the Scrapper in an unarmed brawl at The Hub, then choose Honor or Execution.";
        s.type = ObjectiveType::WinDuel;
        s.targetPersonaId = "kael";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 1;
        s.title = "Tier II: Blademaster Soryu";
        s.objectiveText = "Challenge Blademaster Soryu in Squin to a Katana duel and pass judgment after victory.";
        s.type = ObjectiveType::WinDuel;
        s.targetPersonaId = "soryu";
        s.targetZoneName = "Squin";
        s.waypointWorld = kTownSquin;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 2;
        s.title = "Tier III: Iron-Fist Dax";
        s.objectiveText = "Defeat Martial Arts master Iron-Fist Dax in Shark's fighting ring.";
        s.type = ObjectiveType::WinDuel;
        s.targetPersonaId = "dax";
        s.targetZoneName = "Shark";
        s.waypointWorld = kTownShark;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 3;
        s.title = "Tier IV: General Varn the Undefeated";
        s.objectiveText = "Journey to Admag and challenge Grand Champion General Varn the Undefeated!";
        s.type = ObjectiveType::WinDuel;
        s.targetPersonaId = "varn";
        s.targetZoneName = "Admag";
        s.waypointWorld = kTownAdmag;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 4;
        s.title = "Grand Champion of the Iron Arena";
        s.objectiveText = "You have conquered all four tiers! Claim your Grand Championship reward from General Varn.";
        s.type = ObjectiveType::ChooseReward;
        s.targetPersonaId = "varn";
        s.targetZoneName = "Admag";
        s.waypointWorld = kTownAdmag;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }

    // --- 4-Choice Grand Championship Reward Picker ---
    {
        RewardChoice r{};
        r.id = "arena_recruit_varn";
        r.title = "Recruit General Varn the Undefeated (Permanent Companion)";
        r.description = "The Undefeated Grand Champion pledges his legendary blade to your squad permanently.";
        r.kind = RewardKind::RecruitCompanion;
        r.companionPersonaId = "varn";
        r.faction = QuestFactionId::ShekWarriors;
        r.factionRep = 30;
        r.paragonDelta = 15;
        r.setsFlag = "varn_recruited";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "arena_citadel_deed";
        r.title = "Arena Citadel Building Deed (Building Ownership)";
        r.description = "Claim the Champion's municipal citadel deed, transferring the nearest building to your faction.";
        r.kind = RewardKind::BuildingOwnershipDeed;
        r.faction = QuestFactionId::ShekWarriors;
        r.factionRep = 20;
        r.setsFlag = "arena_citadel_owned";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "arena_grand_purse";
        r.title = "Grand Championship Purse (22,000 Cats)";
        r.description = "Collect the entire four-tier bookmaker pot — 22,000 Cats in heavy coin.";
        r.kind = RewardKind::Cats;
        r.amount = 22000;
        r.faction = QuestFactionId::BorderFreeholders;
        r.factionRep = 15;
        r.setsFlag = "arena_took_purse";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "arena_combat_mastery";
        r.title = "Grandmaster Combat Mastery (+12 Melee Attack & +10 Melee Defence)";
        r.description = "Internalize the combined combat drills of Kael, Soryu, Dax, and General Varn.";
        r.kind = RewardKind::SkillUpgrade;
        r.skillStat = SKILL_MELEE_ATTACK;
        r.skillDelta = 12.0f;
        r.skillStat2 = SKILL_MELEE_DEFENCE;
        r.skillDelta2 = 10.0f;
        r.faction = QuestFactionId::ShekWarriors;
        r.factionRep = 20;
        r.setsFlag = "arena_grandmaster_trained";
        q.rewardChoices.push_back(std::move(r));
    }

    // --- Tier I: Kael the Scrapper ---
    {
        DialogueNode n{};
        n.id = "kael_root";
        n.speakerName = "Kael the Scrapper";
        n.speakerTitle = "Iron Arena Tier I Brawler";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "Oi! Fresh knuckles in The Hub! You look like you've actually eaten a Dustwich "
            "this week. The Iron Arena circuit starts right here with me — beat my fists, then "
            "climb past Soryu, Dax, and General Varn himself. Ready to step into the chalk circle?";

        {
            DialogueOption o{};
            o.text = "Step into the chalk circle. Let's open Tier I right now!";
            o.tagLabel = "[TIER I DUEL]";
            o.nextNodeId = "kael_fight";
            o.cond.forbidFlag = "arena_t1_fought";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 0;
            o.effect.startDuelPersonaId = "kael";
            o.effect.setFlag = "arena_t1_fought";
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "You drop your left shoulder before every hook, Kael. Double the side wager.";
            o.tagLabel = "[MARTIAL ARTS 15]";
            o.nextNodeId = "kael_fight";
            o.cond.reqSkill = SKILL_MARTIAL_ARTS;
            o.cond.reqSkillLevel = 15;
            o.cond.forbidFlag = "arena_t1_fought";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 0;
            o.effect.catsDelta = 500;
            o.effect.startDuelPersonaId = "kael";
            o.effect.setFlag = "arena_t1_fought";
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "The bout is finished, Kael. Time to settle the verdict.";
            o.tagLabel = "[VICTORY VERDICT]";
            o.nextNodeId = "kael_verdict";
            o.cond.reqFlag = "arena_t1_fought";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "kael_fight";
        n.speakerName = "Kael the Scrapper";
        n.speakerTitle = "Iron Arena Tier I Brawler";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "That's the fire I wanted! Keep your chin tucked — here comes the Scrapper's haymaker! "
            "(Speak with Kael again after beating him to deliver your Paragon or Renegade verdict!)";
        n.options.push_back(MakeLeaveOption("[FIGHT KAEL]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "kael_verdict";
        n.speakerName = "Kael the Scrapper";
        n.speakerTitle = "Iron Arena Tier I Brawler";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "Ugh... spit out a tooth... alright, you got me clean. The crowd's screaming for "
            "your call: pull me up like an honorable contender, or finish me for the bookmakers' blood bonus?";
        {
            DialogueOption o{};
            o.text = "[PARAGON: Offer Hand & Spare] Good scrap, Kael. Stand up — I'll take the standard 1,500 Cats.";
            o.tagLabel = "[PARAGON — SPARE]";
            o.nextNodeId = "";
            o.isParagon = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "arena_honorable";
            o.effect.catsDelta = 1500;
            o.effect.alignmentDelta = 15;
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 10;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[RENEGADE: Execute & Claim Trophy] No mercy in the pit. Claim Kael's Brass Knuckles and 2,800 Cats.";
            o.tagLabel = "[RENEGADE — TROPHY]";
            o.nextNodeId = "";
            o.isRenegade = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "arena_ruthless";
            o.effect.catsDelta = 2800;
            o.effect.alignmentDelta = -20;
            o.effect.giveQuestItemId = "trophy_kael_knuckles";
            o.effect.giveQuestItemName = "Kael's Bloodied Knuckles";
            o.effect.giveQuestItemDesc = "A grim Tier I Arena trophy that chills later challengers.";
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    // --- Tier II: Blademaster Soryu (Recruitable Companion if Honorable!) ---
    {
        DialogueNode n{};
        n.id = "soryu_root";
        n.speakerName = "Blademaster Soryu";
        n.speakerTitle = "Iron Arena Tier II Katana Master";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "Every cut leaves a signature in the air. I heard Kael fell in The Hub — now you "
            "bring your steel to Squin for Tier II. Let us see whether your blade speaks of "
            "discipline or mere slaughter.";

        {
            DialogueOption o{};
            o.text = "I spared Kael cleanly. Let's cross blades with true honor, Blademaster.";
            o.tagLabel = "[HONORABLE REPUTATION]";
            o.nextNodeId = "soryu_fight";
            o.cond.reqFlag = "arena_honorable";
            o.cond.forbidFlag = "arena_t2_fought";
            o.hideIfFailed = true;
            o.isParagon = true;
            o.effect.startDuelPersonaId = "soryu";
            o.effect.setFlag = "arena_t2_fought";
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 10;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Toss Kael's bloodied knuckles at Soryu's feet. \"Your tsuba joins my belt next.\"";
            o.tagLabel = "[RUTHLESS REPUTATION]";
            o.nextNodeId = "soryu_fight_ruthless";
            o.cond.reqFlag = "arena_ruthless";
            o.cond.forbidFlag = "arena_t2_fought";
            o.hideIfFailed = true;
            o.isRenegade = true;
            o.effect.startDuelPersonaId = "soryu";
            o.effect.setFlag = "arena_t2_fought";
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Salute in the Second Empire iai-draw posture and challenge Soryu for Tier II.";
            o.tagLabel = "[KATANAS 25]";
            o.nextNodeId = "soryu_fight";
            o.cond.reqSkill = SKILL_KATANAS;
            o.cond.reqSkillLevel = 25;
            o.cond.forbidFlag = "arena_t2_fought";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.startDuelPersonaId = "soryu";
            o.effect.setFlag = "arena_t2_fought";
            o.effect.grantSkill = SKILL_KATANAS;
            o.effect.grantSkillDelta = 2.0f;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Draw steel, Soryu. Tier II begins now.";
            o.tagLabel = "[TIER II DUEL]";
            o.nextNodeId = "soryu_fight";
            o.cond.forbidFlag = "arena_t2_fought";
            o.hideIfFailed = false;
            o.effect.startDuelPersonaId = "soryu";
            o.effect.setFlag = "arena_t2_fought";
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Your blade is lowered, Soryu. Deliver the verdict of Tier II.";
            o.tagLabel = "[VICTORY VERDICT]";
            o.nextNodeId = "soryu_verdict";
            o.cond.reqFlag = "arena_t2_fought";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "You fought with rare grace, Soryu. Walk beside me as a permanent companion.";
            o.tagLabel = "[RECRUIT SORYU]";
            o.nextNodeId = "";
            o.cond.reqFlag = "soryu_spared";
            o.cond.forbidFlag = "soryu_recruited";
            o.hideIfFailed = true;
            o.isParagon = true;
            o.effect.recruitPersonaId = "soryu";
            o.effect.setFlag = "soryu_recruited";
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "soryu_fight";
        n.speakerName = "Blademaster Soryu";
        n.speakerTitle = "Iron Arena Tier II Katana Master";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "A worthy challenger. Breathe deep — the first draw decides the rhythm of the duel.";
        n.options.push_back(MakeLeaveOption("[FIGHT BLADEMASTER SORYU]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "soryu_fight_ruthless";
        n.speakerName = "Blademaster Soryu";
        n.speakerTitle = "Iron Arena Tier II Katana Master";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "A butcher, then. I will cut that arrogance out of you before you ever see Shark's pit!";
        n.options.push_back(MakeLeaveOption("[FIGHT BLADEMASTER SORYU]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "soryu_verdict";
        n.speakerName = "Blademaster Soryu";
        n.speakerTitle = "Iron Arena Tier II Katana Master";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "Superb... my parry came half a heartbeat too late. Tier II belongs to you. "
            "Will you extend the hand of a master, or claim my blade's trophy?";
        {
            DialogueOption o{};
            o.text = "[PARAGON: Offer Hand & Spare] Sheathe your sword, Soryu. (2,500 Cats + unlocks Soryu Recruitment!)";
            o.tagLabel = "[PARAGON — SPARE]";
            o.nextNodeId = "";
            o.isParagon = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "soryu_spared";
            o.effect.catsDelta = 2500;
            o.effect.alignmentDelta = 15;
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[RENEGADE: Execute & Claim Trophy] Take Soryu's Engraved Tsuba and the 4,500 Cats blood purse.";
            o.tagLabel = "[RENEGADE — TROPHY]";
            o.nextNodeId = "";
            o.isRenegade = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "arena_ruthless";
            o.effect.catsDelta = 4500;
            o.effect.alignmentDelta = -20;
            o.effect.giveQuestItemId = "trophy_soryu_tsuba";
            o.effect.giveQuestItemName = "Soryu's Engraved Tsuba";
            o.effect.giveQuestItemDesc = "Taken from the fallen Tier II Katana Master of Squin.";
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    // --- Tier III: Iron-Fist Dax ---
    {
        DialogueNode n{};
        n.id = "dax_root";
        n.speakerName = "Iron-Fist Dax";
        n.speakerTitle = "Iron Arena Tier III Martial Artist";
        n.speakerFaction = QuestFactionId::AntiSlavers;
        n.bodyText =
            "Shark's pit doesn't care how shiny your katana is — my bare knuckles crack samurai "
            "breastplates like swamp-turtle shells. You beat Kael and Soryu to reach Tier III. "
            "Show me what your bones are made of.";

        {
            DialogueOption o{};
            o.text = "Drop into Mira's Iron Palm stance. \"I've trained with the Anti-Slavers too, Dax.\"";
            o.tagLabel = "[IRON PALM RECOGNIZED]";
            o.nextNodeId = "dax_fight";
            o.cond.reqFlag = "learned_iron_palm";
            o.cond.forbidFlag = "arena_t3_fought";
            o.hideIfFailed = true;
            o.isSpecial = true;
            o.effect.startDuelPersonaId = "dax";
            o.effect.setFlag = "arena_t3_fought";
            o.effect.repFaction = QuestFactionId::AntiSlavers;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Match his breathing and snap a bone-rattling palm strike into the air.";
            o.tagLabel = "[MARTIAL ARTS 35]";
            o.nextNodeId = "dax_fight";
            o.cond.reqSkill = SKILL_MARTIAL_ARTS;
            o.cond.reqSkillLevel = 35;
            o.cond.forbidFlag = "arena_t3_fought";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.startDuelPersonaId = "dax";
            o.effect.setFlag = "arena_t3_fought";
            o.effect.grantSkill = SKILL_MARTIAL_ARTS;
            o.effect.grantSkillDelta = 2.0f;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Ring the bell, Dax. Tier III starts right now!";
            o.tagLabel = "[TIER III DUEL]";
            o.nextNodeId = "dax_fight";
            o.cond.forbidFlag = "arena_t3_fought";
            o.hideIfFailed = false;
            o.effect.startDuelPersonaId = "dax";
            o.effect.setFlag = "arena_t3_fought";
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "You're on one knee, Dax. Time for the Tier III verdict.";
            o.tagLabel = "[VICTORY VERDICT]";
            o.nextNodeId = "dax_verdict";
            o.cond.reqFlag = "arena_t3_fought";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "dax_fight";
        n.speakerName = "Iron-Fist Dax";
        n.speakerTitle = "Iron Arena Tier III Martial Artist";
        n.speakerFaction = QuestFactionId::AntiSlavers;
        n.bodyText =
            "Now THAT'S a fighter's glare! Come on — show Shark what breaks first: your guard or my knuckles!";
        n.options.push_back(MakeLeaveOption("[FIGHT IRON-FIST DAX]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "dax_verdict";
        n.speakerName = "Iron-Fist Dax";
        n.speakerTitle = "Iron Arena Tier III Martial Artist";
        n.speakerFaction = QuestFactionId::AntiSlavers;
        n.bodyText =
            "Whew... hits like a falling wall! Only General Varn stands above you in Admag now. "
            "Make your call — spare a fellow martial artist, or finish me for the Syndicate blood wager?";
        {
            DialogueOption o{};
            o.text = "[PARAGON: Offer Hand & Spare] Well fought, Dax. Save your knuckles for slavers. (4,000 Cats)";
            o.tagLabel = "[PARAGON — SPARE]";
            o.nextNodeId = "";
            o.isParagon = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.setQuestStage = 3;
            o.effect.setFlag = "arena_honorable";
            o.effect.catsDelta = 4000;
            o.effect.alignmentDelta = 15;
            o.effect.repFaction = QuestFactionId::AntiSlavers;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[RENEGADE: Execute & Claim Trophy] Tear off Dax's Iron-Chain Handwraps and seize 6,500 Cats.";
            o.tagLabel = "[RENEGADE — TROPHY]";
            o.nextNodeId = "";
            o.isRenegade = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.setQuestStage = 3;
            o.effect.setFlag = "arena_ruthless";
            o.effect.catsDelta = 6500;
            o.effect.alignmentDelta = -20;
            o.effect.giveQuestItemId = "trophy_dax_wraps";
            o.effect.giveQuestItemName = "Dax's Iron-Chain Wraps";
            o.effect.giveQuestItemDesc = "Blood-soaked Martial Arts wraps from the Tier III Arena pit.";
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    // --- Tier IV: General Varn the Undefeated (Grand Championship!) ---
    {
        DialogueNode n{};
        n.id = "varn_root";
        n.speakerName = "General Varn the Undefeated";
        n.speakerTitle = "Iron Arena Grand Champion";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "Forty-seven challengers have climbed the red stairs of Admag. Forty-seven have "
            "fallen beneath my Falling Sun. Whether you climbed with honor or carved a butcher's "
            "road through the lower tiers, only the Grand Championship bout decides who lives in song.";

        {
            DialogueOption o{};
            o.text = "Lock forearms with General Varn — bone against bone — until the iron rings.";
            o.tagLabel = "[STRENGTH 40]";
            o.nextNodeId = "varn_fight";
            o.cond.reqSkill = SKILL_STRENGTH;
            o.cond.reqSkillLevel = 40;
            o.cond.forbidFlag = "arena_t4_fought";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.startDuelPersonaId = "varn";
            o.effect.setFlag = "arena_t4_fought";
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "I have come for the title, General Varn. Begin the Grand Championship duel!";
            o.tagLabel = "[GRAND CHAMPIONSHIP DUEL]";
            o.nextNodeId = "varn_fight";
            o.cond.forbidFlag = "arena_t4_fought";
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.startDuelPersonaId = "varn";
            o.effect.setFlag = "arena_t4_fought";
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "The Undefeated has been beaten. Pass final judgment and claim the Iron Arena!";
            o.tagLabel = "[GRAND VERDICT & REWARDS]";
            o.nextNodeId = "varn_verdict";
            o.cond.reqFlag = "arena_t4_fought";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "varn_fight";
        n.speakerName = "General Varn the Undefeated";
        n.speakerTitle = "Iron Arena Grand Champion";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "SOUND THE WAR HORNS! Show all of Admag whether a new Grand Champion is forged today!";
        n.options.push_back(MakeLeaveOption("[FIGHT GENERAL VARN]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "varn_verdict";
        n.speakerName = "General Varn the Undefeated";
        n.speakerTitle = "Iron Arena Grand Champion";
        n.speakerFaction = QuestFactionId::ShekWarriors;
        n.bodyText =
            "My knee touches the red stone... after twenty years. Glory to you, Grand Champion! "
            "Speak your final verdict over the Iron Arena, and choose your Grand Championship spoil!";
        {
            DialogueOption o{};
            o.text = "[PARAGON: Raise Varn's Hand in Honor] The Iron Arena remembers true warriors! (Open 4-Way Rewards)";
            o.tagLabel = "[PARAGON CHAMPION]";
            o.nextNodeId = "";
            o.isParagon = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "arena_champion";
            o.effect.alignmentDelta = 25;
            o.effect.repFaction = QuestFactionId::ShekWarriors;
            o.effect.repDelta = 30;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[RENEGADE: Seize the Undefeated's Standard] Break his banner for +5,000 bonus Cats! (Open 4-Way Rewards)";
            o.tagLabel = "[RENEGADE CHAMPION]";
            o.nextNodeId = "";
            o.isRenegade = true;
            o.effect.advanceQuestId = "chain3_iron_arena";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "arena_champion";
            o.effect.catsDelta = 5000;
            o.effect.alignmentDelta = -25;
            o.effect.giveQuestItemId = "trophy_varn_standard";
            o.effect.giveQuestItemName = "General Varn's Broken Standard";
            o.effect.giveQuestItemDesc = "Proof that the Undefeated fell under ruthless steel.";
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    return q;
}

// ============================================================================
// CHAIN 4: "Whispers of the Black Ledger" (3-Act Noir Assassination Chain)
// ============================================================================
QuestDef BuildChain4BlackLedger() {
    QuestDef q{};
    q.id = "chain4_black_ledger";
    q.chainName = "Noir Shadow Contract — Acts I-III";
    q.title = "Whispers of the Black Ledger";
    q.summary =
        "The nocturnal broker known only as The Whisper wants Traders Guild factor Broker Vane "
        "erased in Heng. Assassinate him, capture him alive, extort him to fake his death, or "
        "warn Vane and double-cross The Whisper — triggering a 6-hour delayed world consequence.";
    q.primaryFaction = QuestFactionId::SwampSyndicate;
    q.recommendedLevel = 18;
    q.isRadiant = false;
    q.giverPersonaId = "whisper";

    // --- Stages 0..2 ---
    {
        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Act I: Audience in the Dark";
        s.objectiveText =
            "Meet The Whisper in Shark during the Night Window (20:00-06:00) or pass [STEALTH 15] / "
            "[ASSASSINATION 15] to unlock the Black Ledger assassination contract.";
        s.type = ObjectiveType::WaitForTimeWindow;
        s.targetPersonaId = "whisper";
        s.targetZoneName = "Shark";
        s.waypointWorld = kTownShark;
        s.hasWaypoint = true;
        s.windowStartHour = 20;
        s.windowEndHour = 6;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 1;
        s.title = "Act II: Broker Vane in Heng";
        s.objectiveText =
            "Confront Broker Vane in Heng: assassinate him, KO & capture him alive, extort 7,500 Cats "
            "([THIEVING 20] / [STRENGTH 30]), or warn him and double-cross The Whisper!";
        s.type = ObjectiveType::AssassinateTarget;
        s.targetPersonaId = "vane";
        s.targetZoneName = "Heng";
        s.waypointWorld = kTownHeng;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 2;
        s.title = "Act III: Blood & Dividends";
        s.objectiveText =
            "Settle the Black Ledger contract with The Whisper (or finish the double-cross!) to claim "
            "your reward. Expect fallout 6 in-game hours later.";
        s.type = ObjectiveType::ChooseReward;
        s.targetPersonaId = "whisper";
        s.targetZoneName = "Shark";
        s.waypointWorld = kTownShark;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));
    }

    // --- 4-Choice Multi-Reward Picker ---
    {
        RewardChoice r{};
        r.id = "ledger_blood_cats";
        r.title = "Syndicate Escrow Payout (16,000 Cats)";
        r.description = "Withdraw 16,000 Cats in untraceable Syndicate silver from the Shark dead-drop.";
        r.kind = RewardKind::Cats;
        r.amount = 16000;
        r.faction = QuestFactionId::SwampSyndicate;
        r.factionRep = 15;
        r.setsFlag = "ledger_took_cats";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "ledger_shadow_arts";
        r.title = "Shadow Arts Training (+12 Assassination & +10 Stealth)";
        r.description = "Master nocturnal throat-strikes, silent footwork, and blind-spot takedowns.";
        r.kind = RewardKind::SkillUpgrade;
        r.skillStat = SKILL_ASSASSINATION;
        r.skillDelta = 12.0f;
        r.skillStat2 = SKILL_STEALTH;
        r.skillDelta2 = 10.0f;
        r.faction = QuestFactionId::SwampSyndicate;
        r.factionRep = 15;
        r.setsFlag = "shadow_arts_mastered";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "ledger_assassin_forge";
        r.title = "Assassin's Master-Forge (+0.65 Cut Weapon Upgrade)";
        r.description = "Hone your equipped weapon with darkened acid-etched Syndicate serrations.";
        r.kind = RewardKind::WeaponForgeUpgrade;
        r.cutBonus = 0.65f;
        r.bluntBonus = 0.15f;
        r.faction = QuestFactionId::SwampSyndicate;
        r.factionRep = 15;
        r.setsFlag = "assassin_blade_forged";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "ledger_safehouse_deed";
        r.title = "Syndicate Safehouse Deed (Building Ownership)";
        r.description = "Claim a forged Syndicate municipal title transferring the nearest town building to your faction.";
        r.kind = RewardKind::BuildingOwnershipDeed;
        r.faction = QuestFactionId::SwampSyndicate;
        r.factionRep = 20;
        r.setsFlag = "syndicate_safehouse_owned";
        q.rewardChoices.push_back(std::move(r));
    }

    // --- Dialogue Graph: The Whisper (Night Gate + Cross-Quest Memory!) ---
    {
        DialogueNode n{};
        n.id = "whisper_root";
        n.speakerName = "The Whisper";
        n.speakerTitle = "Nocturnal Assassin Broker";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "A hooded silhouette leans against the rain-slick rafters. Only the glint of a "
            "darkened wakizashi answers your stare. \"Daylight belongs to merchants and fools. "
            "Return between 20:00 and 06:00 — or prove you know the dark arts right now.\"";

        {
            DialogueOption o{};
            o.text = "Place Silas's Syndicate Black-Ledger on the crate. \"I already read Broker Vane's pages.\"";
            o.tagLabel = "[BLACK-LEDGER RELIC]";
            o.nextNodeId = "whisper_ledger_reaction";
            o.cond.reqQuestItemId = "black_ledger";
            o.cond.forbidFlag = "ledger_started";
            o.hideIfFailed = true;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "ledger_started";
            o.effect.catsDelta = 2500;
            o.effect.repFaction = QuestFactionId::SwampSyndicate;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Word moves fast — you heard I sold Renn to Warden Voss. Still want my blade?";
            o.tagLabel = "[SLAVER BETRAYAL MEMORY]";
            o.nextNodeId = "whisper_slaver_reaction";
            o.cond.reqFlag = "betrayed_renn_to_slavers";
            o.cond.forbidFlag = "ledger_started";
            o.hideIfFailed = true;
            o.isRenegade = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "The moon is high and the swamp is blind. Give me the contract.";
            o.tagLabel = "[NIGHT 20:00-06:00]";
            o.nextNodeId = "whisper_briefing";
            o.cond.timeStartHour = 20;
            o.cond.timeEndHour = 6;
            o.cond.forbidFlag = "ledger_started";
            o.hideIfFailed = false;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Circle behind the rafters without making a single plank creak.";
            o.tagLabel = "[STEALTH 15]";
            o.nextNodeId = "whisper_briefing";
            o.cond.reqSkill = SKILL_STEALTH;
            o.cond.reqSkillLevel = 15;
            o.cond.forbidFlag = "ledger_started";
            o.hideIfFailed = false;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Flash the silent three-finger Syndicate throat mark.";
            o.tagLabel = "[ASSASSINATION 15]";
            o.nextNodeId = "whisper_briefing";
            o.cond.reqSkill = SKILL_ASSASSINATION;
            o.cond.reqSkillLevel = 15;
            o.cond.forbidFlag = "ledger_started";
            o.hideIfFailed = false;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Broker Vane is dead. The Black Ledger stays buried.";
            o.tagLabel = "[TURN IN — ASSASSINATION]";
            o.nextNodeId = "whisper_payout";
            o.cond.reqFlag = "vane_assassinated";
            o.hideIfFailed = true;
            o.isRenegade = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "I captured Vane alive and pulled the name of your true employer out of him.";
            o.tagLabel = "[TURN IN — CAPTURED ALIVE]";
            o.nextNodeId = "whisper_payout_alive";
            o.cond.reqFlag = "vane_captured_alive";
            o.hideIfFailed = true;
            o.isParagon = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Drop Vane's signet ring on the table. \"Vane is gone. Don't ask how.\"";
            o.tagLabel = "[TURN IN — FORGED DEATH]";
            o.nextNodeId = "whisper_payout";
            o.cond.reqFlag = "vane_extorted";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Vane sends his regards, Whisper. The contract just flipped onto YOU!";
            o.tagLabel = "[DOUBLE-CROSS AMBUSH!]";
            o.nextNodeId = "whisper_doublecross_fight";
            o.cond.reqFlag = "warned_vane_doublecross";
            o.cond.forbidFlag = "duel_won_whisper";
            o.hideIfFailed = true;
            o.isParagon = true;
            o.effect.startDuelPersonaId = "whisper";
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.setFlag = "whisper_ambushed";
            o.effect.alignmentDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Your blade is broken, Whisper. The double-cross stands — I'm claiming the spoils.";
            o.tagLabel = "[CLAIM DOUBLE-CROSS REWARD]";
            o.nextNodeId = "";
            o.cond.reqFlag = "duel_won_whisper";
            o.cond.forbidFlag = "completed_chain4_black_ledger";
            o.hideIfFailed = true;
            o.isParagon = true;
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.setQuestStage = 2;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "whisper_briefing";
        n.speakerName = "The Whisper";
        n.speakerTitle = "Nocturnal Assassin Broker";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "Good. You know how to breathe in the dark. Target: Broker Vane, Traders Guild factor "
            "in Heng. He skimmed three Syndicate spice convoys and kept a list of our agents. "
            "Erase him — or make sure he never whispers a name again. Sixteen thousand Cats or "
            "Shadow Arts mastery await on proof.";
        {
            DialogueOption o{};
            o.text = "Consider Broker Vane marked. I'm heading for Heng.";
            o.tagLabel = "[ACCEPT CONTRACT]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "ledger_started";
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "whisper_ledger_reaction";
        n.speakerName = "The Whisper";
        n.speakerTitle = "Nocturnal Assassin Broker";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "Well, well... Silas's own Black-Ledger! Then you already know Broker Vane in Heng "
            "isn't merely a Guild bean-counter — he's blackmailing half the Shark council. "
            "Here is a 2,500-Cat advance for bringing me the ledger first. Go settle Vane.";
        n.options.push_back(MakeLeaveOption("Heng it is."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "whisper_slaver_reaction";
        n.speakerName = "The Whisper";
        n.speakerTitle = "Nocturnal Assassin Broker";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "Selling a desperate drifter to Warden Voss for six thousand Cats? Cold. Efficient. "
            "And completely untrustworthy. I'll still hire your knife against Broker Vane in Heng — "
            "just remember the Syndicate has eyes in every shadow if you try selling ME out.";
        {
            DialogueOption o{};
            o.text = "Pay on time and you won't have a problem. Mark Vane.";
            o.tagLabel = "[ACCEPT CONTRACT]";
            o.nextNodeId = "";
            o.isRenegade = true;
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "ledger_started";
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "whisper_payout";
        n.speakerName = "The Whisper";
        n.speakerTitle = "Nocturnal Assassin Broker";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "Clean work. The ink on the Black Ledger dries red, and the Guild's ears in Heng go deaf. "
            "Claim your payment — and watch the alleys six hours from now when Vane's creditors notice.";
        {
            DialogueOption o{};
            o.text = "Choose my Black Ledger reward.";
            o.tagLabel = "[4-WAY REWARD PICKER]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "whisper_payout_alive";
        n.speakerName = "The Whisper";
        n.speakerTitle = "Nocturnal Assassin Broker";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "You spared his pulse and squeezed out my employer's cipher? Clever — dangerous, too. "
            "Take your reward and keep that confession cipher close; Heng's nobles won't sleep easy.";
        {
            DialogueOption o{};
            o.text = "Claim my reward.";
            o.tagLabel = "[4-WAY REWARD PICKER]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "whisper_doublecross_fight";
        n.speakerName = "The Whisper";
        n.speakerTitle = "Nocturnal Assassin Broker";
        n.speakerFaction = QuestFactionId::SwampSyndicate;
        n.bodyText =
            "Hiss! You warned Vane?! Then your name goes in the Black Ledger right beside his! "
            "(Defeat The Whisper — Vane's Trade Dividend arrives in 6 hours!)";
        n.options.push_back(MakeLeaveOption("[FIGHT THE WHISPER]"));
        AddNode(q, std::move(n));
    }

    // --- Dialogue Graph: Broker Vane (4 Distinct Resolutions + 6h Delayed Event!) ---
    {
        DialogueNode n{};
        n.id = "vane_root";
        n.speakerName = "Broker Vane";
        n.speakerTitle = "Guild Black-Ledger Factor";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Wait — don't draw yet! I recognize the Shark mud on your boots. The Whisper sent you, "
            "didn't they? Look, I have leverage, coin, and names that reach the High Noble's desk. "
            "Before you spill ink or blood in Heng, hear what a living broker is worth!";

        {
            DialogueOption o{};
            o.text = "No bargaining. The Whisper paid for your head — draw!";
            o.tagLabel = "[ASSASSINATE VANE]";
            o.nextNodeId = "vane_assassinate_done";
            o.cond.forbidFlag = "vane_assassinated";
            o.hideIfFailed = false;
            o.isRenegade = true;
            o.effect.startDuelPersonaId = "vane";
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "vane_assassinated";
            o.effect.alignmentDelta = -25;
            o.effect.repFaction = QuestFactionId::SwampSyndicate;
            o.effect.repDelta = 25;
            o.effect.scheduleEventId = "event_syndicate_retaliation";
            o.effect.scheduleDelayHours = 6.0f;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Strike a non-lethal nerve cluster, knock Vane out cold, and interrogate him alive.";
            o.tagLabel = "[CAPTURE ALIVE — ASSASSINATION 20]";
            o.nextNodeId = "vane_capture_done";
            o.cond.reqSkill = SKILL_ASSASSINATION;
            o.cond.reqSkillLevel = 20;
            o.cond.forbidFlag = "vane_captured_alive";
            o.hideIfFailed = false;
            o.isParagon = true;
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "vane_captured_alive";
            o.effect.giveQuestItemId = "vane_confession_cipher";
            o.effect.giveQuestItemName = "Vane's Interrogation Cipher";
            o.effect.giveQuestItemDesc = "Exposes The Whisper's hidden patron inside Heng's Noble Circle.";
            o.effect.alignmentDelta = 10;
            o.effect.scheduleEventId = "event_syndicate_retaliation";
            o.effect.scheduleDelayHours = 6.0f;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Empty your strongbox — 7,500 Cats and your signet ring — then vanish so I can fake your death.";
            o.tagLabel = "[EXTORT — THIEVING 20]";
            o.nextNodeId = "vane_extort_done";
            o.cond.reqSkill = SKILL_THIEVING;
            o.cond.reqSkillLevel = 20;
            o.cond.forbidFlag = "vane_extorted";
            o.hideIfFailed = false;
            o.isRenegade = true;
            o.effect.catsDelta = 7500;
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "vane_extorted";
            o.effect.giveQuestItemId = "forged_vane_signet";
            o.effect.giveQuestItemName = "Broker Vane's Signet Ring";
            o.effect.giveQuestItemDesc = "Stained with beak-thing blood to convince The Whisper Vane is dead.";
            o.effect.alignmentDelta = -10;
            o.effect.scheduleEventId = "event_syndicate_retaliation";
            o.effect.scheduleDelayHours = 6.0f;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Hoist Vane by his collar against the iron pillar. \"7,500 Cats and your ring — buy your life!\"";
            o.tagLabel = "[EXTORT — STRENGTH 30]";
            o.nextNodeId = "vane_extort_done";
            o.cond.reqSkill = SKILL_STRENGTH;
            o.cond.reqSkillLevel = 30;
            o.cond.forbidFlag = "vane_extorted";
            o.hideIfFailed = false;
            o.isRenegade = true;
            o.effect.catsDelta = 7500;
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "vane_extorted";
            o.effect.giveQuestItemId = "forged_vane_signet";
            o.effect.giveQuestItemName = "Broker Vane's Signet Ring";
            o.effect.giveQuestItemDesc = "Stained with beak-thing blood to convince The Whisper Vane is dead.";
            o.effect.alignmentDelta = -10;
            o.effect.scheduleEventId = "event_syndicate_retaliation";
            o.effect.scheduleDelayHours = 6.0f;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "[PARAGON: Warn Vane & Double-Cross The Whisper] I'm not a Syndicate lapdog. Let's flip the contract!";
            o.tagLabel = "[WARN & DOUBLE-CROSS]";
            o.nextNodeId = "vane_doublecross_ready";
            o.cond.forbidFlag = "warned_vane_doublecross";
            o.hideIfFailed = false;
            o.isParagon = true;
            o.effect.advanceQuestId = "chain4_black_ledger";
            o.effect.setFlag = "warned_vane_doublecross";
            o.effect.alignmentDelta = 20;
            o.effect.repFaction = QuestFactionId::TradersGuild;
            o.effect.repDelta = 20;
            o.effect.scheduleEventId = "event_vane_trade_dividend";
            o.effect.scheduleDelayHours = 6.0f;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vane_assassinate_done";
        n.speakerName = "Broker Vane";
        n.speakerTitle = "Guild Black-Ledger Factor";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Curse you, Shark dog! Guards—! (Eliminate Broker Vane and return to The Whisper!)";
        n.options.push_back(MakeLeaveOption("[ELIMINATE TARGET]"));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vane_capture_done";
        n.speakerName = "Broker Vane";
        n.speakerTitle = "Guild Black-Ledger Factor";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Gah— my shoulder! Alright, alright — don't break my spine! Take the cipher! It names "
            "the exact Noble paying The Whisper behind the Syndicate's back. Return to The Whisper "
            "and watch them sweat!";
        n.options.push_back(MakeLeaveOption("Return to The Whisper."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vane_extort_done";
        n.speakerName = "Broker Vane";
        n.speakerTitle = "Guild Black-Ledger Factor";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Seven thousand five hundred Cats and my gold signet — take it! I'm boarding a caravan "
            "to World's End tonight. Show The Whisper that ring and collect BOTH payouts, you devil.";
        n.options.push_back(MakeLeaveOption("Return to The Whisper with the signet."));
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "vane_doublecross_ready";
        n.speakerName = "Broker Vane";
        n.speakerTitle = "Guild Black-Ledger Factor";
        n.speakerFaction = QuestFactionId::TradersGuild;
        n.bodyText =
            "Brilliant! Go back to Shark and ambush The Whisper before they realize the knife turned "
            "around. I've already wired a grateful Trade Dividend into your name — it clears in 6 "
            "hours, and you'll have full access to the reward vault once The Whisper falls!";
        n.options.push_back(MakeLeaveOption("Back to Shark to spring the trap!"));
        AddNode(q, std::move(n));
    }

    return q;
}

// ============================================================================
// CHAIN 5: "Frontier Quartermaster Turn-Ins" (Real Kenshi Inventory Turn-Ins)
// ============================================================================
QuestDef BuildChain5FrontierSupply() {
    QuestDef q{};
    q.id = "chain5_frontier_supply";
    q.chainName = "Frontier Logistics — Contracts I-V";
    q.title = "Frontier Quartermaster Turn-Ins";
    q.summary =
        "Quartermaster Tomas at The Hub needs real wasteland supplies to keep the freeholder "
        "garrison standing: Iron Plates, Dustwiches, First Aid Kits, Grog, and an Ancient Science "
        "Book. Every delivery lets you pick Cats, permanent Skill Drills, or Master Weapon Tune-Ups.";
    q.primaryFaction = QuestFactionId::BorderFreeholders;
    q.recommendedLevel = 3;
    q.isRadiant = false;
    q.giverPersonaId = "quartermaster_tomas";

    // --- 5 Real Kenshi Item Turn-In Stages ---
    {
        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Delivery I: Structural Steel (3x Iron Plates)";
        s.objectiveText = "Collect 3x Iron Plates in your squad inventory and deliver them to Quartermaster Tomas.";
        s.type = ObjectiveType::TurnInItems;
        s.targetPersonaId = "quartermaster_tomas";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        s.reqItemName = "Iron Plates";
        s.reqItemCount = 3;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 1;
        s.title = "Delivery II: Watchtower Rations (3x Dustwich)";
        s.objectiveText = "Collect 3x Dustwich in your squad inventory and deliver them to Quartermaster Tomas.";
        s.type = ObjectiveType::TurnInItems;
        s.targetPersonaId = "quartermaster_tomas";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        s.reqItemName = "Dustwich";
        s.reqItemCount = 3;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 2;
        s.title = "Delivery III: Field Triage (2x First Aid Kit)";
        s.objectiveText = "Collect 2x First Aid Kit in your squad inventory and deliver them to Quartermaster Tomas.";
        s.type = ObjectiveType::TurnInItems;
        s.targetPersonaId = "quartermaster_tomas";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        s.reqItemName = "First Aid Kit";
        s.reqItemCount = 2;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 3;
        s.title = "Delivery IV: Garrison Morale (2x Grog)";
        s.objectiveText = "Collect 2x Grog in your squad inventory and deliver them to Quartermaster Tomas.";
        s.type = ObjectiveType::TurnInItems;
        s.targetPersonaId = "quartermaster_tomas";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        s.reqItemName = "Grog";
        s.reqItemCount = 2;
        q.stages.push_back(std::move(s));
    }
    {
        QuestStageDef s{};
        s.stageIndex = 4;
        s.title = "Delivery V: Old-World Blueprints (1x Ancient Science Book)";
        s.objectiveText = "Deliver 1x Ancient Science Book to Quartermaster Tomas to complete the Frontier Supply chain.";
        s.type = ObjectiveType::TurnInItems;
        s.targetPersonaId = "quartermaster_tomas";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        s.reqItemName = "Ancient Science Book";
        s.reqItemCount = 1;
        q.stages.push_back(std::move(s));
    }

    // --- Final 4-Way Reward Picker ---
    {
        RewardChoice r{};
        r.id = "supply_treasury";
        r.title = "Frontier Garrison Treasury (14,000 Cats)";
        r.description = "Collect the full Quartermaster logistics bonus — 14,000 Cats.";
        r.kind = RewardKind::Cats;
        r.amount = 14000;
        r.faction = QuestFactionId::BorderFreeholders;
        r.factionRep = 20;
        r.setsFlag = "supply_completed";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "supply_drill";
        r.title = "Quartermaster Field Conditioning (+6 Strength & +6 Athletics)";
        r.description = "Heavy pack marches and anvil drills build lasting wasteland endurance.";
        r.kind = RewardKind::SkillUpgrade;
        r.skillStat = SKILL_STRENGTH;
        r.skillDelta = 6.0f;
        r.skillStat2 = SKILL_ATHLETICS;
        r.skillDelta2 = 6.0f;
        r.faction = QuestFactionId::BorderFreeholders;
        r.factionRep = 20;
        r.setsFlag = "supply_completed";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "supply_weapon_tuneup";
        r.title = "Quartermaster Master Weapon Tune-Up (+0.45 Cut & +0.35 Blunt)";
        r.description = "Tomas re-balances, grinds, and oil-tempers your equipped weapon on his Hub anvil.";
        r.kind = RewardKind::WeaponForgeUpgrade;
        r.cutBonus = 0.45f;
        r.bluntBonus = 0.35f;
        r.faction = QuestFactionId::BorderFreeholders;
        r.factionRep = 20;
        r.setsFlag = "supply_completed";
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = "supply_depot_deed";
        r.title = "Frontier Supply Depot Deed (Building Ownership)";
        r.description = "The Border Freeholders grant you ownership of the nearest town/outpost structure.";
        r.kind = RewardKind::BuildingOwnershipDeed;
        r.faction = QuestFactionId::BorderFreeholders;
        r.factionRep = 25;
        r.setsFlag = "supply_depot_owned";
        q.rewardChoices.push_back(std::move(r));
    }

    // --- Dialogue Graph: Quartermaster Tomas ---
    {
        DialogueNode n{};
        n.id = "tomas_root";
        n.speakerName = "Quartermaster Tomas";
        n.speakerTitle = "Frontier Supply & Turn-In Broker";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "Boots dusty, pack rattling — you look like someone who actually brings back salvage "
            "instead of excuses. The Hub's walls don't patch themselves. Bring me real supplies off "
            "my requisition sheet, and after every single drop you pick your pay: Cats, training "
            "drills, or a weapon tune-up.";

        {
            DialogueOption o{};
            o.text = "Sign me onto the Frontier Supply ledger. What do you need first?";
            o.tagLabel = "[START CONTRACTS]";
            o.nextNodeId = "tomas_signed";
            o.cond.forbidFlag = "supply_started";
            o.hideIfFailed = true;
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain5_frontier_supply";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 0;
            o.effect.setFlag = "supply_started";
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Deliver 3x Iron Plates for the gate barricades.";
            o.tagLabel = "[3x IRON PLATES]";
            o.nextNodeId = "tomas_pay_0";
            o.cond.reqRealItemName = "Iron Plates";
            o.cond.reqRealItemCount = 3;
            o.cond.forbidFlag = "supply_s0_done";
            o.hideIfFailed = false;
            o.effect.consumeRealItemName = "Iron Plates";
            o.effect.consumeRealItemCount = 3;
            o.effect.advanceQuestId = "chain5_frontier_supply";
            o.effect.startQuest = true;
            o.effect.setQuestStage = 1;
            o.effect.setFlag = "supply_s0_done";
            o.effect.repFaction = QuestFactionId::BorderFreeholders;
            o.effect.repDelta = 10;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Deliver 3x Dustwich for the watchtower scouts.";
            o.tagLabel = "[3x DUSTWICH]";
            o.nextNodeId = "tomas_pay_1";
            o.cond.reqFlag = "supply_s0_done";
            o.cond.forbidFlag = "supply_s1_done";
            o.cond.reqRealItemName = "Dustwich";
            o.cond.reqRealItemCount = 3;
            o.hideIfFailed = false;
            o.effect.consumeRealItemName = "Dustwich";
            o.effect.consumeRealItemCount = 3;
            o.effect.advanceQuestId = "chain5_frontier_supply";
            o.effect.setQuestStage = 2;
            o.effect.setFlag = "supply_s1_done";
            o.effect.repFaction = QuestFactionId::BorderFreeholders;
            o.effect.repDelta = 10;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Deliver 2x First Aid Kit for the infirmary.";
            o.tagLabel = "[2x FIRST AID KIT]";
            o.nextNodeId = "tomas_pay_2";
            o.cond.reqFlag = "supply_s1_done";
            o.cond.forbidFlag = "supply_s2_done";
            o.cond.reqRealItemName = "First Aid Kit";
            o.cond.reqRealItemCount = 2;
            o.hideIfFailed = false;
            o.effect.consumeRealItemName = "First Aid Kit";
            o.effect.consumeRealItemCount = 2;
            o.effect.advanceQuestId = "chain5_frontier_supply";
            o.effect.setQuestStage = 3;
            o.effect.setFlag = "supply_s2_done";
            o.effect.repFaction = QuestFactionId::BorderFreeholders;
            o.effect.repDelta = 12;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Deliver 2x Grog for the night watch.";
            o.tagLabel = "[2x GROG]";
            o.nextNodeId = "tomas_pay_3";
            o.cond.reqFlag = "supply_s2_done";
            o.cond.forbidFlag = "supply_s3_done";
            o.cond.reqRealItemName = "Grog";
            o.cond.reqRealItemCount = 2;
            o.hideIfFailed = false;
            o.effect.consumeRealItemName = "Grog";
            o.effect.consumeRealItemCount = 2;
            o.effect.advanceQuestId = "chain5_frontier_supply";
            o.effect.setQuestStage = 4;
            o.effect.setFlag = "supply_s3_done";
            o.effect.repFaction = QuestFactionId::BorderFreeholders;
            o.effect.repDelta = 15;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Deliver 1x Ancient Science Book — final Frontier contract!";
            o.tagLabel = "[1x ANCIENT SCIENCE BOOK]";
            o.nextNodeId = "tomas_pay_4";
            o.cond.reqFlag = "supply_s3_done";
            o.cond.forbidFlag = "supply_s4_done";
            o.cond.reqRealItemName = "Ancient Science Book";
            o.cond.reqRealItemCount = 1;
            o.hideIfFailed = false;
            o.isSpecial = true;
            o.effect.consumeRealItemName = "Ancient Science Book";
            o.effect.consumeRealItemCount = 1;
            o.effect.setFlag = "supply_s4_done";
            o.effect.repFaction = QuestFactionId::BorderFreeholders;
            o.effect.repDelta = 25;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = "Ready to claim my final Frontier Supply reward, Tomas.";
            o.tagLabel = "[CLAIM FINAL REWARD]";
            o.nextNodeId = "tomas_pay_4";
            o.cond.reqFlag = "supply_s4_done";
            o.cond.forbidFlag = "completed_chain5_frontier_supply";
            o.hideIfFailed = true;
            o.isSpecial = true;
            n.options.push_back(std::move(o));
        }
        n.options.push_back(MakeVanillaOption());
        n.options.push_back(MakeLeaveOption());
        AddNode(q, std::move(n));
    }

    {
        DialogueNode n{};
        n.id = "tomas_signed";
        n.speakerName = "Quartermaster Tomas";
        n.speakerTitle = "Frontier Supply & Turn-In Broker";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "First requisition: 3x Iron Plates. After that: 3x Dustwich, 2x First Aid Kits, "
            "2x Grog, and finally 1x Ancient Science Book. Keep those coming and I'll make sure "
            "you walk out richer, stronger, and sharper-edged.";
        n.options.push_back(MakeLeaveOption("I'll track down the Iron Plates."));
        AddNode(q, std::move(n));
    }

    // Per-delivery choice nodes (Cats vs +5 Skill vs Weapon-Smith Tune-Up!)
    auto makeSupplyPayNode = [&](const char* id, const char* intro, int catsPay,
                                 SkillStatId skillA, const char* skillALabel,
                                 SkillStatId skillB, const char* skillBLabel) {
        DialogueNode n{};
        n.id = id;
        n.speakerName = "Quartermaster Tomas";
        n.speakerTitle = "Frontier Supply & Turn-In Broker";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText = intro;
        {
            DialogueOption o{};
            o.text = "Pay me in hard Cats (" + std::to_string(catsPay) + " Cats).";
            o.tagLabel = "[CATS]";
            o.nextNodeId = "";
            o.effect.catsDelta = catsPay;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = std::string("Put me through your garrison drill (") + skillALabel + ").";
            o.tagLabel = "[SKILL UPGRADE]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.grantSkill = skillA;
            o.effect.grantSkillDelta = 5.0f;
            n.options.push_back(std::move(o));
        }
        {
            DialogueOption o{};
            o.text = std::string("Bench-work & weapon tune-up (") + skillBLabel + " + 750 Cats).";
            o.tagLabel = "[WEAPON TUNE-UP]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.grantSkill = skillB;
            o.effect.grantSkillDelta = 5.0f;
            o.effect.catsDelta = 750;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    };

    makeSupplyPayNode("tomas_pay_0",
        "Solid Iron Plates — zero rust! Next up I need 3x Dustwich. How do you want your pay?",
        2200, SKILL_STRENGTH, "+5 Strength", SKILL_WEAPON_SMITH, "+5 Weapon Smith");
    makeSupplyPayNode("tomas_pay_1",
        "Fresh Dustwiches! The watchtower crew will owe you one. Next: 2x First Aid Kits. Take your pick:",
        2800, SKILL_ATHLETICS, "+5 Athletics", SKILL_WEAPON_SMITH, "+5 Weapon Smith");
    makeSupplyPayNode("tomas_pay_2",
        "Clean bandages and splints — saves lives out here. Next: 2x Grog. Choose your compensation:",
        3600, SKILL_MEDIC, "+5 Medic", SKILL_STRENGTH, "+5 Strength");
    makeSupplyPayNode("tomas_pay_3",
        "Genuine Grog! Morale just doubled overnight. Final requisition: 1x Ancient Science Book. Pick your pay:",
        4800, SKILL_ATHLETICS, "+5 Athletics", SKILL_WEAPON_SMITH, "+5 Weapon Smith");

    {
        DialogueNode n{};
        n.id = "tomas_pay_4";
        n.speakerName = "Quartermaster Tomas";
        n.speakerTitle = "Frontier Supply & Turn-In Broker";
        n.speakerFaction = QuestFactionId::BorderFreeholders;
        n.bodyText =
            "An intact Ancient Science Book! You just gave The Hub a fighting chance at a real "
            "future. Pick your grand Frontier reward — Treasury Cats, Field Conditioning, a Master "
            "Weapon Tune-Up, or the Frontier Supply Depot Deed!";
        {
            DialogueOption o{};
            o.text = "Claim final reward.";
            o.tagLabel = "[CHOOSE REWARD]";
            o.nextNodeId = "";
            o.isSpecial = true;
            o.effect.advanceQuestId = "chain5_frontier_supply";
            o.effect.openRewardPicker = true;
            n.options.push_back(std::move(o));
        }
        AddNode(q, std::move(n));
    }

    return q;
}

} // anonymous namespace

// ============================================================================
// Export 1: PopulateChroniclesContent
// ============================================================================
void PopulateChroniclesContent(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    outPersonas.clear();
    outQuests.clear();

    // 14 Named Quest Personas — every persona has real Kenshi world coords AND
    // a DevRoom local offset within 10m..55m of DevRoom origin for immediate testing!
    outPersonas.reserve(14);

    auto addPersona = [&](QuestPersonaDef p) {
        outPersonas.push_back(std::move(p));
    };

    // 1. Archivist Vex
    addPersona(QuestPersonaDef{
        "vex", "Archivist Vex", "Rogue Tech Hunter",
        QuestFactionId::TechHunters, "The Hub",
        kTownHub, Vec3{12.0f, 0.0f, -8.0f},
        "vex_root", NpcMarkerKind::RelicBroker,
        false, false, false, true, 28
    });

    // 2. Warlord Krag the Unbroken
    addPersona(QuestPersonaDef{
        "krag", "Warlord Krag the Unbroken", "Shek Champion Duelist",
        QuestFactionId::ShekWarriors, "Squin",
        kTownSquin, Vec3{24.0f, 0.0f, -14.0f},
        "krag_root", NpcMarkerKind::DuelChampion,
        true, false, false, false, 38
    });

    // 3. Silas the Swamp Broker
    addPersona(QuestPersonaDef{
        "silas", "Silas the Swamp Broker", "Swamp Syndicate Fixer",
        QuestFactionId::SwampSyndicate, "Shark",
        kTownShark, Vec3{28.0f, 0.0f, 12.0f},
        "silas_root", NpcMarkerKind::RelicBroker,
        false, false, false, false, 24
    });

    // 4. Overseer Kess
    addPersona(QuestPersonaDef{
        "kess", "Overseer Kess", "Traders Guild Envoy",
        QuestFactionId::TradersGuild, "Black Desert City",
        kTownBlackDesertCity, Vec3{44.0f, 0.0f, -22.0f},
        "kess_root", NpcMarkerKind::QuestTurnIn,
        true, false, false, false, 45
    });

    // 5. Renn the Broken
    addPersona(QuestPersonaDef{
        "renn", "Renn the Broken", "Desperate Drifter",
        QuestFactionId::BorderFreeholders, "The Hub",
        kTownHub + Vec3{18.0f, 0.0f, -12.0f}, Vec3{16.0f, 0.0f, 6.0f},
        "renn_root", NpcMarkerKind::QuestAvailable,
        false, false, false, false, 12
    });

    // 6. Mira of the Iron Palm
    addPersona(QuestPersonaDef{
        "mira", "Mira of the Iron Palm", "Enslaved Martial Artist",
        QuestFactionId::AntiSlavers, "Rebirth Road",
        kTownRebirthRoad, Vec3{-24.0f, 0.0f, 18.0f},
        "mira_root", NpcMarkerKind::EnslavedCaptive,
        false, false, true, true, 36
    });

    // 7. Warden Voss
    addPersona(QuestPersonaDef{
        "warden_voss", "Warden Voss", "Slaver Caravan Master",
        QuestFactionId::TradersGuild, "Rebirth Road",
        kTownRebirthRoad + Vec3{10.0f, 0.0f, 6.0f}, Vec3{-30.0f, 0.0f, 14.0f},
        "voss_root", NpcMarkerKind::DuelChampion,
        true, true, false, false, 32
    });

    // 8. Kael the Scrapper
    addPersona(QuestPersonaDef{
        "kael", "Kael the Scrapper", "Arena Tier I Brawler",
        QuestFactionId::BorderFreeholders, "The Hub",
        kTownHub + Vec3{-22.0f, 0.0f, 15.0f}, Vec3{-16.0f, 0.0f, 8.0f},
        "kael_root", NpcMarkerKind::DuelChampion,
        true, false, false, false, 18
    });

    // 9. Blademaster Soryu
    addPersona(QuestPersonaDef{
        "soryu", "Blademaster Soryu", "Arena Tier II Katana Master",
        QuestFactionId::ShekWarriors, "Squin",
        kTownSquin + Vec3{-16.0f, 0.0f, 18.0f}, Vec3{-26.0f, 0.0f, -18.0f},
        "soryu_root", NpcMarkerKind::DuelChampion,
        true, false, false, true, 34
    });

    // 10. Iron-Fist Dax
    addPersona(QuestPersonaDef{
        "dax", "Iron-Fist Dax", "Arena Tier III Martial Artist",
        QuestFactionId::AntiSlavers, "Shark",
        kTownShark + Vec3{14.0f, 0.0f, -16.0f}, Vec3{-36.0f, 0.0f, -14.0f},
        "dax_root", NpcMarkerKind::DuelChampion,
        true, false, false, false, 48
    });

    // 11. General Varn the Undefeated
    addPersona(QuestPersonaDef{
        "varn", "General Varn the Undefeated", "Arena Tier IV Grand Champion",
        QuestFactionId::ShekWarriors, "Admag",
        kTownAdmag, Vec3{-42.0f, 0.0f, -28.0f},
        "varn_root", NpcMarkerKind::DuelChampion,
        true, false, false, true, 65
    });

    // 12. The Whisper
    addPersona(QuestPersonaDef{
        "whisper", "The Whisper", "Nocturnal Assassin Broker",
        QuestFactionId::SwampSyndicate, "Shark",
        kTownShark + Vec3{-18.0f, 0.0f, 14.0f}, Vec3{18.0f, 0.0f, 34.0f},
        "whisper_root", NpcMarkerKind::QuestAvailable,
        true, true, false, false, 52
    });

    // 13. Broker Vane
    addPersona(QuestPersonaDef{
        "vane", "Broker Vane", "Guild Black-Ledger Factor",
        QuestFactionId::TradersGuild, "Heng",
        kTownHeng, Vec3{38.0f, 0.0f, 24.0f},
        "vane_root", NpcMarkerKind::AssassinationTarget,
        false, true, false, false, 30
    });

    // 14. Quartermaster Tomas
    addPersona(QuestPersonaDef{
        "quartermaster_tomas", "Quartermaster Tomas", "Frontier Supply Broker",
        QuestFactionId::BorderFreeholders, "The Hub",
        kTownHub + Vec3{8.0f, 0.0f, 20.0f}, Vec3{-12.0f, 0.0f, -8.0f},
        "tomas_root", NpcMarkerKind::QuestAvailable,
        false, false, false, false, 20
    });

    // 5 Massive Interlocking Multi-Act Quest Chains
    outQuests.reserve(5);
    outQuests.push_back(BuildChain1ShatteredCrown());
    outQuests.push_back(BuildChain2ChainsOfRebirth());
    outQuests.push_back(BuildChain3IronArena());
    outQuests.push_back(BuildChain4BlackLedger());
    outQuests.push_back(BuildChain5FrontierSupply());
}

// ============================================================================
// Export 2: GenerateRadiantContract — Infinite Procedural Contract Engine
// Deterministic xorshift32 RNG cycling across 6 distinct wasteland archetypes
// ============================================================================
QuestDef GenerateRadiantContract(uint32_t& rngState, int serialNum, int playerAvgLevel) {
    const int lvl = std::clamp(playerAvgLevel, 1, 100);
    const int safeSerial = (serialNum < 0) ? 0 : serialNum;
    const int archetype = safeSerial % 6;

    // Roll deterministic flavor seeds
    const uint32_t rItem    = NextRng(rngState);
    const uint32_t rTarget  = NextRng(rngState);
    const uint32_t rZone    = NextRng(rngState);
    const uint32_t rPay     = NextRng(rngState);
    const uint32_t rSkill   = NextRng(rngState);

    struct ZoneEntry {
        const char* name;
        Vec3        pos;
    };
    static const std::array<ZoneEntry, 7> kZones{{
        {"The Hub",           kTownHub},
        {"Squin",             kTownSquin},
        {"Shark",             kTownShark},
        {"Heng",              kTownHeng},
        {"Black Desert City", kTownBlackDesertCity},
        {"Rebirth Road",      kTownRebirthRoad},
        {"World's End",       kTownWorldsEnd}
    }};

    static constexpr std::array<const char*, 9> kSupplyItems{{
        "Iron Plates",
        "Copper",
        "Dustwich",
        "Grog",
        "Hashish",
        "First Aid Kit",
        "Ration Pack",
        "Skeleton Repair Kit",
        "Ancient Science Book"
    }};

    static constexpr std::array<const char*, 5> kDuelists{{
        "kael", "krag", "soryu", "dax", "varn"
    }};
    static constexpr std::array<const char*, 5> kDuelistNames{{
        "Kael the Scrapper", "Warlord Krag", "Blademaster Soryu",
        "Iron-Fist Dax", "General Varn"
    }};

    static constexpr std::array<const char*, 3> kTargets{{
        "vane", "warden_voss", "kess"
    }};
    static constexpr std::array<const char*, 3> kTargetNames{{
        "Broker Vane", "Warden Voss", "Overseer Kess"
    }};

    static constexpr std::array<SkillStatId, 6> kRewardSkills{{
        SKILL_MARTIAL_ARTS, SKILL_KATANAS, SKILL_STRENGTH,
        SKILL_ATHLETICS, SKILL_STEALTH, SKILL_MELEE_ATTACK
    }};
    static constexpr std::array<const char*, 6> kRewardSkillNames{{
        "Martial Arts", "Katanas", "Strength",
        "Athletics", "Stealth", "Melee Attack"
    }};

    const ZoneEntry& zone = kZones[rZone % kZones.size()];
    const int baseCats = 2200 + lvl * 240 + static_cast<int>(rPay % 1100u);
    const float skillDelta = std::clamp(3.0f + static_cast<float>(lvl) * 0.12f, 3.0f, 12.0f);
    const float cutBonus   = std::clamp(0.18f + static_cast<float>(lvl) * 0.007f, 0.18f, 0.70f);
    const float bluntBonus = std::clamp(0.10f + static_cast<float>(lvl) * 0.004f, 0.10f, 0.40f);
    const size_t skIdx = rSkill % kRewardSkills.size();

    QuestDef q{};
    q.id = "radiant_" + std::to_string(safeSerial);
    q.chainName = "Radiant Contract Board";
    q.recommendedLevel = lvl;
    q.isRadiant = true;

    const std::string rootId = q.id + "_root";
    const std::string doneId = q.id + "_complete";

    DialogueNode rootNode{};
    rootNode.id = rootId;

    DialogueNode doneNode{};
    doneNode.id = doneId;

    switch (archetype) {
    case 0: {
        // 1. Supply Turn-In (Real Kenshi item)
        const char* item = kSupplyItems[rItem % kSupplyItems.size()];
        const int qty = (std::string(item) == "Ancient Science Book" ||
                         std::string(item) == "Skeleton Repair Kit")
                            ? 1
                            : (2 + static_cast<int>(rItem % 3u));

        q.title = "Supply Requisition #" + std::to_string(safeSerial) + ": " +
                  std::to_string(qty) + "x " + item;
        q.summary = "Quartermaster Tomas posted an urgent frontier requisition for " +
                    std::to_string(qty) + "x " + item + " near " + zone.name + ".";
        q.primaryFaction = QuestFactionId::BorderFreeholders;
        q.giverPersonaId = "quartermaster_tomas";

        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Deliver " + std::to_string(qty) + "x " + item;
        s.objectiveText = "Acquire " + std::to_string(qty) + "x " + item +
                          " in your squad inventory and turn them in to Quartermaster Tomas.";
        s.type = ObjectiveType::TurnInItems;
        s.targetPersonaId = "quartermaster_tomas";
        s.targetZoneName = "The Hub";
        s.waypointWorld = kTownHub;
        s.hasWaypoint = true;
        s.reqItemName = item;
        s.reqItemCount = qty;
        q.stages.push_back(std::move(s));

        rootNode.speakerName = "Quartermaster Tomas";
        rootNode.speakerTitle = "Frontier Supply Broker";
        rootNode.speakerFaction = q.primaryFaction;
        rootNode.bodyText =
            "Contract #" + std::to_string(safeSerial) + " is hot off the caravan wire: "
            "bring me " + std::to_string(qty) + "x " + item + " and pick your reward from the ledger.";

        DialogueOption turnIn{};
        turnIn.text = "Here is " + std::to_string(qty) + "x " + item + ". Mark the requisition filled.";
        turnIn.tagLabel = "[" + std::to_string(qty) + "x " + item + "]";
        turnIn.nextNodeId = doneId;
        turnIn.cond.reqRealItemName = item;
        turnIn.cond.reqRealItemCount = qty;
        turnIn.effect.consumeRealItemName = item;
        turnIn.effect.consumeRealItemCount = qty;
        turnIn.effect.repFaction = q.primaryFaction;
        turnIn.effect.repDelta = 10;
        turnIn.effect.openRewardPicker = true;
        rootNode.options.push_back(std::move(turnIn));
        break;
    }

    case 1: {
        // 2. Street Honor Duel
        const size_t dIdx = rTarget % kDuelists.size();
        const char* duelistId = kDuelists[dIdx];
        const char* duelistName = kDuelistNames[dIdx];

        q.title = "Street Honor Duel #" + std::to_string(safeSerial) + ": " + duelistName;
        q.summary = std::string(duelistName) + " issued an open ring challenge near " + zone.name +
                    ". Step up and prove your combat steel.";
        q.primaryFaction = QuestFactionId::ShekWarriors;
        q.giverPersonaId = duelistId;

        {
            QuestStageDef s{};
            s.stageIndex = 0;
            s.title = "Defeat " + std::string(duelistName);
            s.objectiveText = "Beat " + std::string(duelistName) + " in a 1v1 Street Honor Duel.";
            s.type = ObjectiveType::WinDuel;
            s.targetPersonaId = duelistId;
            s.targetZoneName = zone.name;
            s.waypointWorld = zone.pos;
            s.hasWaypoint = true;
            q.stages.push_back(std::move(s));
        }
        {
            QuestStageDef s{};
            s.stageIndex = 1;
            s.title = "Claim Street Duel Purse";
            s.objectiveText = "Speak with " + std::string(duelistName) + " to claim your Street Honor Duel reward.";
            s.type = ObjectiveType::ChooseReward;
            s.targetPersonaId = duelistId;
            s.targetZoneName = zone.name;
            s.waypointWorld = zone.pos;
            s.hasWaypoint = true;
            q.stages.push_back(std::move(s));
        }

        rootNode.speakerName = duelistName;
        rootNode.speakerTitle = "Arena Duelist";
        rootNode.speakerFaction = q.primaryFaction;
        rootNode.bodyText =
            "Contract #" + std::to_string(safeSerial) + " — an open bout, steel on steel, "
            "no interference. Ready to test your guard?";

        DialogueOption fight{};
        fight.text = "Draw weapon! Let's settle this Street Honor Duel right now.";
        fight.tagLabel = "[START DUEL]";
        fight.nextNodeId = "";
        fight.isSpecial = true;
        fight.effect.advanceQuestId = q.id;
        fight.effect.startDuelPersonaId = duelistId;
        fight.effect.repFaction = q.primaryFaction;
        fight.effect.repDelta = 12;
        rootNode.options.push_back(std::move(fight));

        DialogueOption claim{};
        claim.text = "The duel is won — I'm here to collect my Street Honor Duel payout.";
        claim.tagLabel = "[CLAIM VICTORY REWARD]";
        claim.nextNodeId = "";
        claim.cond.reqFlag = std::string("duel_won_") + duelistId;
        claim.hideIfFailed = true;
        claim.isSpecial = true;
        claim.effect.advanceQuestId = q.id;
        claim.effect.openRewardPicker = true;
        rootNode.options.push_back(std::move(claim));
        break;
    }

    case 2: {
        // 3. Bounty Assassination
        const size_t tIdx = rTarget % kTargets.size();
        const char* targetId = kTargets[tIdx];
        const char* targetName = kTargetNames[tIdx];

        q.title = "Bounty Contract #" + std::to_string(safeSerial) + ": " + targetName;
        q.summary = "The Whisper placed a shadow bounty on " + std::string(targetName) +
                    " operating around " + zone.name + ". Eliminate or capture the target.";
        q.primaryFaction = QuestFactionId::SwampSyndicate;
        q.giverPersonaId = "whisper";

        {
            QuestStageDef s{};
            s.stageIndex = 0;
            s.title = "Neutralize " + std::string(targetName);
            s.objectiveText = "Eliminate or stealth-KO " + std::string(targetName) + " to collect the Syndicate bounty.";
            s.type = ObjectiveType::AssassinateTarget;
            s.targetPersonaId = targetId;
            s.targetZoneName = zone.name;
            s.waypointWorld = zone.pos;
            s.hasWaypoint = true;
            q.stages.push_back(std::move(s));
        }
        {
            QuestStageDef s{};
            s.stageIndex = 1;
            s.title = "Collect Syndicate Bounty";
            s.objectiveText = "Return to The Whisper in Shark to claim your Bounty Contract reward.";
            s.type = ObjectiveType::ChooseReward;
            s.targetPersonaId = "whisper";
            s.targetZoneName = "Shark";
            s.waypointWorld = kTownShark;
            s.hasWaypoint = true;
            q.stages.push_back(std::move(s));
        }

        rootNode.speakerName = "The Whisper";
        rootNode.speakerTitle = "Nocturnal Assassin Broker";
        rootNode.speakerFaction = q.primaryFaction;
        rootNode.bodyText =
            "Bounty #" + std::to_string(safeSerial) + ": " + std::string(targetName) +
            " has grown careless near " + zone.name + ". Clean hit or silent takedown — your choice.";

        DialogueOption hit{};
        hit.text = "Target confirmed. Initiate the bounty takedown.";
        hit.tagLabel = "[BOUNTY HIT]";
        hit.nextNodeId = "";
        hit.isRenegade = true;
        hit.effect.advanceQuestId = q.id;
        hit.effect.startDuelPersonaId = targetId;
        hit.effect.alignmentDelta = -10;
        hit.effect.repFaction = q.primaryFaction;
        hit.effect.repDelta = 12;
        rootNode.options.push_back(std::move(hit));

        DialogueOption claimKill{};
        claimKill.text = std::string(targetName) + " is eliminated. Pay out the Syndicate bounty.";
        claimKill.tagLabel = "[CLAIM BOUNTY]";
        claimKill.nextNodeId = "";
        claimKill.cond.reqFlag = "target_killed_" + q.id;
        claimKill.hideIfFailed = true;
        claimKill.isSpecial = true;
        claimKill.effect.advanceQuestId = q.id;
        claimKill.effect.openRewardPicker = true;
        rootNode.options.push_back(std::move(claimKill));

        DialogueOption claimCap{};
        claimCap.text = std::string(targetName) + " was subdued alive. Pay out the Syndicate bounty.";
        claimCap.tagLabel = "[CLAIM BOUNTY — CAPTURED]";
        claimCap.nextNodeId = "";
        claimCap.cond.reqFlag = "target_captured_" + q.id;
        claimCap.hideIfFailed = true;
        claimCap.isSpecial = true;
        claimCap.effect.advanceQuestId = q.id;
        claimCap.effect.openRewardPicker = true;
        rootNode.options.push_back(std::move(claimCap));
        break;
    }

    case 3: {
        // 4. Slave Liberation
        q.title = "Underground Rescue #" + std::to_string(safeSerial) + ": " + zone.name;
        q.summary = "Anti-Slaver scouts spotted a chained captive near " + std::string(zone.name) +
                    ". Break their shackles by lockpick, stealth, or force.";
        q.primaryFaction = QuestFactionId::AntiSlavers;
        q.giverPersonaId = "renn";

        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Liberate the Captive";
        s.objectiveText = "Free the captive (Mira / Rebirth Road) from slaver shackles.";
        s.type = ObjectiveType::FreeSlave;
        s.targetPersonaId = "mira";
        s.targetZoneName = "Rebirth Road";
        s.waypointWorld = kTownRebirthRoad;
        s.hasWaypoint = true;
        q.stages.push_back(std::move(s));

        rootNode.speakerName = "Renn the Broken";
        rootNode.speakerTitle = "Underground Scout";
        rootNode.speakerFaction = q.primaryFaction;
        rootNode.bodyText =
            "Rescue dispatch #" + std::to_string(safeSerial) + ": another slaver cage rolled past " +
            std::string(zone.name) + ". Pop the lock or break the guards — just get them free!";

        DialogueOption freeOpt{};
        freeOpt.text = "Pick the shackles and guide the captive to safety.";
        freeOpt.tagLabel = "[LIBERATE CAPTIVE]";
        freeOpt.nextNodeId = doneId;
        freeOpt.isParagon = true;
        freeOpt.effect.freeSlavePersonaId = "mira";
        freeOpt.effect.alignmentDelta = 15;
        freeOpt.effect.repFaction = q.primaryFaction;
        freeOpt.effect.repDelta = 15;
        freeOpt.effect.openRewardPicker = true;
        rootNode.options.push_back(std::move(freeOpt));
        break;
    }

    case 4: {
        // 5. Midnight Dead-Drop (Time Window 22:00-05:00 + 16h Deadline!)
        const std::string relicId = "radiant_deaddrop_" + std::to_string(safeSerial);
        q.title = "Midnight Dead-Drop #" + std::to_string(safeSerial) + ": " + zone.name;
        q.summary = "Silas needs a covert midnight cache swept near " + std::string(zone.name) +
                    " between 22:00 and 05:00 within 16 in-game hours.";
        q.primaryFaction = QuestFactionId::SwampSyndicate;
        q.giverPersonaId = "silas";

        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Sweep the Midnight Cache (22:00-05:00, 16h Deadline!)";
        s.objectiveText = "Meet Silas or sweep the " + std::string(zone.name) +
                          " dead-drop between 22:00 and 05:00 before the 16-hour deadline expires.";
        s.type = ObjectiveType::WaitForTimeWindow;
        s.targetPersonaId = "silas";
        s.targetZoneName = zone.name;
        s.waypointWorld = zone.pos;
        s.hasWaypoint = true;
        s.reqRelicId = relicId;
        s.windowStartHour = 22;
        s.windowEndHour = 5;
        s.deadlineHours = 16.0f;
        s.timeoutStage = -1;
        s.timeoutSummary = "The 16-hour dead-drop window collapsed — rival smugglers cleaned out the cache.";
        q.stages.push_back(std::move(s));

        rootNode.speakerName = "Silas the Swamp Broker";
        rootNode.speakerTitle = "Swamp Syndicate Fixer";
        rootNode.speakerFaction = q.primaryFaction;
        rootNode.bodyText =
            "Dead-drop #" + std::to_string(safeSerial) + " goes live strictly between 22:00 and 05:00, "
            "and it's gone in 16 hours. Bring it in clean — or crack it early with [STEALTH 20].";

        DialogueOption nightDrop{};
        nightDrop.text = "Sweep the dead-drop under cover of midnight.";
        nightDrop.tagLabel = "[NIGHT 22:00-05:00]";
        nightDrop.nextNodeId = doneId;
        nightDrop.cond.timeStartHour = 22;
        nightDrop.cond.timeEndHour = 5;
        nightDrop.effect.giveQuestItemId = relicId;
        nightDrop.effect.giveQuestItemName = "Sealed Syndicate Dead-Drop #" + std::to_string(safeSerial);
        nightDrop.effect.giveQuestItemDesc = "Covert midnight satchel recovered for Silas.";
        nightDrop.effect.repFaction = q.primaryFaction;
        nightDrop.effect.repDelta = 12;
        nightDrop.effect.openRewardPicker = true;
        rootNode.options.push_back(std::move(nightDrop));

        DialogueOption stealthBypass{};
        stealthBypass.text = "Slip the watchers in broad daylight and lift the satchel early.";
        stealthBypass.tagLabel = "[STEALTH 20]";
        stealthBypass.nextNodeId = doneId;
        stealthBypass.cond.reqSkill = SKILL_STEALTH;
        stealthBypass.cond.reqSkillLevel = 20;
        stealthBypass.isSpecial = true;
        stealthBypass.effect.giveQuestItemId = relicId;
        stealthBypass.effect.giveQuestItemName = "Sealed Syndicate Dead-Drop #" + std::to_string(safeSerial);
        stealthBypass.effect.giveQuestItemDesc = "Lifted undetected before midnight.";
        stealthBypass.effect.repFaction = q.primaryFaction;
        stealthBypass.effect.repDelta = 14;
        stealthBypass.effect.openRewardPicker = true;
        rootNode.options.push_back(std::move(stealthBypass));
        break;
    }

    default: {
        // 6. Relic Salvage (Cross-Zone Recovery)
        const std::string relicId = "radiant_relic_" + std::to_string(safeSerial);
        q.title = "Relic Salvage #" + std::to_string(safeSerial) + ": " + zone.name;
        q.summary = "Archivist Vex detected a faint Second Empire beacon near " + std::string(zone.name) +
                    ". Recover the salvage core before rival scavengers reach it.";
        q.primaryFaction = QuestFactionId::TechHunters;
        q.giverPersonaId = "vex";

        QuestStageDef s{};
        s.stageIndex = 0;
        s.title = "Recover Second Empire Salvage Core";
        s.objectiveText = "Travel to " + std::string(zone.name) +
                          " and extract the Second Empire Salvage Core for Archivist Vex.";
        s.type = ObjectiveType::AcquireQuestRelic;
        s.targetPersonaId = "vex";
        s.targetZoneName = zone.name;
        s.waypointWorld = zone.pos;
        s.hasWaypoint = true;
        s.reqRelicId = relicId;
        q.stages.push_back(std::move(s));

        rootNode.speakerName = "Archivist Vex";
        rootNode.speakerTitle = "Rogue Tech Hunter";
        rootNode.speakerFaction = q.primaryFaction;
        rootNode.bodyText =
            "Salvage ping #" + std::to_string(safeSerial) + " locked onto a buried core near " +
            std::string(zone.name) + ". Pull it out intact and pick your Tech Hunter reward.";

        DialogueOption salvage{};
        salvage.text = "Hand over the recovered Second Empire Salvage Core.";
        salvage.tagLabel = "[RECOVER RELIC]";
        salvage.nextNodeId = doneId;
        salvage.isSpecial = true;
        salvage.effect.giveQuestItemId = relicId;
        salvage.effect.giveQuestItemName = "Second Empire Salvage Core #" + std::to_string(safeSerial);
        salvage.effect.giveQuestItemDesc = "Intact ancient power-cell recovered for the Tech Hunters.";
        salvage.effect.repFaction = q.primaryFaction;
        salvage.effect.repDelta = 15;
        salvage.effect.openRewardPicker = true;
        rootNode.options.push_back(std::move(salvage));
        break;
    }
    }

    rootNode.options.push_back(MakeLeaveOption());

    doneNode.speakerName = rootNode.speakerName;
    doneNode.speakerTitle = rootNode.speakerTitle;
    doneNode.speakerFaction = q.primaryFaction;
    doneNode.bodyText = "Contract #" + std::to_string(safeSerial) + " settled. Choose your payout below.";
    doneNode.options.push_back(MakeLeaveOption("Claim reward."));

    AddNode(q, std::move(rootNode));
    AddNode(q, std::move(doneNode));

    // --- 3-4 Scaled Multi-Reward Choices ---
    {
        RewardChoice r{};
        r.id = q.id + "_cats";
        r.title = "Contract Purse (" + std::to_string(baseCats) + " Cats)";
        r.description = "Immediate Cats deposit scaled to contract danger tier.";
        r.kind = RewardKind::Cats;
        r.amount = baseCats;
        r.faction = q.primaryFaction;
        r.factionRep = 10;
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = q.id + "_skill";
        r.title = std::string("Field Training (+") + std::to_string(static_cast<int>(skillDelta)) +
                  " " + kRewardSkillNames[skIdx] + ")";
        r.description = "Permanent CharStats combat/field drill courtesy of the contract broker.";
        r.kind = RewardKind::SkillUpgrade;
        r.skillStat = kRewardSkills[skIdx];
        r.skillDelta = skillDelta;
        r.faction = q.primaryFaction;
        r.factionRep = 10;
        q.rewardChoices.push_back(std::move(r));
    }
    {
        RewardChoice r{};
        r.id = q.id + "_forge";
        r.title = "Master Weapon Forge Upgrade";
        r.description = "Permanently hone your equipped weapon's Cut & Blunt damage.";
        r.kind = RewardKind::WeaponForgeUpgrade;
        r.cutBonus = cutBonus;
        r.bluntBonus = bluntBonus;
        r.faction = q.primaryFaction;
        r.factionRep = 10;
        q.rewardChoices.push_back(std::move(r));
    }
    if (lvl >= 20) {
        RewardChoice r{};
        r.id = q.id + "_deed";
        r.title = "High-Tier Municipal Building Deed";
        r.description = "Transfer ownership of the nearest town/outpost building directly to your faction.";
        r.kind = RewardKind::BuildingOwnershipDeed;
        r.faction = q.primaryFaction;
        r.factionRep = 15;
        q.rewardChoices.push_back(std::move(r));
    }

    return q;
}

} // namespace bfp
