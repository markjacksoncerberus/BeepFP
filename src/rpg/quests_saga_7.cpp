#include "rpg/quest_builder_helpers.h"

namespace bfp {

void PopulateSaga7_Borderlands(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;
    const std::string kSaga = "Borderlands & Shatterglass";
    const QuestFactionId kFac = QuestFactionId::BorderFreeholders;

    // ------------------------------------------------------------------------
    // Chain 1: Frontier Sheriff Bounty — Rattler Kade & the Water-Well Ledger
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c01";
        s.sagaName = kSaga;
        s.regionName = "Shatterglass Crossing";
        s.title = "Tin Star at Shatterglass";
        s.summary = "Deputy Corvin Hale needs a drifter with steady iron to hunt down Rattler Kade and recover the Crossing's stolen water-well escrow ledger.";
        s.faction = kFac;
        s.level = 12;
        s.townPos = kPosShatterglassCross;
        s.ringIdx = 70;

        s.giverId = "s7_deputy_hale";
        s.giverName = "Deputy Corvin Hale";
        s.giverRole = "Border Freeholders Deputy";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_rattler_kade";
        s.otherName = "Rattler Kade";
        s.otherRole = "Glass-Road Highwayman";
        s.otherFaction = QuestFactionId::RedSandsCorsairs;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::AssassinateTarget;
        s.act1Title = "Track Rattler Kade to the Dry Wash";
        s.act1Obj = "Confront Rattler Kade outside Shatterglass Crossing and recover the stolen water-well ledger.";
        s.skillCheck = SKILL_PERCEPTION;
        s.skillReq = 18;
        s.skillTag = "PERCEPTION";
        s.altSkillCheck = SKILL_CROSSBOWS;
        s.altSkillReq = 20;
        s.altSkillTag = "CROSSBOWS";
        s.bribeCats = 1800;

        s.relicId = "s7_well_ledger";
        s.relicName = "Shatterglass Water-Well Ledger";
        s.relicDesc = "Oilskin deed-book recording every shared pump-turn and escrow Cat owed to Shatterglass Crossing's homesteaders.";
        s.paragonFlag = "s7_kade_spared";
        s.renegadeFlag = "s7_kade_cut_in";
        s.delayedEventId = "s7_ev_road_gang_reprisal";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "\"You look like someone who knows which end of a bolt spits first. Last night Rattler Kade busted our "
            "pump-house lock and rode off with the Crossing's water-well ledger. Without those tallies, the Guild "
            "taxmen will claim our wells defaulted by sundown. Bring Kade's iron—or his apology—back to my desk.\"";
        s.giverActiveReminder =
            "\"Kade holes up in the alkali wash east of the glass flats. Watch the windward ridge—he strings wire "
            "and rusted tin across the trail so he hears boots half a click out.\"";
        s.otherIntro =
            "Rattler Kade leans against a sun-bleached wagon wheel, thumbs hooked behind a notched crossbow belt. "
            "\"Hale sent a stranger to die over paper? That ledger's worth twice what the Freeholders pay in dry "
            "water. Walk back to town, or show me why you're still breathing in the Border Zone.\"";
        s.skillSuccessLine =
            "\"You buried two glass-wire trip-cords ten paces left and a blind spotter behind that sandstone lip. "
            "Drop the ledger before I cut your string from here.\"";
        s.paragonPitch =
            "\"Take 1,800 Cats as road-passage, leave the ledger intact, and ride south of the Border Zone before Hale's posse catches up.\"";
        s.renegadePitch =
            "\"Keep the Guild's bid warm—split the water-rights payout with me and I'll tell Hale the wash swallowed the book.\"";
        s.climaxIntro =
            "Deputy Hale sets his battered tin star beside the recovered ledger and exhales a cloud of red dust. "
            "\"The wells stay in Freeholder hands another season. Name your cut, drifter—Shatterglass pays its debts.\"";

        s.rewards = {
            MakeCatsReward("s7_c01_cats", "4,500 Cats Frontier Bounty",
                           "Cold Cats straight from the Shatterglass pump-house strongbox.",
                           4500, kFac, 12, 4, "s7_c01_paid"),
            MakeSkillReward("s7_c01_skill", "Deputy's Range Drill (+5 Perception, +5 Crossbows)",
                            "Hale walks you through Borderland sightlines, heat-haze compensation, and fast bolt draws.",
                            SKILL_PERCEPTION, 5.0f, SKILL_CROSSBOWS, 5.0f, kFac, 14, 6),
            MakeForgeReward("s7_c01_forge", "Glass-Grit Edge Honing (+0.12 Cut, +0.08 Blunt)",
                            "Shatterglass smiths dress your weapon with pulverized volcanic glass and hand over 1,200 Cats.",
                            0.12f, 0.08f, 1200, kFac, 10),
            MakeRelicReward("s7_c01_relic", "Freeholder Deputy's Tin Star",
                            "A dented frontier star stamped at Shatterglass Crossing—recognized by honest drifters from Squin to Mourn.",
                            "s7_tin_star", "Freeholder Deputy's Tin Star", kFac, 16, "s7_deputy_badge")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 2: Hub Reconstruction Supply Turn-In (3x Iron Plates) + Reactivity
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c02";
        s.sagaName = kSaga;
        s.regionName = "The Hub";
        s.title = "Iron for the Broken Hub";
        s.summary = "Foreman Maren Pike is rebuilding The Hub's ruined gatehouse with 3x Iron Plates while Scrap-Broker Selt tries to corner the border metal market.";
        s.faction = kFac;
        s.level = 14;
        s.townPos = kPosHub;
        s.ringIdx = 71;

        s.giverId = "s7_foreman_maren";
        s.giverName = "Foreman Maren Pike";
        s.giverRole = "Hub Reconstruction Architect";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_broker_selt";
        s.otherName = "Scrap-Broker Selt";
        s.otherRole = "Guild Salvage Speculator";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker = NpcMarkerKind::RelicBroker;

        s.act1Type = ObjectiveType::TurnInItems;
        s.act1Title = "Deliver 3x Iron Plates or Break Selt's Corner";
        s.act1Obj = "Bring 3x Iron Plates to Foreman Maren Pike in The Hub, or confront Scrap-Broker Selt over his hoarded salvage.";
        s.turnInItem = "Iron Plates";
        s.turnInCount = 3;
        s.skillCheck = SKILL_WEAPON_SMITH;
        s.skillReq = 20;
        s.skillTag = "WEAPON SMITHING";
        s.altSkillCheck = SKILL_THIEVING;
        s.altSkillReq = 22;
        s.altSkillTag = "THIEVING";
        s.bribeCats = 2200;

        s.relicId = "s7_hub_blueprints";
        s.relicName = "Hub Gatehouse Structural Blueprints";
        s.relicDesc = "Charcoal-drafted truss plans for turning The Hub's broken wall into a defensible Freeholder crossroads.";
        s.reactsToFlag = "saga7_c01_resolved";
        s.reactsToLine = "\"Deputy Hale's water-well ledger is back in Freeholder hands—the Crossing's haulers already pledged iron to your crew.\"";
        s.paragonFlag = "s7_hub_gate_rebuilt";
        s.renegadeFlag = "s7_hub_selt_monopoly";
        s.delayedEventId = "s7_ev_hub_tax_riot";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "\"Ten years of rubble and everyone calls The Hub a corpse. Not on my watch. Give me three solid Iron "
            "Plates for the gate-hinges and this town shuts its doors on Dust Bandits for good. Problem is, "
            "Scrap-Broker Selt bought every scrap-cart on the road and doubled the price overnight.\"";
        s.giverActiveReminder =
            "\"Haul me 3x Iron Plates—clean metal, not slag—or lean on Selt down by the burned bar until he releases "
            "the timber and plate crates he locked under Guild wax.\"";
        s.otherIntro =
            "Scrap-Broker Selt taps a brass abacus against a stack of chained iron sheets. \"Supply and demand, "
            "drifter. The Hub stays broken until someone pays Traders Guild rates. Unless you brought heavy silver "
            "or a sharper argument than Maren's hammer.\"";
        s.skillSuccessLine =
            "\"Half those stamped 'Guild-grade' bars are brittle pig-iron slag. One public hammer-test and your "
            "merchant license goes up in smoke—hand over the clean plates now.\"";
        s.paragonPitch =
            "\"Here's 2,200 Cats at fair wholesale. Release the Hub's iron plates and sign the open-road charter.\"";
        s.renegadePitch =
            "\"Keep squeezing Maren. Cut me in on the toll-gate monopoly and I'll make sure her supply runners vanish.\"";
        s.climaxIntro =
            "Foreman Maren wipes forge-soot across her cheek as the new iron crossbeams winch upright over The Hub's "
            "broken archway. \"First real gate this town has seen in a decade. Pick how you want to be remembered.\"";

        s.rewards = {
            MakeCatsReward("s7_c02_cats", "5,200 Cats Builder's Share",
                           "Collected from grateful Hub bar-keepers and independent trade-masters.",
                           5200, kFac, 14, 6),
            MakeSkillReward("s7_c02_skill", "Mason's Conditioning (+5 Strength, +6 Armour Smithing)",
                            "Maren teaches you load-bearing rivets, iron-plate quenching, and heavy-frame posture.",
                            SKILL_STRENGTH, 5.0f, SKILL_ARMOUR_SMITH, 6.0f, kFac, 14, 6),
            MakeForgeReward("s7_c02_forge", "Hub Anvil Reinforcement (+0.15 Cut, +0.15 Blunt)",
                            "Maren reforges your tang and guard at the new gatehouse hearth plus 1,500 Cats.",
                            0.15f, 0.15f, 1500, kFac, 12),
            MakeRecruitReward("s7_c02_recruit", "Recruit Foreman Maren Pike",
                              "Maren hands the trowel to her apprentices and joins your squad as a master frontier engineer.",
                              "s7_foreman_maren", kFac, 18, 10, "s7_recruited_maren")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 3: Dust Bandit Warlord Honor Duel — Garr Ironjaw
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c03";
        s.sagaName = kSaga;
        s.regionName = "Shatterglass Crossing";
        s.title = "High Noon for the Dust King's Bastard";
        s.summary = "Dust Bandit warlord Garr Ironjaw staked his banner in the Crossing yard and challenged Shatterglass to single combat for road-toll dominion.";
        s.faction = kFac;
        s.level = 18;
        s.townPos = kPosShatterglassCross;
        s.ringIdx = 72;

        s.giverId = "s7_watch_bram";
        s.giverName = "Watch-Captain Bramwell";
        s.giverRole = "Shatterglass Toll Warden";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_warlord_garr";
        s.otherName = "Warlord Garr Ironjaw";
        s.otherRole = "Dust-Crown Marauder";
        s.otherFaction = QuestFactionId::RedSandsCorsairs;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Answer Garr Ironjaw's Sunlit Duel";
        s.act1Obj = "Defeat Dust Bandit warlord Garr Ironjaw in a 1-on-1 frontier honor duel at Shatterglass Crossing.";
        s.skillCheck = SKILL_SABRES;
        s.skillReq = 24;
        s.skillTag = "SABRES";
        s.altSkillCheck = SKILL_MELEE_DEFENCE;
        s.altSkillReq = 24;
        s.altSkillTag = "MELEE DEFENCE";
        s.bribeCats = 3000;

        s.relicId = "s7_dust_medallion";
        s.relicName = "Ironjaw's Sand-Crown Medallion";
        s.relicDesc = "Hammered brass outlaw token that Dust Bandit outriders recognize along every Border Zone canyon.";
        s.paragonFlag = "s7_garr_oathbound";
        s.renegadeFlag = "s7_garr_toll_split";
        s.delayedEventId = "s7_ev_dust_raiders_push";
        s.delayedEventHours = 9.0f;

        s.giverPitch =
            "\"Hear that iron bell banging outside the fence? That's Garr Ironjaw—broke away from the Dust King's "
            "tower with forty hungry blades. He offered old desert law: one champion steps into the glass circle at "
            "high sun, winner takes the crossing tolls. My knee took a bolt last winter. Step in for us.\"";
        s.giverActiveReminder =
            "\"Garr's waiting in the shattered-glass yard with a notched Horse Chopper. Don't let him crowd your "
            "left flank—he feints low and hacks for the collar.\"";
        s.otherIntro =
            "Warlord Garr Ironjaw spits red grit onto his boots and raises a scarred sabre toward the scorching sun. "
            "\"So Bramwell hired a stray dog to bleed in his boots! Good. No crossbows, no ambush—just steel and "
            "the glass beneath our heels. Show the Borderlands whose road this is!\"";
        s.skillSuccessLine =
            "\"Your right wrist drops half an inch before every cut—you learned under the old Dust King, and you "
            "never fixed the habit. Drop the blade before I take your fingers.\"";
        s.paragonPitch =
            "\"Take 3,000 Cats as blood-truce silver, swear off raiding Shatterglass caravans, and keep your crew's heads.\"";
        s.renegadePitch =
            "\"Why bleed for Bramwell? Let's split the Shatterglass toll-gate fifty-fifty and bleed every Guild pack-bull that rolls through.\"";
        s.climaxIntro =
            "Watch-Captain Bramwell lets out a bark of laughter as Garr's raiders pack their tents and pull back "
            "beyond the ridge. \"Half the Border Zone saw that stand. Shatterglass owes you more than copper.\"";

        s.rewards = {
            MakeCatsReward("s7_c03_cats", "6,800 Cats Duel Wager Purse",
                           "Every drifter on the wooden boardwalk bet on you—and Bramwell collected the pot.",
                           6800, kFac, 15, 5),
            MakeSkillReward("s7_c03_skill", "Sand-Circle Blade Mastery (+7 Sabres, +6 Melee Defence)",
                            "Bramwell drills you in frontier counter-cuts and wide-stance desert parries.",
                            SKILL_SABRES, 7.0f, SKILL_MELEE_DEFENCE, 6.0f, kFac, 15, 6),
            MakeForgeReward("s7_c03_forge", "Ironjaw Steel Re-Temper (+0.20 Cut, +0.10 Blunt)",
                            "Quenched in alkaline spring water with a weighted pommel, plus 1,800 Cats.",
                            0.20f, 0.10f, 1800, kFac, 12),
            MakeRecruitReward("s7_c03_recruit", "Recruit Warlord Garr Ironjaw",
                              "Respecting strength above all else, Garr bends the knee and swears his blade to your banner.",
                              "s7_warlord_garr", kFac, 18, 8, "s7_recruited_garr")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 4: Midnight Caravan Ambush (22:00-05:00 Night Window + 16h Deadline!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c04";
        s.sagaName = kSaga;
        s.regionName = "Shatterglass Crossing";
        s.title = "Midnight Caravan Ambush";
        s.summary = "Smuggler tactician Cinder-Eyes Dax has rigged a midnight ambush against the Freeholders' grain convoy—intercept him between 22:00 and 05:00 before the 16-hour deadline expires!";
        s.faction = kFac;
        s.level = 20;
        s.townPos = kPosShatterglassCross;
        s.ringIdx = 73;

        s.giverId = "s7_caravan_tessa";
        s.giverName = "Caravan-Master Tessa Vane";
        s.giverRole = "Borderlands Freight Captain";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_ambusher_dax";
        s.otherName = "Cinder-Eyes Dax";
        s.otherRole = "Midnight Ambush Coordinator";
        s.otherFaction = QuestFactionId::SwampSyndicate;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::WaitForTimeWindow;
        s.act1Title = "Intercept Dax During Midnight Window (22:00-05:00)";
        s.act1Obj = "Move out between 22:00 and 05:00 within 16 hours to dismantle Cinder-Eyes Dax's caravan ambush outside Shatterglass Crossing.";
        s.windowStart = 22;
        s.windowEnd = 5;
        s.deadlineHours = 16.0f;
        s.timeoutText = "Dawn broke before Dax's ambush was cleared! Wrecked pack-bulls litter the canyon — hunt Dax down in the smoke.";

        s.skillCheck = SKILL_STEALTH;
        s.skillReq = 26;
        s.skillTag = "STEALTH";
        s.altSkillCheck = SKILL_ASSASSINATION;
        s.altSkillReq = 25;
        s.altSkillTag = "ASSASSINATION";
        s.bribeCats = 3400;

        s.relicId = "s7_ambush_flare";
        s.relicName = "Syndicate Midnight Signal-Flare";
        s.relicDesc = "Copper-cased green phosphorus flare used by Swamp Syndicate highwaymen to coordinate night raids.";
        s.paragonFlag = "s7_caravan_saved";
        s.renegadeFlag = "s7_caravan_plundered";
        s.delayedEventId = "s7_ev_syndicate_hit_squad";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "\"Listen close—we've got sixteen hours before my grain-and-salt pack-bulls hit the red-shale narrows. "
            "My scout overheard Cinder-Eyes Dax bragging he'll drop lanterns across the pass between 22:00 and 05:00 "
            "tonight. Hit his blind before the bell-bull enters the gorge, or Shatterglass starves this month.\"";
        s.giverActiveReminder =
            "\"Remember the clock: 16 hours total, and Dax only sets his ridge spotters in the 22:00 to 05:00 dark "
            "window. Slip up under starlight and break his ambush cold.\"";
        s.otherIntro =
            "Cinder-Eyes Dax crouches behind a shuttered blue lantern, eyes glinting like coals beneath his desert "
            "scarf. \"Well, well—Tessa sent a night-crawler ahead of the bells. My boys have crossbows zeroed on the "
            "canyon floor. You've got ten seconds to decide which side of the loot you're standing on.\"";
        s.skillSuccessLine =
            "\"Your ridge spotters are already tied with their own bowstrings, Dax. Step away from the signal-flare "
            "before nobody finds your boots.\"";
        s.paragonPitch =
            "\"Take 3,400 Cats as hazard-pay, douse the flares, and let Tessa's grain wagons roll into Shatterglass untouched.\"";
        s.renegadePitch =
            "\"Light the green flare early—I'll draw Tessa's guards to the rear wagon while we strip the silver chests clean.\"";
        s.climaxIntro =
            "Tessa Vane swings down from her lead garru as the grain wagons rumble safely inside the timber palisade. "
            "\"Not a single sack lost. You move like a ghost in the dark—take your pick from the manifest.\"";

        s.rewards = {
            MakeCatsReward("s7_c04_cats", "8,500 Cats Convoy Insurance",
                           "Full hazard payout from the Freeholder Caravan Guild.",
                           8500, kFac, 16, 8, "s7_c04_bonus_paid"),
            MakeSkillReward("s7_c04_skill", "Night-Runner's Instinct (+7 Stealth, +6 Athletics)",
                            "Tessa's outriders show you shadow-pacing through canyon moonlight and silent sprints.",
                            SKILL_STEALTH, 7.0f, SKILL_ATHLETICS, 6.0f, kFac, 15, 6),
            MakeForgeReward("s7_c04_forge", "Black-Oxide Night-Blade Finish (+0.22 Cut, +0.12 Blunt)",
                            "Glare-free blackened edge balancing for nocturnal strikes, plus 2,000 Cats.",
                            0.22f, 0.12f, 2000, kFac, 14),
            MakeRelicReward("s7_c04_relic", "Night-Glass Scout Lens",
                            "Smoked crystal monocular salvaged from Syndicate ambushers—prized by Borderlands night-scouts.",
                            "s7_night_glass_lens", "Night-Glass Scout Lens", kFac, 18, "s7_night_lens_owned")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 5: Frontier Relief Supply Turn-In (3x Dustwich) + Reactivity
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c05";
        s.sagaName = kSaga;
        s.regionName = "Shatterglass Crossing";
        s.title = "Rations for the Dry Trail";
        s.summary = "Frontier sawbones Doc Emery Calhoun needs 3x Dustwich for drought refugees while Quartermaster Voss hoards grain behind a locked Guild cellar.";
        s.faction = kFac;
        s.level = 17;
        s.townPos = kPosShatterglassCross;
        s.ringIdx = 74;

        s.giverId = "s7_doc_calhoun";
        s.giverName = "Doc Emery Calhoun";
        s.giverRole = "Frontier Sawbones";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_hoarder_voss";
        s.otherName = "Quartermaster Voss";
        s.otherRole = "Water-Tower Hoarder";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker = NpcMarkerKind::RelicBroker;

        s.act1Type = ObjectiveType::TurnInItems;
        s.act1Title = "Supply 3x Dustwich or Crack Voss's Hoard";
        s.act1Obj = "Deliver 3x Dustwich to Doc Emery Calhoun in Shatterglass Crossing, or force Quartermaster Voss to open his cellar.";
        s.turnInItem = "Dustwich";
        s.turnInCount = 3;
        s.skillCheck = SKILL_MEDIC;
        s.skillReq = 24;
        s.skillTag = "FIELD MEDIC";
        s.altSkillCheck = SKILL_LOCKPICKING;
        s.altSkillReq = 22;
        s.altSkillTag = "LOCKPICKING";
        s.bribeCats = 2400;

        s.relicId = "s7_apothecary_kit";
        s.relicName = "Calhoun's Desert Triage Kit";
        s.relicDesc = "Tin medical case stocked with cactus-sap sutures, desert salts, and clean linen splints.";
        s.reactsToFlag = "s7_caravan_saved";
        s.reactsToLine = "\"Tessa Vane's midnight grain convoy rolled in intact—Voss's drought-scarcity price gouge just collapsed!\"";
        s.paragonFlag = "s7_refugees_fed";
        s.renegadeFlag = "s7_voss_blackmarket";
        s.delayedEventId = "s7_ev_border_fever_spread";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "\"Forty drifters limped in off the Vain border with cracked lips and hollow bellies. Bandages won't "
            "save a woman who hasn't eaten in six days. Fetch me 3x Dustwich for the clinic kettle—or march over "
            "to Quartermaster Voss's cellar and ask why he's sitting on three hundred loaves waiting for panic prices.\"";
        s.giverActiveReminder =
            "\"Three fresh Dustwiches keep my clinic standing through the week. If you go lean on Voss instead, "
            "don't drink anything he pours—his cellar barrels have alkaline mold.\"";
        s.otherIntro =
            "Quartermaster Voss slides a brass padlock shut on his cellar bulkhead. \"Charity kills margins, "
            "drifter. Those refugees should have signed labor contracts in Heng. Unless you're buying wholesale, "
            "get off my porch.\"";
        s.skillSuccessLine =
            "\"Half your upper casks reek of grey-rot blight. One word to the Crossing council and they'll condemn "
            "your entire cellar—donate the clean bread to Calhoun now.\"";
        s.paragonPitch =
            "\"Take 2,400 Cats right now and haul every clean crate of rations over to Doc Calhoun's tent.\"";
        s.renegadePitch =
            "\"Double your prices tomorrow—keep me on a thirty-percent kickback and I'll make sure no free bread reaches the tents.\"";
        s.climaxIntro =
            "Doc Calhoun ladles steaming broth beside stacks of warm Dustwiches while exhausted travelers finally "
            "sleep in the shade. \"A rifle wins a street, friend, but food wins a town. Choose your payment.\"";

        s.rewards = {
            MakeCatsReward("s7_c05_cats", "6,000 Cats Clinic Stipend",
                           "Pooled savings from the Crossing's grateful families and trade-guides.",
                           6000, kFac, 16, 10),
            MakeSkillReward("s7_c05_skill", "Sawbones Field Training (+8 Field Medic, +5 Toughness)",
                            "Calhoun drills you in rapid battlefield splinting, arterial pressure, and heat endurance.",
                            SKILL_MEDIC, 8.0f, SKILL_TOUGHNESS, 5.0f, kFac, 16, 10),
            MakeRelicReward("s7_c05_relic", "Shatterglass Field-Surgeon Satchel",
                            "A waterproof leather apothecary kit revered by Borderland caravan doctors.",
                            "s7_frontier_medkit", "Shatterglass Field-Surgeon Satchel", kFac, 16, "s7_surgeon_satchel"),
            MakeRecruitReward("s7_c05_recruit", "Recruit Doc Emery Calhoun",
                              "With the clinic stabilized, Doc Calhoun straps on his medical pack and joins your squad.",
                              "s7_doc_calhoun", kFac, 20, 12, "s7_recruited_calhoun")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 6: Ghost-Radio Signal in Mourn (AcquireQuestRelic + Night Window)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c06";
        s.sagaName = kSaga;
        s.regionName = "Mourn";
        s.title = "Ghost-Radio Signal in Mourn";
        s.summary = "A haunting Second Empire broadcast pulses from Mourn's dead towers each night—stop Static Mordecai from turning the ghost-radio into a Beak Thing lure.";
        s.faction = kFac;
        s.level = 24;
        s.townPos = kPosMourn;
        s.ringIdx = 75;

        s.giverId = "s7_signal_lyra";
        s.giverName = "Sparks Lyra";
        s.giverRole = "Borderlands Radio-Listener";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_scav_mordecai";
        s.otherName = "Static Mordecai";
        s.otherRole = "Mourn Beacon-Tinker";
        s.otherFaction = QuestFactionId::TechHunters;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::AcquireQuestRelic;
        s.act1Title = "Seize the Ghost-Radio Transceiver in Mourn";
        s.act1Obj = "Confront Static Mordecai in Mourn (best under the 21:00-04:00 broadcast window) and recover the Ghost-Radio Transceiver.";
        s.windowStart = 21;
        s.windowEnd = 4;
        s.skillCheck = SKILL_SCIENCE;
        s.skillReq = 28;
        s.skillTag = "SCIENCE";
        s.altSkillCheck = SKILL_ROBOTICS;
        s.altSkillReq = 25;
        s.altSkillTag = "ROBOTICS";
        s.bribeCats = 3800;

        s.relicId = "s7_ghost_transceiver";
        s.relicName = "Mourn Ghost-Radio Transceiver";
        s.relicDesc = "Cracked Second Empire vacuum-tube transmitter that still whispers coordinates across the Bonefields.";
        s.paragonFlag = "s7_mourn_beacon_silenced";
        s.renegadeFlag = "s7_mourn_lure_sold";
        s.delayedEventId = "s7_ev_beak_thing_stampede";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "\"Put your ear to my copper horn after dark and you'll hear dead voices from Mourn—an old Empire "
            "distress loop that wakes up whenever the wind hits the generator tower. Now a rogue tinker named Static "
            "Mordecai boosted the sub-bass frequency. It's drawing Beak Things straight onto the southern trade road!\"";
        s.giverActiveReminder =
            "\"Mordecai camps beside Mourn's collapsed relay spire. His tubes run hottest between 21:00 and 04:00—get "
            "that Ghost-Radio Transceiver before a herd flattens the next caravan.\"";
        s.otherIntro =
            "Blue sparks arc off Static Mordecai's goggles as a metallic voice drones from a battered speaker box: "
            "'SECTOR SEVEN... HOLD THE LINE...' Mordecai grins wildly. \"Hear that? Three centuries dead and still "
            "louder than any lord in Heng! Step back—I'm tuning the predator resonance to clear the ruins for myself!\"";
        s.skillSuccessLine =
            "\"Your harmonic coil is feeding back into the main capacitor—if you boost it another notch, the spire "
            "arc-flashes your skull. Shut down the lure and hand over the transceiver.\"";
        s.paragonPitch =
            "\"Take 3,800 Cats to buy real salvage gear in Flats Lagoon, shut off the Beak Thing frequency, and leave Mourn's dead in peace.\"";
        s.renegadePitch =
            "\"Aim the low-frequency lure straight at the Traders Guild toll camp—we'll split every crate the Beak Things leave behind.\"";
        s.climaxIntro =
            "Sparks Lyra cradles the cooling vacuum-tube transceiver as the eerie static fades from the Bonefields "
            "horizon. \"The ghosts can finally sleep—and the road past Mourn is quiet again. Take what you earned.\"";

        s.rewards = {
            MakeCatsReward("s7_c06_cats", "9,800 Cats Salvage Bounty",
                           "Paid out from Mourn's desperate scavengers and border traders.",
                           9800, kFac, 16, 6),
            MakeSkillReward("s7_c06_skill", "Second-Empire Signal Lore (+8 Science, +7 Robotics)",
                            "Lyra decodes the transceiver's schematics with you, sharpening your ancient-tech fluency.",
                            SKILL_SCIENCE, 8.0f, SKILL_ROBOTICS, 7.0f, kFac, 18, 8),
            MakeForgeReward("s7_c06_forge", "Arc-Tempered Resonance Edge (+0.25 Cut, +0.18 Blunt)",
                            "High-voltage induction tempering on your primary weapon, plus 2,200 Cats.",
                            0.25f, 0.18f, 2200, kFac, 14),
            MakeRelicReward("s7_c06_relic", "Second-Empire Ghost-Frequency Cipher",
                            "An etched brass frequency wheel capable of decoding hidden border relay beacons.",
                            "s7_ghost_freq_cipher", "Second-Empire Ghost-Frequency Cipher", kFac, 18, "s7_ghost_cipher_owned")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 7: Bounty Hunter Standoff — Silas "Six-Bolt" Rook
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c07";
        s.sagaName = kSaga;
        s.regionName = "Shatterglass Crossing";
        s.title = "Standoff at Red-Glass Arroyo";
        s.summary = "Empire writ-hunter Silas 'Six-Bolt' Rook has cornered homesteader Rhea Ash-Hand on a forged warrant—break the frontier standoff by skill, coin, or steel.";
        s.faction = kFac;
        s.level = 26;
        s.townPos = kPosShatterglassCross;
        s.ringIdx = 76;

        s.giverId = "s7_homesteader_rhea";
        s.giverName = "Rhea Ash-Hand";
        s.giverRole = "Shatterglass Homestead Defender";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_hunter_silas";
        s.otherName = "Silas \"Six-Bolt\" Rook";
        s.otherRole = "Empire Writ-Hunter";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Break Silas Rook's Standoff in the Arroyo";
        s.act1Obj = "Confront bounty hunter Silas \"Six-Bolt\" Rook at Red-Glass Arroyo and settle Rhea Ash-Hand's forged warrant.";
        s.skillCheck = SKILL_CROSSBOWS;
        s.skillReq = 30;
        s.skillTag = "CROSSBOWS";
        s.altSkillCheck = SKILL_PERCEPTION;
        s.altSkillReq = 28;
        s.altSkillTag = "PERCEPTION";
        s.bribeCats = 4200;

        s.relicId = "s7_forged_warrant";
        s.relicName = "Forged Empire Blood-Warrant";
        s.relicDesc = "Crimson-stamped bounty writ bearing a counterfeit Noble seal meant to strip Shatterglass homesteads.";
        s.reactsToFlag = "s7_garr_oathbound";
        s.reactsToLine = "\"Word reached Rook that you already broke Warlord Garr Ironjaw in open dust—his trigger-hand is shaking.\"";
        s.paragonFlag = "s7_rook_humbled";
        s.renegadeFlag = "s7_rhea_sold_out";
        s.delayedEventId = "s7_ev_bounty_guild_vendetta";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "\"Keep your head below the adobe wall! That silhouette up on the red-glass rim is Silas 'Six-Bolt' Rook. "
            "He's waving an Empire warrant claiming my irrigation well belongs to some Noble in Heng. I never set foot "
            "in the Great Desert—the writ's a fraud, and he shoots anyone who walks past the ditch!\"";
        s.giverActiveReminder =
            "\"Rook's perched in Red-Glass Arroyo with a heavy repeating crossbow. Beat him in the standoff or tear "
            "his forged parchment apart before he burns my barn.\"";
        s.otherIntro =
            "Silas Rook spins a loaded bolt between gloved knuckles, eyes cold behind dust-goggles. \"Don't step "
            "between a man and a ten-thousand-Cat paper, stranger. The wax says Rhea Ash-Hand owes blood-tax. You "
            "want to argue law with six steel-tipped quarrels?\"";
        s.skillSuccessLine =
            "\"Your bow-limb is warped three millimeters right and that Noble wax stamp is cold tin-cast from Shark. "
            "Try to draw and I'll pin your shoulder to that boulder.\"";
        s.paragonPitch =
            "\"Take 4,200 Cats to cover your travel expenses, burn the counterfeit writ, and hunt real killers instead of farmers.\"";
        s.renegadePitch =
            "\"I'll flush Rhea out the back gate for half the Empire bounty—no sense letting a good warrant go cold.\"";
        s.climaxIntro =
            "Rhea lowers her rusted cleaver as the dust settles across Red-Glass Arroyo, holding the torn warrant "
            "to the evening breeze. \"Folks out here don't forget who stood in the crossfire for them. Name your due.\"";

        s.rewards = {
            MakeCatsReward("s7_c07_cats", "11,000 Cats Homestead Defense Fund",
                           "Collected from every irrigated farmstead along the Shatterglass basin.",
                           11000, kFac, 18, 10),
            MakeSkillReward("s7_c07_skill", "Six-Bolt Deadeye Drill (+8 Crossbows, +6 Dexterity)",
                            "Fast-draw reloading drills and split-second aim adjustments honed in the arroyo.",
                            SKILL_CROSSBOWS, 8.0f, SKILL_DEXTERITY, 6.0f, kFac, 16, 6),
            MakeForgeReward("s7_c07_forge", "Arroyo Carbon-Steel Hone (+0.28 Cut, +0.15 Blunt)",
                            "Precision edge work and trigger-smooth balance tuning, plus 2,500 Cats.",
                            0.28f, 0.15f, 2500, kFac, 14),
            MakeRecruitReward("s7_c07_recruit", "Recruit Silas \"Six-Bolt\" Rook",
                              "Disgusted by the Guild's counterfeit writ, Silas tears up his badge and rides with your company.",
                              "s7_hunter_silas", kFac, 20, 8, "s7_recruited_silas")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 8: Captured Prospector Rescue (FreeSlave + 18h Deadline!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c08";
        s.sagaName = kSaga;
        s.regionName = "Shatterglass Crossing";
        s.title = "Chains in the Copper Wash";
        s.summary = "Manhunters snatched Old Jed Coppertooth for his deep-vein ore map—break his shackles within 18 hours before he's marched to the slave markets!";
        s.faction = kFac;
        s.level = 27;
        s.townPos = kPosShatterglassCross;
        s.ringIdx = 77;

        s.giverId = "s7_assayer_nora";
        s.giverName = "Assayer Nora Flint";
        s.giverRole = "Crossing Ore-Assayer";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_prospector_jed";
        s.otherName = "Old Jed Coppertooth";
        s.otherRole = "Captured Vein-Prospector";
        s.otherFaction = kFac;
        s.otherMarker = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::FreeSlave;
        s.act1Title = "Rescue Old Jed Coppertooth Within 18 Hours";
        s.act1Obj = "Free Old Jed Coppertooth from the manhunter camp in Copper Wash before the 18-hour deadline expires.";
        s.deadlineHours = 18.0f;
        s.timeoutText = "The manhunters broke camp early and dragged Jed toward the border ridge! Intercept them before he disappears!";

        s.skillCheck = SKILL_LOCKPICKING;
        s.skillReq = 28;
        s.skillTag = "LOCKPICKING";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq = 28;
        s.altSkillTag = "STEALTH";
        s.bribeCats = 4500;

        s.relicId = "s7_copper_claim_map";
        s.relicName = "Jed's Deep-Vein Claim Map";
        s.relicDesc = "Grease-stained surveyor chart marking a massive copper and iron seam directly beneath Shatterglass Crossing.";
        s.paragonFlag = "s7_jed_freed";
        s.renegadeFlag = "s7_jed_claim_stolen";
        s.delayedEventId = "s7_ev_manhunter_raid";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "\"Thank the dust you're here! Old Jed Coppertooth finally struck a vein big enough to fund Shatterglass "
            "for fifty years—and before his ink dried, desert manhunters jumped him in Copper Wash! They move their "
            "chain-gang north in 18 hours. Pull him out of those irons!\"";
        s.giverActiveReminder =
            "\"Eighteen hours, drifter! Jed's shackled by the copper tailings east of the crossing. Pick his collar, "
            "pay off his captors, or cut every chain-link in sight.\"";
        s.otherIntro =
            "Old Jed Coppertooth rattles his rusted neck-iron from a wooden stockade, grinning through a split lip. "
            "\"Nora sent rescue, eh? Keep your voice down—these slaver rats think I swallowed my vein-chart! Snap "
            "this collar and I'll hand Shatterglass enough copper to buy its own army!\"";
        s.skillSuccessLine =
            "\"Three clicks on a worn slaver tumbler—collar's off, Jed. Keep low and follow my shadow out of the wash.\"";
        s.paragonPitch =
            "\"Throw 4,500 Cats at the manhunter boss as buyout ransom and walk Old Jed straight back to Shatterglass.\"";
        s.renegadePitch =
            "\"Tell me where the deep-vein markers are buried first, old man—the manhunters can keep the rest of you.\"";
        s.climaxIntro =
            "Assayer Nora Flint spreads Jed's recovered copper-vein chart across her scale table as the old "
            "prospector rubs his chafed wrists. \"With this seam, the Crossing won't ever beg Heng for coin again.\"";

        s.rewards = {
            MakeCatsReward("s7_c08_cats", "12,000 Cats Vein-Strike Dividend",
                           "Immediate gold-and-copper assay payout from Shatterglass's mining cooperative.",
                           12000, kFac, 18, 12),
            MakeSkillReward("s7_c08_skill", "Chain-Breaker's Craft (+8 Lockpicking, +7 Stealth)",
                            "Jed teaches you how to read rusted slaver tumblers and slip unseen through canyon camps.",
                            SKILL_LOCKPICKING, 8.0f, SKILL_STEALTH, 7.0f, kFac, 18, 10),
            MakeRelicReward("s7_c08_relic", "Coppertooth's Seismic Assay Compass",
                            "Brass-and-lodestone prospecting instrument tuned to rich iron and copper seams.",
                            "s7_vein_compass", "Coppertooth's Seismic Assay Compass", kFac, 18, "s7_vein_compass_owned"),
            MakeRecruitReward("s7_c08_recruit", "Recruit Old Jed Coppertooth",
                              "Tired of digging alone, Old Jed hoists his pickaxe and signs on with your outfit.",
                              "s7_prospector_jed", kFac, 22, 14, "s7_recruited_jed")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 9: Siege Provisions Turn-In (2x Ration Pack) + Hub Reactivity
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c09";
        s.sagaName = kSaga;
        s.regionName = "Shatterglass Crossing";
        s.title = "Last Provisions for the Wall";
        s.summary = "With a Traders Guild & Dust Bandit coalition massing on the horizon, Sergeant Kestrel Ward needs 2x Ration Pack for the watchtowers while Border-Factor Dorn sabotages the cisterns.";
        s.faction = kFac;
        s.level = 30;
        s.townPos = kPosShatterglassCross;
        s.ringIdx = 78;

        s.giverId = "s7_sgt_kestrel";
        s.giverName = "Sergeant Kestrel Ward";
        s.giverRole = "Freeholder Garrison Quartermaster";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_factor_dorn";
        s.otherName = "Border-Factor Dorn";
        s.otherRole = "Paid Saboteur & Toll-Broker";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::TurnInItems;
        s.act1Title = "Supply 2x Ration Pack or Stop Dorn's Sabotage";
        s.act1Obj = "Deliver 2x Ration Pack to Sergeant Kestrel Ward in Shatterglass Crossing, or stop Border-Factor Dorn at the town cisterns.";
        s.turnInItem = "Ration Pack";
        s.turnInCount = 2;
        s.skillCheck = SKILL_MELEE_ATTACK;
        s.skillReq = 32;
        s.skillTag = "MELEE ATTACK";
        s.altSkillCheck = SKILL_TOUGHNESS;
        s.altSkillReq = 30;
        s.altSkillTag = "TOUGHNESS";
        s.bribeCats = 4800;

        s.relicId = "s7_siege_cipher";
        s.relicName = "Coalition Attack-Timing Cipher";
        s.relicDesc = "Encoded marching timetable showing when Iron-Bailiff Kors plans to storm Shatterglass Crossing.";
        s.reactsToFlag = "s7_hub_gate_rebuilt";
        s.reactsToLine = "\"With Foreman Maren's rebuilt Hub gate securing the western road, supply runners already reached Kestrel—Dorn's siege-starvation plot is dead!\"";
        s.paragonFlag = "s7_wall_provisioned";
        s.renegadeFlag = "s7_cistern_betrayed";
        s.delayedEventId = "s7_ev_border_siege_early";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "\"Look north—dust plumes six miles wide. Iron-Bailiff Kors is marching a mixed column of Guild enforcers "
            "and hired bandits to burn our charter. My tower crews need 2x Ration Pack before we lock the gates, and "
            "I just caught wind that Border-Factor Dorn is sneaking around our main cistern with sacks of bitter salt.\"";
        s.giverActiveReminder =
            "\"Bring 2x Ration Pack to the garrison porch—or catch Dorn down by the water cisterns before he ruins "
            "our drinking supply and slips the attack timetable to Kors.\"";
        s.otherIntro =
            "Border-Factor Dorn freezes beside the open cistern hatch, a leather pouch of alkali salt clenched in "
            "one hand and a short spike in the other. \"Always one stubborn Freeholder left standing! Shatterglass "
            "falls tomorrow anyway—why die thirsty when you can sell the gate-key tonight?\"";
        s.skillSuccessLine =
            "\"Drop the salt sack, Dorn. One twitch toward that spike and I'll drive your own hilt through the "
            "cistern hatch. Hand over Kors's marching timetable.\"";
        s.paragonPitch =
            "\"Take 4,800 Cats as severance, surrender the Coalition cipher, and get out of Shatterglass before the garrison hangs you.\"";
        s.renegadePitch =
            "\"Dump the salt and pass me Kors's advance silver—I'll make sure the northern watchtower doors stay unlatched.\"";
        s.climaxIntro =
            "Sergeant Kestrel Ward locks the ration crates behind the barricade and studies the captured Coalition "
            "cipher with grim satisfaction. \"Now we know the exact hour Kors rides in. Marshal Vance is asking for you.\"";

        s.rewards = {
            MakeCatsReward("s7_c09_cats", "14,000 Cats War-Chest Grant",
                           "Emergency garrison treasury unlocked for the final stand.",
                           14000, kFac, 20, 8),
            MakeSkillReward("s7_c09_skill", "Garrison Wall-Fighter Drill (+8 Melee Attack, +8 Toughness)",
                            "Kestrel puts you through brutal barricade drills and iron-chin impact conditioning.",
                            SKILL_MELEE_ATTACK, 8.0f, SKILL_TOUGHNESS, 8.0f, kFac, 20, 10),
            MakeForgeReward("s7_c09_forge", "Siege-Breaker Tempering (+0.32 Cut, +0.22 Blunt)",
                            "Heavy garrison whetstone and shock-absorbent grip wrap, plus 3,000 Cats.",
                            0.32f, 0.22f, 3000, kFac, 16),
            MakeRelicReward("s7_c09_relic", "Shatterglass Watch-Banner",
                            "A weathered ochre-and-steel pennant flown from the Crossing's central watchtower.",
                            "s7_garrison_banner", "Shatterglass Watch-Banner", kFac, 20, "s7_watch_banner_owned")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 10 CLIMAX: "Charter of Shatterglass Crossing" (Deed / Marshal Vance / +12 Ath+Tough / Master-Forge!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga7_c10";
        s.sagaName = kSaga;
        s.regionName = "Shatterglass Crossing";
        s.townId = "shatterglass_crossing";
        s.title = "Charter of Shatterglass Crossing";
        s.summary = "Marshal Harlan Vance convenes the Borderland assembly to seal Shatterglass Crossing's sovereignty—defeat Coalition War-Bailiff Kors in the plaza to claim the town's destiny!";
        s.faction = kFac;
        s.level = 35;
        s.townPos = kPosShatterglassCross;
        s.ringIdx = 79;

        s.giverId = "s7_marshal_vance";
        s.giverName = "Marshal Harlan Vance";
        s.giverRole = "Frontier Marshal of Shatterglass";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s7_bailiff_kors";
        s.otherName = "Iron-Bailiff Kors";
        s.otherRole = "Coalition War-Enforcer";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Defeat Iron-Bailiff Kors for the Crossing Charter";
        s.act1Obj = "Confront Coalition War-Bailiff Kors in Shatterglass Crossing and win the climactic duel for frontier sovereignty.";
        s.skillCheck = SKILL_MELEE_ATTACK;
        s.skillReq = 38;
        s.skillTag = "MELEE ATTACK";
        s.altSkillCheck = SKILL_ATHLETICS;
        s.altSkillReq = 36;
        s.altSkillTag = "ATHLETICS";
        s.bribeCats = 7500;

        s.relicId = "s7_shatterglass_charter";
        s.relicName = "Signed Charter of Shatterglass Crossing";
        s.relicDesc = "Iron-bound frontier proclamation ratified by every homesteader, deputy, and caravan master in the Border Zone.";
        s.reactsToFlag = "s7_jed_freed";
        s.reactsToLine = "\"Old Jed Coppertooth's deep-vein wealth already funded the Crossing's militia—the frontier council has voted Marshal Vance full sovereignty!\"";
        s.paragonFlag = "s7_charter_freeholders";
        s.renegadeFlag = "s7_charter_syndicate";
        s.delayedEventId = "s7_ev_borderlands_war_echo";
        s.delayedEventHours = 14.0f;

        s.giverPitch =
            "\"This is the hour the Borderlands either grow a spine or get carved up by Heng and the bandits. "
            "Iron-Bailiff Kors just rode into the glass plaza with an iron-clad retinue demanding I burn our town "
            "charter. You've bled for every dusty inch of this crossing—stand beside me and break his banner!\"";
        s.giverActiveReminder =
            "\"Kors waits by the central crossroads bell in full masterwork plate. Beat him in the dirt before the "
            "town council and the Charter of Shatterglass Crossing is signed in iron forever.\"";
        s.otherIntro =
            "Iron-Bailiff Kors slams his heavy war-cleaver into the shattered-glass pavement, sending pale sparks "
            "across the silent square. \"Freeholders? A pack of squatters playing sheriff in the dust! The Traders "
            "Guild owns the roads, the water, and the iron. Step forward, champion—let's see what your charter weighs!\"";
        s.skillSuccessLine =
            "\"Your heavy plate leaves a two-beat gap every time you pivot on loose glass, Kors. Drop the cleaver "
            "before I dismantle your armor in front of your own men.\"";
        s.paragonPitch =
            "\"Take 7,500 Cats as bloodless withdrawal indemnity, witness the Frontier Charter, and tell Heng that Shatterglass trades as an equal—never a vassal.\"";
        s.renegadePitch =
            "\"Forget Marshal Vance's idealism—name me sole Proprietor of Shatterglass Crossing and we'll bleed every northern caravan for the Guild's treasury.\"";
        s.climaxIntro =
            "The crossroads bell rings out across the Border Zone as homesteaders, deputies, and caravan guards cheer "
            "around the newly stamped Charter of Shatterglass Crossing. Marshal Harlan Vance offers you the iron pen. "
            "\"This town stands because of you. Claim the frontier deed, take my star at your flank, or claim our greatest craft.\"";

        s.rewards = {
            MakeDeedReward("s7_c10_deed", "Claim Shatterglass Crossing Town Deed",
                           "Sign the Frontier Charter as Sovereign Proprietor of Shatterglass Crossing (transfers building deed & town ownership, or 20,000 Cats stipend).",
                           "shatterglass_crossing", 20000, kFac, 25, 15, "s7_deed_shatterglass"),
            MakeRecruitReward("s7_c10_recruit", "Recruit Marshal Harlan Vance",
                              "Marshal Vance entrusts the deputies with the bell and rides into the wastes as your legendary companion.",
                              "s7_marshal_vance", kFac, 22, 15, "s7_recruited_vance"),
            MakeSkillReward("s7_c10_skill", "Frontier Marshal's Conditioning (+12 Athletics, +12 Toughness)",
                            "Hard-won Borderland grit permanently elevates your speed and iron-bodied endurance.",
                            SKILL_ATHLETICS, 12.0f, SKILL_TOUGHNESS, 12.0f, kFac, 20, 12, "s7_marshal_training"),
            MakeForgeReward("s7_c10_forge", "Shatterglass Master-Forge (+0.42 Cut, +0.32 Blunt)",
                            "The Crossing's finest smiths fold deep-vein steel into your weapon for a permanent masterwork edge, plus 5,000 Cats.",
                            0.42f, 0.32f, 5000, kFac, 18, "s7_master_forge")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
