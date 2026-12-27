#include "rpg/quest_builder_helpers.h"

namespace bfp {

void PopulateSaga6_VerdantCovenant(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;

    const std::string kSaga   = "Saga VI: The Verdant Covenant";
    const std::string kRegion = "Emerald Oasis";
    constexpr QuestFactionId kFac = QuestFactionId::VerdantCovenant;

    // ========================================================================
    // Chain 1: Antidote for the Burning Sky (Acid-Rain Antidote — 3x First Aid Kit)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c01";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Antidote for the Burning Sky";
        s.summary     = "Deliver 3x First Aid Kit to Bio-Alchemist Lin to synthesize an acid-rain alkali salve for Emerald Oasis, or pry hoarded medical crates from Quartermaster Bren.";
        s.faction     = kFac;
        s.level       = 14;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 60;

        s.giverId     = "s6_herbalist_lin";
        s.giverName   = "Bio-Alchemist Lin";
        s.giverRole   = "Oasis Triage Botanist";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId      = "s6_quartermaster_bren";
        s.otherName    = "Quartermaster Bren";
        s.otherRole    = "Hoarding Caravan Apothecary";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Supply 3x First Aid Kit or Confront Bren";
        s.act1Obj     = "Bring 3x First Aid Kit to Bio-Alchemist Lin in Emerald Oasis, or confront Quartermaster Bren over his hoarded medical crates.";
        s.turnInItem  = "First Aid Kit";
        s.turnInCount = 3;

        s.skillCheck    = SKILL_MEDIC;
        s.skillReq      = 20;
        s.skillTag      = "MEDIC";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq   = 20;
        s.altSkillTag   = "SCIENCE";
        s.bribeCats     = 2000;
        s.relicId       = "s6_alkali_reagent";
        s.relicName     = "Covenant Alkali Reagent";
        s.relicDesc     = "Crushed limestone and aloe concentrate that neutralizes desert acid burns.";
        s.paragonFlag   = "s6_antidote_brewed";
        s.renegadeFlag  = "s6_bren_raided";
        s.delayedEventId    = "s6_ev_caravan_grudge";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Mind the green steam rising off the terrace glass, traveler. A sour acid-squall blew south off the Deadlands "
            "last night and blistered half our nursery tenders. I have the aloe base, but I need 3x First Aid Kits for sterile "
            "saline — unless you can pry Quartermaster Bren's hoarded medical crates open down by the dry gulch.";
        s.giverActiveReminder =
            "Bring me 3x First Aid Kits before the burns turn septic, or reason with Quartermaster Bren where he's "
            "sitting on enough bandages to wrap a leviathan.";
        s.otherIntro =
            "Keep your hands off the waxed trunks! Supply and demand doesn't bend for acid rain, drifter. If the "
            "Verdant Covenant wants sterile gauze, they can pay triple-tariff rates like everyone else in the south.";
        s.paragonPitch =
            "Here's 2,000 Cats — fair cost plus travel margin. Open the crates now before good people lose their sight.";
        s.renegadePitch =
            "Keep your gauze, Bren — cut me in on the price-gouging and I'll tell Lin the caravan was eaten by beak-things.";
        s.skillSuccessLine =
            "Diagnose the spreading chemical blisters on Bren's own pack-driver and trade field-triage for three full medical crates.";
        s.climaxIntro =
            "The alkali salve took immediately — the blistering is already receding across the greenhouse ward! "
            "Emerald Oasis owes you a debt of life, traveler. Choose your reward from the Covenant stores.";

        s.rewards = {
            MakeCatsReward("s6_c01_cats", "Triage Stipend (4,500 Cats)",
                           "Clean coin pooled by the healed hydroponic tenders of Emerald Oasis.",
                           4500, kFac, 14, 6, "s6_antidote_brewed"),
            MakeSkillReward("s6_c01_skill", "Alkali Field-Medicine (+6 Medic / +6 Science)",
                            "Bio-Alchemist Lin instructs you in acid-burn triage and botanical chemistry.",
                            SKILL_MEDIC, 6.0f, SKILL_SCIENCE, 6.0f, kFac, 14, 8, "s6_antidote_brewed"),
            MakeRelicReward("s6_c01_relic", "Verdant Alkali Filter",
                            "A woven reed-and-lime breather charm prized by acid-zone explorers.",
                            "s6_alkali_salve_vial", "Verdant Alkali Filter", kFac, 15, "s6_antidote_brewed"),
            MakeForgeReward("s6_c01_forge", "Alkali-Treated Steel (+0.15 Cut / +0.10 Blunt)",
                            "Coat and polish your weapon against desert acid pitting (+1,200 Cats).",
                            0.15f, 0.10f, 1200, kFac, 12, "s6_antidote_brewed")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 2: Rations for the Seed-Vault (3x Dustwich Supply + Recruitable Scout)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c02";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Rations for the Seed-Vault";
        s.summary     = "Deliver 3x Dustwich to sustain the sealed hydroponic vault crews in Emerald Oasis, or negotiate a foraging pact with canyon scout Forager Mira.";
        s.faction     = kFac;
        s.level       = 16;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 61;

        s.giverId     = "s6_keeper_tomas";
        s.giverName   = "Seed-Keeper Tomas";
        s.giverRole   = "Hydroponic Vault Overseer";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s6_forager_mira";
        s.otherName       = "Forager Mira";
        s.otherRole       = "Rival Desert Scrounger";
        s.otherFaction    = QuestFactionId::BorderFreeholders;
        s.otherMarker     = NpcMarkerKind::CompanionCandidate;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Deliver 3x Dustwich or Parley with Mira";
        s.act1Obj     = "Bring 3x Dustwich to Seed-Keeper Tomas in Emerald Oasis, or strike a ration deal with Forager Mira.";
        s.turnInItem  = "Dustwich";
        s.turnInCount = 3;

        s.skillCheck    = SKILL_ATHLETICS;
        s.skillReq      = 22;
        s.skillTag      = "ATHLETICS";
        s.altSkillCheck = SKILL_MEDIC;
        s.altSkillReq   = 22;
        s.altSkillTag   = "MEDIC";
        s.bribeCats     = 2400;
        s.reactsToFlag  = "saga6_c01_resolved";
        s.reactsToLine  = "[WORLD MEMORY] Lin's healed greenhouse workers already cleared the lower pantry — open the vault chute now!";
        s.paragonFlag   = "s6_vault_fed";
        s.renegadeFlag  = "s6_seed_skimmed";
        s.delayedEventId    = "s6_ev_forager_truce";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Six days ago a silt-collapse jammed the condensation pumps inside our deep Seed-Vault. Eight engineers "
            "are sealed below keeping the pre-Second-Empire wheat strains alive on stale water alone. Bring me 3x Dustwich "
            "to lower down the air-shaft — or convince Forager Mira to share the dry-cactus cache she stripped from the canyon.";
        s.giverActiveReminder =
            "Three Dustwiches will keep the vault engineers on their feet until the pumps clear. If your pack is empty, "
            "Forager Mira camps along the red-clay ridge just outside the reeds.";
        s.otherIntro =
            "Easy, stranger — I spotted you two dunes back. If Seed-Keeper Tomas sent you begging for my canyon rations, "
            "tell him my boots bled for every loaf and cactus-root in this sack. What's it worth to you?";
        s.paragonPitch =
            "Take 2,400 Cats plus permanent water-drawing rights at the Oasis cisterns — feed the vault crews and earn an ally.";
        s.renegadePitch =
            "Forget feeding Tomas's engineers for charity — let's sell half his heirloom seed packets to Heng spice merchants.";
        s.skillSuccessLine =
            "Outpace Mira across the canyon scree to a hidden wild-cactus hollow, splitting a fresh harvest cleanly for both camps.";
        s.climaxIntro =
            "The lift-rope came up empty and the pumps are humming again! Eight good engineers and a thousand years of "
            "rare seeds survived thanks to you. Pick your reward from the Vault Overseer's chest.";

        s.rewards = {
            MakeCatsReward("s6_c02_cats", "Seed-Vault Gratitude (5,200 Cats)",
                           "Trade silver from the Covenant's surplus grain coffers.",
                           5200, kFac, 14, 6, "s6_vault_fed"),
            MakeSkillReward("s6_c02_skill", "Canyon-Runner Stamina (+6 Athletics / +5 Toughness)",
                            "Train on the Oasis rim trails carrying heavy water-bladders.",
                            SKILL_ATHLETICS, 6.0f, SKILL_TOUGHNESS, 5.0f, kFac, 12, 4, "s6_vault_fed"),
            MakeRecruitReward("s6_c02_recruit", "Recruit Forager Mira",
                              "Impressed by your grit and fair dealing, Forager Mira joins your squad.",
                              "s6_forager_mira", kFac, 16, 8, "s6_vault_fed"),
            MakeForgeReward("s6_c02_forge", "Vault-Alloy Reinforcing (+0.16 Cut / +0.12 Blunt)",
                            "Strengthen your weapon shaft with salvaged hydroponic titanium (+1,400 Cats).",
                            0.16f, 0.12f, 1400, kFac, 12, "s6_vault_fed")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 3: The Leviathan Pearl Hunt (Relic Hunt vs Poacher Vask)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c03";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "The Leviathan Pearl Hunt";
        s.summary     = "Recover a bio-luminescent Leviathan Pearl from Poacher Vask on the salt flats so the Covenant can stabilize Emerald Oasis's deep water purifiers.";
        s.faction     = kFac;
        s.level       = 19;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 62;

        s.giverId     = "s6_hunter_korr";
        s.giverName   = "Harpooner Korr";
        s.giverRole   = "Veteran Leviathan Tracker";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s6_poacher_vask";
        s.otherName     = "Poacher Vask";
        s.otherRole     = "Ivory Syndicate Trophy-Hunter";
        s.otherFaction  = QuestFactionId::RedSandsCorsairs;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type  = ObjectiveType::AcquireQuestRelic;
        s.act1Title = "Claim the Luminous Leviathan Pearl";
        s.act1Obj   = "Track down Poacher Vask near Emerald Oasis and secure the Luminous Leviathan Pearl.";

        s.skillCheck    = SKILL_PERCEPTION;
        s.skillReq      = 25;
        s.skillTag      = "PERCEPTION";
        s.altSkillCheck = SKILL_CROSSBOWS;
        s.altSkillReq   = 24;
        s.altSkillTag   = "CROSSBOWS";
        s.bribeCats     = 3200;
        s.relicId       = "s6_leviathan_pearl";
        s.relicName     = "Luminous Leviathan Pearl";
        s.relicDesc     = "A fist-sized calcareous pearl humming with bio-mineral filtration properties.";
        s.paragonFlag   = "s6_pearl_secured";
        s.renegadeFlag  = "s6_vask_pact";
        s.delayedEventId    = "s6_ev_poacher_ambush";
        s.delayedEventHours = 7.0f;

        s.giverPitch =
            "Listen to the low thunder in the ground — a bull Leviathan walked the southern flats last dusk and shed "
            "a luminous pearl in the salt basin. Crushed into our aquifer filters, one pearl purifies a million gallons. "
            "Problem is, Poacher Vask's corsair crew beat me to the carcass and aims to hawk it as a noble bauble!";
        s.giverActiveReminder =
            "Poacher Vask is perched above the bleached ribcage with a heavy eagle-crossbow. Spot his blind-ridge, "
            "out-shoot him, or buy the pearl before his skiff hauls it north.";
        s.otherIntro =
            "Freeze right there, dirt-crawler! One more step toward these Leviathan bones and my bolt pins your kneecap "
            "to the salt-crust. Harpooner Korr wants my pearl? Tell the Covenant to fight a four-story beast themselves!";
        s.paragonPitch =
            "Take 3,200 Cats for your trouble and leave the pearl for the oasis wells — even corsairs need clean water on the road.";
        s.renegadePitch =
            "Keep the pearl's outer shell for Korr — sell me the dense core and we'll split what Catun jewelers pay for it.";
        s.skillSuccessLine =
            "Read the wind-dust off the salt ridge, spot Vask's decoy lookout, and snatch the glowing pearl right from his saddlebag.";
        s.climaxIntro =
            "Look at that pale emerald sheen — pure mineral resonance! Our water-filters will run sweet for ten harvests "
            "off this single pearl. Pick your trophy from the trackers' hall, hunter.";

        s.rewards = {
            MakeCatsReward("s6_c03_cats", "Leviathan Bounty (6,800 Cats)",
                           "Hunter's share paid from the Emerald Oasis water-guild reserve.",
                           6800, kFac, 14, 4, "s6_pearl_secured"),
            MakeSkillReward("s6_c03_skill", "Giant-Tracker's Eye (+7 Crossbows / +7 Perception)",
                            "Harpooner Korr drills you in long-range windage and titan weak-point spotting.",
                            SKILL_CROSSBOWS, 7.0f, SKILL_PERCEPTION, 7.0f, kFac, 14, 5, "s6_pearl_secured"),
            MakeRelicReward("s6_c03_relic", "Leviathan Resonance Charm",
                            "A carved bone-and-pearl talisman that calms pack beasts and marks you as a true hunter.",
                            "s6_leviathan_scale_charm", "Leviathan Resonance Charm", kFac, 16, "s6_pearl_secured"),
            MakeForgeReward("s6_c03_forge", "Leviathan-Bone Balance (+0.22 Cut / +0.14 Blunt)",
                            "Inlay your weapon grip with dense titan bone for crushing follow-through (+1,900 Cats).",
                            0.22f, 0.14f, 1900, kFac, 12, "s6_pearl_secured")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 4: Spear of the Reed-Warden (Polearm Warden Honor Duel + Recruit!)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c04";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Spear of the Reed-Warden";
        s.summary     = "Test your steel against Warden Kael in a traditional Oasis Polearm Honor Duel to earn access to the Covenant's inner terraces.";
        s.faction     = kFac;
        s.level       = 22;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 63;

        s.giverId     = "s6_elder_sora";
        s.giverName   = "Elder Sora";
        s.giverRole   = "High Botanist of the Reed-Ring";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s6_warden_kael";
        s.otherName       = "Warden Kael";
        s.otherRole       = "Oasis Polearm Champion";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherCanRecruit = true;

        s.act1Type  = ObjectiveType::WinDuel;
        s.act1Title = "Defeat Warden Kael in a Polearm Honor Duel";
        s.act1Obj   = "Best Oasis Polearm Champion Warden Kael in a 1-on-1 duel in Emerald Oasis.";

        s.skillCheck    = SKILL_POLEARMS;
        s.skillReq      = 28;
        s.skillTag      = "POLEARMS";
        s.altSkillCheck = SKILL_MELEE_DEFENCE;
        s.altSkillReq   = 26;
        s.altSkillTag   = "MELEE DEFENCE";
        s.bribeCats     = 3500;
        s.paragonFlag   = "s6_kael_honored";
        s.renegadeFlag  = "s6_kael_humiliated";
        s.delayedEventId    = "s6_ev_warden_challenge";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Every oasis that forgets how to fight becomes a slaver's watering-hole within a season. Before the Reed-Ring "
            "grants you full Covenant trust, our Polearm Champion Warden Kael asks to measure your discipline on the sand-ring. "
            "Meet his naginata with honor, and the terraces open to you.";
        s.giverActiveReminder =
            "Warden Kael stands beside the lily-pool with his ash-shaft polearm drawn. Beat him cleanly in a 1v1 honor duel "
            "or demonstrate reach control worthy of the Reed-Ring.";
        s.otherIntro =
            "Step onto the wet sand, challenger. Three summers ago I broke a cannibal war-pack at this very bridge with "
            "nothing but seven feet of ashwood and tempered steel. Raise your guard — let's see if you bend like reeds or snap.";
        s.paragonPitch =
            "Contribute 3,500 Cats to the Oasis Watch armory for new armor plates and settle the rite with a respectful bow.";
        s.renegadePitch =
            "Kick wet grit into Kael's eyes during the salute and hammer his ribs before he can set his footing.";
        s.skillSuccessLine =
            "Step inside Kael's long-arc sweep, bind his ashwood shaft at the balance point, and disarm him in one fluid turn.";
        s.climaxIntro =
            "Even Elder Sora applauded from the bridge! Few outsiders keep their footing against Kael's reach. "
            "You walk as a sworn friend of the Reed-Ring now — claim your reward.";

        s.rewards = {
            MakeCatsReward("s6_c04_cats", "Reed-Ring Honor Purse (7,500 Cats)",
                           "Ceremonial silver bestowed upon champions of the Oasis ring.",
                           7500, kFac, 15, 5, "s6_kael_honored"),
            MakeSkillReward("s6_c04_skill", "Reed-Warden Reach Drills (+8 Polearms / +6 Melee Defence)",
                            "Warden Kael drills you in sweeping perimeter control and shaft parries.",
                            SKILL_POLEARMS, 8.0f, SKILL_MELEE_DEFENCE, 6.0f, kFac, 15, 6, "s6_kael_honored"),
            MakeRecruitReward("s6_c04_recruit", "Recruit Warden Kael",
                              "Eager to guard the frontier at your side, Warden Kael pledges his polearm to your squad.",
                              "s6_warden_kael", kFac, 18, 10, "s6_kael_honored"),
            MakeForgeReward("s6_c04_forge", "Ash-Tempered Edge (+0.26 Cut / +0.10 Blunt)",
                            "Oasis smiths re-grind your weapon edge for sweeping beast-cleave (+2,100 Cats).",
                            0.26f, 0.10f, 2100, kFac, 12, "s6_kael_honored")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 5: Chains in the Conservatory (Enslaved Botanist Rescue — 18h Deadline!)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c05";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Chains in the Conservatory";
        s.summary     = "Rescue enslaved mycologist Botanist Ezra from slaver cages on the canyon rim within 18 hours before his frost-lotus knowledge is lost forever.";
        s.faction     = kFac;
        s.level       = 24;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 64;

        s.giverId     = "s6_matron_yara";
        s.giverName   = "Matron Yara";
        s.giverRole   = "Covenant Seed-Archivist";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s6_botanist_ezra";
        s.otherName       = "Botanist Ezra";
        s.otherRole       = "Enslaved Mycologist";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive  = true;
        s.otherCanRecruit = true;

        s.act1Type      = ObjectiveType::FreeSlave;
        s.act1Title     = "Free Botanist Ezra Within 18 Hours";
        s.act1Obj       = "Liberate Botanist Ezra from his canyon-rim slaver cage near Emerald Oasis before the 18-hour deadline runs out.";
        s.deadlineHours = 18.0f;
        s.timeoutText   = "Eighteen hours elapsed! The slaver overseers dragged Botanist Ezra onto the high road — intercept them directly before they vanish into the dunes!";

        s.skillCheck    = SKILL_LOCKPICKING;
        s.skillReq      = 26;
        s.skillTag      = "LOCKPICKING";
        s.altSkillCheck = SKILL_MEDIC;
        s.altSkillReq   = 26;
        s.altSkillTag   = "MEDIC";
        s.bribeCats     = 4000;
        s.relicId       = "s6_ezra_spores";
        s.relicName     = "Frost-Lotus Spore Ampoule";
        s.relicDesc     = "Chilled ceramic tube preserving Ezra's drought-resistant lotus cultures.";
        s.paragonFlag   = "s6_ezra_freed";
        s.renegadeFlag  = "s6_ezra_exploited";
        s.delayedEventId    = "s6_ev_slaver_reprisal";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Manhunters hit our outer spore-shed before dawn and dragged Botanist Ezra into a sun-cage up on the ridge! "
            "Ezra is the only living soul who knows the germination ratios for our frost-lotus medicine. Their chain-wagon "
            "leaves in 18 hours — bring him back alive before the heat breaks him!";
        s.giverActiveReminder =
            "Only 18 hours before the slaver wagon rolls! Pick Ezra's cage lock, fight the wardens off, or ransom his "
            "collar before the sun reaches high noon tomorrow.";
        s.otherIntro =
            "Water... please, just a mouthful — no, wait, you're wearing the Verdant knot! Matron Yara sent you! "
            "My frost-lotus ampoule is still buried beneath the sand in my left boot, and these shackles are biting to the bone.";
        s.paragonPitch =
            "Slap 4,000 Cats into the slaver captain's ledger to legally buy Ezra's freedom papers and shatter his chains on the spot.";
        s.renegadePitch =
            "Hand me the frost-lotus ampoule through the bars first, Ezra — I'll sell the formula to the highest bidder while you run.";
        s.skillSuccessLine =
            "Rake the corroded slaver padlock silent in two heartbeats, splint Ezra's bruised ankle, and slip down the reed-gulch.";
        s.climaxIntro =
            "Ezra is resting under shade-cloth with a bowl of broth, and the frost-lotus cultures survived the heat! "
            "You saved the future of our medicine-beds, friend. Choose your payment.";

        s.rewards = {
            MakeCatsReward("s6_c05_cats", "Conservatory Rescue Bounty (8,400 Cats)",
                           "Coin gathered from every apothecary and seed-tender in Emerald Oasis.",
                           8400, kFac, 16, 8, "s6_ezra_freed"),
            MakeSkillReward("s6_c05_skill", "Spore-Keeper's Craft (+8 Lockpicking / +7 Medic)",
                            "Combine nimble cage-breaking with Ezra's sterile field-healing methods.",
                            SKILL_LOCKPICKING, 8.0f, SKILL_MEDIC, 7.0f, kFac, 15, 8, "s6_ezra_freed"),
            MakeRecruitReward("s6_c05_recruit", "Recruit Botanist Ezra",
                              "Grateful for his life, Botanist Ezra joins your squad as a master medic and scholar.",
                              "s6_botanist_ezra", kFac, 20, 12, "s6_ezra_freed"),
            MakeRelicReward("s6_c05_relic", "Frost-Lotus Germination Codex",
                            "Illuminated botanical plates revealing rare medicinal compounds across Kenshi.",
                            "s6_germination_codex", "Frost-Lotus Germination Codex", kFac, 16, "s6_ezra_freed")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 6: Blight of the Sunken Marsh (Swamp Toxin Neutralization + Reactivity)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c06";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Blight of the Sunken Marsh";
        s.summary     = "Neutralize caustic swamp-refining runoff poisoning the Emerald Oasis tributary and shut down Swamp Syndicate dumper Dredger Husk.";
        s.faction     = kFac;
        s.level       = 26;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 65;

        s.giverId     = "s6_alchemist_riven";
        s.giverName   = "Alchemist Riven";
        s.giverRole   = "Swamp-Edge Bio-Chemist";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s6_dredger_husk";
        s.otherName     = "Dredger Husk";
        s.otherRole     = "Swamp Syndicate Slurry-Dumper";
        s.otherFaction  = QuestFactionId::SwampSyndicate;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type  = ObjectiveType::AcquireQuestRelic;
        s.act1Title = "Neutralize the Swamp Toxin Sluice";
        s.act1Obj   = "Confront Dredger Husk along the marsh tributary near Emerald Oasis and recover the Alchemical Blight Neutralizer.";

        s.skillCheck    = SKILL_SCIENCE;
        s.skillReq      = 30;
        s.skillTag      = "SCIENCE";
        s.altSkillCheck = SKILL_TOUGHNESS;
        s.altSkillReq   = 28;
        s.altSkillTag   = "TOUGHNESS";
        s.bribeCats     = 4500;
        s.relicId       = "s6_neutralizer_core";
        s.relicName     = "Alchemical Blight Neutralizer";
        s.relicDesc     = "Pressurized lime-and-kelp canister that precipitates swamp toxins out of standing water.";
        s.reactsToFlag  = "s6_pearl_secured";
        s.reactsToLine  = "[WORLD MEMORY] I already secured the Leviathan Pearl — one spoon of its powder neutralizes Husk's entire toxin vat!";
        s.paragonFlag   = "s6_blight_cleansed";
        s.renegadeFlag  = "s6_husk_bribed";
        s.delayedEventId    = "s6_ev_blight_bloom";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Dip a stick in the western reed-channel and watch the bark blacken in ten seconds. Swamp Syndicate "
            "hemp-boilers under Dredger Husk have been dumping caustic lye-slurry straight into our feeder creek! "
            "If that plume reaches the deep roots, Emerald Oasis turns to grey salt. Shut down Husk's sluice and neutralize the blight!";
        s.giverActiveReminder =
            "Dredger Husk operates his rusted copper pumps in the reed-mist west of the Oasis. Neutralize his slurry "
            "vats with chemistry, weather the fumes to smash the valves, or buy him off the creek for good.";
        s.otherIntro =
            "Cough — keep back from the green foam unless you like your lungs pickled! The Verdant Covenant thinks "
            "they own every drop of rain in this valley? Shark pays triple for refined hemp-oil, and the sludge has to go somewhere!";
        s.paragonPitch =
            "Take 4,500 Cats to haul your waste-barrels into the dead alkali sinkholes instead — keep the Oasis creek alive.";
        s.renegadePitch =
            "Keep dumping until the Covenant panics — split the emergency water-monopoly profits with me once their wells sour.";
        s.skillSuccessLine =
            "Balance the lye-acid valve with crushed lime-kelp catalyst, turning Husk's toxic runoff into inert white silt on the spot.";
        s.climaxIntro =
            "The western channel is running crystal clear again — fish are already darting under the lily pads! "
            "Better yet, we traced Husk's secret payments to a Heng Water-Baron. Claim your reward, purifier.";

        s.rewards = {
            MakeCatsReward("s6_c06_cats", "Purification Grant (9,600 Cats)",
                           "Clean trade silver awarded by the Oasis hydro-chemists.",
                           9600, kFac, 16, 6, "s6_blight_cleansed"),
            MakeSkillReward("s6_c06_skill", "Toxin-Hardened Alchemist (+8 Science / +8 Toughness)",
                            "Master caustic neutralization and build iron resilience against swamp miasma.",
                            SKILL_SCIENCE, 8.0f, SKILL_TOUGHNESS, 8.0f, kFac, 15, 6, "s6_blight_cleansed"),
            MakeRelicReward("s6_c06_relic", "Covenant Spore-Filter Seal",
                            "A master-crafted bio-charcoal canister prized by deep-swamp expeditions.",
                            "s6_spore_filter_mask", "Covenant Spore-Filter Seal", kFac, 16, "s6_blight_cleansed"),
            MakeForgeReward("s6_c06_forge", "Sludge-Tempered Finish (+0.28 Cut / +0.14 Blunt)",
                            "Oil-quench your blade in neutralized swamp-mineral bath for ruthless heft (+2,600 Cats).",
                            0.28f, 0.14f, 2600, kFac, 12, "s6_blight_cleansed")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 7: The Dawn Harvest Ritual (05:00-09:00 Window + 18h Deadline!)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c07";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "The Dawn Harvest Ritual";
        s.summary     = "Protect the rare 05:00-09:00 Dawn Harvest of the night-blooming agave within 18 hours from Blight-Raider Dax's incendiary saboteurs.";
        s.faction     = kFac;
        s.level       = 29;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 66;

        s.giverId     = "s6_cantor_faye";
        s.giverName   = "Dawn-Cantor Faye";
        s.giverRole   = "Solar-Dew Ritualist";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s6_raider_dax";
        s.otherName     = "Blight-Raider Dax";
        s.otherRole     = "Sun-Scorched Saboteur";
        s.otherFaction  = QuestFactionId::RedSandsCorsairs;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type      = ObjectiveType::WaitForTimeWindow;
        s.act1Title     = "Guard the 05:00-09:00 Dawn Harvest (18h Limit)";
        s.act1Obj       = "Intercept Blight-Raider Dax during the 05:00-09:00 Dawn Harvest window within 18 hours to secure the Chalice of Morning Dew.";
        s.windowStart   = 5;
        s.windowEnd     = 9;
        s.deadlineHours = 18.0f;
        s.timeoutText   = "The 18-hour bloom window collapsed! Blight-Raider Dax torched the outer agave ridge — stop him before he steals the last surviving nectar chalice!";

        s.skillCheck    = SKILL_SCIENCE;
        s.skillReq      = 32;
        s.skillTag      = "SCIENCE";
        s.altSkillCheck = SKILL_PERCEPTION;
        s.altSkillReq   = 30;
        s.altSkillTag   = "PERCEPTION";
        s.bribeCats     = 5200;
        s.relicId       = "s6_dawn_dew_chalice";
        s.relicName     = "Chalice of Morning Dew";
        s.relicDesc     = "Luminous golden agave nectar harvested at first light — heals deep cellular trauma.";
        s.reactsToFlag  = "s6_ezra_freed";
        s.reactsToLine  = "[WORLD MEMORY] Botanist Ezra's rescued notes doubled the early bloom — we can harvest right past Dax's ambush!";
        s.paragonFlag   = "s6_dawn_harvest_saved";
        s.renegadeFlag  = "s6_nectar_diverted";
        s.delayedEventId    = "s6_ev_raider_backlash";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Once a year, our silver-spined desert agave opens its petals ONLY between 05:00 and 09:00, weeping a "
            "golden dew that knits shattered bone. The bloom wilts forever in 18 hours — and our scouts spotted "
            "Blight-Raider Dax creeping into the dawn-mist with pitch-torches to burn the terrace! Guard the Dawn Harvest!";
        s.giverActiveReminder =
            "Remember the window: 05:00 to 09:00, and the bloom dies in 18 hours! Intercept Blight-Raider Dax before "
            "his spark hits the dry agave husks.";
        s.otherIntro =
            "Too slow, garden-dog! Look at that orange sunrise hitting the agave petals — one flick of my flint and "
            "the Verdant Covenant's precious miracle-harvest goes up in sweet-smelling smoke! Unless you've got a better offer?";
        s.paragonPitch =
            "Douse the pitch-torches and take 5,200 Cats — your raiders eat for a season, and the Dawn Harvest lives.";
        s.renegadePitch =
            "Don't burn it — bottle the golden nectar with me and we'll sell it to dying United Cities nobles for ten times Faye's price.";
        s.skillSuccessLine =
            "Drench the upwind brush with cold condensation mist to choke Dax's flint-sparks, then tap the full nectar chalice cleanly.";
        s.climaxIntro =
            "The Chalice of Morning Dew brims with living gold, and the sun rose over an unburned terrace! "
            "Bio-Sage Orion himself heard of your vigilance. Choose your reward from the Dawn-Cantor's sanctuary.";

        s.rewards = {
            MakeCatsReward("s6_c07_cats", "Dawn-Bloom Tithe (11,500 Cats)",
                           "Generous silver earned from the season's preserved agave elixir.",
                           11500, kFac, 16, 6, "s6_dawn_harvest_saved"),
            MakeSkillReward("s6_c07_skill", "Solar-Dew Mastery (+9 Science / +8 Perception)",
                            "Dawn-Cantor Faye teaches you photobiology and sharp sunrise-horizon scouting.",
                            SKILL_SCIENCE, 9.0f, SKILL_PERCEPTION, 8.0f, kFac, 16, 6, "s6_dawn_harvest_saved"),
            MakeRecruitReward("s6_c07_recruit", "Recruit Dawn-Cantor Faye",
                              "With the harvest safe, Dawn-Cantor Faye joins your squad as a master bio-alchemist.",
                              "s6_cantor_faye", kFac, 20, 10, "s6_dawn_harvest_saved"),
            MakeForgeReward("s6_c07_forge", "Sun-Gilded Edge (+0.30 Cut / +0.16 Blunt)",
                            "Infuse your weapon's temper with radiant agave resin (+3,000 Cats).",
                            0.30f, 0.16f, 3000, kFac, 14, "s6_dawn_harvest_saved")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 8: Dagger in the Aqueduct (Water-Baron Assassin/Saboteur Confrontation!)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c08";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Dagger in the Aqueduct";
        s.summary     = "Intercept Water-Baron assassin Verra the Salt-Blade in Emerald Oasis's nocturnal aqueducts (22:00-05:00) before she salts the artesian wellhead.";
        s.faction     = kFac;
        s.level       = 32;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 67;

        s.giverId     = "s6_steward_hal";
        s.giverName   = "Aqueduct Steward Hal";
        s.giverRole   = "Hydro-Gate Engineer";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s6_saboteur_verra";
        s.otherName     = "Verra the Salt-Blade";
        s.otherRole     = "Water-Baron's Assassin";
        s.otherFaction  = QuestFactionId::TradersGuild;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type    = ObjectiveType::AssassinateTarget;
        s.act1Title   = "Stop Verra the Salt-Blade in the Aqueduct";
        s.act1Obj     = "Confront Water-Baron assassin Verra the Salt-Blade in Emerald Oasis between 22:00 and 05:00.";
        s.windowStart = 22;
        s.windowEnd   = 5;

        s.skillCheck    = SKILL_ASSASSINATION;
        s.skillReq      = 34;
        s.skillTag      = "ASSASSINATION";
        s.altSkillCheck = SKILL_POLEARMS;
        s.altSkillReq   = 32;
        s.altSkillTag   = "POLEARMS";
        s.bribeCats     = 5800;
        s.relicId       = "s6_salt_orders";
        s.relicName     = "Water-Baron's Sabotage Writ";
        s.relicDesc     = "Sealed contract from Water-Baron Vok ordering the salting of Emerald Oasis's main spring.";
        s.reactsToFlag  = "saga6_c06_resolved";
        s.reactsToLine  = "[WORLD MEMORY] Tracing Husk's swamp payments already revealed Verra's hidden grate — spring the trap now!";
        s.paragonFlag   = "s6_aqueduct_saved";
        s.renegadeFlag  = "s6_verra_deal";
        s.delayedEventId    = "s6_ev_water_war";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "Someone pried the iron grating off Cistern Three last night and left rock-salt traces along the catwalk. "
            "A Heng Water-Baron hired Verra the Salt-Blade — a notorious well-poisoner and wetwork killer — to drop "
            "brine-charges into our artesian heart between 22:00 and 05:00. Stop her in the dark before the Oasis dies of thirst!";
        s.giverActiveReminder =
            "Verra moves when the sluice wheels slow between 22:00 and 05:00. Ambush her in the aqueduct shadows, "
            "pin her down with reach, or extract her patron's sabotage writ alive.";
        s.otherIntro =
            "Splash... soft boots on wet stone, not bad. Steward Hal finally hired someone who knows which end of a "
            "blade to hold. Water-Baron Vok wants this green little miracle dried into dust so every caravan buys his "
            "Heng well-water. Step aside, and I'll let you share the Baron's silver.";
        s.paragonPitch =
            "Take 5,800 Cats to walk away from Baron Vok's dirty contract and hand me the Sabotage Writ as proof.";
        s.renegadePitch =
            "Drop a half-charge to spook the elders, split Vok's bounty with me, and let's watch water prices triple overnight.";
        s.skillSuccessLine =
            "Drop behind Verra off the cistern arch, knock the salt-charge clear into dry stone, and subdue her with a silent nerve-lock.";
        s.climaxIntro =
            "The artesian wellhead is untouched, and Baron Vok's own Sabotage Writ is nailed to the council board! "
            "Now everyone knows who sits behind these raids. Claim your reward, guardian of the cisterns.";

        s.rewards = {
            MakeCatsReward("s6_c08_cats", "Aqueduct Defense Purse (13,500 Cats)",
                           "Emergency silver released by the Emerald Oasis water stewards.",
                           13500, kFac, 16, 6, "s6_aqueduct_saved"),
            MakeSkillReward("s6_c08_skill", "Cistern-Shadow Tactics (+9 Polearms / +8 Assassination)",
                            "Master tight-corridor reach strikes and nocturnal tunnel takedowns.",
                            SKILL_POLEARMS, 9.0f, SKILL_ASSASSINATION, 8.0f, kFac, 16, 4, "s6_aqueduct_saved"),
            MakeRelicReward("s6_c08_relic", "Artesian Sluice Master-Key",
                            "A bronze hydro-wheel key granting command over every hidden cistern in Emerald Oasis.",
                            "s6_aqueduct_key", "Artesian Sluice Master-Key", kFac, 18, "s6_aqueduct_saved"),
            MakeForgeReward("s6_c08_forge", "Salt-Bane Quench (+0.34 Cut / +0.16 Blunt)",
                            "Cold-quench your weapon in pure artesian mineral water for wicked bite (+3,600 Cats).",
                            0.34f, 0.16f, 3600, kFac, 14, "s6_aqueduct_saved")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 9: Trial of the Iron-Root (Leviathan-Slayer Honor Duel + Recruit!)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c09";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Trial of the Iron-Root";
        s.summary     = "Face Leviathan-Slayer Thorne the Iron-Root in a high-tier honor duel beneath the ancient banyan roots to earn the Covenant's supreme war-trust.";
        s.faction     = kFac;
        s.level       = 35;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 68;

        s.giverId     = "s6_sage_orion";
        s.giverName   = "Bio-Sage Orion";
        s.giverRole   = "Keeper of the Deep Aquifer";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s6_champion_thorne";
        s.otherName       = "Thorne the Iron-Root";
        s.otherRole       = "Leviathan-Slayer Sentinel";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherCanRecruit = true;

        s.act1Type  = ObjectiveType::WinDuel;
        s.act1Title = "Best Thorne the Iron-Root in Combat";
        s.act1Obj   = "Defeat Leviathan-Slayer Thorne the Iron-Root in a live honor duel beneath the Emerald Oasis banyan.";

        s.skillCheck    = SKILL_POLEARMS;
        s.skillReq      = 38;
        s.skillTag      = "POLEARMS";
        s.altSkillCheck = SKILL_TOUGHNESS;
        s.altSkillReq   = 36;
        s.altSkillTag   = "TOUGHNESS";
        s.bribeCats     = 6500;
        s.reactsToFlag  = "saga6_c07_resolved";
        s.reactsToLine  = "[WORLD MEMORY] Saving the Dawn Harvest already proved my mettle to the elders — invoke the Iron-Root Accord!";
        s.paragonFlag   = "s6_thorne_sworn";
        s.renegadeFlag  = "s6_thorne_broken";
        s.delayedEventId    = "s6_ev_ironroot_oath";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Water-Baron Vok's war-caravan is massing beyond the salt ridge, and Oasis Ranger Sylva needs a war-leader "
            "the whole Covenant will follow without hesitation. Before we place the Heart-Seed in your hands, face "
            "Thorne the Iron-Root — the hunter who brought down a coastal Leviathan alone — beneath the ancient banyan.";
        s.giverActiveReminder =
            "Thorne waits where the banyan roots drink straight from the emerald pool. Stand your ground against his "
            "iron-shod halberd in a 1-on-1 duel and earn the sentinel's salute.";
        s.otherIntro =
            "So you're the wanderer who saved our seeds, purged our water, and stood watch at dawn. Good deeds earn "
            "bread, friend — only unbreakable spine earns command when Baron Vok's samurai charge. Draw steel and strike!";
        s.paragonPitch =
            "Endow the Sentinel Forge with 6,500 Cats to arm every oasis militia-fighter and let our blades strike Baron Vok instead.";
        s.renegadePitch =
            "Feint a yield and crack Thorne's knee-joint with a low sweep — let the Covenant fear your ruthlessness.";
        s.skillSuccessLine =
            "Absorb Thorne's thunderous overhead halberd blow on your guard, turn his momentum into the banyan trunk, and hold your point to his throat.";
        s.climaxIntro =
            "Thorne lowered his halberd and knelt in the emerald shallows — the first time in twenty years! "
            "Ranger Sylva is waiting at the main gate; the final battle for Emerald Oasis begins now. Claim your prize.";

        s.rewards = {
            MakeCatsReward("s6_c09_cats", "Sentinel War-Chest (15,500 Cats)",
                           "Ancient silver reserves unlocked by Bio-Sage Orion for the coming siege.",
                           15500, kFac, 18, 6, "s6_thorne_sworn"),
            MakeSkillReward("s6_c09_skill", "Iron-Root Resilience (+10 Polearms / +9 Toughness)",
                            "Train beside Thorne in Leviathan-breaker footwork and bone-hardening grit.",
                            SKILL_POLEARMS, 10.0f, SKILL_TOUGHNESS, 9.0f, kFac, 18, 8, "s6_thorne_sworn"),
            MakeRecruitReward("s6_c09_recruit", "Recruit Thorne the Iron-Root",
                              "Sworn by the banyan roots, the legendary Leviathan-Slayer joins your squad!",
                              "s6_champion_thorne", kFac, 22, 12, "s6_thorne_sworn"),
            MakeForgeReward("s6_c09_forge", "Iron-Root Halberd Temper (+0.38 Cut / +0.18 Blunt)",
                            "Hammer-fold your blade with Leviathan-slayer steel (+4,200 Cats).",
                            0.38f, 0.18f, 4200, kFac, 16, "s6_thorne_sworn")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 10 (CLIMAX): Heart of Emerald Oasis!
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga6_c10";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = "emerald_oasis";
        s.title       = "Heart of Emerald Oasis";
        s.summary     = "Confront Imperial Water-Baron Vok at the gates of Emerald Oasis to break his aquifer siege and claim the Heart of the Verdant Covenant.";
        s.faction     = kFac;
        s.level       = 38;
        s.townPos     = kPosEmeraldOasis;
        s.ringIdx     = 69;

        s.giverId     = "s6_ranger_sylva";
        s.giverName   = "Oasis Ranger Sylva";
        s.giverRole   = "Voice of the Verdant Covenant";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s6_baron_vok";
        s.otherName     = "Water-Baron Vok";
        s.otherRole     = "Imperial Aquifer Conqueror";
        s.otherFaction  = QuestFactionId::TradersGuild;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type  = ObjectiveType::AssassinateTarget;
        s.act1Title = "Break Water-Baron Vok's Aquifer Siege";
        s.act1Obj   = "Confront and defeat Water-Baron Vok outside Emerald Oasis to secure the Heart-Seed and save the sanctuary.";

        s.skillCheck    = SKILL_POLEARMS;
        s.skillReq      = 42;
        s.skillTag      = "POLEARMS";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq   = 40;
        s.altSkillTag   = "SCIENCE";
        s.bribeCats     = 8500;
        s.relicId       = "s6_emerald_heart_seed";
        s.relicName     = "Heart-Seed of Emerald Oasis";
        s.relicDesc     = "A glowing emerald bio-crystal core that sustains the oasis's self-renewing aquifer.";
        s.reactsToFlag  = "saga6_c08_resolved";
        s.reactsToLine  = "[WORLD MEMORY] Stopping Verra's aqueduct sabotage exposed Vok's illegal writ — his own mercs are already wavering!";
        s.paragonFlag   = "s6_oasis_free";
        s.renegadeFlag  = "s6_oasis_tribute";
        s.delayedEventId    = "s6_ev_oasis_bloom";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "Look past the palm canopy — dust-plumes across the whole eastern horizon. Water-Baron Vok came in person "
            "with armored guild levies and steam-pumps to drain our aquifer dry and sell Emerald Oasis back to the desert "
            "one cup at a time. Ride out, break Vok's command, and the Heart of Emerald Oasis is yours to steward forever!";
        s.giverActiveReminder =
            "Baron Vok directs the siege from his shaded palanquin above the salt-ditch. Shatter his guard with polearm "
            "fury, sabotage his pressure-pumps with pure science, or force a bloodless charter retreat.";
        s.otherIntro =
            "Look at this green folly — fresh water wasted on ragged botanists and runaway slaves! I am Water-Baron Vok, "
            "and by sunset my pumps will suck this valley bone-dry. Kneel and become my warden, drifter, or feed the palms!";
        s.paragonPitch =
            "Post an 8,500 Cat trade-charter settlement guaranteeing permanent free-aquifer autonomy and send Vok's levies home peacefully.";
        s.renegadePitch =
            "Hand me the siege purse and turn your steam-pumps over to my banner — the Oasis pays tribute to ME now, not Heng!";
        s.skillSuccessLine =
            "Vault the siege barricade, cleave Vok's gilded standard in two with a single sweeping arc, and level your tip at his throat.";
        s.climaxIntro =
            "The siege-drums are silent, Baron Vok's banners lie trampled in the reeds, and the great spring surges "
            "brighter than ever! You are the savior of Emerald Oasis, champion. Claim your grand reward — the sanctuary deed "
            "itself, my bow and spear in your squad, grandmaster Medic & Polearm doctrine, or our ultimate Master-Forge!";

        s.rewards = {
            MakeDeedReward("s6_c10_deed", "Claim the Emerald Oasis Sanctuary Deed",
                           "Take direct building ownership & sovereign stewardship of Emerald Oasis under your banner!",
                           "emerald_oasis", 18000, kFac, 25, 14, "s6_emerald_oasis_claimed"),
            MakeRecruitReward("s6_c10_recruit", "Recruit Oasis Ranger Sylva",
                              "Oasis Ranger Sylva pledges her seasoned spear and frontier wisdom to your squad.",
                              "s6_ranger_sylva", kFac, 25, 14, "s6_sylva_recruited"),
            MakeSkillReward("s6_c10_skill", "Covenant Grandmastery (+12 Medic / +12 Polearms)",
                            "Receive the Verdant Covenant's supreme bio-alchemical medical, science & polearm doctrine.",
                            SKILL_MEDIC, 12.0f, SKILL_POLEARMS, 12.0f, kFac, 24, 10, "s6_verdant_grandmaster"),
            MakeForgeReward("s6_c10_forge", "Heart-Seed Master-Forge (+0.55 Cut / +0.25 Blunt)",
                            "Bio-alchemists re-forge your weapon with Leviathan-pearl & Heart-Seed resonance (+8,000 Cats).",
                            0.55f, 0.25f, 8000, kFac, 22, "s6_master_forged")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
