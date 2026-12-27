#include "rpg/quest_builder_helpers.h"

namespace bfp {

void PopulateSaga8_SaltboneSlaverWars(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;
    const std::string kSaga = "Saltbone Prison & Slaver Wars";
    const QuestFactionId kAnti  = QuestFactionId::AntiSlavers;
    const QuestFactionId kGuild = QuestFactionId::TradersGuild;

    // ------------------------------------------------------------------------
    // Chain 1: Smuggling Lockpicks/Tools into Saltbone (2x Iron Plates / [LOCKPICKING 25])
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c01";
        s.sagaName = kSaga;
        s.regionName = "Saltbone Penal Colony";
        s.title = "Iron Files in the Salt-Cart";
        s.summary = "Anti-Slaver yard contact Tala 'Key-Tooth' needs 2x Iron Plates smuggled past Turnkey Bort so Cellblock C can grind lockpicks before the uprising.";
        s.faction = kAnti;
        s.level = 16;
        s.townPos = kPosSaltbonePrison;
        s.ringIdx = 80;

        s.giverId = "s8_whisper_tala";
        s.giverName = "Tala \"Key-Tooth\"";
        s.giverRole = "Anti-Slaver Yard Contact";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_turnkey_bort";
        s.otherName = "Turnkey Bort";
        s.otherRole = "Saltbone Gate-Sergeant";
        s.otherFaction = kGuild;
        s.otherMarker = NpcMarkerKind::RelicBroker;

        s.act1Type = ObjectiveType::TurnInItems;
        s.act1Title = "Smuggle 2x Iron Plates or Lift Bort's Key-Blanks";
        s.act1Obj = "Deliver 2x Iron Plates to Tala \"Key-Tooth\" at Saltbone Penal Colony, or bypass Turnkey Bort's gate search.";
        s.turnInItem = "Iron Plates";
        s.turnInCount = 2;
        s.skillCheck = SKILL_LOCKPICKING;
        s.skillReq = 25;
        s.skillTag = "LOCKPICKING";
        s.altSkillCheck = SKILL_THIEVING;
        s.altSkillReq = 24;
        s.altSkillTag = "THIEVING";
        s.bribeCats = 2200;

        s.relicId = "s8_smuggled_picks";
        s.relicName = "Saltbone Master-Pick Bundle";
        s.relicDesc = "Twelve hardened spring-steel picks filed down from contraband plates and wrapped in oiled burlap.";
        s.paragonFlag = "s8_picks_smuggled";
        s.renegadeFlag = "s8_bort_tipped_off";
        s.delayedEventId = "s8_ev_yard_lockdown";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "\"Keep your eyes on the salt-pile and talk low. Saltbone Penal Colony swallows a hundred souls a season "
            "and spits out dust. If we're going to crack Block C's shackles, I need 2x Iron Plates tucked under the "
            "mule-cart false floor—or someone with fast fingers to copy Turnkey Bort's yard ring.\"";
        s.giverActiveReminder =
            "\"Bring 2x Iron Plates back to my laundry cart, or lean on Turnkey Bort at the main sluice-gate. One "
            "bundle of good picks turns fifty prisoners into a riot.\"";
        s.otherIntro =
            "Turnkey Bort jingles a heavy iron key-ring against his cudgel and narrows his eyes at your pack. "
            "\"Nobody rolls metal past the Saltbone gate without Traders Guild wax, drifter. Empty your pockets—or "
            "give me a shiny reason to stare at the dunes instead.\"";
        s.skillSuccessLine =
            "\"Your padlock uses a three-pin Heng ward with a sloppy dead-spring. I already traced your master-key "
            "biting while you were bragging—stand aside, Turnkey.\"";
        s.paragonPitch =
            "\"Take 2,200 Cats to grease the gate-ledger, look the other way for five minutes, and nobody bleeds on your shift.\"";
        s.renegadePitch =
            "\"Tala's hiding contraband files behind the laundry troughs—pay me a snitch bounty and you can lock Block C down tight.\"";
        s.climaxIntro =
            "Tala slips the cold iron blanks beneath her shawl, a fierce spark lighting her dust-rimmed eyes. "
            "\"Every cell-door in the lower yard just became a suggestion. Take your share before the watch changes.\"";

        s.rewards = {
            MakeCatsReward("s8_c01_cats", "5,500 Cats Underground Purse",
                           "Smuggled silver stashed by Anti-Slaver runners outside the perimeter dunes.",
                           5500, kAnti, 14, 8),
            MakeSkillReward("s8_c01_skill", "Cellblock Pick-Craft (+7 Lockpicking, +6 Thievery)",
                            "Tala shows you blind-feel tensioning on Traders Guild slave shackles.",
                            SKILL_LOCKPICKING, 7.0f, SKILL_THIEVING, 6.0f, kAnti, 15, 8),
            MakeForgeReward("s8_c01_forge", "Shackle-File Edge Hone (+0.16 Cut, +0.10 Blunt)",
                            "Hidden prison-yard grinders put a razor bevel on your weapon, plus 1,200 Cats.",
                            0.16f, 0.10f, 1200, kAnti, 12),
            MakeRelicReward("s8_c01_relic", "Saltbone Tension-Wrench",
                            "A spring-steel lockpick wrench etched with the broken-chain sigil of the Anti-Slavers.",
                            "s8_bone_tension_wrench", "Saltbone Tension-Wrench", kAnti, 16, "s8_wrench_owned")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 2: Underground Gladiator Pit Honor Duel — Krag "Red-Rib"
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c02";
        s.sagaName = kSaga;
        s.regionName = "Saltbone Penal Colony";
        s.title = "Blood Sand of the Pit";
        s.summary = "Saltbone's slavers force convicts into the sunken gladiator pit for Noble bets—defeat undefeated pit-breaker Krag 'Red-Rib' to ignite hope across the cellblocks!";
        s.faction = kAnti;
        s.level = 20;
        s.townPos = kPosSaltbonePrison;
        s.ringIdx = 81;

        s.giverId = "s8_pit_mender_ori";
        s.giverName = "Ori the Chain-Mender";
        s.giverRole = "Underground Pit Doctor";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_champ_krag";
        s.otherName = "Krag \"Red-Rib\"";
        s.otherRole = "Undefeated Saltbone Pit-Breaker";
        s.otherFaction = kGuild;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Win the Underground Gladiator Pit Duel";
        s.act1Obj = "Step into Saltbone's blood-sand pit and defeat undefeated champion Krag \"Red-Rib\" in single combat.";
        s.skillCheck = SKILL_MARTIAL_ARTS;
        s.skillReq = 26;
        s.skillTag = "MARTIAL ARTS";
        s.altSkillCheck = SKILL_DODGE;
        s.altSkillReq = 26;
        s.altSkillTag = "DODGE";
        s.bribeCats = 3000;

        s.relicId = "s8_gladiator_brand";
        s.relicName = "Broken Arena-Ring Medallion";
        s.relicDesc = "Bronze champion's token snapped cleanly down the center—passed hand to hand in the dark cells.";
        s.reactsToFlag = "s8_picks_smuggled";
        s.reactsToLine = "\"With Tala's smuggled picks already loosening collar-bolts in Block C, Krag knows the pit guards won't last the week.\"";
        s.paragonFlag = "s8_pit_inspired";
        s.renegadeFlag = "s8_pit_fixed_match";
        s.delayedEventId = "s8_ev_cellblock_riot";
        s.delayedEventHours = 9.0f;

        s.giverPitch =
            "\"Every night the Nobles drink wine above the sunken salt-ring and watch starved prisoners get broken by "
            "their pet champion, Krag 'Red-Rib.' As long as Krag stands undefeated, the inmates think the Guild can't "
            "be beaten. Drop into the blood-sand and humble him in front of all four cellblocks!\"";
        s.giverActiveReminder =
            "\"Krag fights bare-knuckle and ruthless in the pit below the salt-mills. Don't trade blows chest-to-chest—"
            "turn his weight against the rim-wall and make the crowd roar.\"";
        s.otherIntro =
            "Krag \"Red-Rib\" slams scarred forearms together as hundreds of shackled spectators hammer tin cups "
            "against the iron bars above. \"Fresh meat bought a ticket to the sand! The Nobles promised me double "
            "rations for your teeth—show me if you've got fire or just noise!\"";
        s.skillSuccessLine =
            "\"You telegraph every right hook by rolling your scarred ribcage—step in once more and I'll drop you "
            "flat without drawing steel. Fight the slavers, not their captives.\"";
        s.paragonPitch =
            "\"Here's 3,000 Cats to buy out your pit-bond from the bookmakers—yield the ring and stand with the prisoners when the horn blows.\"";
        s.renegadePitch =
            "\"Take a dive in the third round after I bet the Noble gallery heavy—we'll split the rigged purse before sunrise.\"";
        s.climaxIntro =
            "Ori binds your knuckles while the chant of your name echoes up from the subterranean grates. \"Hear "
            "that sound? For the first time in five years, Saltbone isn't afraid. Claim your fighter's due.\"";

        s.rewards = {
            MakeCatsReward("s8_c02_cats", "7,500 Cats Pit-Gallery Winnings",
                           "Every inmate and desert outrider who backed the underdog shares the slavers' lost coin.",
                           7500, kAnti, 16, 6),
            MakeSkillReward("s8_c02_skill", "Blood-Sand Pit Mastery (+7 Martial Arts, +7 Dodge)",
                            "Hard lessons from the sunken salt-ring sharpen your unarmed strikes and footwork.",
                            SKILL_MARTIAL_ARTS, 7.0f, SKILL_DODGE, 7.0f, kAnti, 18, 8),
            MakeForgeReward("s8_c02_forge", "Pit-Forged Knuckle & Edge Weighting (+0.20 Cut, +0.18 Blunt)",
                            "Ori's hidden smiths re-balance your primary weapon for brutal close-quarters impact, plus 1,600 Cats.",
                            0.20f, 0.18f, 1600, kAnti, 14),
            MakeRecruitReward("s8_c02_recruit", "Recruit Krag \"Red-Rib\"",
                              "Humbled in the blood-sand, Krag snaps his arena brand in two and swears his fists to your cause.",
                              "s8_champ_krag", kAnti, 20, 10, "s8_recruited_krag")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 3: Freeing the Rebel Blacksmith from Chains (FreeSlave + 24h Deadline!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c03";
        s.sagaName = kSaga;
        s.regionName = "Saltbone Penal Colony";
        s.title = "Hammer in Chains";
        s.summary = "Master rebel blacksmith Vaelen is chained for the acid-salt quarry march—break him free within 24 hours so the uprising has blades and shackle-breakers!";
        s.faction = kAnti;
        s.level = 22;
        s.townPos = kPosSaltbonePrison;
        s.ringIdx = 82;

        s.giverId = "s8_rebel_soren";
        s.giverName = "Soren Ash-Link";
        s.giverRole = "Anti-Slaver Cell Leader";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_smith_vaelen";
        s.otherName = "Blacksmith Vaelen";
        s.otherRole = "Chained Rebel Forgemaster";
        s.otherFaction = kAnti;
        s.otherMarker = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::FreeSlave;
        s.act1Title = "Free Blacksmith Vaelen Within 24 Hours";
        s.act1Obj = "Liberate rebel blacksmith Vaelen from his quarry-chains at Saltbone Penal Colony before the 24-hour deadline expires.";
        s.deadlineHours = 24.0f;
        s.timeoutText = "The quarry shift-bell tolled and Vaelen was marched into the outer salt-flats! Fight through his escort immediately!";

        s.skillCheck = SKILL_STRENGTH;
        s.skillReq = 28;
        s.skillTag = "STRENGTH";
        s.altSkillCheck = SKILL_LOCKPICKING;
        s.altSkillReq = 28;
        s.altSkillTag = "LOCKPICKING";
        s.bribeCats = 3500;

        s.relicId = "s8_rebel_tongs";
        s.relicName = "Vaelen's Shackle-Breaker Tongs";
        s.relicDesc = "Heavy notched forge-tongs engineered to snap Traders Guild neck-bolts without waking the yard.";
        s.paragonFlag = "s8_vaelen_freed";
        s.renegadeFlag = "s8_vaelen_left_in_salt";
        s.delayedEventId = "s8_ev_quarry_crackdown";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "\"We have twenty-four hours—not a minute more. The wardens caught Blacksmith Vaelen hammering hidden "
            "shackle-breakers inside the boiler-pit and chained him to the acid-salt quarry post. If he dies out "
            "in the flats, our rebellion fights with bare stones. Get him out of those irons!\"";
        s.giverActiveReminder =
            "\"Twenty-four hours on the clock! Vaelen's pinned near the outer salt-post. Break his chain-anchor by "
            "brute strength, pick his double-tumbler collar, or buy off the quarry boss.\"";
        s.otherIntro =
            "Blacksmith Vaelen strains against thick salt-crusted leg-irons, soot still caked across his massive "
            "shoulders. \"Soren sent you? Good—my forge-tongs are buried under the third ash-heap! Snap this collar "
            "before the quarry whip-men drag me east, and I'll arm every soul in Saltbone!\"";
        s.skillSuccessLine =
            "\"Brace your heel against the post, Vaelen—I'm wrenching the anchor-pin clean out of the salt-rock. "
            "There! Iron gives before we do.\"";
        s.paragonPitch =
            "\"Slip 3,500 Cats to the quarry-sergeant as an 'accidental death' write-off and walk Vaelen straight to safety.\"";
        s.renegadePitch =
            "\"Tell me where you hid the tempered weapon-blanks, smith—I'll take the steel and leave the wardens your carcass.\"";
        s.climaxIntro =
            "Soren Ash-Link claps a hand on Blacksmith Vaelen's unchained shoulder inside the hidden cistern vault. "
            "\"With Vaelen's hammer free, Saltbone's chains have an expiration date. Choose what you need most.\"";

        s.rewards = {
            MakeCatsReward("s8_c03_cats", "8,200 Cats Rebellion War-Fund",
                           "Hard-saved coin gathered by freed laborers across the Skimsands.",
                           8200, kAnti, 18, 12),
            MakeSkillReward("s8_c03_skill", "Forgemaster's Might (+8 Weapon Smithing, +6 Strength)",
                            "Vaelen teaches you cold-forging iron plates and brute leverage against heavy restraints.",
                            SKILL_WEAPON_SMITH, 8.0f, SKILL_STRENGTH, 6.0f, kAnti, 18, 10),
            MakeForgeReward("s8_c03_forge", "Vaelen's Chain-Breaker Temper (+0.26 Cut, +0.22 Blunt)",
                            "Vaelen folds reclaimed prison-bar steel into your weapon edge, plus 1,800 Cats.",
                            0.26f, 0.22f, 1800, kAnti, 16),
            MakeRecruitReward("s8_c03_recruit", "Recruit Blacksmith Vaelen",
                              "Vaelen hands his tongs to the cellblock apprentices and marches beside you as master smith.",
                              "s8_smith_vaelen", kAnti, 22, 14, "s8_recruited_vaelen")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 4: Corrupt Slaver Warden Assassination or Bribery — Deputy-Warden Malrik
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c04";
        s.sagaName = kSaga;
        s.regionName = "Saltbone Penal Colony";
        s.title = "The Warden's Silver Ledger";
        s.summary = "Corrupt Deputy-Warden Malrik skims Noble tribute and runs a secret execution ledger—assassinate him, blackmail him, or cut a dirty bargain in the salt-tower.";
        s.faction = kAnti;
        s.level = 25;
        s.townPos = kPosSaltbonePrison;
        s.ringIdx = 83;

        s.giverId = "s8_informant_ves";
        s.giverName = "Ves the Scribe";
        s.giverRole = "Prison Ledger Mole";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_warden_malrik";
        s.otherName = "Deputy-Warden Malrik";
        s.otherRole = "Corrupt Slaver Quartermaster";
        s.otherFaction = kGuild;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::AssassinateTarget;
        s.act1Title = "Eliminate or Compromise Deputy-Warden Malrik";
        s.act1Obj = "Infiltrate Deputy-Warden Malrik's salt-tower office in Saltbone Penal Colony and seize his off-book slave ledger.";
        s.skillCheck = SKILL_ASSASSINATION;
        s.skillReq = 30;
        s.skillTag = "ASSASSINATION";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq = 28;
        s.altSkillTag = "STEALTH";
        s.bribeCats = 4200;

        s.relicId = "s8_silver_ledger";
        s.relicName = "Malrik's Off-Book Slave Ledger";
        s.relicDesc = "Silver-clasped accounting book detailing every ghost prisoner, bribed noble, and guard rotation in Saltbone.";
        s.reactsToFlag = "s8_vaelen_freed";
        s.reactsToLine = "\"Blacksmith Vaelen's escape already put Malrik's neck on the Noble chopping block—he's terrified and ready to fold!\"";
        s.paragonFlag = "s8_malrik_exposed";
        s.renegadeFlag = "s8_malrik_partnered";
        s.delayedEventId = "s8_ev_guild_audit_squad";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "\"I copy the guard rosters for Deputy-Warden Malrik by day and slip names to the Anti-Slavers by night. "
            "Malrik just drafted a purge list for twenty cellblock organizers—and he keeps the prison's entire guard "
            "rotation inside his silver ledger. Silence him, blackmail him, or bleed his greed dry.\"";
        s.giverActiveReminder =
            "\"Malrik counts skimmed tribute in the salt-tower office above the north yard. Get that silver ledger "
            "before his purge squad marches into the blocks.\"";
        s.otherIntro =
            "Deputy-Warden Malrik slams a silver-clasped book shut as you step out of the stairwell shadows, sweat "
            "beading beneath his lacquered hat. \"How did a rat climb past my watch?! Wait—don't swing yet! Every "
            "soul in Saltbone has a price. Name yours before I ring the tower bell!\"";
        s.skillSuccessLine =
            "\"Touch that bell-rope and your throat opens before the clapper moves. One pressure-strike to the "
            "neck—sleep tight, Warden, I'm taking the silver ledger.\"";
        s.paragonPitch =
            "\"Take 4,200 Cats in clean getaway silver, hand over the purge list and guard rosters, and vanish into the Skimsands tonight.\"";
        s.renegadePitch =
            "\"Keep your tower, Malrik—cut me in for forty percent of your ghost-prisoner skimming and I'll feed Ves's name to your hounds.\"";
        s.climaxIntro =
            "Ves the Scribe turns the pages of the captured silver ledger by candlelight, mapping every blind spot "
            "in the colony's watchtowers. \"The purge is dead, and Saltbone's gates are wide open on paper. Pick your cut.\"";

        s.rewards = {
            MakeCatsReward("s8_c04_cats", "10,500 Cats Warden's Strongbox",
                           "Embezzled Traders Guild tax silver liberated from Malrik's hidden floorboard.",
                           10500, kAnti, 16, 4),
            MakeSkillReward("s8_c04_skill", "Tower-Shadow Technique (+8 Assassination, +7 Stealth)",
                            "Precision knockout pressure points and silent stairwell movement.",
                            SKILL_ASSASSINATION, 8.0f, SKILL_STEALTH, 7.0f, kAnti, 18, 6),
            MakeForgeReward("s8_c04_forge", "Silent-Steel Precision Hone (+0.25 Cut, +0.12 Blunt)",
                            "Thin-profile razor honing tuned for decisive ambush strikes, plus 2,200 Cats.",
                            0.25f, 0.12f, 2200, kAnti, 14),
            MakeRelicReward("s8_c04_relic", "Saltbone Warden's Pass-Signet",
                            "A heavy bronze seal ring that opens restricted yard checkpoints across the penal colony.",
                            "s8_warden_signet", "Saltbone Warden's Pass-Signet", kAnti, 18, "s8_signet_owned")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 5: Nighttime Tunnel Breakout (22:00-05:00 Night Window + 18h Deadline!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c05";
        s.sagaName = kSaga;
        s.regionName = "Saltbone Penal Colony";
        s.title = "Tunnel Under the Salt-Moon";
        s.summary = "Sapper Kora Dust-Nail dug an escape tunnel to the outer drainage culvert—slip past Searchlight-Captain Henrik during the 22:00-05:00 night window to lead twenty captives free!";
        s.faction = kAnti;
        s.level = 27;
        s.townPos = kPosSaltbonePrison;
        s.ringIdx = 84;

        s.giverId = "s8_digger_kora";
        s.giverName = "Kora Dust-Nail";
        s.giverRole = "Salt-Tunnel Sapper";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_watch_henrik";
        s.otherName = "Searchlight-Captain Henrik";
        s.otherRole = "Night-Watch Houndmaster";
        s.otherFaction = kGuild;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::WaitForTimeWindow;
        s.act1Title = "Execute the Nighttime Tunnel Breakout (22:00-05:00)";
        s.act1Obj = "Strike between 22:00 and 05:00 within 18 hours to neutralize Searchlight-Captain Henrik and open the drainage culvert.";
        s.windowStart = 22;
        s.windowEnd = 5;
        s.deadlineHours = 18.0f;
        s.timeoutText = "Morning light exposed the loose sand at the culvert! Henrik's watch-hounds are swarming—fight your way to the grate!";

        s.skillCheck = SKILL_STEALTH;
        s.skillReq = 32;
        s.skillTag = "STEALTH";
        s.altSkillCheck = SKILL_LOCKPICKING;
        s.altSkillReq = 30;
        s.altSkillTag = "LOCKPICKING";
        s.bribeCats = 4600;

        s.relicId = "s8_culvert_map";
        s.relicName = "Saltbone Sub-Drainage Map";
        s.relicDesc = "Charcoal tunnel map charting every dried storm-culvert and watchtower blind-angle under Saltbone.";
        s.paragonFlag = "s8_tunnel_breakout_clean";
        s.renegadeFlag = "s8_tunnel_collapsed_betrayal";
        s.delayedEventId = "s8_ev_hound_pursuit";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "\"Three months scratching through packed salt with broken spoons—and we're six inches from the outer "
            "storm-grate! Twenty miners are crouched in the dark waiting for tonight's 22:00 to 05:00 shift. Only "
            "Searchlight-Captain Henrik and his lantern patrol stand over the culvert. Clear that grate before dawn!\"";
        s.giverActiveReminder =
            "\"Hit the outer drainage ditch between 22:00 and 05:00 before the 18-hour cave-in window runs out. "
            "Silence Henrik's lamp-tower and pop the storm-grate so twenty souls walk out free.\"";
        s.otherIntro =
            "Searchlight-Captain Henrik sweeps a hooded oil-lantern across the dry drainage culvert, hearing sand "
            "trickle beneath the iron grate. \"Halt! Who's crouching by the storm-bars?! Wait—something's moving "
            "under the grating! Sound the horn—no, wait, drop your weapon, trespasser!\"";
        s.skillSuccessLine =
            "\"Lamp's choked, hound-whistle's cut, and the storm-grate bolts are already sliding free. Twenty "
            "shadows just slipped into the dunes right under your nose, Captain.\"";
        s.paragonPitch =
            "\"Take 4,600 Cats to report a collapsed salt-drain on the south side and pull your lanterns back for ten minutes.\"";
        s.renegadePitch =
            "\"Flood the drainage sluice right now, Captain—collect the bounty for twenty captured tunnelers and wire my finder's fee.\"";
        s.climaxIntro =
            "Kora Dust-Nail pulls her headscarf down in the pre-dawn wind as the last of the twenty freed miners "
            "vanishes over the Skimsands ridge toward Spring. \"Saltbone's walls just cracked wide open. Name your reward.\"";

        s.rewards = {
            MakeCatsReward("s8_c05_cats", "11,500 Cats Underground Railroad Bounty",
                           "Paid out by Spring's Anti-Slaver safehouse network for twenty living souls.",
                           11500, kAnti, 20, 14),
            MakeSkillReward("s8_c05_skill", "Moonless Sapper's Pace (+8 Athletics, +8 Stealth)",
                            "Endless night runs through Skimsands trenches hone your silent sprint.",
                            SKILL_ATHLETICS, 8.0f, SKILL_STEALTH, 8.0f, kAnti, 18, 10),
            MakeRelicReward("s8_c05_relic", "Sapper's Moonless Cloak-Clasp",
                            "A dulled iron cloak-pin worn by Saltbone's tunnel-breakers as proof of the midnight escape.",
                            "s8_night_cloak_clasp", "Sapper's Moonless Cloak-Clasp", kAnti, 18, "s8_sapper_clasp_owned"),
            MakeRecruitReward("s8_c05_recruit", "Recruit Kora Dust-Nail",
                              "Kora shoulders her crowbar and joins your squad as a fearless subterranean scout.",
                              "s8_digger_kora", kAnti, 22, 14, "s8_recruited_kora")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 6: Intercepting the Noble's Slave-Train — Gideon Lash
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c06";
        s.sagaName = kSaga;
        s.regionName = "Skimsands Trade Road";
        s.title = "Ambush on the Noble's Slave-Train";
        s.summary = "A heavily guarded Noble slave-train is marching fifty chained artisans out of Heng toward Saltbone—intercept Caravan-Driver Gideon Lash in the dunes!";
        s.faction = kAnti;
        s.level = 29;
        s.townPos = kPosHeng;
        s.ringIdx = 85;

        s.giverId = "s8_runner_jax";
        s.giverName = "Jax Wind-Cut";
        s.giverRole = "Anti-Slaver Outrider";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_driver_gideon";
        s.otherName = "Gideon Lash";
        s.otherRole = "Noble Slave-Train Master";
        s.otherFaction = kGuild;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Break Gideon Lash's Noble Slave-Train";
        s.act1Obj = "Confront slave-train master Gideon Lash on the Skimsands road and shatter the convoy's chain-line.";
        s.skillCheck = SKILL_KATANAS;
        s.skillReq = 32;
        s.skillTag = "KATANAS";
        s.altSkillCheck = SKILL_CROSSBOWS;
        s.altSkillReq = 30;
        s.altSkillTag = "CROSSBOWS";
        s.bribeCats = 5200;

        s.relicId = "s8_noble_manifest";
        s.relicName = "Noble Slave-Train Charter";
        s.relicDesc = "Gold-leaf human cargo manifest stamped by Heng's noble houses—explosive leverage across the desert.";
        s.reactsToFlag = "s8_tunnel_breakout_clean";
        s.reactsToLine = "\"Half the miners you freed in the Saltbone tunnel breakout are crouched behind the dune crest waiting on your whistle!\"";
        s.paragonFlag = "s8_slave_train_liberated";
        s.renegadeFlag = "s8_slave_train_ransomed";
        s.delayedEventId = "s8_ev_samurai_enforcers";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "\"Hear the iron bells grinding south of Heng? That's Gideon Lash's Noble slave-train—fifty chained "
            "smiths, weavers, and doctors bound for Saltbone's mines. Once those cages cross the colony gate, "
            "they're dead. Hit the lead wagon in the open dunes and unseat Lash before dusk!\"";
        s.giverActiveReminder =
            "\"Gideon Lash rides point ahead of the cage-wagons on the Skimsands road. Break him in steel or "
            "shatter his hitch-chains and watch fifty prisoners scatter to freedom.\"";
        s.otherIntro =
            "Gideon Lash cracks a barbed leather whip from the lead cage-wagon, flanked by lacquered mercenaries. "
            "\"An Anti-Slaver stray blocking a Noble charter? You've got guts, drifter—I'll give you that. Step "
            "aside or I'll fit you for a collar right beside these artisans!\"";
        s.skillSuccessLine =
            "\"One clean draw through the iron hitch-pin—your lead wagon just dropped its axle, Lash, and your "
            "cage doors are swinging wide. Yield before fifty hands pull you down.\"";
        s.paragonPitch =
            "\"Take 5,200 Cats as bogus 'desert loss' buyout, unlock every cage-latch right now, and ride back to Heng with your neck intact.\"";
        s.renegadePitch =
            "\"Spare the doctors for my private buyout and double-chain the rest—I'll split the Noble delivery bonus with you.\"";
        s.climaxIntro =
            "Jax Wind-Cut waves as the last freed artisan sprints toward the northern canyon trail, leaving the "
            "shattered cage-wagons burning in the red sand. \"Heng will roar when they hear this. Take your reward.\"";

        s.rewards = {
            MakeCatsReward("s8_c06_cats", "13,500 Cats Captured Noble Payroll",
                           "Guard-stipend chests cracked straight off the ruined slave-train.",
                           13500, kAnti, 20, 12),
            MakeSkillReward("s8_c06_skill", "Outrider's Flash-Draw (+8 Katanas, +7 Athletics)",
                            "Jax drills you in running draw-cuts and dune-crest pursuit sprints.",
                            SKILL_KATANAS, 8.0f, SKILL_ATHLETICS, 7.0f, kAnti, 20, 10),
            MakeForgeReward("s8_c06_forge", "Skimsands Chain-Slicer Edge (+0.30 Cut, +0.16 Blunt)",
                            "Finely tapered blade work designed to shear iron links and lacquered plate, plus 2,800 Cats.",
                            0.30f, 0.16f, 2800, kAnti, 16),
            MakeRelicReward("s8_c06_relic", "Liberator's Broken-Chain Standard",
                            "A crimson desert scarf knotted around a severed Noble slave-ring—rallies Anti-Slavers on sight.",
                            "s8_broken_shackle_standard", "Liberator's Broken-Chain Standard", kAnti, 22, "s8_standard_owned")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 7: Cellblock Supplies (3x Dried Meat) & Betrayal-Flag Reactivity!
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c07";
        s.sagaName = kSaga;
        s.regionName = "Saltbone Penal Colony";
        s.title = "Poison in the Mess Kettle";
        s.summary = "Cellblock cook Marta Kettle-Scar needs 3x Dried Meat for starving solitary rebels while slaver snitch Pipp 'Ear-to-Stone' doses the prison soup with nerve-sedative.";
        s.faction = kAnti;
        s.level = 30;
        s.townPos = kPosSaltbonePrison;
        s.ringIdx = 86;

        s.giverId = "s8_cook_marta";
        s.giverName = "Marta Kettle-Scar";
        s.giverRole = "Cellblock Cook & Rebel";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_snitch_pipp";
        s.otherName = "Pipp \"Ear-to-Stone\"";
        s.otherRole = "Slaver Cellblock Informant";
        s.otherFaction = kGuild;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::TurnInItems;
        s.act1Title = "Bring 3x Dried Meat or Unmask Snitch Pipp";
        s.act1Obj = "Deliver 3x Dried Meat to Marta Kettle-Scar in Saltbone Penal Colony, or confront informant Pipp over the sedated mess kettle.";
        s.turnInItem = "Dried Meat";
        s.turnInCount = 3;
        s.skillCheck = SKILL_MEDIC;
        s.skillReq = 30;
        s.skillTag = "FIELD MEDIC";
        s.altSkillCheck = SKILL_PERCEPTION;
        s.altSkillReq = 30;
        s.altSkillTag = "PERCEPTION";
        s.bribeCats = 4400;

        s.relicId = "s8_informant_list";
        s.relicName = "Saltbone Snitch Roster";
        s.relicDesc = "Encoded scratch-slate naming every prisoner paid in extra water to spy for High-Warden Veyne.";
        s.reactsToFlag = "s8_malrik_partnered";
        s.reactsToLine = "\"Pipp heard you cut a dirty deal with Deputy-Warden Malrik earlier—he thinks you're on the Guild's payroll and hands over his entire snitch slate!\"";
        s.paragonFlag = "s8_cellblock_united";
        s.renegadeFlag = "s8_snitch_network_bought";
        s.delayedEventId = "s8_ev_solitary_purge";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "\"Don't touch tonight's broth! High-Warden Veyne's pet snitch, Pipp 'Ear-to-Stone,' slipped pale "
            "swamp-root sedative into the rebel kettle so Block A sleeps straight through the uprising signal! "
            "Smuggle me 3x Dried Meat for the solitary fighters—and shut Pipp's poisoned mouth for good.\"";
        s.giverActiveReminder =
            "\"Bring 3x Dried Meat to the kitchen vent, or corner Pipp near the salt-cellar before he sells our "
            "entire cell-leader roster to the High-Warden.\"";
        s.otherIntro =
            "Pipp \"Ear-to-Stone\" darts behind a pile of flour sacks, clutching a tin vial and a chalk-marked "
            "slate. \"Hey—easy now! A man's gotta survive in Saltbone! Marta's rebellion is suicide! Why not let "
            "me whisper your name to Veyne as a friend instead of a corpse?\"";
        s.skillSuccessLine =
            "\"That's distilled blood-weed sedative—too much stops the heart instead of putting folks to sleep. "
            "Hand over the antidote salt and your snitch slate before I make you drink your own vial.\"";
        s.paragonPitch =
            "\"Take 4,400 Cats to buy your own freedom papers off the Guild dock, hand over the snitch list, and stop poisoning fellow prisoners.\"";
        s.renegadePitch =
            "\"Keep dosing Marta's soup—just transfer your informant ring to me so I control who wakes up when the bells ring.\"";
        s.climaxIntro =
            "Marta Kettle-Scar dumps the tainted broth into the sand and passes clean rations through the solitary "
            "bars. \"Every block will be sharp-eyed and hungry for vengeance when the signal fires. Pick your due.\"";

        s.rewards = {
            MakeCatsReward("s8_c07_cats", "12,800 Cats Kitchen-Cellar Stash",
                           "Hidden silver pressed into the kitchen floor-stones by three generations of rebels.",
                           12800, kAnti, 18, 10),
            MakeSkillReward("s8_c07_skill", "Counter-Toxin Vigilance (+8 Field Medic, +8 Perception)",
                            "Marta teaches you poison diagnostics and reading telltale habits in a crowded room.",
                            SKILL_MEDIC, 8.0f, SKILL_PERCEPTION, 8.0f, kAnti, 18, 10),
            MakeRelicReward("s8_c07_relic", "Saltbone Purifier Vial",
                            "A copper apothecary flask filled with desert-charcoal neutralizer prized by rebel scouts.",
                            "s8_antidote_vial", "Saltbone Purifier Vial", kAnti, 18, "s8_purifier_owned"),
            MakeRecruitReward("s8_c07_recruit", "Recruit Marta Kettle-Scar",
                              "Marta trades her ladle for a heavy cleaver and marches with your squad.",
                              "s8_cook_marta", kAnti, 22, 12, "s8_recruited_marta")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 8: Tinfist's Messenger in Chains (FreeSlave + 20h Deadline + Reactivity!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c08";
        s.sagaName = kSaga;
        s.regionName = "Spring";
        s.title = "Tinfist's Messenger in Chains";
        s.summary = "Anti-Slaver courier Lin Swift-Heel was caged by Guild manhunters while carrying Spring's war-code for the Saltbone uprising—free her within 20 hours!";
        s.faction = kAnti;
        s.level = 33;
        s.townPos = kPosSpring;
        s.ringIdx = 87;

        s.giverId = "s8_envoy_kaito";
        s.giverName = "Master Kaito Iron-Palm";
        s.giverRole = "Spring Anti-Slaver Emissary";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_captive_lin";
        s.otherName = "Lin Swift-Heel";
        s.otherRole = "Captured Anti-Slaver Courier";
        s.otherFaction = kAnti;
        s.otherMarker = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::FreeSlave;
        s.act1Title = "Liberate Courier Lin Swift-Heel Within 20 Hours";
        s.act1Obj = "Rescue captured Anti-Slaver courier Lin Swift-Heel from the Guild cage-camp before the 20-hour deadline expires.";
        s.deadlineHours = 20.0f;
        s.timeoutText = "The Guild bounty-hunters broke camp and hauled Lin's cage toward the Saltbone keep! Break them on the march!";

        s.skillCheck = SKILL_MARTIAL_ARTS;
        s.skillReq = 36;
        s.skillTag = "MARTIAL ARTS";
        s.altSkillCheck = SKILL_TOUGHNESS;
        s.altSkillReq = 34;
        s.altSkillTag = "TOUGHNESS";
        s.bribeCats = 5800;

        s.relicId = "s8_spring_war_seal";
        s.relicName = "Spring Fist-and-Chain War Seal";
        s.relicDesc = "Iron medallion stamped in Spring committing an Anti-Slaver strike vanguard to storm Saltbone's outer wall.";
        s.reactsToFlag = "s8_slave_train_liberated";
        s.reactsToLine = "\"The artisans you freed from Gideon Lash's Noble slave-train already tracked Lin's cage-wagon to the ridge—we have the jump on them!\"";
        s.paragonFlag = "s8_spring_backed_uprising";
        s.renegadeFlag = "s8_war_seal_auctioned";
        s.delayedEventId = "s8_ev_antislaver_strike_force";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "\"Saltbone's prisoners cannot break the High-Warden's samurai alone—they need Spring's iron fists at "
            "the eastern wall. My courier Lin Swift-Heel rode south with our war-seal and got netted by Traders "
            "Guild hunters in the passes. You have twenty hours to smash her cage before they reach the colony.\"";
        s.giverActiveReminder =
            "\"Twenty hours, fighter. Lin's caged in the boulder-camp down the ridge. Break her chains in Spring's "
            "unarmed way, soak their bolts, or buy her out before High-Warden Veyne reads our attack plan.\"";
        s.otherIntro =
            "Lin Swift-Heel sits cross-legged inside a scarred iron cage, bruised knuckles wrapped in torn cloth. "
            "\"You carry Spring's stride! Don't mind my ribs—the war-seal's still sewn inside my boot-lining. Pop "
            "this cage door and help me break these slavers before they signal the colony!\"";
        s.skillSuccessLine =
            "\"Two palm-strikes split the slaver captain's breastplate and snapped the cage-bolt clean. Grab your "
            "war-seal, Lin—Spring marches on Saltbone!\"";
        s.paragonPitch =
            "\"Throw 5,800 Cats at the mercenary captain to walk away from a losing Guild contract and unlock Lin's cage right now.\"";
        s.renegadePitch =
            "\"Toss me the Spring war-seal through the bars, Lin—High-Warden Veyne pays triple for advance warning of an Anti-Slaver strike.\"";
        s.climaxIntro =
            "Master Kaito Iron-Palm bows deeply as Lin Swift-Heel sets the unbroken iron war-seal upon the war-table. "
            "\"Spring's strike vanguard moves at moonrise. Saltbone's chains will shatter—claim your earned honor.\"";

        s.rewards = {
            MakeCatsReward("s8_c08_cats", "15,000 Cats Spring War-Treasury",
                           "Direct war-chest disbursement from the Anti-Slaver leadership in Spring.",
                           15000, kAnti, 22, 14),
            MakeSkillReward("s8_c08_skill", "Iron-Palm Crucible (+9 Martial Arts, +8 Toughness)",
                            "Master Kaito tempers your fists and stance in Spring's legendary unarmed discipline.",
                            SKILL_MARTIAL_ARTS, 9.0f, SKILL_TOUGHNESS, 8.0f, kAnti, 22, 14),
            MakeForgeReward("s8_c08_forge", "Spring Vanguard Tempering (+0.34 Cut, +0.28 Blunt)",
                            "Mountain-quenched balance work worthy of Anti-Slaver captains, plus 3,200 Cats.",
                            0.34f, 0.28f, 3200, kAnti, 18),
            MakeRecruitReward("s8_c08_recruit", "Recruit Lin Swift-Heel",
                              "Refusing to sit out the final storming of Saltbone, Lin Swift-Heel joins your squad.",
                              "s8_captive_lin", kAnti, 25, 16, "s8_recruited_lin")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 9: The Arena-Master's Last Wager — Executioner Vorn Iron-Yoke
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c09";
        s.sagaName = kSaga;
        s.regionName = "Saltbone Penal Colony";
        s.title = "The Arena-Master's Last Wager";
        s.summary = "To seize Saltbone's inner armory before the uprising, defeat Executioner Vorn Iron-Yoke in the central blood-pit and wrench the armory vault key from his belt!";
        s.faction = kAnti;
        s.level = 36;
        s.townPos = kPosSaltbonePrison;
        s.ringIdx = 88;

        s.giverId = "s8_gladiator_darius";
        s.giverName = "Darius \"Chain-Sworn\"";
        s.giverRole = "Rebel Pit-Brother";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_exec_vorn";
        s.otherName = "Executioner Vorn Iron-Yoke";
        s.otherRole = "Saltbone Pit-Executioner";
        s.otherFaction = kGuild;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Defeat Executioner Vorn in the Central Blood-Pit";
        s.act1Obj = "Face Executioner Vorn Iron-Yoke in Saltbone's grand pit and seize the inner-armory vault key.";
        s.skillCheck = SKILL_HEAVY;
        s.skillReq = 36;
        s.skillTag = "HEAVY WEAPONS";
        s.altSkillCheck = SKILL_MELEE_DEFENCE;
        s.altSkillReq = 36;
        s.altSkillTag = "MELEE DEFENCE";
        s.bribeCats = 6500;

        s.relicId = "s8_armory_key";
        s.relicName = "Saltbone Inner-Armory Vault Key";
        s.relicDesc = "Massive toothed brass key that unlocks three hundred confiscated blades inside Saltbone Keep.";
        s.reactsToFlag = "s8_pit_inspired";
        s.reactsToLine = "\"Ever since you humbled Krag in the blood-sand, half the arena guards refuse to step into the ring to save Vorn.\"";
        s.paragonFlag = "s8_armory_seized";
        s.renegadeFlag = "s8_arena_crown_claimed";
        s.delayedEventId = "s8_ev_guild_legion_march";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "\"Every cellblock is coiled like a spring, waiting on Crixus's war-horn. One lock stands between two "
            "hundred rebels and the armory's blades—and Executioner Vorn Iron-Yoke wears that key chained to his "
            "heavy Plank! Step into the grand pit, drop the butcher, and arm the uprising!\"";
        s.giverActiveReminder =
            "\"Vorn swings a slab of iron twice a man's width in the center of the arena. Break his momentum, take "
            "the armory vault key, and Crixus will blow the horn for the keep!\"";
        s.otherIntro =
            "Executioner Vorn Iron-Yoke drags a scarred Plank across the blood-stained salt, grinding sparks from "
            "the stone curb. \"Rebels! Rats chewing on iron bars! Come die loud so the cellblocks hear their savior "
            "crack in half!\"";
        s.skillSuccessLine =
            "\"Your heavy Plank over-commits three feet past center on every downward chop. Catch the flat, twist "
            "your wrists—and your weapon's mine. Drop the armory key, Vorn.\"";
        s.paragonPitch =
            "\"Take 6,500 Cats in arena-purse silver, drop the armory key in the sand, and walk out of Saltbone before the cellblocks tear you apart.\"";
        s.renegadePitch =
            "\"Keep the armory locked for now—declare me Grand Champion of Saltbone and we'll extort double tribute from both Nobles and rebels.\"";
        s.climaxIntro =
            "Darius \"Chain-Sworn\" raises the heavy brass armory key to a deafening roar as steel blades pour out "
            "into hundreds of scarred hands. \"The yard is ours! Crixus is waiting at the keep gate for the final push.\"";

        s.rewards = {
            MakeCatsReward("s8_c09_cats", "17,500 Cats Arena Vault Purse",
                           "Every wager box from the Nobles' high gallery emptied into your satchel.",
                           17500, kAnti, 22, 8),
            MakeSkillReward("s8_c09_skill", "Pit-Breaker's Form (+9 Heavy Weapons, +9 Melee Defence)",
                            "Hardened defensive leverage and crushing counter-weight mastery from the grand pit.",
                            SKILL_HEAVY, 9.0f, SKILL_MELEE_DEFENCE, 9.0f, kAnti, 22, 10),
            MakeForgeReward("s8_c09_forge", "Armory Master-Tempering (+0.38 Cut, +0.34 Blunt)",
                            "Reforged using confiscated Traders Guild masterwork billets, plus 4,000 Cats.",
                            0.38f, 0.34f, 4000, kAnti, 18),
            MakeRelicReward("s8_c09_relic", "Shattered Iron-Yoke Crest",
                            "Vorn's split steel pauldron—proof across the Skimsands that Saltbone's butcher fell.",
                            "s8_executioner_collar", "Shattered Iron-Yoke Crest", kAnti, 22, "s8_yoke_crest_owned")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // Chain 10 CLIMAX: "Uprising at Saltbone Colony" (saltbone_prison Deed / Gladiator Champion / +12 MA+STR / 25,000 Cats!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id = "saga8_c10";
        s.sagaName = kSaga;
        s.regionName = "Saltbone Penal Colony";
        s.townId = "saltbone_prison";
        s.title = "Uprising at Saltbone Colony";
        s.summary = "Gladiator Champion Crixus 'Salt-Breaker' sounds the war-horn across the cellblocks—storm Saltbone Keep and bring down High-Warden Cassian Veyne to decide the colony's fate!";
        s.faction = kAnti;
        s.level = 42;
        s.townPos = kPosSaltbonePrison;
        s.ringIdx = 89;

        s.giverId = "s8_champion_sparta";
        s.giverName = "Crixus \"Salt-Breaker\"";
        s.giverRole = "Gladiator Champion of Saltbone";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s8_highwarden_veyne";
        s.otherName = "High-Warden Cassian Veyne";
        s.otherRole = "Traders Guild Lord-Gaoler";
        s.otherFaction = kGuild;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Bring Down High-Warden Cassian Veyne";
        s.act1Obj = "Storm the Saltbone Keep courtyard and defeat High-Warden Cassian Veyne in the climactic battle for Saltbone Penal Colony.";
        s.skillCheck = SKILL_MARTIAL_ARTS;
        s.skillReq = 42;
        s.skillTag = "MARTIAL ARTS";
        s.altSkillCheck = SKILL_STRENGTH;
        s.altSkillReq = 40;
        s.altSkillTag = "STRENGTH";
        s.bribeCats = 10000;

        s.relicId = "s8_saltbone_deed_seal";
        s.relicName = "Broken Chains & Deed of Saltbone Colony";
        s.relicDesc = "The Traders Guild colony seal cracked across a liberated iron shackle—symbol of the great Skimsands uprising.";
        s.reactsToFlag = "s8_spring_backed_uprising";
        s.reactsToLine = "\"Spring's Anti-Slaver strike vanguard just scaled the eastern salt-wall—High-Warden Veyne's garrison is surrounded and crumbling!\"";
        s.paragonFlag = "s8_saltbone_liberated";
        s.renegadeFlag = "s8_saltbone_new_tyrant";
        s.delayedEventId = "s8_ev_traders_guild_embargo";
        s.delayedEventHours = 16.0f;

        s.giverPitch =
            "\"Hear the cellblocks?! Two hundred broken collars hammering the iron stairs as one! This is our "
            "moment—no more pits, no more whips, no more dying in the salt for Heng's silk! High-Warden Cassian "
            "Veyne locked himself behind the Keep banners with his gilded samurai. Tear him off his throne with me!\"";
        s.giverActiveReminder =
            "\"Veyne waits in the Saltbone Keep courtyard in gilded plate. End his reign—by steel, bare fist, or "
            "shattering his nerve—and Saltbone Penal Colony becomes a free fortress forever!\"";
        s.otherIntro =
            "High-Warden Cassian Veyne draws a gleaming Meitou-grade sabre beneath the burning Traders Guild banner, "
            "stepping over shattered shackles. \"Animals! Everything you eat, every drop of water in this desert "
            "belongs to the Guild! Come then, rebel—show me what freedom buys against steel!\"";
        s.skillSuccessLine =
            "\"Gilded armor slows your shoulders, Veyne—watch how an Anti-Slaver palm-strike caves masterwork plate "
            "inward. Kneel in the salt you forced three thousand souls to bleed in.\"";
        s.paragonPitch =
            "\"Take 10,000 Cats as hostage-ransom passage back to Heng, sign the unconditional liberation deed of Saltbone Colony, and never set foot in the Skimsands again.\"";
        s.renegadePitch =
            "\"Your garrison is finished, Veyne—hand me the Saltbone deed and the 25,000-Cat vault key, and I'll run these mines under a new banner while you flee.\"";
        s.climaxIntro =
            "The Traders Guild banner plunges in flames from the high salt-tower as hundreds of freed gladiators, "
            "smiths, and miners flood the sun-drenched courtyard. Crixus \"Salt-Breaker\" drops Veyne's broken "
            "chains at your feet. \"Saltbone is free—and its legend bears your name. Claim the colony deed, take "
            "me at your shoulder, master our pit-art, or empty the slavers' vault!\"";

        s.rewards = {
            MakeDeedReward("s8_c10_deed", "Liberate & Claim Saltbone Colony Deed",
                           "Claim Saltbone Penal Colony as a liberated free-fortress under your deed (transfers building & town ownership, or 25,000 Cats stipend).",
                           "saltbone_prison", 25000, kAnti, 30, 20, "s8_deed_saltbone"),
            MakeRecruitReward("s8_c10_recruit", "Recruit Crixus \"Salt-Breaker\" (Gladiator Champion)",
                              "Saltbone's undefeated rebel Gladiator Champion swears blood-oath to march at your side across Kenshi.",
                              "s8_champion_sparta", kAnti, 25, 20, "s8_recruited_champion"),
            MakeSkillReward("s8_c10_skill", "Unchained Gladiator's Ascension (+12 Martial Arts, +12 Strength)",
                            "Forged in pit-fire and prison revolution, your unarmed strike power and raw strength ascend permanently.",
                            SKILL_MARTIAL_ARTS, 12.0f, SKILL_STRENGTH, 12.0f, kAnti, 24, 15, "s8_gladiator_ascension"),
            MakeCatsReward("s8_c10_cats", "25,000 Cats Slaver Vault Spoils",
                           "Crack open High-Warden Veyne's entire iron treasury chest and pocket 25,000 Cats.",
                           25000, kAnti, 15, -5, "s8_claimed_vault_cats")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
