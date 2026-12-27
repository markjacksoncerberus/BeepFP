#include "rpg/quest_builder_helpers.h"

namespace bfp {

// ============================================================================
// SAGA 10: CRIMSON ARENA & CONTINENT LEGENDS — 8 Weapon Grandmasters,
//          Continent Bounty Grand Tour, & GRAND CONTINENT FINALE!
// 10 Unique Multi-Act Branching Quest Chains (saga10_c01 .. saga10_c10)
// 20 Distinct Named Personas (s10_*)
// ============================================================================
void PopulateSaga10_CrimsonLegends(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;
    const QuestFactionId kFac = QuestFactionId::ShekWarriors;
    const std::string kSaga   = "Crimson Arena & Continent Legends";
    const std::string kRegion = "Crimson Arena Citadel";
    const std::string kTown   = "crimson_citadel";
    const Vec3 kPos           = kPosCrimsonCitadel;

    // ------------------------------------------------------------------------
    // CHAIN 1: Way of the Singing Edge — KATANA Grandmaster Duel
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c01";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Way of the Singing Edge";
        s.summary     = "Challenge Katana School Sovereign Grandmaster Raiden in the First Pillar ring to inherit Lv 50 Katana mastery.";
        s.faction     = kFac;
        s.level       = 30;
        s.townPos     = kPos;
        s.ringIdx     = 100;

        s.giverId     = "s10_herald_kora";
        s.giverName   = "Arena Herald Kora";
        s.giverRole   = "Crimson Trials Registrar";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_master_raiden";
        s.otherName       = "Grandmaster Raiden";
        s.otherRole       = "Katana School Sovereign";
        s.otherFaction    = QuestFactionId::GildedConclave;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Best Katana Grandmaster Raiden";
        s.act1Obj     = "Defeat Grandmaster Raiden in a 1v1 Katana Pillar duel or prove unmatched blade speed in Crimson Arena Citadel.";

        s.skillCheck    = SKILL_KATANAS;
        s.skillReq      = 30;
        s.skillTag      = "KATANAS";
        s.altSkillCheck = SKILL_DEXTERITY;
        s.altSkillReq   = 28;
        s.altSkillTag   = "DEXTERITY";
        s.bribeCats     = 4000;

        s.relicId           = "s10_katana_pillar_seal";
        s.relicName         = "First Pillar Seal (Katana)";
        s.relicDesc         = "Silk-wrapped tsuba awarded only to duelists who survive Grandmaster Raiden's Iai-draw.";
        s.paragonFlag       = "s10_c01_katana_honored";
        s.renegadeFlag      = "s10_c01_katana_rigged";
        s.delayedEventId    = "s10_ev_conclave_duel_wagers";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Welcome to the Crimson Arena Citadel, challenger—where the Eight Weapon Pillars separate legends from buzzard-meat. "
            "Your first trial stands in the East Sand-Ring: Grandmaster Raiden, an exiled samurai whose Nodachi clears its "
            "scabbard faster than a crossbow bolt leaves the rail. Best him cleanly and the Katana School's secret stance is yours.";
        s.giverActiveReminder =
            "Grandmaster Raiden waits beside the bronze bell. Watch his left thumb—the instant it taps the guard, the cut is already flying.";
        s.otherIntro =
            "Another wanderer eager to bleed on Stenn sand. A katana is not a cleaver for desperate brawlers; it is breath, "
            "distance, and a single decisive line. Draw when your pulse is still—or turn back with both arms attached.";
        s.skillSuccessLine =
            "Mirror his draw-angle half a heartbeat early—steel rings once against steel, stopping a hair's breadth from Raiden's throat before his blade clears leather.";
        s.paragonPitch =
            "Post 4,000 Cats into the Arena Honor Purse to sponsor wounded duelists and let us settle this as an exhibition of pure form.";
        s.renegadePitch =
            "Split the ring-side gamblers' pot with me—throw the third exchange cleanly and we'll clean out every bookie in Squin.";
        s.climaxIntro =
            "The East Bell tolls! Grandmaster Raiden bowed his head to the sand—the First Pillar of the Crimson Arena belongs "
            "to you. Claim the Katana School's permanent mastery or choose your champion's tribute.";

        s.rewards = {
            MakeSkillReward("s10_c01_r1", "Katana Grandmastery (+12 Katanas, +6 Dexterity)",
                            "Unlock permanent Katana School mastery toward Lv 50 lethal draw-specials.",
                            SKILL_KATANAS, 12.0f, SKILL_DEXTERITY, 6.0f, kFac, 18, 6, "s10_mastery_katana"),
            MakeForgeReward("s10_c01_r2", "Iai-Draw Whisper Polish (+0.70 Cut, +0.10 Blunt)",
                            "Water-stone polish your blade to a razor-singing ceremonial edge.",
                            0.70f, 0.10f, 1500, kFac, 15, "s10_c01_forge"),
            MakeCatsReward("s10_c01_r3", "First Pillar Champion's Purse (9,000 Cats)",
                           "Claim the arena house purse from Raiden's unbeaten streak.",
                           9000, kFac, 14, 0, "s10_c01_cats"),
            MakeRecruitReward("s10_c01_r4", "Recruit Grandmaster Raiden",
                              "Invite the Katana School Sovereign to walk the continent at your side.",
                              "s10_master_raiden", kFac, 22, 10, "s10_raiden_recruited")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 2: Fang in the Blind Spot — SHORT BLADE Grandmaster Duel (Night Ring)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c02";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Fang in the Blind Spot";
        s.summary     = "Out-duel Short Blade Grandmaster Whisper-Blade Nyx in the darkened night-ring (20:00-04:00) to unlock Short Blade mastery.";
        s.faction     = kFac;
        s.level       = 32;
        s.townPos     = kPos;
        s.ringIdx     = 101;

        s.giverId     = "s10_broker_sable";
        s.giverName   = "Pit-Bookie Sable";
        s.giverRole   = "Night-Ring Matchmaker";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_master_nyx";
        s.otherName       = "Whisper-Blade Nyx";
        s.otherRole       = "Short Blade Grandmaster";
        s.otherFaction    = QuestFactionId::SwampSyndicate;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Best Short Blade Master Nyx (20:00-04:00)";
        s.act1Obj     = "Defeat Whisper-Blade Nyx in the Second Pillar dusk-ring or out-feint her twin wakizashi under night cover.";
        s.windowStart = 20;
        s.windowEnd   = 4;

        s.skillCheck    = SKILL_DEXTERITY;
        s.skillReq      = 30;
        s.skillTag      = "DEXTERITY";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 28;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 4200;

        s.relicId           = "s10_shortblade_pillar_seal";
        s.relicName         = "Second Pillar Seal (Short Blade)";
        s.relicDesc         = "Black-lacquered wakizashi clasp stamped with the Night-Ring crescent.";
        s.paragonFlag       = "s10_c02_nyx_respected";
        s.renegadeFlag      = "s10_c02_poison_deal";
        s.delayedEventId    = "s10_ev_syndicate_ring_feud";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "When the sun drops behind the Stenn mesas, the Shek kill the braziers and hand the sand to the fast killers. "
            "Whisper-Blade Nyx holds the Second Pillar with twin short blades—ninjas and swamp-cutters swear she vanishes "
            "between heartbeats. Step into the dim ring after 20:00 and prove you can survive inside arm's length.";
        s.giverActiveReminder =
            "Nyx fights sharpest between 20:00 and 04:00. Watch your blind-side ribs—her short-blade feints punish wide swings.";
        s.otherIntro =
            "Big swords make big noise and slow corpses. Out here in the low brazier-smoke, ten inches of folded steel finds "
            "every seam in samurai plate before you finish raising your guard. Ready to dance in the dark?";
        s.skillSuccessLine =
            "Catch her off-hand wrist pivot before the low slash completes—turning her own twin-blade momentum cleanly into a disarm.";
        s.paragonPitch =
            "Put 4,200 Cats into the Syndicate sanctuary fund for runaway Shinobi orphans and teach me the true short-blade footwork.";
        s.renegadePitch =
            "We don't need fair rules—slip me the night-ring backdoor ledger and I'll let your Shark smugglers run unchecked bets.";
        s.climaxIntro =
            "Never seen anyone track Nyx's shadow-step without losing a finger! The crowd's howling for blood, and the Second "
            "Pillar mark is officially carved beside your name. Pick your reward before the dawn horn blows.";

        s.rewards = {
            MakeSkillReward("s10_c02_r1", "Short Blade Grandmastery (+12 Dexterity, +10 Katanas)",
                            "Permanent reflex & short-blade mastery unlocking blinding Lv 50 flurry specials.",
                            SKILL_DEXTERITY, 12.0f, SKILL_KATANAS, 10.0f, kFac, 18, 6, "s10_mastery_shortblade"),
            MakeForgeReward("s10_c02_r2", "Viper-Point Micro-Bevel (+0.65 Cut, +0.15 Blunt)",
                            "Lighten and needle-taper your blade's tip for ruthless close-quarters strikes.",
                            0.65f, 0.15f, 1800, kFac, 15, "s10_c02_forge"),
            MakeCatsReward("s10_c02_r3", "Night-Ring Stakes Payout (9,500 Cats)",
                           "Sweep the entire high-stakes midnight betting pool.",
                           9500, kFac, 14, 0, "s10_c02_cats"),
            MakeRelicReward("s10_c02_r4", "Nyx's Shadow-Weave Scabbard",
                            "Claim a whisper-silent nocturnal relic scabbard for your Quest Satchel.",
                            "s10_twin_fang_scabbard", "Nyx's Shadow-Weave Scabbard", kFac, 18, "s10_c02_relic")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 3: Iron Tempest of the Dunes — SABRE Grandmaster Duel
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c03";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Iron Tempest of the Dunes";
        s.summary     = "Break the legendary parry-wall of Sabre Grandmaster Desert-Blade Halim in the Third Pillar ring to unlock Sabre mastery.";
        s.faction     = kFac;
        s.level       = 34;
        s.townPos     = kPos;
        s.ringIdx     = 102;

        s.giverId     = "s10_warden_torg";
        s.giverName   = "Warden Torg";
        s.giverRole   = "Shek Honor-Judge";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_master_halim";
        s.otherName       = "Desert-Blade Halim";
        s.otherRole       = "Sabre School Grandmaster";
        s.otherFaction    = QuestFactionId::RedSandsCorsairs;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Duel Sabre Grandmaster Halim";
        s.act1Obj     = "Defeat Desert-Blade Halim in the Third Pillar duel or shatter his famed desert-sabre guard.";

        s.skillCheck    = SKILL_SABRES;
        s.skillReq      = 30;
        s.skillTag      = "SABRES";
        s.altSkillCheck = SKILL_MELEE_DEFENCE;
        s.altSkillReq   = 30;
        s.altSkillTag   = "MELEE DEFENCE";
        s.bribeCats     = 4600;

        s.relicId           = "s10_sabre_pillar_seal";
        s.relicName         = "Third Pillar Seal (Sabre)";
        s.relicDesc         = "Curved brass crossguard emblem bestowed by the Sabre School of the Crimson Arena.";
        s.reactsToFlag      = "saga10_c01_resolved";
        s.reactsToLine      = "[First Pillar Seal] Grandmaster Raiden's seal proves my steel—Halim already respects the line of my blade and opens the Sabre Scroll!";
        s.paragonFlag       = "s10_c03_halim_compact";
        s.renegadeFlag      = "s10_c03_corsair_cut";
        s.delayedEventId    = "s10_ev_corsair_caravan_challenge";
        s.delayedEventHours = 7.0f;

        s.giverPitch =
            "A flatskin who survives the First Pillar earns my glance; one who breaks Desert-Blade Halim's guard earns "
            "Shek respect. Halim defended six caravans solo across the Great Desert with nothing but a Foreign Sabre and "
            "an iron wrist. Step into the noon glare and test your balance against the Tempest of the Dunes.";
        s.giverActiveReminder =
            "Halim stands in the South Ring. Don't swing wild—his counter-riposte turns reckless power straight back into your ribs.";
        s.otherIntro =
            "The desert teaches one truth above all others: the storm kills the impatient, and patience kills the rest. "
            "Every challenger swings hard for the first ten seconds—then gasps when my sabre is still unbroken. Show me your guard!";
        s.skillSuccessLine =
            "Bind his curved spine along the forte and step inside the arc—forcing Halim's own defensive fulcrum wide open.";
        s.paragonPitch =
            "Contribute 4,600 Cats to fortify Rusthull's free caravan escorts, and let us trade blades as peers instead of enemies.";
        s.renegadePitch =
            "Drop the honor speech—sell me the Red Sands caravan schedules under the table and take your share of the salvage.";
        s.climaxIntro =
            "Sparks like desert lightning! Even the Shek veterans on the high wall hammered their gauntlets when Halim's "
            "guard finally cracked. The Third Pillar is yours—take your mastery and your spoils.";

        s.rewards = {
            MakeSkillReward("s10_c03_r1", "Sabre Grandmastery (+12 Sabres, +7 Melee Defence)",
                            "Permanent Sabre mastery & defensive riposte training toward Lv 50 specials.",
                            SKILL_SABRES, 12.0f, SKILL_MELEE_DEFENCE, 7.0f, kFac, 20, 6, "s10_mastery_sabre"),
            MakeForgeReward("s10_c03_r2", "Sand-Riposte Guard Temper (+0.65 Cut, +0.25 Blunt)",
                            "Rebalance your hilt and temper the spine for crisp defensive counters.",
                            0.65f, 0.25f, 2000, kFac, 16, "s10_c03_forge"),
            MakeCatsReward("s10_c03_r3", "Third Pillar War-Purse (10,500 Cats)",
                           "Collect the arena tribute posted by Stenn caravan lords.",
                           10500, kFac, 15, 0, "s10_c03_cats"),
            MakeRecruitReward("s10_c03_r4", "Recruit Desert-Blade Halim",
                              "Bring the Sabre School Grandmaster permanently into your squad.",
                              "s10_master_halim", kFac, 22, 10, "s10_halim_recruited")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 4: Weight of the Falling Mountain — HEAVY WEAPON Grandmaster Duel
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c04";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Weight of the Falling Mountain";
        s.summary     = "Stand toe-to-toe against Shek titan Iron-Horn Gromm in the Fourth Pillar ring to earn Heavy Weapon Grandmastery.";
        s.faction     = kFac;
        s.level       = 38;
        s.townPos     = kPos;
        s.ringIdx     = 103;

        s.giverId     = "s10_thane_brokk";
        s.giverName   = "Thane Brokk";
        s.giverRole   = "Hundred-Guardian Veteran";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_master_gromm";
        s.otherName       = "Iron-Horn Gromm";
        s.otherRole       = "Heavy Weapon Grandmaster";
        s.otherFaction    = QuestFactionId::ShekWarriors;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Best Heavy Master Gromm";
        s.act1Obj     = "Defeat Iron-Horn Gromm in a 1v1 Fourth Pillar clash or match the raw force of his Fragment Axe.";

        s.skillCheck    = SKILL_HEAVY;
        s.skillReq      = 32;
        s.skillTag      = "HEAVY WEAPONS";
        s.altSkillCheck = SKILL_STRENGTH;
        s.altSkillReq   = 35;
        s.altSkillTag   = "STRENGTH";
        s.bribeCats     = 5200;

        s.relicId           = "s10_heavy_pillar_seal";
        s.relicName         = "Fourth Pillar Seal (Heavy)";
        s.relicDesc         = "Massive iron-bound horn-ring forged for warriors who withstand the Falling Mountain cleave.";
        s.paragonFlag       = "s10_c04_gromm_bloodoath";
        s.renegadeFlag      = "s10_c04_sand_blinded";
        s.delayedEventId    = "s10_ev_shek_challenger_wave";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Enough dancing with toothpicks! The Fourth Pillar belongs to true Shek war-iron—Fragment Axes, Plank-Blades, "
            "and Falling Suns heavy enough to split a Garru in half. Iron-Horn Gromm has broken forty challengers' collarbones "
            "without taking a knee. Face him in the center stone-circle and prove your spine can bear the mountain.";
        s.giverActiveReminder =
            "Gromm waits in the Center Pit, leaning on eighty kilos of blackened steel. Do not flinch when the cleave drops.";
        s.otherIntro =
            "*Laughs like grinding boulders* Good! You did not run at the sight of real iron! Every blow I strike carries "
            "the weight of Squin's ancestors. Meet my edge square—if you survive three swings, I will name you kinsman!";
        s.skillSuccessLine =
            "Plant your lead boot into the flagstone and absorb his full overhead chop cleanly—matching eighty kilos of momentum without sliding an inch!";
        s.paragonPitch =
            "Donate 5,200 Cats in fine steel ingots to Squin's Hundred-Guardian smithies and honor our duel as brothers-in-arms.";
        s.renegadePitch =
            "Why bleed for crowd cheers when I can slip dust into the judge's ledger and split the arena tribute right now?";
        s.climaxIntro =
            "KRAL'S BONES! Did you hear the shockwave when your steel met Gromm's?! Even the old horn-lords rose to their feet "
            "roaring your name! The Fourth Pillar is conquered—claim the strength of the Heavy School!";

        s.rewards = {
            MakeSkillReward("s10_c04_r1", "Heavy Weapon Grandmastery (+12 Heavy Weapons, +8 Strength)",
                            "Unlock permanent Heavy Weapon supremacy toward devastating Lv 50 cleave specials.",
                            SKILL_HEAVY, 12.0f, SKILL_STRENGTH, 8.0f, kFac, 22, 8, "s10_mastery_heavy"),
            MakeForgeReward("s10_c04_r2", "Shatter-Cleaver Counterweight (+0.60 Cut, +0.65 Blunt)",
                            "Weight and reinforce your weapon's strike-head for bone-crushing impact.",
                            0.60f, 0.65f, 2200, kFac, 18, "s10_c04_forge"),
            MakeCatsReward("s10_c04_r3", "Fourth Pillar War-Tribute (12,000 Cats)",
                           "Accept the Shek warband's purse for toppling Iron-Horn Gromm.",
                           12000, kFac, 16, 0, "s10_c04_cats"),
            MakeRecruitReward("s10_c04_r4", "Recruit Iron-Horn Gromm",
                              "Swear the Shek Heavy Weapon titan permanently into your playable squad.",
                              "s10_master_gromm", kFac, 25, 12, "s10_gromm_recruited")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 5: Rending of the Steel Shell — HACKER Grandmaster Duel
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c05";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Rending of the Steel Shell";
        s.summary     = "Confront ex-Inquisitor Paladin-Breaker Castus in the Fifth Pillar ring to master armor-rending Hacker techniques.";
        s.faction     = kFac;
        s.level       = 40;
        s.townPos     = kPos;
        s.ringIdx     = 104;

        s.giverId     = "s10_smith_valen";
        s.giverName   = "Armourer Valen";
        s.giverRole   = "Crimson Ring Forgemaster";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_master_castus";
        s.otherName       = "Paladin-Breaker Castus";
        s.otherRole       = "Hacker School Grandmaster";
        s.otherFaction    = QuestFactionId::IronVanguard;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Best Hacker Master Castus";
        s.act1Obj     = "Defeat Paladin-Breaker Castus in the Fifth Pillar arena or prove superior armor-splitting technique.";

        s.skillCheck    = SKILL_HACKERS;
        s.skillReq      = 34;
        s.skillTag      = "HACKERS";
        s.altSkillCheck = SKILL_TOUGHNESS;
        s.altSkillReq   = 34;
        s.altSkillTag   = "TOUGHNESS";
        s.bribeCats     = 5800;

        s.relicId           = "s10_hacker_pillar_seal";
        s.relicName         = "Fifth Pillar Seal (Hacker)";
        s.relicDesc         = "Split breastplate fragment bearing the Iron Vanguard's twin-hook cipher.";
        s.reactsToFlag      = "saga10_c04_resolved";
        s.reactsToLine      = "[Fourth Pillar Seal] Iron-Horn Gromm's horn-ring already proved I can shatter heavy steel—Castus salutes and yields the Hacker codex!";
        s.paragonFlag       = "s10_c05_castus_redeemed";
        s.renegadeFlag      = "s10_c05_vanguard_bribe";
        s.delayedEventId    = "s10_ev_paladin_remnant_skirmish";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Every time Paladin-Breaker Castus enters the Fifth Pillar, I spend three days hammering dented Samurai breastplates "
            "back into shape. He walked away from Blister Hill ten years ago, kept his Paladin's Cross, and perfected a hooked "
            "cleave that opens plate armor and Skeleton chassis like tin cans. Break his rhythm and claim the Hacker School's secret.";
        s.giverActiveReminder =
            "Castus holds the Iron-Grate Ring. Protect your torso—one clean hooked chop peels Masterwork plate straight off the bone.";
        s.otherIntro =
            "Steel lies to cowards, promising safety behind riveted plates. A true Hacker speaks the truth: every shell cracks "
            "if you find the weld-line. Step onto the iron grate and let us see whether your armor—or your will—breaks first.";
        s.skillSuccessLine =
            "Hook the inner bevel of his Cross on the back-swing and wrench the leverage pin—exposing the exact seam Castus spent decades hiding.";
        s.paragonPitch =
            "Commit 5,800 Cats to Ironwatch Bastion's veteran hospital so ex-Paladins and Skeletons alike can heal, and pass on your Hacker art peacefully.";
        s.renegadePitch =
            "Spare the sermon, Castus—sell me your Blister Hill patrol blind-spots and we'll raid a Holy Nation supply train together.";
        s.climaxIntro =
            "By the anvil, you actually turned Castus's own armor-breaker hook against him! My repair rack finally gets a night "
            "off, and the Fifth Pillar crest is yours. Claim your Hacker Grandmastery or forge-work.";

        s.rewards = {
            MakeSkillReward("s10_c05_r1", "Hacker Grandmastery (+12 Hackers, +7 Toughness)",
                            "Permanent armor-rending mastery unlocking Lv 50 Hacker cleave specials.",
                            SKILL_HACKERS, 12.0f, SKILL_TOUGHNESS, 7.0f, kFac, 20, 6, "s10_mastery_hacker"),
            MakeForgeReward("s10_c05_r2", "Armour-Biter Serration (+0.75 Cut, +0.40 Blunt)",
                            "Reforge your edge bevel to tear effortlessly through heavy plate and robotics.",
                            0.75f, 0.40f, 2500, kFac, 18, "s10_c05_forge"),
            MakeCatsReward("s10_c05_r3", "Fifth Pillar Bounty (13,000 Cats)",
                           "Claim the Iron Vanguard's standing prize for defeating Castus.",
                           13000, kFac, 16, 0, "s10_c05_cats"),
            MakeRelicReward("s10_c05_r4", "Castus's Cracked Plate Insignia",
                            "Keep the legendary Hacker master's cloven medallion in your Quest Satchel.",
                            "s10_breaker_insignia", "Castus's Cracked Plate Insignia", kFac, 20, "s10_c05_relic")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 6: Reach of the Endless Horizon — POLEARM Grandmaster Duel
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c06";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Reach of the Endless Horizon";
        s.summary     = "Close the impossible distance against Leviathan-slayer Naginata-Saint Kaida in the Sixth Pillar ring to unlock Polearm mastery.";
        s.faction     = kFac;
        s.level       = 42;
        s.townPos     = kPos;
        s.ringIdx     = 105;

        s.giverId     = "s10_scout_rhea";
        s.giverName   = "Outrider Rhea";
        s.giverRole   = "Stenn Border Spearman";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_master_kaida";
        s.otherName       = "Naginata-Saint Kaida";
        s.otherRole       = "Polearm School Grandmaster";
        s.otherFaction    = QuestFactionId::VerdantCovenant;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Best Polearm Master Kaida";
        s.act1Obj     = "Defeat Naginata-Saint Kaida in the Sixth Pillar arena or break through her flawless two-meter polearm perimeter.";

        s.skillCheck    = SKILL_POLEARMS;
        s.skillReq      = 35;
        s.skillTag      = "POLEARMS";
        s.altSkillCheck = SKILL_ATHLETICS;
        s.altSkillReq   = 35;
        s.altSkillTag   = "ATHLETICS";
        s.bribeCats     = 6200;

        s.relicId           = "s10_polearm_pillar_seal";
        s.relicName         = "Sixth Pillar Seal (Polearm)";
        s.relicDesc         = "Emerald-tasseled spear-ring carved from Leviathan ivory by the Verdant Covenant.";
        s.paragonFlag       = "s10_c06_kaida_sworn";
        s.renegadeFlag      = "s10_c06_ivory_poached";
        s.delayedEventId    = "s10_ev_leviathan_hunters_rally";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Seven adult Leviathans have fallen to one woman's naginata in the Southern Wetlands—and now she holds the "
            "Sixth Pillar of the Crimson Citadel. Naginata-Saint Kaida never lets an opponent step closer than two meters; "
            "her sweeping arcs control the entire sand-ring like a whirlpool. Break inside her reach and earn the Polearm crown.";
        s.giverActiveReminder =
            "Kaida patrols the Wind-Terrace Ring. Respect her sweep radius—footwork and shaft-control decide this clash.";
        s.otherIntro =
            "Distance is life, challenger. Beasts ten stories tall learn too late that weight means nothing if you cannot "
            "touch your killer. Step across the chalk line—show me how you cross two meters of whistling steel.";
        s.skillSuccessLine =
            "Slide along the ashwood shaft off-angle during her high sweep, nullifying the lever-arc and locking the blade's collar dead still.";
        s.paragonPitch =
            "Pledge 6,200 Cats to supply the Emerald Oasis wildlife wardens, and let us exchange our polearm forms under Covenant peace.";
        s.renegadePitch =
            "Forget the ring rules—cut me in on the Verdant Covenant's Leviathan-pearl trade and we'll both walk away loaded.";
        s.climaxIntro =
            "Incredible! You actually stepped straight through the Horizon Sweep without catching a single scar! Kaida's "
            "spearmen are saluting with raised shafts—the Sixth Pillar belongs to you. Choose your prize.";

        s.rewards = {
            MakeSkillReward("s10_c06_r1", "Polearm Grandmastery (+12 Polearms, +7 Athletics)",
                            "Permanent reach & footwork mastery unlocking sweeping Lv 50 Polearm specials.",
                            SKILL_POLEARMS, 12.0f, SKILL_ATHLETICS, 7.0f, kFac, 22, 8, "s10_mastery_polearm"),
            MakeForgeReward("s10_c06_r2", "Leviathan-Piercer Balance (+0.72 Cut, +0.35 Blunt)",
                            "Re-taper your weapon's center of balance for blistering reach and impact.",
                            0.72f, 0.35f, 2600, kFac, 18, "s10_c06_forge"),
            MakeCatsReward("s10_c06_r3", "Sixth Pillar Hunter's Purse (14,000 Cats)",
                           "Accept the Leviathan-ivory auction proceeds reserved for the Pillar victor.",
                           14000, kFac, 16, 0, "s10_c06_cats"),
            MakeRecruitReward("s10_c06_r4", "Recruit Naginata-Saint Kaida",
                              "Invite the legendary Leviathan-slayer Polearm Grandmaster into your squad.",
                              "s10_master_kaida", kFac, 24, 12, "s10_kaida_recruited")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 7: Thunder of the Unbroken Bone — BLUNT Grandmaster Duel
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c07";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Thunder of the Unbroken Bone";
        s.summary     = "Endure the bone-rattling iron jitte of Blunt Grandmaster Bulwark-Crusher Ornn in the Seventh Pillar circle to earn Blunt mastery.";
        s.faction     = kFac;
        s.level       = 44;
        s.townPos     = kPos;
        s.ringIdx     = 106;

        s.giverId     = "s10_warden_morr";
        s.giverName   = "Judge Morr";
        s.giverRole   = "Iron-Club Keeper";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_master_bulwark";
        s.otherName       = "Bulwark-Crusher Ornn";
        s.otherRole       = "Blunt School Grandmaster";
        s.otherFaction    = QuestFactionId::ShekWarriors;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Best Blunt Master Ornn";
        s.act1Obj     = "Defeat Bulwark-Crusher Ornn in the Seventh Pillar stone-circle or withstand his bone-shaking iron maul.";

        s.skillCheck    = SKILL_BLUNT;
        s.skillReq      = 36;
        s.skillTag      = "BLUNT";
        s.altSkillCheck = SKILL_TOUGHNESS;
        s.altSkillReq   = 38;
        s.altSkillTag   = "TOUGHNESS";
        s.bribeCats     = 6800;

        s.relicId           = "s10_blunt_pillar_seal";
        s.relicName         = "Seventh Pillar Seal (Blunt)";
        s.relicDesc         = "Solid cast-iron wrist-ring worn by champions who survive Ornn's shockwave strikes.";
        s.paragonFlag       = "s10_c07_ornn_mercy_oath";
        s.renegadeFlag      = "s10_c07_knuckle_racket";
        s.delayedEventId    = "s10_ev_brawler_pit_uprising";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Blades spill messy blood, but Blunt iron tests what a warrior's bones are truly made of! Bulwark-Crusher Ornn "
            "holds the Seventh Pillar with a weighted heavy jitte and a spiked war-club—he's put sixty champions to sleep "
            "without opening a single vein. Step into the Flagstone Circle and see if your skull rings louder than his iron.";
        s.giverActiveReminder =
            "Ornn waits in the Flagstone Circle. Brace your stance—even blocked blows from his maul send shockwaves straight to your heels.";
        s.otherIntro =
            "A sharp edge is a shortcut for folk afraid of taking a hit! Here in the Seventh Circle, we test marrow, nerve, "
            "and unbroken bone. Raise your iron—knock me senseless or wake up staring at the Stenn stars!";
        s.skillSuccessLine =
            "Roll your shoulder through the shock-arc and counter with a dead-center iron-bar trap—ringing Ornn's own jitte straight out of his grip!";
        s.paragonPitch =
            "Put 6,800 Cats toward Border Freeholder town-guard batons so sheriffs can arrest outlaws alive—honor the code of unbroken bone.";
        s.renegadePitch =
            "Cut the bloodless lectures—let's run an underground no-holds-barred bone-breaker pit behind the Citadel and split the gate.";
        s.climaxIntro =
            "THUNDEROUS! When Ornn's knees finally hit the flagstones, the whole amphitheater shook like an avalanche! "
            "Seven Pillars down—only one school stands between you and the Grand Conclave. Claim your Blunt Grandmastery!";

        s.rewards = {
            MakeSkillReward("s10_c07_r1", "Blunt Grandmastery (+12 Blunt, +8 Toughness)",
                            "Permanent concussion & resilience mastery unlocking Lv 50 Blunt shockwave specials.",
                            SKILL_BLUNT, 12.0f, SKILL_TOUGHNESS, 8.0f, kFac, 22, 8, "s10_mastery_blunt"),
            MakeForgeReward("s10_c07_r2", "Seismic-Impact Iron Core (+0.15 Cut, +0.90 Blunt)",
                            "Dense-forged weighted strike-core that turns every blow into a guard-shattering quake.",
                            0.15f, 0.90f, 2800, kFac, 18, "s10_c07_forge"),
            MakeCatsReward("s10_c07_r3", "Seventh Pillar Iron Purse (15,000 Cats)",
                           "Collect the undefeated purse stacked atop Ornn's anvil.",
                           15000, kFac, 16, 0, "s10_c07_cats"),
            MakeRelicReward("s10_c07_r4", "Ornn's Master-Weighted Jitte",
                            "Carry the Blunt Grandmaster's heirloom iron trophy in your Quest Satchel.",
                            "s10_unbroken_jitte", "Ornn's Master-Weighted Jitte", kFac, 20, "s10_c07_relic")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 8: Bolt and Palm in Perfect Unity — CROSSBOW & MARTIAL ARTS Grandmaster Duel
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c08";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Bolt and Palm in Perfect Unity";
        s.summary     = "Face Ashborn sovereign Grandmaster Kestrel in the Eighth Pillar sky-terrace to master both Crossbows and Martial Arts.";
        s.faction     = kFac;
        s.level       = 46;
        s.townPos     = kPos;
        s.ringIdx     = 107;

        s.giverId     = "s10_monk_zeno";
        s.giverName   = "Adept Zeno";
        s.giverRole   = "Ashborn Envoy to the Citadel";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_master_kestrel";
        s.otherName       = "Grandmaster Kestrel";
        s.otherRole       = "Crossbow & Martial Arts Sovereign";
        s.otherFaction    = QuestFactionId::AshbornOrder;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Best Crossbow & Martial Arts Master Kestrel";
        s.act1Obj     = "Defeat Grandmaster Kestrel atop the Eighth Pillar sky-terrace or match her Eagle's Cross and Empty-Hand perfection.";

        s.skillCheck    = SKILL_CROSSBOWS;
        s.skillReq      = 36;
        s.skillTag      = "CROSSBOWS";
        s.altSkillCheck = SKILL_MARTIAL_ARTS;
        s.altSkillReq   = 36;
        s.altSkillTag   = "MARTIAL ARTS";
        s.bribeCats     = 7500;

        s.relicId           = "s10_unity_pillar_seal";
        s.relicName         = "Eighth Pillar Seal (Bolt & Palm)";
        s.relicDesc         = "Obsidian archer's thumb-ring fused with Ashborn iron-knuckle wrap.";
        s.reactsToFlag      = "saga10_c06_resolved";
        s.reactsToLine      = "[Sixth Pillar Seal] Kaida testified that I command both long reach and close steel—Kestrel bows and opens the Bolt-and-Palm sanctuary!";
        s.paragonFlag       = "s10_c08_ashborn_alliance";
        s.renegadeFlag      = "s10_c08_sniper_contract";
        s.delayedEventId    = "s10_ev_ashborn_pilgrimage";
        s.delayedEventHours = 9.0f;

        s.giverPitch =
            "You have climbed to the Eighth and highest Pillar of the Crimson Citadel—the Wind-Spire Terrace. Grandmaster "
            "Kestrel of the Ashborn Order commands the farthest kill and the nearest: an Eagle's Cross bolt across the canyon, "
            "and bare-fisted palm strikes that shatter steel ribs up close. Conquer both ranges to complete the Eight Schools.";
        s.giverActiveReminder =
            "Grandmaster Kestrel meditates at the cliff-edge terrace. Stay sharp at range and never underestimate empty hands.";
        s.otherIntro =
            "Eight roads lead up the mountain, yet only stillness waits at the summit. At two hundred paces my bolt finds your "
            "heart; at two paces my palm stops your lungs. Show me that your eye and your fist speak the same language.";
        s.skillSuccessLine =
            "Read the canyon crosswind and release half a breath ahead of her trigger-pull—splitting her own target-flag clean in two before dropping into Iron-Palm stance.";
        s.paragonPitch =
            "Offer 7,500 Cats to rebuild Cinder Spire's mountain clinics and unite the Ashborn Order with the Crimson Citadel in peace.";
        s.renegadePitch =
            "Forget monastery vows—name your price and let's turn your Eagle's Cross marksmen into the continent's deadliest private hit-squad.";
        s.climaxIntro =
            "All Eight Weapon Pillars have bowed before one champion! Grandmaster Kestrel herself inked your name onto the "
            "Crimson Obelisk. Claim the twin mastery of Crossbow and Martial Arts—the continent's highest legends await you now.";

        s.rewards = {
            MakeSkillReward("s10_c08_r1", "Bolt & Palm Grandmastery (+12 Crossbows, +12 Martial Arts)",
                            "Unlock permanent dual mastery toward Lv 50 Eagle-Eye shots and Ashborn Martial Arts specials!",
                            SKILL_CROSSBOWS, 12.0f, SKILL_MARTIAL_ARTS, 12.0f, kFac, 24, 10, "s10_mastery_bolt_palm"),
            MakeForgeReward("s10_c08_r2", "Sight-Line & Knuckle Calibration (+0.80 Cut, +0.50 Blunt)",
                            "Harmonic Ashborn balance tuning for supreme precision and kinetic transfer.",
                            0.80f, 0.50f, 3200, kFac, 20, "s10_c08_forge"),
            MakeCatsReward("s10_c08_r3", "Eighth Pillar Summit Purse (16,500 Cats)",
                           "Claim the accumulated tribute of all Eight Weapon Schools.",
                           16500, kFac, 18, 0, "s10_c08_cats"),
            MakeRecruitReward("s10_c08_r4", "Recruit Grandmaster Kestrel",
                              "Bring the Ashborn Crossbow & Martial Arts Sovereign into your playable squad.",
                              "s10_master_kestrel", kFac, 26, 12, "s10_kestrel_recruited")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 9: The Continent Bounty Grand Tour (Notorious Warlord + 24h Deadline!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c09";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "The Continent Bounty Grand Tour";
        s.summary     = "Hunt down continent-wide scourge Warlord Malrik the Ash-Reaver within 24 hours before his combined war-column escapes into the deep wastes.";
        s.faction     = kFac;
        s.level       = 48;
        s.townPos     = kPos;
        s.ringIdx     = 108;

        s.giverId     = "s10_marshal_drake";
        s.giverName   = "Grand Marshal Drake";
        s.giverRole   = "Continent Bounty Boardmaster";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_warlord_malrik";
        s.otherName       = "Warlord Malrik the Ash-Reaver";
        s.otherRole       = "Continent's Most-Wanted Warlord";
        s.otherFaction    = QuestFactionId::RedSandsCorsairs;
        s.otherMarker     = NpcMarkerKind::AssassinationTarget;
        s.otherIsDuelist  = false;
        s.otherIsTarget   = true;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type      = ObjectiveType::AssassinateTarget;
        s.act1Title     = "Eliminate or Capture Warlord Malrik (24h)";
        s.act1Obj       = "Intercept Warlord Malrik the Ash-Reaver within 24 in-game hours and bring down his cross-zone raiding empire.";
        s.deadlineHours = 24.0f;
        s.timeoutText   = "The 24-hour bounty window closed! Warlord Malrik torched the Stenn road-posts and marched straight to the Crimson Citadel gates to mock your claim — end him in the dust!";

        s.skillCheck    = SKILL_PERCEPTION;
        s.skillReq      = 38;
        s.skillTag      = "PERCEPTION";
        s.altSkillCheck = SKILL_ASSASSINATION;
        s.altSkillReq   = 38;
        s.altSkillTag   = "ASSASSINATION";
        s.bribeCats     = 9000;

        s.relicId           = "s10_reaver_bounty_writ";
        s.relicName         = "Blood-Sealed Continent Bounty Writ";
        s.relicDesc         = "Joint warrant bearing the wax seals of Squin, Heng, Shark, and World's End.";
        s.reactsToFlag      = "saga10_c08_resolved";
        s.reactsToLine      = "[Ashborn Recon Network] Grandmaster Kestrel's canyon scouts pinned Malrik's war-camp across three zones—we struck at dawn and broke his column!";
        s.paragonFlag       = "s10_c09_malrik_captured_alive";
        s.renegadeFlag      = "s10_c09_reaver_loot_split";
        s.delayedEventId    = "s10_ev_reaver_remnants_scatter";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "Look at this warrant—four wax seals on one parchment: Shek Kingdom, Traders Guild, Swamp Syndicate, and Tech Hunters. "
            "Only one monster unites every rival capital in hatred: Warlord Malrik the Ash-Reaver. His deserter war-column "
            "has burned caravans from the Great Desert to Stenn, and our scouts say he breaks camp for the Ashlands in 24 hours. "
            "Catch him, end him, or haul him back in chains—and the combined Continent Bounty is yours!";
        s.giverActiveReminder =
            "Twenty-four hours before Malrik vanishes into the ash-storms! Track his signal fires across the Stenn ridge and cut the serpent's head off.";
        s.otherIntro =
            "Ha! The Crimson Citadel's shiny champion rides out to collect the lords' blood-money! Every noble from Heng to "
            "Admag bleeds drifters dry—I just stopped pretending it's called taxes. Draw your steel, hunter, or ride beside "
            "the only free warlord left on this broken rock!";
        s.skillSuccessLine =
            "I read your trail-blinds three valleys back, Malrik—your flank archers are already neutralized and your escape canyon is blocked. Drop the blade.";
        s.paragonPitch =
            "Post 9,000 Cats in amnesty bonds for your starving deserters so they lay down arms without slaughter, and face lawful trial alive.";
        s.renegadePitch =
            "Burn the warrant—hand over your plundered caravan chest right here and I'll report you dead in a canyon rockslide.";
        s.climaxIntro =
            "Malrik's iron banner is broken and every trade road from Sho-Battai to Squin just exhaled! Word of your 24-hour "
            "hunt already reached the High Arbiter—the Grand Conclave is summoning you to the Citadel's throne-ring. Claim your bounty!";

        s.rewards = {
            MakeCatsReward("s10_c09_r1", "Combined Continent Bounty Treasury (28,000 Cats)",
                           "Cash in all four regional warrants at once for a staggering war-chest.",
                           28000, kFac, 24, 6, "s10_c09_bounty_cats"),
            MakeSkillReward("s10_c09_r2", "Manhunter's Reflex Synthesis (+10 Melee Attack, +10 Dodge)",
                            "Sharpen killer instincts forged across a continent-wide pursuit.",
                            SKILL_MELEE_ATTACK, 10.0f, SKILL_DODGE, 10.0f, kFac, 22, 6, "s10_c09_skill"),
            MakeForgeReward("s10_c09_r3", "Reaver-Bane Mastercraft (+0.95 Cut, +0.50 Blunt)",
                            "Reforge your equipped weapon with steel stripped from Malrik's war-standard.",
                            0.95f, 0.50f, 4000, kFac, 20, "s10_c09_forge"),
            MakeRelicReward("s10_c09_r4", "Continent Marshal's Obsidian Star",
                            "Accept the highest bounty-hunter crest ever struck across the Shattered Continent.",
                            "s10_sovereign_bounty_badge", "Continent Marshal's Obsidian Star", kFac, 25, "s10_c09_star")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 10 GRAND CONTINENT FINALE: Sovereign of the Shattered Continent!
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga10_c10";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Sovereign of the Shattered Continent";
        s.summary     = "The Mass Effect-scale endgame reckoning! Stand before the assembled factions of the Shattered Continent, face Grand Champion Veyron the Unbroken, and claim your ultimate legacy.";
        s.faction     = kFac;
        s.level       = 55;
        s.townPos     = kPos;
        s.ringIdx     = 109;

        s.giverId     = "s10_high_arbiter_voss";
        s.giverName   = "High Arbiter Voss-Raan";
        s.giverRole   = "Voice of the Crimson Conclave";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s10_grand_champion_kratos";
        s.otherName       = "Grand Champion Veyron the Unbroken";
        s.otherRole       = "Undefeated Sovereign of the Shattered Continent";
        s.otherFaction    = QuestFactionId::ShekWarriors;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "The Final Reckoning of the Continent";
        s.act1Obj     = "Confront Grand Champion Veyron the Unbroken before the assembled Crimson Conclave to decide the future of the Shattered Continent.";

        s.skillCheck    = SKILL_MELEE_ATTACK;
        s.skillReq      = 45;
        s.skillTag      = "MELEE ATTACK";
        s.altSkillCheck = SKILL_MELEE_DEFENCE;
        s.altSkillReq   = 45;
        s.altSkillTag   = "MELEE DEFENCE";
        s.bribeCats     = 15000;

        s.relicId           = "s10_continent_crown_seal";
        s.relicName         = "Seal of the Shattered Continent";
        s.relicDesc         = "Reforged crown-medallion uniting the Eight Weapon Pillars, the Frontier Strongholds, and the Crimson Conclave.";
        s.reactsToFlag      = "saga9_c10_resolved";
        s.reactsToLine      = "[Rekindled Kiln of the Ancients] The white-gold flame of the Second Empire already answers my call across the Ashlands—Grand Champion Veyron lowers his blade and summons the Conclave!";
        s.paragonFlag       = "s10_ending_united_accord";
        s.renegadeFlag      = "s10_ending_iron_hegemony";
        s.delayedEventId    = "s10_ev_dawn_of_new_age";
        s.delayedEventHours = 24.0f;

        s.giverPitch =
            "Hear the horns from every rampart, legend. Envoys from The Hub, Squin, Heng, World's End, Spring, Ironwatch, "
            "New Hivehaven, and the Kiln of the Ancients pack the Crimson Colosseum tiers tonight. Every war you ended, every "
            "slave you freed, every pillar you conquered has converged on this single sand-circle. Step forward to meet Grand "
            "Champion Veyron the Unbroken—and decide who shapes the next century of the Shattered Continent!";
        s.giverActiveReminder =
            "Grand Champion Veyron stands alone beneath the crimson sun-banner. Win by steel, supreme mastery, or grand compact—history is watching.";
        s.otherIntro =
            "Ten thousand blades have tasted this sand, yet none carried the weight of a whole continent's hopes and grudges "
            "like you do tonight. I have held the Sovereign's banner for thirty bloody years waiting for one worthy successor. "
            "Show the Twelve Factions who you truly are—draw, speak, or command the dawn!";
        s.skillSuccessLine =
            "Step into perfect center-line equilibrium—matching Veyron's legend-tier feint, riposte, and killer intent in one breathless clash that brings the entire Colosseum to its feet!";
        s.paragonPitch =
            "Endow the Twelve-Faction Peace Accord with 15,000 Cats and forge a free continent where slavers, tyrants, and warlords answer to united steel.";
        s.renegadePitch =
            "Peace is a lullaby for weak kings—kneel before strength, Veyron, and let every citadel from Mongrel to Heng pay tribute to our iron hegemony!";
        s.climaxIntro =
            "SILENCE FALLS ACROSS TEN THOUSAND WARRIORS—THEN THE SKY SPLITS WITH YOUR NAME! Grand Champion Veyron has passed "
            "the crimson standard into your hands, and envoys from every corner of the world bow to the Sovereign of the "
            "Shattered Continent! Step to the Conclave Ledger and claim your eternal endgame legacy!";

        s.rewards = {
            MakeDeedReward("s10_c10_r1", "Claim Crimson Arena Citadel Sovereignty Deed",
                           "Assume permanent ownership and command of the grand Crimson Arena Citadel itself!",
                           kTown, 45000, kFac, 35, 15, "crimson_citadel_claimed"),
            MakeCatsReward("s10_c10_r2", "Claim the Continent's Tribute Vault (50,000 Cats)",
                           "Empty the combined imperial treasury pledged by the Twelve Factions.",
                           50000, kFac, 25, 0, "continent_tribute_claimed"),
            MakeSkillReward("s10_c10_r3", "Supreme Combat Mastery (+15 Melee Attack & +15 Melee Defence)",
                            "Ascend to transcendent continent-legend combat prowess across every weapon style.",
                            SKILL_MELEE_ATTACK, 15.0f, SKILL_MELEE_DEFENCE, 15.0f, kFac, 30, 10, "supreme_combat_mastery"),
            MakeForgeReward("s10_c10_r4", "Ultimate Relic Forge: Continent-Breaker (+1.35 Cut / +0.75 Blunt)",
                            "Bless your equipped weapon with the pinnacle relic-forging of the Shattered Continent!",
                            1.35f, 0.75f, 10000, kFac, 30, "sovereign_relic_forged"),
            MakeRecruitReward("s10_c10_r5", "Recruit Grand Champion Veyron the Unbroken",
                              "Swear the undefeated Sovereign of the Crimson Arena permanently into your playable squad!",
                              "s10_grand_champion_kratos", kFac, 35, 20, "veyron_recruited")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
