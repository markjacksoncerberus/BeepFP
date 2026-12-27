#include "rpg/quest_builder_helpers.h"

namespace bfp {

void PopulateSaga3_RedSandsCorsairs(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;
    const QuestFactionId kFac = QuestFactionId::RedSandsCorsairs;
    const std::string kSaga   = "Red Sands Corsairs";
    const std::string kRegion = "Rusthull Haven";

    // =========================================================================
    // CHAIN 1 (saga3_c01): Ribs of the Fallen Tanker — Sky-Tanker Salvage
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c01";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Ribs of the Fallen Tanker";
        s.summary     = "Brace the groaning steel ribs of Rusthull Haven's sky-tanker hull before a Traders Guild claim-jumper strips the keel.";
        s.faction     = kFac;
        s.level       = 14;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 30;

        s.giverId     = "s3_g01";
        s.giverName   = "Bosun Kestrel-Iron";
        s.giverRole   = "Hullwright & Salvage Foreman";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId      = "s3_o01";
        s.otherName    = "Dredge-Master Olin";
        s.otherRole    = "Traders Guild Claim-Jumper";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Keel Bulkhead Salvage";
        s.act1Obj     = "Bring 3x Iron Plates to Bosun Kestrel-Iron, or confront Dredge-Master Olin stripping the lower ribs.";
        s.turnInItem  = "Iron Plates";
        s.turnInCount = 3;

        s.skillCheck    = SKILL_SCIENCE;
        s.skillReq      = 22;
        s.skillTag      = "SCIENCE";
        s.altSkillCheck = SKILL_LOCKPICKING;
        s.altSkillReq   = 20;
        s.altSkillTag   = "LOCKPICKING";
        s.bribeCats     = 2200;

        s.relicId       = "s3_relic_keel_gyro";
        s.relicName     = "Sky-Tanker Keel Gyroscope";
        s.relicDesc     = "A brass-cased pre-collapse stabilizer gyroscope pried from Rusthull Haven's tilted keel.";
        s.paragonFlag   = "s3_tanker_saved";
        s.renegadeFlag  = "s3_tanker_sold";
        s.delayedEventId    = "s3_ev_hull_surge";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Hear that metallic groan overhead? That's forty thousand tons of pre-collapse sky-tanker settling deeper "
            "into the dunes. Rusthull Haven lives inside these ribs, drifter. I need three heavy Iron Plates welded "
            "across the aft spine before dusk — and worse, a Traders Guild vulture named Dredge-Master Olin is torching "
            "bolts off the lower keel with a forged salvage writ.";
        s.giverActiveReminder =
            "Bring me 3x Iron Plates to brace the bulkhead, or go down to the sand-choked keel and shut Dredge-Master "
            "Olin's cutting crew down for good. Keep your head low — the lower ribs drop sharp.";
        s.otherIntro =
            "Dredge-Master Olin taps a glowing plasma-cutter against a riveted hull beam as sand hisses through the vents. "
            "\"Easy, Corsair lapdog. I hold a genuine Sho-Battai scrap-license for everything below the waterline — or "
            "whatever counts as a waterline in this blasted desert. Step aside or make me an offer worth my torches.\"";
        s.skillSuccessLine =
            "Your cutting angle is about to shear the load-bearing keel truss — one more inch and six hundred tons of hull crushes your whole crew.";
        s.paragonPitch =
            "Take 2,200 Cats to buy out your Traders Guild writ and hand over the Keel Gyroscope cleanly.";
        s.renegadePitch =
            "Forget the Bosun. Split the scrap profit with me and I'll sign off on stripping the whole aft ribcage.";
        s.climaxIntro =
            "Bosun Kestrel-Iron wipes weld-soot from her goggles and stares up at the newly braced sky-tanker arch. "
            "\"The ribs held, and the haven breathes another decade. You earned first pick from the salvage locker, drifter.\"";

        s.rewards = {
            MakeCatsReward("s3_c01_cats", "Salvage Locker Cut (5,200 Cats)",
                           "Claim a heavy pouch of stamped salvage Cats straight from the dockhouse safe.",
                           5200, kFac, 12, 0, "s3_tanker_saved"),
            MakeSkillReward("s3_c01_skill", "Hullwright Structural Mastery (+6 Science / +5 Weapon Smith)",
                            "Study pre-collapse sky-tanker metallurgy and frame engineering with Kestrel-Iron.",
                            SKILL_SCIENCE, 6.0f, SKILL_WEAPON_SMITH, 5.0f, kFac, 14, 5, "s3_tanker_saved"),
            MakeForgeReward("s3_c01_forge", "Keel-Riveted Blade Tempering",
                            "Reinforce your equipped weapon with salvaged tanker-keel alloy plates.",
                            0.24f, 0.16f, 1200, kFac, 12, "s3_tanker_saved"),
            MakeRecruitReward("s3_c01_recruit", "Recruit Bosun Kestrel-Iron",
                              "Bring the veteran sky-tanker hullwright into your squad as an engineer and fighter.",
                              "s3_g01", kFac, 16, 8, "s3_tanker_saved")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 2 (saga3_c02): Crosshairs Over the Salt Flats — Crossbow Sniper Duel
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c02";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Crosshairs Over the Salt Flats";
        s.summary     = "Answer a lethal crossbow honor duel against renegade sharpshooter Hawkeye Vex on the sun-bleached dunes.";
        s.faction     = kFac;
        s.level       = 18;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 31;

        s.giverId     = "s3_g02";
        s.giverName   = "Deadeye Mara";
        s.giverRole   = "Corsair Ballistics Mistress";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s3_o02";
        s.otherName       = "Hawkeye Vex";
        s.otherRole       = "Renegade Eagle's Cross Marksman";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherCanRecruit = true;

        s.act1Type   = ObjectiveType::WinDuel;
        s.act1Title  = "Salt-Ridge Sniper Duel";
        s.act1Obj    = "Meet Hawkeye Vex on the salt flats outside Rusthull Haven and defeat or out-shoot him.";

        s.skillCheck    = SKILL_CROSSBOWS;
        s.skillReq      = 28;
        s.skillTag      = "CROSSBOWS";
        s.altSkillCheck = SKILL_PERCEPTION;
        s.altSkillReq   = 26;
        s.altSkillTag   = "PERCEPTION";
        s.bribeCats     = 2600;

        s.relicId       = "s3_relic_windage_lens";
        s.relicName     = "Pre-Collapse Rangefinder Lens";
        s.relicDesc     = "A crystal-ground optic sight calibrated for hundred-meter Great Desert crosswinds.";
        s.paragonFlag   = "s3_vex_humbled";
        s.renegadeFlag  = "s3_vex_rigged";
        s.delayedEventId    = "s3_ev_sniper_feud";
        s.delayedEventHours = 7.0f;

        s.giverPitch =
            "Hawkeye Vex used to be our best watchtower gunner until his ego swelled bigger than a Leviathan's gut. "
            "Now he's perched out on the salt ridge, pinning supply runners in the dust and boasting nobody on the "
            "Great Desert Coast can match his Eagle's Cross. Go out there and humble him under Corsair duel rules.";
        s.giverActiveReminder =
            "Watch the heat shimmer on the salt flats — Vex zeroes his bolts three clicks left for the coastal wind. "
            "Beat him in a fair duel or out-read his ballistics before he kills one of our apprentices.";
        s.otherIntro =
            "Hawkeye Vex lowers a polished Eagle's Cross, a cold smile cracking beneath his sand-scarf. \"Deadeye Mara "
            "sent fresh meat? Good. My trigger finger was getting stiff. Step across the chalk line and let's see if "
            "you can breathe faster than a steel-tipped bolt flies.\"";
        s.skillSuccessLine =
            "Your bowstring's frayed two inches off the cam and you're compensating four mils high for a wind that already shifted east. Drop the bluff.";
        s.paragonPitch =
            "Take 2,600 Cats as a clean wager payout, lower your bow, and come back to the watchtowers where you belong.";
        s.renegadePitch =
            "Split the ambush loot with me instead — we'll bleed Mara's caravans from the ridge and double our take.";
        s.climaxIntro =
            "Deadeye Mara whistles softly as she inspects your scored bolt-tally. \"Nobody's shut Hawkeye Vex up in "
            "five dry seasons. The whole watchtower line is cheering your name — name your prize, sharpshooter.\"";

        s.rewards = {
            MakeCatsReward("s3_c02_cats", "Sniper's Wager Purse (6,400 Cats)",
                           "Collect the watchtower betting pool stacked against Hawkeye Vex.",
                           6400, kFac, 12, 0),
            MakeSkillReward("s3_c02_skill", "Coastal Windage Drills (+8 Crossbows / +6 Perception)",
                            "Train long-range desert ballistics and thermal-mirage tracking with Deadeye Mara.",
                            SKILL_CROSSBOWS, 8.0f, SKILL_PERCEPTION, 6.0f, kFac, 15, 6),
            MakeRecruitReward("s3_c02_recruit", "Recruit Hawkeye Vex",
                              "Humbled by your mastery, the elite Eagle's Cross marksman pledges his bolts to your banner.",
                              "s3_o02", kFac, 16, 8),
            MakeRelicReward("s3_c02_relic", "Hawkeye's Hair-Trigger Assembly",
                            "A precision-milled crossbow trigger relic prized by desert sharpshooters.",
                            "s3_relic_hawks_trigger", "Hawkeye's Hair-Trigger Assembly", kFac, 15)
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 3 (saga3_c03): Midnight Contraband Run — Night Window + 16h Deadline
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c03";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Midnight Contraband Run";
        s.summary     = "Slip banned sky-capacitor crates past United Cities reef customs between 22:00 and 05:00 before the 16-hour tide closes.";
        s.faction     = kFac;
        s.level       = 22;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 32;

        s.giverId     = "s3_g03";
        s.giverName   = "Sable Tide-Runner";
        s.giverRole   = "Night-Manifest Quartermaster";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s3_o03";
        s.otherName     = "Customs Warden Garrik";
        s.otherRole     = "United Cities Reef Inspector";
        s.otherFaction  = QuestFactionId::TradersGuild;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type      = ObjectiveType::WaitForTimeWindow;
        s.act1Title     = "Nocturnal Reef Crossing (22:00-05:00)";
        s.act1Obj       = "Slip past Customs Warden Garrik during the 22:00-05:00 night window within 16 hours.";
        s.windowStart   = 22;
        s.windowEnd     = 5;
        s.deadlineHours = 16.0f;
        s.timeoutText   = "Dawn broke over the reef! Customs Warden Garrik impounded the skiff — break his checkpoint by force or deal.";

        s.skillCheck    = SKILL_STEALTH;
        s.skillReq      = 30;
        s.skillTag      = "STEALTH";
        s.altSkillCheck = SKILL_ATHLETICS;
        s.altSkillReq   = 26;
        s.altSkillTag   = "ATHLETICS";
        s.bribeCats     = 3000;

        s.reactsToFlag  = "s3_tanker_saved";
        s.reactsToLine  = "[WORLD MEMORY] Use Bosun Kestrel-Iron's braced tanker crane to swing the crates over the reef wall unseen.";

        s.relicId       = "s3_relic_tide_manifest";
        s.relicName     = "Encrypted Tide-Runner Manifest";
        s.relicDesc     = "Wax-sealed contraband ledger charting every blind spot in the Sho-Battai patrol grid.";
        s.paragonFlag   = "s3_smuggle_clean";
        s.renegadeFlag  = "s3_smuggle_ratted";
        s.delayedEventId    = "s3_ev_customs_raid";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Three crates of pre-collapse power capacitors are sitting on a sandbar half a click out, and United Cities "
            "Customs Warden Garrik has lantern-boats combing the shallows. We move strictly between 22:00 and 05:00 when "
            "the coastal fog hugs the rust-pilings — and you've got sixteen hours before the spring tide swallows the drop.";
        s.giverActiveReminder =
            "Wait for nightfall (22:00-05:00) and don't let the 16-hour clock bleed dry. Garrik's inspectors carry "
            "flare-bolts, so stay silent or hit fast.";
        s.otherIntro =
            "Customs Warden Garrik swings a shuttered brass lantern across the wet sand, illuminating your boots. "
            "\"Halt in the name of Emperor Tengu's Trade Board! Unmarked crates at this hour mean Corsair smuggling — "
            "and smugglers pay in shackles or silver.\"";
        s.skillSuccessLine =
            "Slip behind the salt-crusted piling while his lantern sweeps seaward, haul the crates silently, and vanish before his boots turn.";
        s.paragonPitch =
            "Here's 3,000 Cats in 'harbor anchorage fees.' Stamp the manifest clean and nobody bleeds on the rocks tonight.";
        s.renegadePitch =
            "Hand me the informant bounty right now and I'll give you Sable Tide-Runner's secret cave coordinates.";
        s.climaxIntro =
            "Sable Tide-Runner snaps the seals on the recovered capacitor crates and exhales a sharp laugh. "
            "\"Dry as bone and humming with juice. You run the night tide like a born Corsair — pick your reward.\"";

        s.rewards = {
            MakeCatsReward("s3_c03_cats", "Contraband Cut (8,500 Cats)",
                           "Take your clean smuggler's share from the black-market capacitor buyers.",
                           8500, kFac, 14, 0),
            MakeSkillReward("s3_c03_skill", "Reef-Runner Shadowcraft (+8 Stealth / +6 Thieving)",
                            "Learn nocturnal silt-stepping and silent cargo-lifting from Sable's smuggling crew.",
                            SKILL_STEALTH, 8.0f, SKILL_THIEVING, 6.0f, kFac, 15, 4),
            MakeForgeReward("s3_c03_forge", "Black-Oiled Night-Blade Finish",
                            "Coat and hone your weapon with non-reflective reef-tar and hardened steel edge-work.",
                            0.30f, 0.14f, 1500, kFac, 13),
            MakeRelicReward("s3_c03_relic", "Tide-Runner Signal Lantern",
                            "A hooded violet-glass smuggler lantern that marks safe midnight passages across the coast.",
                            "s3_relic_tide_beacon", "Tide-Runner Signal Lantern", kFac, 16)
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 4 (saga3_c04): Mutiny in the Aft Bilge — Assassination / Double-Cross
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c04";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Mutiny in the Aft Bilge";
        s.summary     = "Hunt down Quartermaster Scurv before he sells Rusthull Haven's drydock codes to Swamp Syndicate sharks.";
        s.faction     = kFac;
        s.level       = 25;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 33;

        s.giverId     = "s3_g04";
        s.giverName   = "First Mate Darrow";
        s.giverRole   = "Deck Enforcer of Rusthull";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s3_o04";
        s.otherName     = "Quartermaster Scurv";
        s.otherRole     = "Mutineer Ringleader";
        s.otherFaction  = QuestFactionId::SwampSyndicate;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type   = ObjectiveType::AssassinateTarget;
        s.act1Title  = "Silence the Aft Bilge Mutiny";
        s.act1Obj    = "Confront Quartermaster Scurv in the rusted aft bilge — eliminate him, expose his ledger, or cut a darker deal.";

        s.skillCheck    = SKILL_ASSASSINATION;
        s.skillReq      = 32;
        s.skillTag      = "ASSASSINATION";
        s.altSkillCheck = SKILL_PERCEPTION;
        s.altSkillReq   = 30;
        s.altSkillTag   = "PERCEPTION";
        s.bribeCats     = 3400;

        s.relicId       = "s3_relic_mutiny_ledger";
        s.relicName     = "Scurv's Skimmed-Plunder Ledger";
        s.relicDesc     = "Blood-smudged accounting book listing every Corsair bribed by Swamp Syndicate brokers.";
        s.paragonFlag   = "s3_mutiny_crushed";
        s.renegadeFlag  = "s3_mutiny_backed";
        s.delayedEventId    = "s3_ev_bilge_mutiny";
        s.delayedEventHours = 5.0f;

        s.giverPitch =
            "Every bolt of crossbow ammo and half our rum barrels have been bleeding out of the aft hold for a month. "
            "I tracked the leak straight to Quartermaster Scurv — the rat's meeting Swamp Syndicate couriers down in the "
            "bilge tonight to sell our turret passwords. End his mutiny before dawn breaks red over this hull.";
        s.giverActiveReminder =
            "Scurv never walks without a concealed dirk and two bought deckhands. Drop him quiet, prove his treason, "
            "or drag his ledger back to the bridge.";
        s.otherIntro =
            "Quartermaster Scurv leans against an oil drum, flipping a Shark-minted silver token between scarred knuckles. "
            "\"Darrow sent an outsider to do his dirty work? Smart man — he knew his own crew wouldn't draw on me. "
            "Before you swing, ask yourself whether Corsair honor pays better than Syndicate gold.\"";
        s.skillSuccessLine =
            "Drop from the overhead catwalk in a single silent blur, press steel to Scurv's carotid, and strip the bilge ledger clean.";
        s.paragonPitch =
            "Pay off your indebted deckhands with these 3,400 Cats, turn in the ledger, and walk out of Rusthull alive.";
        s.renegadePitch =
            "Keep the turret codes, Scurv. I'll tell Darrow you drowned in the bilge — for half the Syndicate payout.";
        s.climaxIntro =
            "First Mate Darrow slams the recovered ledger shut on the chart table, his jaw finally unclenching. "
            "\"The bilge is ours again, and the traitors scattered like sand-fleas. Take your pick from the captain's chest.\"";

        s.rewards = {
            MakeCatsReward("s3_c04_cats", "Confiscated Mutiny Hoard (9,200 Cats)",
                           "Claim the unlaundered Cats hidden beneath Scurv's bilge floorboard.",
                           9200, kFac, 14, 0, "s3_mutiny_crushed"),
            MakeSkillReward("s3_c04_skill", "Close-Quarters Deck Execution (+8 Assassination / +6 Dexterity)",
                            "Drill ruthless tight-corridor takedowns with First Mate Darrow.",
                            SKILL_ASSASSINATION, 8.0f, SKILL_DEXTERITY, 6.0f, kFac, 15, 2, "s3_mutiny_crushed"),
            MakeForgeReward("s3_c04_forge", "Bilge-Steel Dirk Tempering",
                            "Reforge your weapon's balance for lightning-fast deck-boarding strikes.",
                            0.34f, 0.16f, 1800, kFac, 14, "s3_mutiny_crushed"),
            MakeRecruitReward("s3_c04_recruit", "Recruit First Mate Darrow",
                              "Recruit the battle-hardened Corsair deck enforcer to stand shoulder to shoulder with you.",
                              "s3_g04", kFac, 18, 6, "s3_mutiny_crushed")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 5 (saga3_c05): Chains on the Astrolabe — Press-Ganged Navigator Rescue
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c05";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Chains on the Astrolabe";
        s.summary     = "Liberate press-ganged star-cartographer Navigator Lyra-Sands from a Noble slaver pen along the desert coast.";
        s.faction     = kFac;
        s.level       = 28;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 34;

        s.giverId     = "s3_g05";
        s.giverName   = "Old Barnacle Jeth";
        s.giverRole   = "Retired Dune-Pilot";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s3_o05";
        s.otherName       = "Navigator Lyra-Sands";
        s.otherRole       = "Press-Ganged Star-Cartographer";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive  = true;
        s.otherCanRecruit = true;

        s.act1Type   = ObjectiveType::FreeSlave;
        s.act1Title  = "Break the Slaver Shackles";
        s.act1Obj    = "Free Navigator Lyra-Sands from her coastal slaver cage via lockpicking, ransom, or combat.";

        s.skillCheck    = SKILL_LOCKPICKING;
        s.skillReq      = 34;
        s.skillTag      = "LOCKPICKING";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 32;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 3800;

        s.relicId       = "s3_relic_brass_sextant";
        s.relicName     = "Lyra's Brass Astrolabe";
        s.relicDesc     = "Etched with secret Great Desert dune-wells and ancient sky-ship flight corridors.";
        s.paragonFlag   = "s3_lyra_freed";
        s.renegadeFlag  = "s3_lyra_betrayed";
        s.delayedEventId    = "s3_ev_slaver_bounty";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "My eyes went milky from desert glare ten winters back, so I passed every dune-chart in my skull to my "
            "apprentice, Navigator Lyra-Sands. Last night Noble slavers netted her while she was sighting stars off the "
            "east dunes. If they drag her to Sho-Battai's stone camps, Rusthull loses its best pathfinder forever.";
        s.giverActiveReminder =
            "Her cage sits by the salt-crusted slave-post east of the hull. Pick the shackle pins, smash the wardens, "
            "or throw coin in their teeth — just bring Lyra home free.";
        s.otherIntro =
            "Navigator Lyra-Sands grips the iron bars of her sun-baked cage, her wrists chafed raw by slaver manacles. "
            "\"Jeth sent you? Listen fast — the warden's caravan moves within the hour, and they took my brass astrolabe "
            "to sell to a Noble collector. Break these cuffs and I'll chart you a road straight through hell.\"";
        s.skillSuccessLine =
            "Slide twin tension picks into the heavy UC manacle tumblers — click, snap — and slide the cage bolt open without waking the guards.";
        s.paragonPitch =
            "Count out 3,800 Cats to buy her freedom papers on the spot and shatter the manacles right in front of the slaver.";
        s.renegadePitch =
            "Sorry, Lyra — the slaver captain offered me double for your astrolabe and your silence. Enjoy the mines.";
        s.climaxIntro =
            "Old Barnacle Jeth blinks back grit as Lyra clasps his weathered hands. \"By the dry seas, you actually "
            "pulled her out of the chains! Rusthull owes you a debt written in starlight — take your pick.\"";

        s.rewards = {
            MakeCatsReward("s3_c05_cats", "Pilot Guild Gratitude (9,800 Cats)",
                           "Accept the pooled savings of Rusthull's grateful dune-runners and scouts.",
                           9800, kFac, 15, 10, "s3_lyra_freed"),
            MakeSkillReward("s3_c05_skill", "Shackle-Breaker Agility (+8 Lockpicking / +7 Athletics)",
                            "Master slave-lock bypassing and full-sprint desert extraction routes.",
                            SKILL_LOCKPICKING, 8.0f, SKILL_ATHLETICS, 7.0f, kFac, 16, 12, "s3_lyra_freed"),
            MakeRecruitReward("s3_c05_recruit", "Recruit Navigator Lyra-Sands",
                              "Freed from slavery, the brilliant star-cartographer joins your squad as scout and gunner.",
                              "s3_o05", kFac, 18, 15, "s3_lyra_freed"),
            MakeRelicReward("s3_c05_relic", "Great Desert Star-Compass",
                            "A magnetic brass relic compass that points cleanly through blinding sandstorms.",
                            "s3_relic_dune_compass", "Great Desert Star-Compass", kFac, 16, "s3_lyra_freed")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 6 (saga3_c06): Copper for the Sky-Turbine — 2x Copper Salvage
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c06";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Copper for the Sky-Turbine";
        s.summary     = "Deliver 2x Copper to rewind Rusthull's wind-turbine dynamo or outwit Tech Hunter scavenger Baron Krell.";
        s.faction     = kFac;
        s.level       = 30;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 35;

        s.giverId     = "s3_g06";
        s.giverName   = "Sparks Velka";
        s.giverRole   = "Sky-Turbine Artificer";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId      = "s3_o06";
        s.otherName    = "Scavenger Baron Krell";
        s.otherRole    = "Sand-Skimmer Scrap Lord";
        s.otherFaction = QuestFactionId::TechHunters;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Wind-Turbine Copper Rewind";
        s.act1Obj     = "Bring 2x Copper to Sparks Velka, or wrestle the insulated coils away from Scavenger Baron Krell.";
        s.turnInItem  = "Copper";
        s.turnInCount = 2;

        s.skillCheck    = SKILL_ROBOTICS;
        s.skillReq      = 34;
        s.skillTag      = "ROBOTICS";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq   = 32;
        s.altSkillTag   = "SCIENCE";
        s.bribeCats     = 4000;

        s.reactsToFlag  = "s3_mutiny_crushed";
        s.reactsToLine  = "[WORLD MEMORY] With Scurv's mutiny crushed, tap the locked aft auxiliary bus to jumpstart the turbine immediately.";

        s.relicId       = "s3_relic_copper_bus";
        s.relicName     = "High-Gauge Turbine Coil";
        s.relicDesc     = "Spun pre-collapse copper busbar capable of powering an entire desert harbor.";
        s.paragonFlag   = "s3_turbine_lit";
        s.renegadeFlag  = "s3_turbine_siphoned";
        s.delayedEventId    = "s3_ev_grid_blackout";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Our sky-tanker's dorsal wind-turbine runs every water condenser and floodlight in Rusthull Haven, and the "
            "primary copper windings just melted into slag during last night's dust squall. Bring me 2x pure Copper "
            "ingots — or go pry the spare pre-collapse stator out of Scavenger Baron Krell's greedy claws.";
        s.giverActiveReminder =
            "Two chunks of raw Copper and I can re-spool the coils myself. Otherwise, Krell's camped by the wreck "
            "perimeter boasting about the stator he pried off our tail fin.";
        s.otherIntro =
            "Scavenger Baron Krell rests a heavy wrench over a gleaming coil of braided ancient copper. \"Finders "
            "keepers under Tech Hunter law, Corsair. Your little pirate hull went dark, which makes this stator "
            "abandoned salvage — unless you have the brains or coin to prove otherwise.\"";
        s.skillSuccessLine =
            "That's a phase-locked Second-Empire armature — wire it without a Corsair ballast regulator and it'll arc straight through your chest.";
        s.paragonPitch =
            "Take 4,000 Cats fair market value for the stator and keep Tech Hunter caravans welcome at Rusthull's docks.";
        s.renegadePitch =
            "Keep the stator, Krell. Let Rusthull's floodlights die and we'll loot the blind warehouses together.";
        s.climaxIntro =
            "Blue sparks cascade across the sky-tanker's ribs as the dorsal wind-turbine roars back to life, flooding "
            "the port in warm amber light. Sparks Velka grins wide: \"Power's at ninety percent! Pick your prize!\"";

        s.rewards = {
            MakeCatsReward("s3_c06_cats", "Harbor Grid Rebate (10,500 Cats)",
                           "Receive a fat stipend from every merchant whose water-condenser you just saved.",
                           10500, kFac, 14, 4),
            MakeSkillReward("s3_c06_skill", "Second-Empire Dynamo Lore (+8 Science / +8 Robotics)",
                            "Absorb Velka's salvaged manuals on ancient electrical coils and servo wiring.",
                            SKILL_SCIENCE, 8.0f, SKILL_ROBOTICS, 8.0f, kFac, 16, 6),
            MakeForgeReward("s3_c06_forge", "Copper-Arc Capacitor Forge",
                            "Inlay conductive copper channels along your blade's spine for brutal shock impact.",
                            0.36f, 0.24f, 2000, kFac, 14),
            MakeRelicReward("s3_c06_relic", "Sky-Turbine Dynamo Core",
                            "A humming miniature dynamo relic salvaged from the tanker's auxiliary engine room.",
                            "s3_relic_turbine_core", "Sky-Turbine Dynamo Core", kFac, 16)
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 7 (saga3_c07): Cutlass of the Red Captain — Sabre Duel for Captaincy
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c07";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Cutlass of the Red Captain";
        s.summary     = "Challenge self-styled warlord Captain Cutthroat Brine to a Sabre honor duel for control of the Corsair fleet.";
        s.faction     = kFac;
        s.level       = 34;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 36;

        s.giverId     = "s3_g07";
        s.giverName   = "Boatswain Rourke";
        s.giverRole   = "Arbiter of the Deck Code";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s3_o07";
        s.otherName       = "Captain Cutthroat Brine";
        s.otherRole       = "Self-Styled Corsair Warlord";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherCanRecruit = true;

        s.act1Type   = ObjectiveType::WinDuel;
        s.act1Title  = "Prow-Deck Sabre Duel";
        s.act1Obj    = "Meet Captain Cutthroat Brine on the tilted tanker prow and defeat him under the Deck Code.";

        s.skillCheck    = SKILL_SABRES;
        s.skillReq      = 38;
        s.skillTag      = "SABRES";
        s.altSkillCheck = SKILL_MELEE_DEFENCE;
        s.altSkillReq   = 36;
        s.altSkillTag   = "MELEE DEFENCE";
        s.bribeCats     = 4500;

        s.relicId       = "s3_relic_deck_epaulette";
        s.relicName     = "Red Captain's Iron Epaulette";
        s.relicDesc     = "Scarred shoulder-plate passed down by undefeated Corsair blade-captains.";
        s.paragonFlag   = "s3_brine_defeated";
        s.renegadeFlag  = "s3_brine_poisoned";
        s.delayedEventId    = "s3_ev_deck_vendetta";
        s.delayedEventHours = 7.0f;

        s.giverPitch =
            "Under the Deck Code, any Corsair with the steel to hold the prow can claim a fleet chair. Captain "
            "Cutthroat Brine's been bullying independent crews into paying blood-tithes, daring anyone to cross sabres "
            "with him. If we don't break his streak today, he'll drag Rusthull into a pointless war with the Shek.";
        s.giverActiveReminder =
            "Brine fights with a heavy Desert Sabre — high guard, sweeping riposte. Beat him clean in the chalk ring "
            "and his whole crew will kneel to the Deck Code.";
        s.otherIntro =
            "Captain Cutthroat Brine scrapes his notched Desert Sabre across the rusted tanker prow, throwing bright "
            "orange sparks into the wind. \"Another challenger clutching Rourke's rulebook? Ha! Let's see if your "
            "wrists hold when red steel comes singing down!\"";
        s.skillSuccessLine =
            "Feint low, bind his over-committed high guard at the crossguard, and flick his sabre spinning across the rusted deck plates.";
        s.paragonPitch =
            "Buy out your fleet shares for 4,500 Cats right now and step down with your crew's respect intact.";
        s.renegadePitch =
            "Slip blood-lotus dust into his canteen before the bell — nobody will care how he fell once we split his tithe.";
        s.climaxIntro =
            "Boatswain Rourke raises your arm before the roaring prow-deck crowd. \"The Deck Code has spoken! Brine's "
            "tyranny is broken, and every blade in Rusthull salutes you. Claim the captain's due!\"";

        s.rewards = {
            MakeCatsReward("s3_c07_cats", "Warlord's Tithe Chest (12,000 Cats)",
                           "Empty the ironbound tithe chest Brine extorted from desert skiff captains.",
                           12000, kFac, 16, 4),
            MakeSkillReward("s3_c07_skill", "Corsair Prow-Fencing (+9 Sabres / +7 Melee Defence)",
                            "Master sweeping desert sabre parries and uneven-deck footwork.",
                            SKILL_SABRES, 9.0f, SKILL_MELEE_DEFENCE, 7.0f, kFac, 18, 6),
            MakeForgeReward("s3_c07_forge", "Crimson-Tempered Desert Sabre Edge",
                            "Re-quench your weapon in Corsair oil-troughs for devastating slashing lethality.",
                            0.42f, 0.20f, 2500, kFac, 15),
            MakeRecruitReward("s3_c07_recruit", "Recruit Captain Cutthroat Brine",
                              "Beaten under the Deck Code, the fierce sabre warlord swears loyalty to your stronger blade.",
                              "s3_o07", kFac, 18, 8)
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 8 (saga3_c08): The Stolen Star-Chart of Sho-Battai — Relic Hunt
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c08";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "The Stolen Star-Chart of Sho-Battai";
        s.summary     = "Recover a stolen pre-collapse Orbital Star-Chart from a Gilded Conclave relic fence before it leaves the coast.";
        s.faction     = kFac;
        s.level       = 38;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 37;

        s.giverId     = "s3_g08";
        s.giverName   = "Chart-Keeper Nessa";
        s.giverRole   = "Corsair Archive Keeper";
        s.giverMarker = NpcMarkerKind::RelicBroker;

        s.otherId      = "s3_o08";
        s.otherName    = "Archivist Mordecai";
        s.otherRole    = "Gilded Conclave Relic Fence";
        s.otherFaction = QuestFactionId::GildedConclave;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type   = ObjectiveType::AcquireQuestRelic;
        s.act1Title  = "Recover the Orbital Star-Chart";
        s.act1Obj    = "Track down Archivist Mordecai and retrieve the pre-collapse Orbital Star-Chart.";

        s.skillCheck    = SKILL_THIEVING;
        s.skillReq      = 40;
        s.skillTag      = "THIEVING";
        s.altSkillCheck = SKILL_PERCEPTION;
        s.altSkillReq   = 38;
        s.altSkillTag   = "PERCEPTION";
        s.bribeCats     = 5000;

        s.reactsToFlag  = "s3_lyra_freed";
        s.reactsToLine  = "[WORLD MEMORY] Navigator Lyra-Sands spots the Conclave's forged cipher — swap out the decoy and claim the true Star-Chart!";

        s.relicId       = "s3_relic_orbital_chart";
        s.relicName     = "Pre-Collapse Orbital Star-Chart";
        s.relicDesc     = "Etched titanium plate mapping ancient sky-tanker beacon codes and coastal defense batteries.";
        s.paragonFlag   = "s3_starchart_recovered";
        s.renegadeFlag  = "s3_starchart_copied";
        s.delayedEventId    = "s3_ev_conclave_knives";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Last night a velvet-cloaked Gilded Conclave agent slipped out of our map vault with the crown jewel of "
            "Rusthull Haven: the titanium Orbital Star-Chart pulled from the sky-tanker's bridge. It holds the firing "
            "ciphers for the old coastal flare-batteries! Hunt down the fence, Archivist Mordecai, before his caravan "
            "vanishes toward Sho-Battai.";
        s.giverActiveReminder =
            "Mordecai carries the chart inside a false-bottomed lacquer tube. Out-steal him, spot his bluff, or cut "
            "through his hired blades — just bring that titanium plate home.";
        s.otherIntro =
            "Archivist Mordecai adjusts twin smoked spectacles and cradles a gold-trimmed scroll tube. \"Corsair "
            "brutes chasing starlight? How quaint. The Gilded Conclave already wired a buyer in Glass Market. "
            "Unless you can match aristocratic pockets — or outwit my guards — you're wasting desert air.\"";
        s.skillSuccessLine =
            "Bump his cloak shoulder with a magician's palm-roll, swap the titanium chart for a rolled scrap-bill, and step back grinning.";
        s.paragonPitch =
            "Here's 5,000 Cats to cancel the Conclave contract cleanly and return Rusthull's heritage intact.";
        s.renegadePitch =
            "Make a rub-copy of the battery ciphers for the Conclave and split their gold with me — Nessa will never know.";
        s.climaxIntro =
            "Chart-Keeper Nessa runs gloved fingertips across the etched titanium constellations, tears shining in her "
            "eyes. \"Every firing grid, every ancient dune beacon — intact! Rusthull's teeth just grew back. Choose your reward.\"";

        s.rewards = {
            MakeCatsReward("s3_c08_cats", "Archive Recovery Bounty (14,500 Cats)",
                           "Collect the full bounty posted by Rusthull's captains' council.",
                           14500, kFac, 16, 4, "s3_starchart_recovered"),
            MakeSkillReward("s3_c08_skill", "Star-Chart Sight & Sleight (+9 Perception / +8 Thieving)",
                            "Study optical cipher-reading and high-stakes vault extraction techniques.",
                            SKILL_PERCEPTION, 9.0f, SKILL_THIEVING, 8.0f, kFac, 18, 6, "s3_starchart_recovered"),
            MakeRelicReward("s3_c08_relic", "Corsair Star-Sight Monocle",
                            "A pre-collapse targeting monocle etched with orbital horizon grids.",
                            "s3_relic_star_monocle", "Corsair Star-Sight Monocle", kFac, 18, "s3_starchart_recovered"),
            MakeRecruitReward("s3_c08_recruit", "Recruit Chart-Keeper Nessa",
                              "The sharp-eyed Corsair archivist and scout joins your squad on the open road.",
                              "s3_g08", kFac, 18, 8, "s3_starchart_recovered")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 9 (saga3_c09): Blood Tax on the Reef — UC Tax-Collector Ambush
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c09";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Blood Tax on the Reef";
        s.summary     = "Intercept Imperial Tax-Exactor Lord Fenris within 20 hours before his United Cities levy crushes Rusthull Haven.";
        s.faction     = kFac;
        s.level       = 42;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 38;

        s.giverId     = "s3_g09";
        s.giverName   = "Harbormaster Taggart";
        s.giverRole   = "Rusthull Toll-Keeper";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s3_o09";
        s.otherName     = "Tax-Exactor Lord Fenris";
        s.otherRole     = "United Cities Imperial Collector";
        s.otherFaction  = QuestFactionId::TradersGuild;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type      = ObjectiveType::AssassinateTarget;
        s.act1Title     = "Intercept the Imperial Levy";
        s.act1Obj       = "Stop Tax-Exactor Lord Fenris within 20 hours via ambush, extortion, or forged charter.";
        s.deadlineHours = 20.0f;
        s.timeoutText   = "Lord Fenris reached the harbor gates with samurai escorts! Confront him at the barricade now.";

        s.skillCheck    = SKILL_CROSSBOWS;
        s.skillReq      = 44;
        s.skillTag      = "CROSSBOWS";
        s.altSkillCheck = SKILL_ASSASSINATION;
        s.altSkillReq   = 42;
        s.altSkillTag   = "ASSASSINATION";
        s.bribeCats     = 5500;

        s.relicId       = "s3_relic_uc_warrant";
        s.relicName     = "Shattered Imperial Levy Warrant";
        s.relicDesc     = "Torn parchment bearing Emperor Tengu's tax stamp — proof that Rusthull pays no Noble.";
        s.paragonFlag   = "s3_taxman_routed";
        s.renegadeFlag  = "s3_taxman_bribed";
        s.delayedEventId    = "s3_ev_uc_blockade";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Signal flags just went up along the north dune! Tax-Exactor Lord Fenris is marching down the salt road "
            "with a gilded levy chest and an imperial confiscation writ. He claims every scrap of Rusthull belongs to "
            "the United Cities. You've got twenty hours to break his procession before his samurai lock our ramps.";
        s.giverActiveReminder =
            "Hit Fenris in the canyon narrows before his levy reaches the hull — a bolt through his palanquin banner "
            "will send half his hired thugs running for Sho-Battai.";
        s.otherIntro =
            "Tax-Exactor Lord Fenris sneers from beneath a crimson parasol, flanked by lacquer-armored retainers. "
            "\"Outlaw rabble! Emperor Tengu demands forty percent of every bolt, ingot, and breath drawn inside that "
            "rusty corpse of a ship. Kneel and open your coffers, or be branded rebels!\"";
        s.skillSuccessLine =
            "Send a heavy steel bolt straight through his parasol pole an inch from his nose — his retainers dive into the sand while he drops the writ.";
        s.paragonPitch =
            "Hand him 5,500 Cats under a forged Free-Port Charter so he saves face in Heng and leaves Rusthull untouched.";
        s.renegadePitch =
            "Help me shake down Rusthull's richest smugglers instead — split the imperial tax rake fifty-fifty.";
        s.climaxIntro =
            "Harbormaster Taggart pins the torn imperial levy warrant to the port tavern door with a dagger. "
            "\"Not a single Cat goes to the Nobles! The whole coast is singing your name — take your share.\"";

        s.rewards = {
            MakeCatsReward("s3_c09_cats", "Captured Levy Chest (16,500 Cats)",
                           "Split the glittering United Cities tax strongbox right off Fenris's pack bull.",
                           16500, kFac, 18, 4),
            MakeSkillReward("s3_c09_skill", "Canyon Ambush Mastery (+10 Crossbows / +8 Melee Attack)",
                            "Drill rapid ambush volleys and shock-charge follow-ups with the harbor guard.",
                            SKILL_CROSSBOWS, 10.0f, SKILL_MELEE_ATTACK, 8.0f, kFac, 18, 6),
            MakeForgeReward("s3_c09_forge", "Reef-Breaker Armor-Piercing Edge",
                            "Grind a ruthless samurai-plate-splitting bevel onto your equipped weapon.",
                            0.46f, 0.28f, 3000, kFac, 16),
            MakeRelicReward("s3_c09_relic", "Forged Imperial Tax Seal",
                            "A stolen jade-and-gold United Cities stamp worth its weight in bluff and leverage.",
                            "s3_relic_uc_seal", "Forged Imperial Tax Seal", kFac, 18)
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 10 CLIMAX (saga3_c10): Flagship of Rusthull Haven
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga3_c10";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = "rusthull_haven";
        s.title       = "Flagship of Rusthull Haven";
        s.summary     = "Stand beside Captain Vane-Red against Admiral Korrigan's dreadnought siege and decide the sovereignty of Rusthull Haven.";
        s.faction     = kFac;
        s.level       = 48;
        s.townPos     = kPosRusthullHaven;
        s.ringIdx     = 39;

        s.giverId     = "s3_g10";
        s.giverName   = "Captain Vane-Red";
        s.giverRole   = "Commodore of the Red Sands Corsairs";
        s.giverMarker = NpcMarkerKind::CompanionCandidate;

        s.otherId        = "s3_o10";
        s.otherName      = "Admiral Korrigan";
        s.otherRole      = "Traders Guild Dreadnought Commander";
        s.otherFaction   = QuestFactionId::TradersGuild;
        s.otherMarker    = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;

        s.act1Type   = ObjectiveType::WinDuel;
        s.act1Title  = "Battle for the Sky-Tanker Drydock";
        s.act1Obj    = "Break Admiral Korrigan's siege on Rusthull Haven and claim the Flagship's destiny.";

        s.skillCheck    = SKILL_CROSSBOWS;
        s.skillReq      = 50;
        s.skillTag      = "CROSSBOWS";
        s.altSkillCheck = SKILL_SABRES;
        s.altSkillReq   = 48;
        s.altSkillTag   = "SABRES";
        s.bribeCats     = 8000;

        s.reactsToFlag  = "s3_starchart_recovered";
        s.reactsToLine  = "[WORLD MEMORY] Fire the Orbital Star-Chart's pre-collapse flare battery from the tanker bridge — scatter Korrigan's siege line!";

        s.relicId       = "s3_relic_flagship_pennant";
        s.relicName     = "Crimson Pennant of Rusthull";
        s.relicDesc     = "The wind-torn crimson standard flown from the highest rib of Rusthull Haven.";
        s.paragonFlag   = "s3_haven_freeport";
        s.renegadeFlag  = "s3_haven_corsair_tyrant";
        s.delayedEventId    = "s3_ev_red_sands_armada";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "Every gun on the tilted deck is loaded, drifter. Traders Guild Admiral Korrigan just crossed the dune "
            "crest with three armored siege-crawlers and a warrant to raze Rusthull Haven to scrap. You braced our "
            "ribs, broke our mutineers, and humbled our rivals. Stand with me on the bridge one last time — win "
            "today, and the Red Sands Corsairs will remember you as our flagship's true legend.";
        s.giverActiveReminder =
            "Korrigan leads from the breach himself in heavy lacquered plate. Drop him with steel, out-shoot his "
            "sniper screen, or ignite the old tanker's bridge defenses.";
        s.otherIntro =
            "Admiral Korrigan plants a gilded pole-axe in the churning red sand as his armored vanguard closes in. "
            "\"Rusthull Haven's piratical farce ends at sunset! Surrender Captain Vane-Red's head and the sky-tanker's "
            "deed, or watch your precious scrap-heap burn down to the bedrock!\"";
        s.skillSuccessLine =
            "Thread a masterwork bolt clean through Korrigan's visor-slit clasp at eighty paces — shattering his helm and his vanguard's nerve in one shot.";
        s.paragonPitch =
            "Sign an 8,000-Cat Free-Port Maritime Accord right here — trade flows tax-fair, Rusthull stays sovereign, and nobody dies in the sand.";
        s.renegadePitch =
            "Sink Korrigan's siege-crawlers and strip every surviving Guild merchant down to their boots — Rusthull rules the coast by fear!";
        s.climaxIntro =
            "Smoke curls past the crimson banner snapping atop the sky-tanker's prow. Captain Vane-Red holsters his "
            "smoking repeater crossbow and gives you a fierce salute. \"Korrigan's broken and the Great Desert Coast "
            "knows who owns the red sands. Name your legend — port deed, my personal service, our deadliest marksmanship, "
            "or the sky-tanker's master-forge!\"";

        s.rewards = {
            MakeDeedReward("s3_c10_deed", "Port Deed of Rusthull Haven",
                           "Claim sovereign building ownership over Rusthull Haven's sky-tanker stronghold (or 30,000 Cats).",
                           "rusthull_haven", 30000, kFac, 25, 12, "s3_haven_freeport"),
            MakeRecruitReward("s3_c10_recruit", "Recruit Captain Vane-Red (Master Marksman)",
                              "The legendary Corsair Commodore joins your squad permanently with unmatched ranged fire.",
                              "s3_g10", kFac, 25, 15, "s3_vane_recruited"),
            MakeSkillReward("s3_c10_skill", "Commodore's Eagle-Eye Doctrine (+12 Crossbows / +12 Perception)",
                            "Permanent peak-tier ballistic mastery passed down directly by Captain Vane-Red.",
                            SKILL_CROSSBOWS, 12.0f, SKILL_PERCEPTION, 12.0f, kFac, 22, 10, "s3_eagle_eye"),
            MakeForgeReward("s3_c10_forge", "Sky-Tanker Master-Forge Upgrade",
                            "Reforge your equipped weapon in the tanker's pre-collapse arc furnace (+0.55 Cut / +0.35 Blunt + 10,000 Cats).",
                            0.55f, 0.35f, 10000, kFac, 22, "s3_master_forged")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
