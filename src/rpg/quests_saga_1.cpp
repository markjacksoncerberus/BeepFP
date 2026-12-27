#include "rpg/quest_builder_helpers.h"

namespace bfp {

void PopulateSaga1_IronVanguard(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;
    constexpr auto kFac = QuestFactionId::IronVanguard;
    const std::string kSaga = "Iron Vanguard Saga";
    const std::string kRegion = "Ironwatch Bastion";

    // =========================================================================
    // CHAIN 1 (saga1_c01): Ex-Paladin Desertion Trial
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c01";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "The Broken Oath Tribunal";
        s.summary = "Investigate an ex-Paladin scout accused of abandoning a Vanguard watch-post in Border Canyon and decide whether he faces the firing line or returns to the ranks.";
        s.faction = kFac;
        s.level = 14;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 10;

        s.giverId = "s1_justicar_marek";
        s.giverName = "Justicar Marek";
        s.giverRole = "Tribunal Marshal, Iron Vanguard";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_deserter_torin";
        s.otherName = "Brother Torin";
        s.otherRole = "Accused Ex-Paladin Scout";
        s.otherFaction = QuestFactionId::BorderFreeholders;
        s.otherMarker = NpcMarkerKind::CompanionCandidate;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::TalkToNpc;
        s.act1Title = "Interrogate Brother Torin";
        s.act1Obj = "Find Brother Torin near the Ironwatch cisterns and uncover why he abandoned Eastern Watchpost Four.";

        s.skillCheck = SKILL_PERCEPTION;
        s.skillReq = 22;
        s.skillTag = "PERCEPTION";
        s.altSkillCheck = SKILL_MEDIC;
        s.altSkillReq = 18;
        s.altSkillTag = "MEDIC";
        s.bribeCats = 2200;

        s.relicId = "relic_s1_oath_seal";
        s.relicName = "Cracked Paladin Oath-Seal";
        s.relicDesc = "A scorched bronze seal pried off an inquisitor courier. Its cipher stamp proves Torin's patrol orders were forged from inside Ironwatch.";

        s.paragonFlag = "s1_c01_paragon";
        s.renegadeFlag = "s1_c01_renegade";
        s.delayedEventId = "ev_s1_tribunal_verdict";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Every man who trades Okran's tabard for Vanguard iron swears one law: you do not leave a Skeleton or a human brother to bleed on the canyon floor. "
            "Three nights ago, Brother Torin vanished from Watchpost Four before an inquisitor skirmish. The Skeletons want him court-martialed; the ex-Paladins whisper he was set up. "
            "You're an outsider with no old loyalties. Find Torin at the cisterns and bring me the truth before the tribunal convenes.";
        s.giverActiveReminder =
            "Torin is hiding in the lower cistern shadows east of the ramparts. Listen to his defense, inspect his wounds, and decide whether he's a coward or a scapegoat.";
        s.otherIntro =
            "Keep your hand off your hilt, drifter. I didn't run from the inquisitors — I broke formation to pull three starving Escaped Servants out of a kill-box! "
            "When I doubled back to Watchpost Four, our own beacon had been extinguished from the inside and a Blister Hill hit-team was waiting with my exact patrol ledger. "
            "Marek won't believe a word without proof — or coin enough to buy me passage out of the canyon.";
        s.skillSuccessLine =
            "Wait — that wax stamp on your patrol parchment isn't Marek's seal. The serif is chipped on the left ridge. Someone inside Ironwatch forged your dispatch to lure your squad into an ambush.";
        s.paragonPitch =
            "Take these Cats to relocate the refugees safely and hand me that forged dispatch seal. I'll testify before Marek and clear your name properly.";
        s.renegadePitch =
            "Your life is worth more to Blister Hill's bounty brokers than to Marek. Pay me off for my silence — or I drag you back in irons and collect double.";
        s.climaxIntro =
            "So the tribunal rests on your testimony. A forged order from inside my own bastion... That chills my blood worse than any inquisitor blade. "
            "Ironwatch owes you for keeping our first trial from turning into a witch-hunt. Name your price from the quartermaster's ledger.";

        s.rewards = {
            MakeCatsReward("s1_c01_r1", "Tribunal Stipend (4,500 Cats)",
                           "Draw hard silver from the Iron Vanguard garrison chest for completing the investigation.",
                           4500, kFac, 12, 4, "s1_c01_cats"),
            MakeSkillReward("s1_c01_r2", "Bastion Shield-Wall Drill (+4 Melee Defence, +3 Hackers)",
                            "Train with Justicar Marek's ex-Paladin guard in heavy defensive stances and hacker counter-cuts.",
                            SKILL_MELEE_DEFENCE, 4.0f, SKILL_HACKERS, 3.0f, kFac, 14, 6, "s1_c01_drill"),
            MakeRecruitReward("s1_c01_r3", "Recruit Brother Torin",
                              "Offer the cleared ex-Paladin scout a permanent place in your squad as a loyal vanguard skirmisher.",
                              "s1_deserter_torin", kFac, 16, 10, "s1_c01_torin_recruited"),
            MakeRelicReward("s1_c01_r4", "Keep the Cracked Paladin Oath-Seal",
                            "Retain the authentic forged seal as intelligence leverage across the Border Canyon.",
                            "relic_s1_oath_seal", "Cracked Paladin Oath-Seal", kFac, 15, "s1_c01_seal_kept")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 2 (saga1_c02): Skeleton Siege-Breaker Artillery Turn-In (3x Iron Plates)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c02";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Iron for the Siege-Breakers";
        s.summary = "Supply Artificer Unit K-9 with 3x Iron Plates to rebuild Ironwatch's Second-Empire rail-harpoons, or break the foundry broker hoarding canyon steel.";
        s.faction = kFac;
        s.level = 16;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 11;

        s.giverId = "s1_artificer_k9";
        s.giverName = "Artificer Unit K-9";
        s.giverRole = "Skeleton Siege Quartermaster";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_scrap_baron_dax";
        s.otherName = "Baron Dax";
        s.otherRole = "Foundry Cartel Steel-Broker";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker = NpcMarkerKind::RelicBroker;

        s.act1Type = ObjectiveType::TurnInItems;
        s.act1Title = "Deliver 3x Iron Plates or Confront Baron Dax";
        s.act1Obj = "Bring 3x Iron Plates to Artificer Unit K-9 at Ironwatch Bastion, or break Baron Dax's steel monopoly outside the gates.";
        s.turnInItem = "Iron Plates";
        s.turnInCount = 3;

        s.skillCheck = SKILL_WEAPON_SMITH;
        s.skillReq = 24;
        s.skillTag = "WEAPON SMITH";
        s.altSkillCheck = SKILL_ROBOTICS;
        s.altSkillReq = 20;
        s.altSkillTag = "ROBOTICS";
        s.bribeCats = 2600;

        s.relicId = "relic_s1_ballistics_core";
        s.relicName = "Siege-Breaker Ballistics Core";
        s.relicDesc = "A calibrated Second-Empire rangefinder lens used to zero heavy harpoon batteries against armored paladin columns.";

        s.paragonFlag = "s1_c02_paragon";
        s.renegadeFlag = "s1_c02_renegade";
        s.delayedEventId = "ev_s1_battery_online";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Query: do you know what stops a Holy Nation battering ram before it splinters a cliffside gate? High-tensile iron rails and two centuries of Skeleton math. "
            "My eastern harpoon battery has cracked trunnions, and Baron Dax's Traders Guild caravan just bought out every smelter from Squin to the Hub. "
            "Bring me three fresh Iron Plates — or persuade Dax to unlock his wagons before the dust-storms blind our sightlines.";
        s.giverActiveReminder =
            "Three Iron Plates will restore the siege-breakers to ninety-four percent torque. If you lack the steel, Baron Dax is parked along the outer switchback counting his profits.";
        s.otherIntro =
            "Ah, another mercenary running errands for rust-buckets! Iron Plates are wartime commodities, friend — and my Guild charter lets me charge triple while Blister Hill sharpens its crosses. "
            "Unless you've got deep pockets or know enough metallurgy to tell me why my shipment is actually slag, step away from my pack-bulls.";
        s.skillSuccessLine =
            "Your crates are high-sulfur cold-rolled scrap — one volley on a harpoon rail and they'll shatter into shrapnel. Give K-9 the three good billets at base rate before I tell the Traders Guild you're peddling counterfeit ore.";
        s.paragonPitch =
            "Here's fair market compensation in Cats for the three prime plates. Let the garrison fortify its walls — a standing Bastion keeps your trade roads clear of bandits too.";
        s.renegadePitch =
            "Sell K-9 the brittle slag plates and pocket the difference. Split the Guild kickback with me and we'll both walk away heavier.";
        s.climaxIntro =
            "Structural weld complete. Recoil dampers singing within zero-point-three millimeters of Second-Empire tolerance. "
            "Human gratitude is noisy, so I will offer something more durable: select your compensation from the foundry bay.";

        s.rewards = {
            MakeCatsReward("s1_c02_r1", "Foundry Requisition Payout (5,200 Cats)",
                           "Claim a full munitions bounty from Unit K-9's reserve vault.",
                           5200, kFac, 12, 4, "s1_c02_cats"),
            MakeForgeReward("s1_c02_r2", "Skeleton Rail-Tempering (+0.18 Cut, +0.24 Blunt, +1,200 Cats)",
                            "Let Artificer Unit K-9 fold canyon iron into your active weapon for superior armor-cracking force.",
                            0.18f, 0.24f, 1200, kFac, 14, "s1_c02_forged"),
            MakeSkillReward("s1_c02_r3", "Ordnance Calibration Seminar (+5 Weapon Smith, +4 Crossbows)",
                            "Study Second-Empire metallurgy and ballistic drop charts alongside K-9.",
                            SKILL_WEAPON_SMITH, 5.0f, SKILL_CROSSBOWS, 4.0f, kFac, 14, 5, "s1_c02_skill"),
            MakeRelicReward("s1_c02_r4", "Siege-Breaker Ballistics Core",
                            "Receive K-9's spare Second-Empire targeting prism for long-range contracts.",
                            "relic_s1_ballistics_core", "Siege-Breaker Ballistics Core", kFac, 15, "s1_c02_relic")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 3 (saga1_c03): Canyon Bridge Night-Ambush (22:00-05:00 + 18h deadline)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c03";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Midnight at Canyon Bridge";
        s.summary = "Ambush a Holy Nation sapper column beneath Canyon Bridge during the 22:00-05:00 night window before they collapse Ironwatch's eastern lifeline within 18 hours.";
        s.faction = kFac;
        s.level = 19;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 12;

        s.giverId = "s1_lt_vessa";
        s.giverName = "Lieutenant Vessa";
        s.giverRole = "Night-Watch Recon Officer";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_inquisitor_vorak";
        s.otherName = "Sub-Inquisitor Vorak";
        s.otherRole = "Holy Nation Sapper Commander";
        s.otherFaction = QuestFactionId::BorderFreeholders;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::WaitForTimeWindow;
        s.act1Title = "Night Ambush at Canyon Bridge (22:00-05:00)";
        s.act1Obj = "Intercept Sub-Inquisitor Vorak's demolition crew beneath Canyon Bridge between 22:00 and 05:00 before the 18-hour detonation deadline expires.";
        s.windowStart = 22;
        s.windowEnd = 5;
        s.deadlineHours = 18.0f;
        s.timeoutText = "Dawn broke and Vorak's sappers blew the first arch! Confront Vorak in the smoking gorge before he finishes collapsing the span!";

        s.skillCheck = SKILL_STEALTH;
        s.skillReq = 28;
        s.skillTag = "STEALTH";
        s.altSkillCheck = SKILL_ASSASSINATION;
        s.altSkillReq = 25;
        s.altSkillTag = "ASSASSINATION";
        s.bribeCats = 3000;

        s.relicId = "relic_s1_detonator_key";
        s.relicName = "Bridge Sapper Detonator Key";
        s.relicDesc = "A heavy brass ignition key pulled from Vorak's blasting satchel, disabling six black-powder charges packed into the canyon piers.";

        s.paragonFlag = "s1_c03_paragon";
        s.renegadeFlag = "s1_c03_renegade";
        s.delayedEventId = "ev_s1_bridge_fallout";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "Listen sharp — our canyon listening posts just picked up muffled pickaxes under the eastern stone bridge. "
            "Sub-Inquisitor Vorak brought a dozen zealot sappers with black-powder casks to drop our sole supply span into the gorge. "
            "They only work under dark sky — 22:00 to 05:00 — and my scouts estimate eighteen hours before the charges are primed. Cut them down in the dark.";
        s.giverActiveReminder =
            "Move under cover of night between 22:00 and 05:00. Vorak carries the brass detonator key on his belt — take it by stealth, steel, or cunning before the 18-hour clock runs dry.";
        s.otherIntro =
            "Halt in Okran's shadow! Who dares creep beneath the arches at this cursed hour? "
            "You wear no holy flame — you're one of those apostate Bastion dogs! Three more wedges in this keystone and your metal abominations will starve on their rock!";
        s.skillSuccessLine =
            "Look down at your belt, Vorak. I slipped the detonator key off your sash ten seconds ago and soaked your fuses in canyon runoff. Pull your sappers back before my bowmen drop you from the parapet.";
        s.paragonPitch =
            "Take these Cats to buy passage back to Okran's Gulf and leave the charges unlit. Your men live to see sunrise, and the bridge stands.";
        s.renegadePitch =
            "Light half the charges to panic the Bastion garrison — I'll buy the detonator key off you and sell 'emergency repair timber' to Ironwatch at ten times the rate.";
        s.climaxIntro =
            "The eastern arch still stands, and every supply bull rolling into Ironwatch this week rolls across steel you saved. "
            "Commander Haldrin cleared a special commendation for your night-op. Choose what serves you best.";

        s.rewards = {
            MakeCatsReward("s1_c03_r1", "Night-Watch Bounty (6,500 Cats)",
                           "Collect the full anti-sabotage bounty authorized by Ironwatch command.",
                           6500, kFac, 14, 5, "s1_c03_cats"),
            MakeSkillReward("s1_c03_r2", "Canyon Recon Training (+5 Stealth, +4 Perception)",
                            "Drill with Lieutenant Vessa's shadow scouts in dark-canyon stalking and sentinel spotting.",
                            SKILL_STEALTH, 5.0f, SKILL_PERCEPTION, 4.0f, kFac, 15, 6, "s1_c03_skill"),
            MakeForgeReward("s1_c03_r3", "Nocturne Edge Honing (+0.22 Cut, +0.14 Blunt, +1,500 Cats)",
                            "Have Vessa's armorer blacken and razor-hone your blade for silent night engagements.",
                            0.22f, 0.14f, 1500, kFac, 14, "s1_c03_forge"),
            MakeRecruitReward("s1_c03_r4", "Recruit Lieutenant Vessa",
                              "Bring Ironwatch's sharpest night-watch officer directly into your permanent squad.",
                              "s1_lt_vessa", kFac, 18, 10, "s1_c03_vessa_recruited")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 4 (saga1_c04): Traitor Spy Assassination (Reacts to s1_c01_paragon!)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c04";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Viper in the Garrison";
        s.summary = "Unmask and neutralize Scribe Selene, a Swamp Syndicate mole leaking Ironwatch turret blind-spots to hostile raiders and inquisitors.";
        s.faction = kFac;
        s.level = 22;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 13;

        s.giverId = "s1_spymaster_orlan";
        s.giverName = "Quartermaster Orlan";
        s.giverRole = "Bastion Counter-Intelligence Chief";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_traitor_selene";
        s.otherName = "Scribe Selene";
        s.otherRole = "Infiltrated Signal-Cipher Traitor";
        s.otherFaction = QuestFactionId::SwampSyndicate;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::AssassinateTarget;
        s.act1Title = "Eliminate or Expose Scribe Selene";
        s.act1Obj = "Confront Scribe Selene in the Bastion signal annex and neutralize her espionage ring before she transmits the garrison blind-spots.";

        s.skillCheck = SKILL_ASSASSINATION;
        s.skillReq = 30;
        s.skillTag = "ASSASSINATION";
        s.altSkillCheck = SKILL_LOCKPICKING;
        s.altSkillReq = 26;
        s.altSkillTag = "LOCKPICKING";
        s.bribeCats = 3500;

        s.relicId = "relic_s1_cipher_ledger";
        s.relicName = "Syndicate Signal-Cipher Ledger";
        s.relicDesc = "A coded vellum book listing dead-drops, bribe accounts, and vault keys used by Swamp Syndicate and Conclave agents across Border Canyon.";

        s.reactsToFlag = "s1_c01_paragon";
        s.reactsToLine = "[BROTHER TORIN'S TESTIMONY] I already traced the chipped wax seal from Torin's trial straight to Scribe Selene's desk — arrest her now and seize her cipher ledger!";

        s.paragonFlag = "s1_c04_paragon";
        s.renegadeFlag = "s1_c04_renegade";
        s.delayedEventId = "ev_s1_viper_network";
        s.delayedEventHours = 9.0f;

        s.giverPitch =
            "Close the hatch behind you. For six weeks someone inside Ironwatch has been heliographing our turret firing arcs and shift rotations from the upper bell-loft. "
            "Every audit points to Scribe Selene — quiet, immaculate handwriting, and a little too cozy with Swamp Syndicate couriers. "
            "Take her out quietly, extract her cipher ledger, and make sure she never sends another blink across the canyon.";
        s.giverActiveReminder =
            "Selene works alone in the eastern signal annex. Don't let her burn her cipher book — kill her, knock her cold, or crack her strongbox before she signals her handlers.";
        s.otherIntro =
            "Orlan finally stopped staring at his own boots, did he? Don't flatter yourself — the Iron Vanguard is a rusted cage of deserters and walking scrap-heaps. "
            "The Swamp Syndicate and Glass Market pay real silver for fortress maps. Take one more step and I drop this lamp onto the cipher ledger!";
        s.skillSuccessLine =
            "Too slow, Selene — your wrist is already pinned and the wick is out. Drop the knife or I snap your collarbone before the oil hits the stone.";
        s.paragonPitch =
            "Take these Cats to vanish south toward Shark and leave the cipher ledger intact. No blood on the Bastion floor, and Orlan closes the file.";
        s.renegadePitch =
            "Keep broadcasting fake coordinates to Orlan's enemies while we sell the real turret schedules to the highest bidder. Pay me my cut right now.";
        s.climaxIntro =
            "The signal mirrors are dark and Selene's cipher book is in our vault. Half the dead-drops listed in here stretch all the way to Blister Hill and Glass Market. "
            "Quiet work saves more lives than a dozen cavalry charges. Pick your payment.";

        s.rewards = {
            MakeCatsReward("s1_c04_r1", "Black-Budget Payout (7,200 Cats)",
                           "Accept untraceable silver directly from Orlan's counter-intelligence chest.",
                           7200, kFac, 14, 0, "s1_c04_cats"),
            MakeSkillReward("s1_c04_r2", "Silent Neutralization & Vaultcraft (+6 Assassination, +5 Lockpicking)",
                            "Receive clandestine infiltration instruction from Orlan's veteran spook handlers.",
                            SKILL_ASSASSINATION, 6.0f, SKILL_LOCKPICKING, 5.0f, kFac, 15, 2, "s1_c04_skill"),
            MakeForgeReward("s1_c04_r3", "Whisper-Steel Folding (+0.26 Cut, +0.10 Blunt, +1,800 Cats)",
                            "Commission a razor-balanced counter-espionage edge forged in Ironwatch's hidden basement smithy.",
                            0.26f, 0.10f, 1800, kFac, 14, "s1_c04_forge"),
            MakeRelicReward("s1_c04_r4", "Ironwatch Black Dossier",
                            "Keep a verified copy of Selene's Syndicate cipher book for leverage in future operations.",
                            "relic_s1_black_dossier", "Ironwatch Black Dossier", kFac, 16, "s1_c04_dossier")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 5 (saga1_c05): Captured Vanguard Medic Slave-Rescue
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c05";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Chains Beneath the Ravine";
        s.summary = "Liberate captured Vanguard Field-Surgeon Alden from a slaver chain-gang holding him in the lower canyon before he is marched to Rebirth Road.";
        s.faction = kFac;
        s.level = 24;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 14;

        s.giverId = "s1_sergeant_kora";
        s.giverName = "Sergeant Kora";
        s.giverRole = "2nd Vanguard Breacher Squad";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_medic_alden";
        s.otherName = "Field-Surgeon Alden";
        s.otherRole = "Captured Vanguard Combat Medic";
        s.otherFaction = QuestFactionId::IronVanguard;
        s.otherMarker = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::FreeSlave;
        s.act1Title = "Liberate Field-Surgeon Alden";
        s.act1Obj = "Break Field-Surgeon Alden free from the slaver chain-camp in the lower ravine by lockpicking, ransom, or steel.";

        s.skillCheck = SKILL_LOCKPICKING;
        s.skillReq = 28;
        s.skillTag = "LOCKPICKING";
        s.altSkillCheck = SKILL_MEDIC;
        s.altSkillReq = 24;
        s.altSkillTag = "MEDIC";
        s.bribeCats = 4000;

        s.relicId = "relic_s1_trauma_rig";
        s.relicName = "Vanguard Field Trauma Rig";
        s.relicDesc = "Alden's surgical satchel stocked with hemostatic sutures and skeleton hydraulic sealant.";

        s.paragonFlag = "s1_c05_paragon";
        s.renegadeFlag = "s1_c05_renegade";
        s.delayedEventId = "ev_s1_slaver_reprisal";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "My squad took mortar-shrapnel clearing dust-bandits off the south road, and when we fell back, Traders Guild manhunters bagged our field-surgeon Alden! "
            "That man has stitched up half the Bastion — human veins and Skeleton servo-lines alike. Without him our infirmary is just a morgue with cots. "
            "The slavers camped in the lower ravine to wait out the windstorm. Crack his shackles and bring him home!";
        s.giverActiveReminder =
            "Alden is chained beside the slaver cages below the southern cliff. Pick the manacles, buy out his bill of sale, or cut every warden down in the dirt.";
        s.otherIntro =
            "Keep your voice low — the slaver boss sleeps ten paces off with a heavy jitte! "
            "My left ankle is bolted into a double-tumbler collar and they confiscated my surgical kit. "
            "If they haul me onto Rebirth Road at first light, Ironwatch loses its only trauma surgeon. Can you spring this lock?";
        s.skillSuccessLine =
            "Hold still — standard Traders Guild pin-tumbler. One twist of the tension wrench and... click. Your shackles are open, Surgeon. Stay behind me while we clear the ridge.";
        s.paragonPitch =
            "I'll pay off the slaver captain's inflated ransom bill right now in hard Cats and walk you out the front gate in daylight. No more wounded left behind.";
        s.renegadePitch =
            "I'll break your chains only if you hand over your restricted narcotics cache and sign over half your infirmary fees to me. Take it or rot in Rebirth.";
        s.climaxIntro =
            "Alden's already back in the infirmary yelling at three recruits for walking on splinted legs — best music I've heard all month! "
            "My breacher squad chipped in from our own hazard pay for this. Take your pick, hero.";

        s.rewards = {
            MakeCatsReward("s1_c05_r1", "Breacher Squad Hazard Pool (7,800 Cats)",
                           "Accept the pooled silver of the 2nd Breacher Squad for saving their medic.",
                           7800, kFac, 15, 8, "s1_c05_cats"),
            MakeRecruitReward("s1_c05_r2", "Recruit Field-Surgeon Alden",
                              "Invite the grateful combat surgeon to travel permanently with your squad.",
                              "s1_medic_alden", kFac, 20, 12, "s1_c05_alden_recruited"),
            MakeSkillReward("s1_c05_r3", "Battlefield Triage & Grit (+7 Field Medic, +4 Toughness)",
                            "Train under Alden in rapid hemorrhage control and pain-conditioning under fire.",
                            SKILL_MEDIC, 7.0f, SKILL_TOUGHNESS, 4.0f, kFac, 16, 8, "s1_c05_skill"),
            MakeRelicReward("s1_c05_r4", "Vanguard Field Trauma Rig",
                            "Claim Alden's master-grade surgical rig for emergency desert operations.",
                            "relic_s1_trauma_rig", "Vanguard Field Trauma Rig", kFac, 15, "s1_c05_relic")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 6 (saga1_c06): Honor Duel Against Paladin-Turncoat Captain
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c06";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Blood of the Turncoat";
        s.summary = "Answer Captain Valen the Turncoat's formal honor-duel challenge at the Canyon Proving Grounds to keep his mercenary company from defecting to Blister Hill.";
        s.faction = kFac;
        s.level = 28;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 15;

        s.giverId = "s1_centurion_ghast";
        s.giverName = "Centurion Ghast";
        s.giverRole = "Skeleton Arms-Master, Ironwatch";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_capt_valen";
        s.otherName = "Captain Valen the Turncoat";
        s.otherRole = "Renegade Paladin War-Captain";
        s.otherFaction = QuestFactionId::BorderFreeholders;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Duel Captain Valen at the Proving Grounds";
        s.act1Obj = "Defeat Captain Valen the Turncoat in a 1-on-1 honor duel (or out-maneuver his pride) to secure his mercenary banners for Ironwatch.";

        s.skillCheck = SKILL_MELEE_ATTACK;
        s.skillReq = 34;
        s.skillTag = "MELEE ATTACK";
        s.altSkillCheck = SKILL_HACKERS;
        s.altSkillReq = 30;
        s.altSkillTag = "HACKERS";
        s.bribeCats = 4800;

        s.relicId = "relic_s1_turncoat_crest";
        s.relicName = "Valen's Defaced Paladin Crest";
        s.relicDesc = "A heavy iron pauldrons-crest hammered smooth of Holy Nation iconography, surrendered by a beaten war-captain.";

        s.paragonFlag = "s1_c06_paragon";
        s.renegadeFlag = "s1_c06_renegade";
        s.delayedEventId = "ev_s1_turncoat_banner";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Captain Valen once broke three Shek shield-walls in the name of the Phoenix before deserting to join us. "
            "Now he claims Ironwatch has grown soft under joint Skeleton command and has planted his war-banner at the Canyon Proving Grounds. "
            "His forty heavy infantry follow strength alone. Step into the chalk ring, break his guard in single combat, and remind him what steel looks like.";
        s.giverActiveReminder =
            "Valen fights with an oversized Paladin's Cross and telegraphs his overhead cleave on the second step. Best him cleanly in a 1v1 duel and his men will kneel to the Bastion.";
        s.otherIntro =
            "Ghast sent a hired drifter to answer a war-captain's gauntlet? Good — at least you bleed red instead of black hydraulic oil! "
            "My men didn't cross the canyon to polish boots for ancient machines. Prove the Vanguard still has fangs in its mouth, or watch my banner march back to the Holy Flame!";
        s.skillSuccessLine =
            "Your left shoulder drops two inches before every overhead hack, Valen — I can read your footwork from twenty paces. Step into the ring if you want your pride broken in front of your own squad, or yield now with honor.";
        s.paragonPitch =
            "Here's the back-pay your company was owed from the Border march. Lower your banner, take your men's wages, and stand with Ironwatch as equals — human and Skeleton alike.";
        s.renegadePitch =
            "Throw the duel publicly so Haldrin pays me the champion's purse, then split the Holy Nation defection bribe with me once the dust settles.";
        s.climaxIntro =
            "Valen's heavy infantry marched back through the main gate an hour ago without a single murmur of mutiny. "
            "Respect is forged faster on an anvil than in a council room. Claim your laurels, champion.";

        s.rewards = {
            MakeCatsReward("s1_c06_r1", "Proving Grounds Champion Purse (8,500 Cats)",
                           "Collect the wager pot put up by the Bastion officers for defeating Captain Valen.",
                           8500, kFac, 16, 4, "s1_c06_cats"),
            MakeSkillReward("s1_c06_r2", "Paladin-Breaker Swordsmanship (+6 Hackers, +5 Melee Attack)",
                            "Spare with Centurion Ghast to master heavy anti-armor cleaves and aggressive footwork.",
                            SKILL_HACKERS, 6.0f, SKILL_MELEE_ATTACK, 5.0f, kFac, 18, 6, "s1_c06_skill"),
            MakeForgeReward("s1_c06_r3", "Proving-Anvil War Forge (+0.28 Cut, +0.26 Blunt, +2,000 Cats)",
                            "Have Ghast re-balance and edge-quench your weapon to Second-Empire dueling standards.",
                            0.28f, 0.26f, 2000, kFac, 16, "s1_c06_forge"),
            MakeRecruitReward("s1_c06_r4", "Recruit Captain Valen the Turncoat",
                              "Accept the humbled war-captain's oath of fealty and add his heavy blade to your squad.",
                              "s1_capt_valen", kFac, 20, 10, "s1_c06_valen_recruited")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 7 (saga1_c07): Stolen Okranite Relic Heist (Reacts to saga1_c04_resolved!)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c07";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "The Stolen Sun-Chalice";
        s.summary = "Recover the stolen Okranite Sun-Chalice from a Gilded Conclave smuggler before Blister Hill uses its theft as pretext for an all-out crusade on Ironwatch.";
        s.faction = kFac;
        s.level = 30;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 16;

        s.giverId = "s1_archivist_null";
        s.giverName = "Archivist Null-7";
        s.giverRole = "Skeleton Relic Conservator";
        s.giverMarker = NpcMarkerKind::RelicBroker;

        s.otherId = "s1_fence_marrow";
        s.otherName = "Marrow the Gilded";
        s.otherRole = "High-Relic Conclave Smuggler";
        s.otherFaction = QuestFactionId::GildedConclave;
        s.otherMarker = NpcMarkerKind::RelicBroker;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::AcquireQuestRelic;
        s.act1Title = "Heist the Burned Sun-Chalice";
        s.act1Obj = "Infiltrate Marrow the Gilded's courier vault near Ironwatch and retrieve the stolen Burned Sun-Chalice of Blister Hill.";

        s.skillCheck = SKILL_THIEVING;
        s.skillReq = 34;
        s.skillTag = "THIEVING";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq = 32;
        s.altSkillTag = "STEALTH";
        s.bribeCats = 5500;

        s.relicId = "relic_s1_okran_chalice";
        s.relicName = "Burned Sun-Chalice of Blister Hill";
        s.relicDesc = "A sacred hammered-gold Okranite reliquary stolen to frame Ironwatch Bastion for sacrilege.";

        s.reactsToFlag = "saga1_c04_resolved";
        s.reactsToLine = "[SELENE'S CIPHER LEDGER] Scribe Selene's black book already lists Marrow's hidden courier lockbox code — I lifted the Sun-Chalice clean before his guards even woke up!";

        s.paragonFlag = "s1_c07_paragon";
        s.renegadeFlag = "s1_c07_renegade";
        s.delayedEventId = "ev_s1_chalice_crusade";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "Alarming diplomatic calculus: three days ago, the Burned Sun-Chalice vanished from a Holy Nation shrine, and forged witnesses swore Skeleton raiders from Ironwatch carried it south. "
            "In truth, Marrow the Gilded — a Glass Market smuggler — staged the theft to provoke a siege so he can profiteer off war-salvage. "
            "Steal that chalice out of Marrow's courier lockbox before the High Paladin's heralds reach our canyon.";
        s.giverActiveReminder =
            "Marrow holds court in a guarded trade-tent off the eastern canyon rim. Lift the Sun-Chalice cleanly, buy him out, or take it off his corpse.";
        s.otherIntro =
            "Well, well — an emissary from the tin-can monastery! You're looking for a certain shiny golden cup, yes? "
            "Do you have any idea how much the Gilded Conclave earns when Holy Nation paladins and Skeletons tear each other to scrap? "
            "That chalice is my investment portfolio — and you haven't got the fingers to pry it loose.";
        s.skillSuccessLine =
            "Check your velvet courier-chest, Marrow. I swapped the chalice for a four-pound canyon cobble while you were admiring your own rings. Leave Border Canyon before I hand your name to the inquisitors.";
        s.paragonPitch =
            "Here's five-and-a-half thousand Cats to cover your Conclave transit fees. Hand over the Sun-Chalice intact so this canyon doesn't drown in blood over a rigged heist.";
        s.renegadePitch =
            "Melt down the Sun-Chalice's gold trim, sell the base to an outlaw collector, and split the war-profiteering shares with me. Let the Bastion burn for all I care.";
        s.climaxIntro =
            "The Sun-Chalice is secured and our diplomatic courier is already riding north to expose Marrow's scheme. "
            "For a brief moment, reason outran fanaticism on this continent. Select your reward from the Archive Vault.";

        s.rewards = {
            MakeCatsReward("s1_c07_r1", "Archive Recovery Fee (9,400 Cats)",
                           "Draw a premier salvage payout from Archivist Null-7's reserve coffer.",
                           9400, kFac, 16, 5, "s1_c07_cats"),
            MakeRelicReward("s1_c07_r2", "Second-Empire Sun Astrolabe",
                            "Receive an ancient Skeleton navigation astrolabe prized by Tech Hunters and border scouts.",
                            "relic_s1_sun_astrolabe", "Second-Empire Sun Astrolabe", kFac, 18, "s1_c07_relic"),
            MakeSkillReward("s1_c07_r3", "Vault-Cracker Conditioning (+6 Thieving, +5 Stealth)",
                            "Study Second-Empire security bypasses and silent extraction drills with Null-7.",
                            SKILL_THIEVING, 6.0f, SKILL_STEALTH, 5.0f, kFac, 16, 4, "s1_c07_skill"),
            MakeDeedReward("s1_c07_r4", "Ironwatch Vault Annex Deed",
                           "Claim legal ownership of a fortified storage house within Ironwatch Bastion (or 11,000 Cats fallback).",
                           "ironwatch_bastion", 11000, kFac, 20, 8, "s1_c07_deed")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 8 (saga1_c08): Supply Convoy Race (16h deadline)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c08";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Convoy of the Starving Wall";
        s.summary = "Race through the Dust-Viper gorge within 16 in-game hours to shatter Grask the Toll-King's blockade before Ironwatch's vital supply convoy collapses.";
        s.faction = kFac;
        s.level = 33;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 17;

        s.giverId = "s1_quartermaster_bren";
        s.giverName = "Quartermaster Bren";
        s.giverRole = "Vanguard Logistics Captain";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_toll_king_grask";
        s.otherName = "Grask the Toll-King";
        s.otherRole = "Canyon Ravager Road-Boss";
        s.otherFaction = QuestFactionId::RedSandsCorsairs;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;

        s.act1Type = ObjectiveType::TravelToZone;
        s.act1Title = "Break Grask's Canyon Blockade (16h Deadline)";
        s.act1Obj = "Reach Grask the Toll-King's canyon barricade within 16 hours and force the road open for Ironwatch's ammunition and ration convoy.";
        s.deadlineHours = 16.0f;
        s.timeoutText = "Sixteen hours elapsed and Grask's raiders seized two ration wagons! Confront Grask directly to salvage what remains of the convoy!";

        s.skillCheck = SKILL_ATHLETICS;
        s.skillReq = 36;
        s.skillTag = "ATHLETICS";
        s.altSkillCheck = SKILL_STRENGTH;
        s.altSkillReq = 34;
        s.altSkillTag = "STRENGTH";
        s.bribeCats = 6000;

        s.relicId = "relic_s1_convoy_manifest";
        s.relicName = "Stamped Vanguard Convoy Manifest";
        s.relicDesc = "A blood-smudged quartermaster's tally authorizing priority munitions deliveries across the Border Canyon.";

        s.paragonFlag = "s1_c08_paragon";
        s.renegadeFlag = "s1_c08_renegade";
        s.delayedEventId = "ev_s1_convoy_famine";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Our grain bins are scraping timber and the bolt-racks are half empty! "
            "Twelve pack-garru carrying flour, repair kits, and crossbow bolts just got boxed in at Dust-Viper Gorge by Grask the Toll-King and his desert corsairs. "
            "The convoy's water runs out in sixteen hours flat. Sprint down that gorge, break Grask's toll-gate, and bring my wagons home!";
        s.giverActiveReminder =
            "Every hour counts — sixteen hours until the garru drop from thirst! Grask respects raw endurance, heavy muscle, or cold silver. Get that barricade cleared!";
        s.otherIntro =
            "Nobody rolls twelve fat pack-beasts through my canyon without paying the Toll-King's tithe! "
            "Half the bolts, half the grog, and every repair kit on the lead wagon — or we pick off your drivers from the rim rocks one by one. "
            "You look winded already, runner. Ready to kneel?";
        s.skillSuccessLine =
            "Winded? I just ran the upper switchback in half the time it took your scouts to load their turrets — and I already kicked your rock-slide triggers loose on the ridge above you. Open the gate before your own boulders bury you.";
        s.paragonPitch =
            "Take six thousand Cats as a one-time road-passage tariff and let the wounded drivers and pack-garru roll straight through to Ironwatch.";
        s.renegadePitch =
            "Keep three wagons of Ironwatch's munitions for your corsairs and wire me my cut of the black-market resale. Bren will be grateful just to get the grain.";
        s.climaxIntro =
            "Twelve pack-garru through the inner portcullis with bolts to spare! You just bought Ironwatch another month of fight on pure grit and speed. "
            "Pick whatever you want from the supply train — you earned it ten times over.";

        s.rewards = {
            MakeCatsReward("s1_c08_r1", "Convoy Salvage Bonus (10,500 Cats)",
                           "Claim the emergency logistics bonus guaranteed by the Vanguard Treasury.",
                           10500, kFac, 16, 6, "s1_c08_cats"),
            MakeSkillReward("s1_c08_r2", "Forced-March Conditioning (+6 Athletics, +6 Strength)",
                            "Train with Bren's heavy supply runners in loaded canyon sprints and pack-hauling power.",
                            SKILL_ATHLETICS, 6.0f, SKILL_STRENGTH, 6.0f, kFac, 18, 6, "s1_c08_skill"),
            MakeForgeReward("s1_c08_r3", "Siege-Wagon Heavy Temper (+0.24 Cut, +0.32 Blunt, +2,400 Cats)",
                            "Reinforce your weapon's spine with high-density axle steel from the convoy's repair forge.",
                            0.24f, 0.32f, 2400, kFac, 16, "s1_c08_forge"),
            MakeRecruitReward("s1_c08_r4", "Recruit Quartermaster Bren",
                              "Bring Ironwatch's tireless logistics captain into your permanent expedition squad.",
                              "s1_quartermaster_bren", kFac, 20, 10, "s1_c08_bren_recruited")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 9 (saga1_c09): Cross-Chain Reactivity — Second Empire Armistice Trap
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c09";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Echoes of the Second Empire";
        s.summary = "Confront Legate Calvus at the outer watchtower when he offers Ironwatch a treacherous peace treaty demanding the surrender of every Skeleton veteran.";
        s.faction = kFac;
        s.level = 36;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 18;

        s.giverId = "s1_warden_tark";
        s.giverName = "Iron-Warden Tark";
        s.giverRole = "Veteran Skeleton Phalanx Leader";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_legate_calvus";
        s.otherName = "Legate Calvus";
        s.otherRole = "Phoenix Peace Envoy & Provocateur";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::TalkToNpc;
        s.act1Title = "Confront Legate Calvus at the Parley Tower";
        s.act1Obj = "Meet Legate Calvus outside the bastion gate and expose the hidden betrayal buried in his armistice offer.";

        s.skillCheck = SKILL_SCIENCE;
        s.skillReq = 38;
        s.skillTag = "SCIENCE";
        s.altSkillCheck = SKILL_ROBOTICS;
        s.altSkillReq = 35;
        s.altSkillTag = "ROBOTICS";
        s.bribeCats = 7000;

        s.relicId = "relic_s1_emperor_edict";
        s.relicName = "Forged Phoenix Armistice Edict";
        s.relicDesc = "A gilded treaty scroll laced with a hidden EMP relay intended to paralyze Ironwatch's Skeleton defenders during the signing ceremony.";

        s.reactsToFlag = "saga1_c06_resolved";
        s.reactsToLine = "[CAPTAIN VALEN'S DEFEAT] Your back-channel coup already died in the Proving Grounds when Valen fell — drop the EMP scroll and get out of Border Canyon before Tark crushes your escort!";

        s.paragonFlag = "s1_c09_paragon";
        s.renegadeFlag = "s1_c09_renegade";
        s.delayedEventId = "ev_s1_armistice_shattered";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Two thousand years ago I watched empires crumble because humans feared the metal standing beside them. Now history knocks on our gate in a gilded robe. "
            "Legate Calvus arrived under white banner claiming the Phoenix will spare every human in Ironwatch if they hand us Skeletons over for the smelter. "
            "Worse — my optical sensors detect an ancient electromagnetic pulse capacitor hidden inside his treaty case. Go to that parley and tear the mask off him.";
        s.giverActiveReminder =
            "Calvus waits beneath the white banner outside the bastion wall. Inspect his treaty case for Second-Empire pulse tech — or settle his treachery the old-fashioned way.";
        s.otherIntro =
            "Step forward, traveler — surely you possess more sense than these rusted relics! "
            "Think of the bloodshed avoided if the ex-Paladins simply surrender their soulless machines and kneel for mercy. "
            "Come closer and inspect the Phoenix's golden scroll-case... don't mind the faint humming inside.";
        s.skillSuccessLine =
            "That 'golden scroll-case' is a Second-Empire arc-capacitor tuned to fry Skeleton motor-cortices within forty meters! You came here to paralyze the garrison during a truce, Calvus — your parley protection is void.";
        s.paragonPitch =
            "Take seven thousand Cats to pay off your hired Guild mercenaries, hand over the arc-capacitor scroll intact, and carry word north: Ironwatch stands undivided.";
        s.renegadePitch =
            "Trigger the pulse just long enough to let me loot the Skeleton armory during the panic, and I'll sign off on your safe withdrawal. Pay me up front.";
        s.climaxIntro =
            "When the ex-Paladins saw that hidden arc-capacitor, not a single human stepped away from the line. They stood shoulder to shoulder with my phalanx and raised their hackers. "
            "Whatever marches down this canyon next, we meet it as one legion. Choose your honorarium, friend.";

        s.rewards = {
            MakeCatsReward("s1_c09_r1", "Phalanx War-Chest (12,000 Cats)",
                           "Accept a heavy chest of pre-collapse silver coin guarded by Iron-Warden Tark.",
                           12000, kFac, 18, 6, "s1_c09_cats"),
            MakeSkillReward("s1_c09_r2", "Second-Empire Chassis Doctrine (+7 Robotics, +6 Toughness)",
                            "Learn Skeleton frame maintenance and relentless shock-absorption drills from Tark.",
                            SKILL_ROBOTICS, 7.0f, SKILL_TOUGHNESS, 6.0f, kFac, 20, 8, "s1_c09_skill"),
            MakeRelicReward("s1_c09_r3", "Second-Empire Aegis Plating",
                            "Receive a rare fragment of ancient carbon-ceramic bastion armor kept by Tark since the Old Wars.",
                            "relic_s1_aegis_plate", "Second-Empire Aegis Plating", kFac, 20, "s1_c09_relic"),
            MakeRecruitReward("s1_c09_r4", "Recruit Iron-Warden Tark",
                              "Welcome the unbreakable Skeleton phalanx veteran into your permanent squad.",
                              "s1_warden_tark", kFac, 22, 12, "s1_c09_tark_recruited")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 10 CLIMAX (saga1_c10): Siege of Ironwatch Bastion
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga1_c10";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.townId = "ironwatch_bastion";
        s.title = "Siege of Ironwatch Bastion";
        s.summary = "Stand at the Citadel Gate as High-Paladin Solus's crusade descends on Ironwatch Bastion, break the siege commander, and claim the stronghold's ultimate legacy.";
        s.faction = kFac;
        s.level = 42;
        s.townPos = kPosIronwatchBastion;
        s.ringIdx = 19;

        s.giverId = "s1_cmdr_haldrin";
        s.giverName = "Commander Haldrin";
        s.giverRole = "Supreme Commander, Iron Vanguard";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s1_high_paladin_solus";
        s.otherName = "High-Paladin Solus";
        s.otherRole = "Wrath of Blister Hill — Siege Commander";
        s.otherFaction = QuestFactionId::BorderFreeholders;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Break High-Paladin Solus at the Citadel Gate";
        s.act1Obj = "Confront High-Paladin Solus within 24 hours outside Ironwatch Bastion and shatter his siege column in single combat or decisive strategy.";
        s.deadlineHours = 24.0f;
        s.timeoutText = "Twenty-four hours passed and Solus's siege rams breached the outer barbican! Cut down High-Paladin Solus in the courtyard before the Bastion falls!";

        s.skillCheck = SKILL_HEAVY;
        s.skillReq = 44;
        s.skillTag = "HEAVY WEAPONS";
        s.altSkillCheck = SKILL_HACKERS;
        s.altSkillReq = 42;
        s.altSkillTag = "HACKERS";
        s.bribeCats = 9500;

        s.relicId = "relic_s1_vanguard_standard";
        s.relicName = "Sovereign Banner of Ironwatch";
        s.relicDesc = "The battle-scarred iron-and-crimson standard raised above Ironwatch Bastion after the defeat of High-Paladin Solus.";

        s.reactsToFlag = "saga1_c09_resolved";
        s.reactsToLine = "[UNITED PHALANX] Exposing Calvus's EMP trap rallied every ex-Paladin and Skeleton veteran along the canyon — our siege-breakers just shattered Solus's vanguard before he could form ranks!";

        s.paragonFlag = "s1_c10_paragon";
        s.renegadeFlag = "s1_c10_renegade";
        s.delayedEventId = "ev_s1_bastion_dawn";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "Look east across the canyon, warrior — three hundred torches winding down the red cliffs. "
            "High-Paladin Solus himself has come from Blister Hill to erase Ironwatch Bastion from the map before tomorrow's sunset. "
            "Every gun, every medic, every oath you forged along this wall comes down to the next twenty-four hours. "
            "Meet Solus at the Citadel Gate and break the spearhead of his crusade!";
        s.giverActiveReminder =
            "Solus commands from the forward siege-banner in front of our main gate. Defeat him in single combat, break his heavy guard, or dismantle his column before the 24-hour siege breaks our walls!";
        s.otherIntro =
            "So this is the champion of the iron heretics! Look upon the banner of Blister Hill and despair — no fortress of traitors and walking skeletons has ever survived my hammer. "
            "Step forward and let Okran's steel judge who owns this canyon!";
        s.skillSuccessLine =
            "Your crusade ends on this rock, Solus! One heavy sweep shatters your vanguard's shield-lock and leaves your flanks bare to our cliffside harpoons — sound the retreat or die beneath your own banner!";
        s.paragonPitch =
            "Take nine-and-a-half thousand Cats in war-reparations to bury your dead and pull your levies back to Blister Hill. Ironwatch claims only peace on its own cliffs — not a war of extermination.";
        s.renegadePitch =
            "Yield the Bastion's outer toll-rights to me instead of Haldrin, withdraw your paladins intact, and I'll bleed every merchant crossing Border Canyon for both our coffers.";
        s.climaxIntro =
            "The torches are retreating north and the harpoon rails are cooling in the dawn wind. Ironwatch Bastion still stands — and every soul on these ramparts is chanting your name. "
            "As Supreme Commander, I place the highest honors of the Iron Vanguard at your feet: sovereignty over our citadel, my own sword at your side, grandmaster martial drill, or our finest Meitou-grade forge. Choose your legacy!";

        s.rewards = {
            MakeDeedReward("s1_c10_r1", "Sovereign Deed of Ironwatch Bastion",
                           "Claim full sovereignty and citadel building ownership over Ironwatch Bastion (or 18,000 Cats fallback).",
                           "ironwatch_bastion", 18000, kFac, 25, 10, "s1_bastion_sovereign"),
            MakeRecruitReward("s1_c10_r2", "Recruit Commander Haldrin",
                              "Commander Haldrin passes the garrison baton and joins your playable squad as an elite vanguard champion.",
                              "s1_cmdr_haldrin", kFac, 25, 12, "s1_haldrin_recruited"),
            MakeSkillReward("s1_c10_r3", "Iron Vanguard Grandmaster Mastery (+12 Heavy Weapons, +12 Hackers)",
                            "Complete the supreme Bastion war-doctrine, permanently granting +12 Heavy Weapons and +12 Hackers.",
                            SKILL_HEAVY, 12.0f, SKILL_HACKERS, 12.0f, kFac, 25, 8, "s1_grandmaster_drill"),
            MakeForgeReward("s1_c10_r4", "Meitou-Grade Vanguard Master-Forge (+0.48 Cut, +0.44 Blunt, +5,000 Cats)",
                            "Reforge your active weapon in Ironwatch's ancient crucible to legendary Meitou-grade cutting and crushing power.",
                            0.48f, 0.44f, 5000, kFac, 24, "s1_meitou_forged")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
