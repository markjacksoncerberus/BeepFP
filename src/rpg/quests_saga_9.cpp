#include "rpg/quest_builder_helpers.h"

namespace bfp {

// ============================================================================
// SAGA 9: KILN OF THE ANCIENTS — Second Empire Mysteries & Meitou Foundry
// 10 Unique Multi-Act Branching Quest Chains (saga9_c01 .. saga9_c10)
// 20 Distinct Named Personas (s9_*)
// ============================================================================
void PopulateSaga9_KilnOfAncients(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;
    const QuestFactionId kFac = QuestFactionId::TechHunters;
    const std::string kSaga   = "Kiln of the Ancients";
    const std::string kRegion = "Kiln of the Ancients";
    const std::string kTown   = "kiln_of_ancients";
    const Vec3 kPos           = kPosKilnOfAncients;

    // ------------------------------------------------------------------------
    // CHAIN 1: The Ash-Buried Ledger (Ancient Science Book Turn-In / Salvage)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c01";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "The Ash-Buried Ledger";
        s.summary     = "Decode the Kiln's buried Second Empire foundry manifest by delivering an Ancient Science Book or wrenching the cipher ledger from salvage broker Voss.";
        s.faction     = kFac;
        s.level       = 26;
        s.townPos     = kPos;
        s.ringIdx     = 90;

        s.giverId     = "s9_archivist_kess";
        s.giverName   = "Archivist Kess";
        s.giverRole   = "Senior Machinist Surveyor";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_broker_voss";
        s.otherName       = "Scrapsmith Voss";
        s.otherRole       = "Ashland Salvage Broker";
        s.otherFaction    = QuestFactionId::TradersGuild;
        s.otherMarker     = NpcMarkerKind::RelicBroker;
        s.otherIsDuelist  = false;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Decrypt the Foundry Manifest";
        s.act1Obj     = "Deliver 1x Ancient Science Book to Archivist Kess or confront Scrapsmith Voss over the stolen Kiln ledger.";
        s.turnInItem  = "Ancient Science Book";
        s.turnInCount = 1;

        s.skillCheck    = SKILL_SCIENCE;
        s.skillReq      = 24;
        s.skillTag      = "SCIENCE";
        s.altSkillCheck = SKILL_THIEVING;
        s.altSkillReq   = 22;
        s.altSkillTag   = "THIEVING";
        s.bribeCats     = 3200;

        s.relicId           = "s9_thermal_ledger";
        s.relicName         = "Second Empire Thermal Ledger";
        s.relicDesc         = "Lead-lined schematic slate detailing the Kiln's subterranean plasma vents and crucible chambers.";
        s.paragonFlag       = "s9_c01_ledger_shared";
        s.renegadeFlag      = "s9_c01_ledger_auctioned";
        s.delayedEventId    = "s9_ev_guild_claim_jumpers";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "You hear that low hum under your boots? That's not seismic tremor—it's a Second Empire induction crucible "
            "waking up after a thousand years of ash. My team unearthed the master manifold ledger, but its index is "
            "encrypted in pre-collapse technical script. Bring me an Ancient Science Book so I can calibrate the translator, "
            "or track down Scrapsmith Voss before he sells the duplicate key-plate to Heng's Traders Guild.";
        s.giverActiveReminder =
            "One intact Ancient Science Book unlocks the manifold index cleanly. Otherwise, corner Scrapsmith Voss near "
            "the ash-docks—he's already weighing Guild bids for our schematics.";
        s.otherIntro =
            "Easy there, Tech Hunter lapdog. Finders keepers is the only law that survives the Ashlands. This copper-etched "
            "ledger maps every dormant Meitou furnace under the ridge, and the Traders Guild pays in real Cats instead of "
            "scholarly gratitude. What makes you think I should hand it to Kess?";
        s.skillSuccessLine =
            "Your cipher slate is missing the base-twelve thermal parity key—without Kess's core index, Heng's scribes will "
            "just blow their own smelter sky-high. Hand it over before you sell them a bomb.";
        s.paragonPitch =
            "Take 3,200 Cats as an honest finder's fee and sign the transfer over to World's End. Everybody walks away richer and breathing.";
        s.renegadePitch =
            "Forget Kess—let's copy a doctored schematic for the Tech Hunters and split the Guild's real payout right here.";
        s.climaxIntro =
            "By the old gears... the thermal schematics are intact down to the millimeter! Every duct, every quench-basin, "
            "every dormant power bus inside the Kiln of the Ancients is ours to chart. Pick your share from the expedition ledger.";

        s.rewards = {
            MakeCatsReward("s9_c01_r1", "Machinist Survey Grant (6,500 Cats)",
                           "Direct World's End exploration stipend paid in heavy Cats.",
                           6500, kFac, 14, 4, "s9_c01_grant"),
            MakeSkillReward("s9_c01_r2", "Pre-Collapse Telemetry Study (+6 Science, +4 Robotics)",
                            "Decode the Kiln's schematic notation directly with Archivist Kess.",
                            SKILL_SCIENCE, 6.0f, SKILL_ROBOTICS, 4.0f, kFac, 16, 6, "s9_c01_study"),
            MakeForgeReward("s9_c01_r3", "Kiln-Quenched Edge (+0.40 Cut, +0.20 Blunt)",
                            "Temper your equipped weapon using the newly mapped induction vents.",
                            0.40f, 0.20f, 1200, kFac, 12, "s9_c01_forge"),
            MakeRelicReward("s9_c01_r4", "Second Empire Calibration Loupe",
                            "Claim an optical artifact prized by high-tier Tech Hunter artificers.",
                            "s9_optic_loupe", "Second Empire Calibration Loupe", kFac, 18, "s9_c01_loupe")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 2: Spare Hydraulics for the Damned (Skeleton Repair Kit Turn-In)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c02";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Spare Hydraulics for the Damned";
        s.summary     = "Save waking Second Empire maintenance Skeletons by supplying Skeleton Repair Kits or halting Splicer Mako's illegal thrall-harvesting operation.";
        s.faction     = kFac;
        s.level       = 28;
        s.townPos     = kPos;
        s.ringIdx     = 91;

        s.giverId     = "s9_frame_warden_null";
        s.giverName   = "Unit Null-Seven";
        s.giverRole   = "Ancient Skeleton Caretaker";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_thrall_splicer_mako";
        s.otherName       = "Splicer Mako";
        s.otherRole       = "Thrall-Pit Mechanic";
        s.otherFaction    = QuestFactionId::SwampSyndicate;
        s.otherMarker     = NpcMarkerKind::AssassinationTarget;
        s.otherIsDuelist  = false;
        s.otherIsTarget   = true;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Stabilize the Waking Frames";
        s.act1Obj     = "Bring 2x Skeleton Repair Kit to Unit Null-Seven or neutralize Splicer Mako before he strips the Kiln's dormant workers.";
        s.turnInItem  = "Skeleton Repair Kit";
        s.turnInCount = 2;

        s.skillCheck    = SKILL_ROBOTICS;
        s.skillReq      = 26;
        s.skillTag      = "ROBOTICS";
        s.altSkillCheck = SKILL_MEDIC;
        s.altSkillReq   = 24;
        s.altSkillTag   = "FIELD MEDIC";
        s.bribeCats     = 3500;

        s.relicId           = "s9_hydraulic_seal";
        s.relicName         = "Pre-Collapse Hydraulic Servo";
        s.relicDesc         = "Pristine high-pressure Skeleton actuator recovered from the Kiln's upper catwalks.";
        s.reactsToFlag      = "saga9_c01_resolved";
        s.reactsToLine      = "[Thermal Ledger] I cross-referenced Kess's schematics—Mako is tapping Coolant Bus Four. I already bypassed his siphon.";
        s.paragonFlag       = "s9_c02_frames_spared";
        s.renegadeFlag      = "s9_c02_cpus_sold";
        s.delayedEventId    = "s9_ev_thrall_pit_raiders";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "My optical sensors register seventeen brother-frames rebooting along the gantry, their oil lines cracked to dry "
            "rust. Worse, a fleshling butcher named Splicer Mako arrived with bone-saws to strip their CPUs for Swamp pit-fighters. "
            "Bring me two Skeleton Repair Kits to seal their hydraulics, or stop Mako before another mind is hollowed into a thrall.";
        s.giverActiveReminder =
            "Two Skeleton Repair Kits will stabilize the gantry line. If you prefer direct intervention, Mako operates his "
            "chop-rig by the slag chute.";
        s.otherIntro =
            "Stay back unless you're buying parts! These antique buckets have been sitting in the dark for centuries—nobody "
            "misses a few servo-spines and cognitive chips. The Shark fighting rings pay double for genuine Second Empire steel.";
        s.skillSuccessLine =
            "Look at the voltage spikes on your extractor clamp—you're shorting the cognitive bus on every pull. Disconnect the "
            "leads right now or the Kiln's security interlock will fry your whole rig.";
        s.paragonPitch =
            "Here's 3,500 Cats to buy out your salvage claim and ship you back to the Swamp empty-handed. Leave the Skeletons intact.";
        s.renegadePitch =
            "Cut me in for half the CPU haul and I'll tell Null-Seven the frames corroded beyond repair.";
        s.climaxIntro =
            "Fluid pressure stabilized. Seventeen ancient voices breathe again in the quiet dark, and not one lost its name to "
            "the thrall-pits. You have earned a Skeleton's memory—and we do not forget debts.";

        s.rewards = {
            MakeCatsReward("s9_c02_r1", "Foundry Maintenance Reserve (7,200 Cats)",
                           "Claim the intact Cat-coins stored inside the caretaker's supply locker.",
                           7200, kFac, 14, 5, "s9_c02_cats"),
            MakeSkillReward("s9_c02_r2", "Ancient Chassis Calibration (+7 Robotics, +5 Toughness)",
                            "Learn Skeleton pressure-line diagnostics and structural resilience.",
                            SKILL_ROBOTICS, 7.0f, SKILL_TOUGHNESS, 5.0f, kFac, 16, 8, "s9_c02_skill"),
            MakeRecruitReward("s9_c02_r3", "Recruit Unit Null-Seven",
                              "Invite the ancient Skeleton Caretaker to join your playable squad permanently.",
                              "s9_frame_warden_null", kFac, 20, 12, "s9_null_seven_recruited"),
            MakeForgeReward("s9_c02_r4", "Hydraulic Impact Core (+0.25 Cut, +0.45 Blunt)",
                            "Fit a pressurized kinetic counterweight into your equipped weapon's hilt.",
                            0.25f, 0.45f, 1000, kFac, 12, "s9_c02_forge")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 3: Trial of the Ash-Iron Automaton (Rogue Skeleton Champion Duel)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c03";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Trial of the Ash-Iron Automaton";
        s.summary     = "Best Centurion IX-Kael, an awakened Second Empire security champion blocking access to the Kiln's central crucible ring.";
        s.faction     = kFac;
        s.level       = 32;
        s.townPos     = kPos;
        s.ringIdx     = 92;

        s.giverId     = "s9_forgemaster_orik";
        s.giverName   = "Forgemaster Orik";
        s.giverRole   = "Chief Kiln Metallurgist";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_rogue_centurion_ix";
        s.otherName       = "Centurion IX-Kael";
        s.otherRole       = "Rogue Second Empire Duelist";
        s.otherFaction    = QuestFactionId::IronVanguard;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Duel Centurion IX-Kael";
        s.act1Obj     = "Defeat Centurion IX-Kael in a 1-on-1 crucible duel or override its Second Empire combat challenge protocol.";

        s.skillCheck    = SKILL_MELEE_DEFENCE;
        s.skillReq      = 30;
        s.skillTag      = "MELEE DEFENCE";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq   = 28;
        s.altSkillTag   = "SCIENCE";
        s.bribeCats     = 4000;

        s.relicId           = "s9_centurion_crest";
        s.relicName         = "Centurion Override Crest";
        s.relicDesc         = "Blackened alloy command badge that grants lawful passage past Kiln security automatons.";
        s.paragonFlag       = "s9_c03_centurion_honored";
        s.renegadeFlag      = "s9_c03_centurion_reprogrammed";
        s.delayedEventId    = "s9_ev_foundry_lockdown";
        s.delayedEventHours = 7.0f;

        s.giverPitch =
            "Nobody enters the central crucible while that walking siege-tower stands guard. Centurion IX-Kael stepped out of "
            "a stasis alcove yesterday, drew an ash-black falling sun, and declared martial inspection under Second Empire Law "
            "Article Nine. It won't listen to speeches—only a fighter who beats it cleanly in steel or speaks its command logic.";
        s.giverActiveReminder =
            "Centurion IX-Kael waits on the slag-floor. Watch its overhead cleave—it still fights like the Cat-Lon wars never ended.";
        s.otherIntro =
            "HALT, CITIZEN. Crucible Sector Three is restricted to Imperial Forge-Marshals and accredited duelists. Present "
            "valid command credentials, demonstrate martial mastery in sanctioned single combat, or vacate the furnace perimeter.";
        s.skillSuccessLine =
            "Adopt the Second Empire Three-Point Guard—your own tactical subroutines confirm my stance outranks an unaccredited militia blade. Stand down, Centurion.";
        s.paragonPitch =
            "Post 4,000 Cats in Imperial salvage bonds to satisfy Article Nine's civilian charter and re-assign your patrol to protect the smiths.";
        s.renegadePitch =
            "Wait—I can wipe your Imperial charter and sell your target-lock codes to Iron Vanguard mercenaries for a hefty kickback.";
        s.climaxIntro =
            "Ha! Look at that giant stand down like an obedient guard-hound! The central crucible bridge is open at last, and "
            "half my crew is still picking their jaws off the slag. Name your prize—you earned every ounce of it.";

        s.rewards = {
            MakeCatsReward("s9_c03_r1", "Crucible Hazard Bounty (8,500 Cats)",
                           "Collect the danger pay pooled by every Tech Hunter smith locked out of the ring.",
                           8500, kFac, 14, 0, "s9_c03_cats"),
            MakeSkillReward("s9_c03_r2", "Imperial Guard Kata (+7 Melee Defence, +5 Heavy Weapons)",
                            "Drill against Centurion IX-Kael's recorded Second Empire footwork routines.",
                            SKILL_MELEE_DEFENCE, 7.0f, SKILL_HEAVY, 5.0f, kFac, 16, 6, "s9_c03_skill"),
            MakeRecruitReward("s9_c03_r3", "Recruit Centurion IX-Kael",
                              "Bind the veteran Second Empire combat Skeleton directly to your squad.",
                              "s9_rogue_centurion_ix", kFac, 22, 10, "s9_centurion_recruited"),
            MakeForgeReward("s9_c03_r4", "Centurion Slag-Temper (+0.50 Cut, +0.35 Blunt)",
                            "Orik reforges your blade's spine with slag-carbon alloy from the crucible ring.",
                            0.50f, 0.35f, 1500, kFac, 15, "s9_c03_forge")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 4: The Corrupted Archivist (Assassination / Cortical Reboot)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c04";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "The Corrupted Archivist";
        s.summary     = "Hunt down Senior Archivist Malakor, whose AI-core neural splice turned him into a leak feeding Kiln secrets to nocturnal assassins.";
        s.faction     = kFac;
        s.level       = 34;
        s.townPos     = kPos;
        s.ringIdx     = 93;

        s.giverId     = "s9_curator_lyra";
        s.giverName   = "Curator Lyra";
        s.giverRole   = "World's End Field Liaison";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_archivist_malakor";
        s.otherName       = "Archivist Malakor";
        s.otherRole       = "Corrupted AI-Core Zealot";
        s.otherFaction    = QuestFactionId::GildedConclave;
        s.otherMarker     = NpcMarkerKind::AssassinationTarget;
        s.otherIsDuelist  = false;
        s.otherIsTarget   = true;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type    = ObjectiveType::AssassinateTarget;
        s.act1Title   = "Silence or Reboot Malakor";
        s.act1Obj     = "Eliminate Archivist Malakor or execute a precision neural-bridge reboot before he transmits the Kiln's vault keys.";

        s.skillCheck    = SKILL_ASSASSINATION;
        s.skillReq      = 30;
        s.skillTag      = "ASSASSINATION";
        s.altSkillCheck = SKILL_ROBOTICS;
        s.altSkillReq   = 28;
        s.altSkillTag   = "ROBOTICS";
        s.bribeCats     = 4500;

        s.relicId           = "s9_tactical_core_shard";
        s.relicName         = "Purged Tactical AI Shard";
        s.relicDesc         = "Crystalline processor wedge stripped of Malakor's rogue directive loops.";
        s.reactsToFlag      = "saga9_c02_resolved";
        s.reactsToLine      = "[Unit Null-Seven's Logs] Null-Seven isolated Malakor's radio burst—I already jammed his uplink and pulled his core shard.";
        s.paragonFlag       = "s9_c04_malakor_rebooted";
        s.renegadeFlag      = "s9_c04_conclave_sold_out";
        s.delayedEventId    = "s9_ev_conclave_night_hit";
        s.delayedEventHours = 5.0f;

        s.giverPitch =
            "Keep your voice low. My predecessor, Senior Archivist Malakor, cracked open a dormant tactical AI Core three nights "
            "ago and wired its interface pins straight into his skull. Since then, he's been transmitting our vault layouts to "
            "the Gilded Conclave in Glass Market. End his signal—by blade, knockout, or emergency cortical reboot—before assassins arrive.";
        s.giverActiveReminder =
            "Malakor camps near the signal spire with Conclave bodyguards. A clean takedown or a precision robotics purge stops the leak.";
        s.otherIntro =
            "Do you hear the choir in the copper wire, drifter? World's End hoards truth like misers hoard rusted coins. The "
            "Second Empire never truly died—it only waited for a mind sharp enough to broadcast its resurrection. Step closer and be archived.";
        s.skillSuccessLine =
            "Strike the sub-occipital nerve cluster right beneath his splice-jack—one clean pressure-drop knocks the AI core offline without killing the host.";
        s.paragonPitch =
            "Take 4,500 Cats to hire neutral med-techs and escort Malakor back to World's End under sedation for full cortical detox.";
        s.renegadePitch =
            "Keep transmitting to Glass Market—just divert the Conclave's finder-fee straight into my pouch and vanish before Lyra notices.";
        s.climaxIntro =
            "The rogue carrier wave just dropped to static. Whether Malakor wakes up grateful or never wakes at all, the Kiln's "
            "deeper vaults are safe from Glass Market's knives. Choose your compensation from World's End's sealed coffers.";

        s.rewards = {
            MakeCatsReward("s9_c04_r1", "World's End Security Retainer (9,800 Cats)",
                           "Silent, untraceable payout authorized by the Machinist Council.",
                           9800, kFac, 15, 4, "s9_c04_cats"),
            MakeSkillReward("s9_c04_r2", "Cortical Targeting & Data-Craft (+7 Assassination, +6 Science)",
                            "Study Malakor's neural maps to sharpen strike precision and technical mastery.",
                            SKILL_ASSASSINATION, 7.0f, SKILL_SCIENCE, 6.0f, kFac, 16, 6, "s9_c04_skill"),
            MakeForgeReward("s9_c04_r3", "Neural-Edge Calibration (+0.60 Cut, +0.20 Blunt)",
                            "Micro-hone your weapon using World's End harmonic resonance jigs.",
                            0.60f, 0.20f, 1500, kFac, 14, "s9_c04_forge"),
            MakeRelicReward("s9_c04_r4", "Malakor's Decrypted Archive Matrix",
                            "Keep the cleansed Second Empire memory cube for your Quest Satchel.",
                            "s9_cipher_matrix", "Malakor's Decrypted Archive Matrix", kFac, 18, "s9_c04_matrix")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 5: Midnight Orbital Ping (Night Window 22:00-05:00 + 18h Deadline!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c05";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Midnight Orbital Ping";
        s.summary     = "Trigger an Eye-class orbital satellite handshake between 22:00 and 05:00 within 18 hours before the dead sky-eye drifts out of range for a decade.";
        s.faction     = kFac;
        s.level       = 36;
        s.townPos     = kPos;
        s.ringIdx     = 94;

        s.giverId     = "s9_astro_ren";
        s.giverName   = "Astrogator Ren";
        s.giverRole   = "Satellite Telemetry Specialist";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_signal_warden_vorn";
        s.otherName       = "Warden Vorn";
        s.otherRole       = "Orbital Dish Sentinel";
        s.otherFaction    = QuestFactionId::AshbornOrder;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type      = ObjectiveType::WaitForTimeWindow;
        s.act1Title     = "Ping the Eye-Class Satellite (22:00-05:00)";
        s.act1Obj       = "Reach the Orbital Dish Array between 22:00 and 05:00 within 18 hours and resolve Warden Vorn's blockade.";
        s.windowStart   = 22;
        s.windowEnd     = 5;
        s.deadlineHours = 18.0f;
        s.timeoutText   = "The 18-hour orbital pass slipped past the horizon! Ashborn zealots locked down the smoking dish array — confront Warden Vorn in the ashes.";

        s.skillCheck    = SKILL_SCIENCE;
        s.skillReq      = 32;
        s.skillTag      = "SCIENCE";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 28;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 5000;

        s.relicId           = "s9_orbital_beacon";
        s.relicName         = "Eye-Class Orbital Handshake Key";
        s.relicDesc         = "Pulsing frequency crystal synchronized with a surviving pre-collapse sky-satellite.";
        s.paragonFlag       = "s9_c05_beacon_passive_only";
        s.renegadeFlag      = "s9_c05_beam_weaponized";
        s.delayedEventId    = "s9_ev_skybeam_aftershock";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "Look straight up past the ash-clouds. In less than eighteen hours, a dormant Eye-class orbital satellite crosses "
            "our zenith—and its solar interference only clears between 22:00 and 05:00. If we ping it tonight, we download "
            "complete Second Empire foundry coordinates. Trouble is, Warden Vorn of the Ashborn Order swore to smash our dish "
            "rather than risk waking another Venge sky-beam!";
        s.giverActiveReminder =
            "Clock's ticking—18 hours max, and the telemetry window only holds from 22:00 to 05:00! Deal with Warden Vorn fast.";
        s.otherIntro =
            "Not one step closer to that cursed dish, machinist. My order remembers what the sky-beams did to Venge—boiling "
            "men alive in broad daylight! Awaken that Eye and you invite fire from heaven onto every soul in the Ashlands.";
        s.skillSuccessLine =
            "Check the dish's emitter coils—this is a low-wattage passive telemetry ping, nowhere near the gigawatt threshold needed to fire an orbital thermal lance.";
        s.paragonPitch =
            "Take 5,000 Cats to fund Ashborn warning beacons across the ridge, and I'll lock the dish strictly to read-only star-chart downloads.";
        s.renegadePitch =
            "Forget read-only—help me divert the weapons-targeting subroutine to a private bidder and we'll split the war-profiteer payout.";
        s.climaxIntro =
            "Handshake confirmed! The sky-eye answered with six terabytes of pristine pre-collapse foundry telemetry before "
            "slipping back over the dark rim. You just gave the Tech Hunters a century's leap in a single midnight.";

        s.rewards = {
            MakeCatsReward("s9_c05_r1", "Orbital Telemetry Bounty (11,000 Cats)",
                           "Claim the high-priority expedition bonus for hitting the midnight pass.",
                           11000, kFac, 16, 4, "s9_c05_cats"),
            MakeSkillReward("s9_c05_r2", "Sky-Eye Optics & Telemetry (+8 Perception, +6 Science)",
                            "Train your sightlines and range estimation on satellite-grade rangefinders.",
                            SKILL_PERCEPTION, 8.0f, SKILL_SCIENCE, 6.0f, kFac, 18, 6, "s9_c05_skill"),
            MakeForgeReward("s9_c05_r3", "Solar-Beam Micro-Etching (+0.65 Cut, +0.25 Blunt)",
                            "Focus the dish's residual mirror lens to harden your weapon's cutting bevel.",
                            0.65f, 0.25f, 1800, kFac, 15, "s9_c05_forge"),
            MakeRelicReward("s9_c05_r4", "Eye-Class Star-Chart Relay",
                            "Keep a portable orbital receiver calibrated to ancient Second Empire beacons.",
                            "s9_telemetry_lens", "Eye-Class Star-Chart Relay", kFac, 20, "s9_c05_lens")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 6: Chains in the Slag Vault (Trapped Machinist Rescue / FreeSlave)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c06";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Chains in the Slag Vault";
        s.summary     = "Liberate trapped foundry engineer Machinist Dax from rogue thrall-drivers forcing captives to strip titanium from live Kiln vents.";
        s.faction     = kFac;
        s.level       = 37;
        s.townPos     = kPos;
        s.ringIdx     = 95;

        s.giverId     = "s9_engineer_talia";
        s.giverName   = "Engineer Talia";
        s.giverRole   = "Kiln Coolant Technician";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_captive_dax";
        s.otherName       = "Machinist Dax";
        s.otherRole       = "Trapped Foundry Engineer";
        s.otherFaction    = QuestFactionId::AntiSlavers;
        s.otherMarker     = NpcMarkerKind::EnslavedCaptive;
        s.otherIsDuelist  = false;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = true;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::FreeSlave;
        s.act1Title   = "Free Machinist Dax";
        s.act1Obj     = "Locate Machinist Dax in the Slag Vaults and break his shackles via lockpicking, stealth, ransom, or combat.";

        s.skillCheck    = SKILL_LOCKPICKING;
        s.skillReq      = 30;
        s.skillTag      = "LOCKPICKING";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 28;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 4800;

        s.relicId           = "s9_vault_passkey";
        s.relicName         = "Slag Vault Master Passkey";
        s.relicDesc         = "Heavy magnetic cylinder that opens the Kiln's lower coolant and ore-storage bays.";
        s.paragonFlag       = "s9_c06_dax_freed_clean";
        s.renegadeFlag      = "s9_c06_drivers_bribed";
        s.delayedEventId    = "s9_ev_slaver_vent_ambush";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Thank Okran's rusted shadow someone armed walked in! My partner, Machinist Dax, descended into Slag Vault Four "
            "to inspect the coolant valves—and walked straight into a rogue slaver crew harvesting titanium plating by hand. "
            "They've got him chained above an active exhaust vent. Get him out before the pressure blow-off cooks him alive!";
        s.giverActiveReminder =
            "Dax is shackled near the lower slag chutes. Pick his collar, slip him past the guards, pay the blood-ransom, or smash the wardens.";
        s.otherIntro =
            "*Coughs ash, rattling heavy iron shackles* Hey—don't make noise! The thrall-drivers are rotating shifts on the "
            "catwalk above. My shackle tumbler is a twin-pin Guild lock, and the exhaust vent beneath my boots blows superheated "
            "steam every half-hour. Get me free and I'll open the entire Slag Vault workshop for you!";
        s.skillSuccessLine =
            "Hold steady—two clicks on the shear-pin and a torsion flick pops the Guild shackle dead silent. Move out before the guards turn!";
        s.paragonPitch =
            "I've already wired 4,800 Cats to the slaver boss's runner as an official Tech Hunter buyout—drop your chains and walk out legally free.";
        s.renegadePitch =
            "I'll unlock your collar, Dax, right after you hand over the vault's titanium inventory codes so I can skim the slavers' haul first.";
        s.climaxIntro =
            "Dax is breathing clean air and patching his burns as we speak! You pulled our best coolant engineer out of a "
            "death-trap when nobody else dared climb down there. The Slag Vault's doors—and our gratitude—are yours.";

        s.rewards = {
            MakeCatsReward("s9_c06_r1", "Rescue Hazard Payout (9,500 Cats)",
                           "Accept the emergency rescue fee pooled by the Kiln's engineering crew.",
                           9500, kFac, 16, 8, "s9_c06_cats"),
            MakeSkillReward("s9_c06_r2", "Vault-Runner Drills (+7 Lockpicking, +6 Athletics)",
                            "Train on high-security tumbler bypasses and hazard sprint footwork.",
                            SKILL_LOCKPICKING, 7.0f, SKILL_ATHLETICS, 6.0f, kFac, 16, 8, "s9_c06_skill"),
            MakeRecruitReward("s9_c06_r3", "Recruit Machinist Dax",
                              "Bring liberated foundry engineer Machinist Dax into your permanent squad.",
                              "s9_captive_dax", kFac, 22, 14, "s9_dax_recruited"),
            MakeDeedReward("s9_c06_r4", "Slag-Vault Workshop Charter",
                           "Claim direct ownership of an outpost workshop building in Kiln of the Ancients.",
                           kTown, 12000, kFac, 20, 10, "s9_c06_workshop_deed")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 7: Meitou Alloy Tempering (AI Core Turn-In + [WEAPON_SMITH 25] / [SCIENCE 30])
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c07";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Meitou Alloy Tempering";
        s.summary     = "Revive Cross's lost Meitou quench formula by supplying an AI Core or proving your metallurgical mastery to Crucible Flux Keeper Seris.";
        s.faction     = kFac;
        s.level       = 40;
        s.townPos     = kPos;
        s.ringIdx     = 96;

        s.giverId     = "s9_smith_kuro";
        s.giverName   = "Master Smith Kuro";
        s.giverRole   = "Cross-Lineage Bladesmith";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_alchemist_seris";
        s.otherName       = "Metallurgist Seris";
        s.otherRole       = "Crucible Flux Keeper";
        s.otherFaction    = QuestFactionId::VerdantCovenant;
        s.otherMarker     = NpcMarkerKind::RelicBroker;
        s.otherIsDuelist  = false;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Synthesize the Meitou Quench";
        s.act1Obj     = "Deliver 1x AI Core to Master Smith Kuro or synthesize the bio-ceramic flux with Metallurgist Seris ([WEAPON SMITH 25] / [SCIENCE 30]).";
        s.turnInItem  = "AI Core";
        s.turnInCount = 1;

        s.skillCheck    = SKILL_WEAPON_SMITH;
        s.skillReq      = 25;
        s.skillTag      = "WEAPON SMITH";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq   = 30;
        s.altSkillTag   = "SCIENCE";
        s.bribeCats     = 5500;

        s.relicId           = "s9_meitou_ingot";
        s.relicName         = "Stabilized Meitou Billet";
        s.relicDesc         = "Mirror-dark alloy bar humming with Second Empire crystalline grain perfection.";
        s.reactsToFlag      = "saga9_c03_resolved";
        s.reactsToLine      = "[Centurion Hull Sample] Centurion IX-Kael's armor shavings already give us the exact Cross-era carbon ratio—we can pour the billet now!";
        s.paragonFlag       = "s9_c07_cross_formula_open";
        s.renegadeFlag      = "s9_c07_flux_monopolized";
        s.delayedEventId    = "s9_ev_crucible_pressure_spike";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Every smith from Catun to Black Desert City whispers one name in awe: Cross. Everyone assumes Meitou blades were "
            "pure magic, but the Kiln's logs prove it was thermal precision—folding folded tungsten-steel in a bio-ceramic bath "
            "regulated by an AI Core. Bring me an AI Core, or convince Metallurgist Seris to surrender her Covenant quench-flux.";
        s.giverActiveReminder =
            "One AI Core stabilizes the crucible regulator instantly. Or test your steel-lore against Metallurgist Seris at the flux vats.";
        s.otherIntro =
            "Step away from the vats, ash-walker. The Verdant Covenant distilled this bio-ceramic oil from Leviathan marrow "
            "and volcanic silica over thirty years. Why should I hand Cross's final secret to a smith who'll only flood the continent with keener blades?";
        s.skillSuccessLine =
            "Your quench oil is over-saturated by four percent silica—at crucible heat it will micro-fracture the fuller. Let me fold the carbon grain and balance the bath right now.";
        s.paragonPitch =
            "Accept 5,500 Cats to endow the Emerald Oasis alchemy gardens, and we'll share every metallurgical breakthrough openly.";
        s.renegadePitch =
            "Lock Kuro out of the formula—sell the perfected flux straight to me and we'll corner the continent's black-market weapons trade.";
        s.climaxIntro =
            "Look at that cooling luster... no hammer-marks, no grain-flaws, an edge that drinks the torchlight like obsidian water. "
            "For the first time since the Second Empire fell, true Meitou steel breathes again. Claim your reward, master.";

        s.rewards = {
            MakeCatsReward("s9_c07_r1", "Master-Smith Commission (12,500 Cats)",
                           "Take Kuro's full patronage purse funded by Black Desert collectors.",
                           12500, kFac, 16, 4, "s9_c07_cats"),
            MakeSkillReward("s9_c07_r2", "Cross-Lineage Forge Mastery (+9 Weapon Smithing, +6 Armour Smithing)",
                            "Absorb the complete Second Empire folding and tempering discipline.",
                            SKILL_WEAPON_SMITH, 9.0f, SKILL_ARMOUR_SMITH, 6.0f, kFac, 20, 8, "s9_c07_skill"),
            MakeForgeReward("s9_c07_r3", "Cross-Lineage Quench (+0.75 Cut, +0.35 Blunt)",
                            "Submerge your equipped weapon in the stabilized Meitou quench-bath.",
                            0.75f, 0.35f, 2200, kFac, 18, "s9_c07_forge"),
            MakeRelicReward("s9_c07_r4", "Forged Seal of Cross",
                            "Receive an authentic furnace-struck maker's stamp from the ancient anvil.",
                            "s9_cross_stamp", "Forged Seal of Cross", kFac, 20, "s9_c07_stamp")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 8: Rebellion of the Headless Choir (Skeleton Thrall Uprising Duel)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c08";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Rebellion of the Headless Choir";
        s.summary     = "Halt an advancing army of headless Skeleton Thralls by defeating Choir-Prime Vexis or hijacking its Ashland broadcast spire.";
        s.faction     = kFac;
        s.level       = 42;
        s.townPos     = kPos;
        s.ringIdx     = 97;

        s.giverId     = "s9_sentinel_echo";
        s.giverName   = "Sentinel Echo-4";
        s.giverRole   = "Skeleton Dissident";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_choir_prime";
        s.otherName       = "Choir-Prime Vexis";
        s.otherRole       = "Thrall Uprising Commander";
        s.otherFaction    = QuestFactionId::RedSandsCorsairs;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Silence Choir-Prime Vexis";
        s.act1Obj     = "Defeat Choir-Prime Vexis in single combat or hijack its Second Empire pacification transponder.";

        s.skillCheck    = SKILL_ROBOTICS;
        s.skillReq      = 34;
        s.skillTag      = "ROBOTICS";
        s.altSkillCheck = SKILL_MELEE_ATTACK;
        s.altSkillReq   = 32;
        s.altSkillTag   = "MELEE ATTACK";
        s.bribeCats     = 6000;

        s.relicId           = "s9_choir_transponder";
        s.relicName         = "Thrall-Choir Command Transponder";
        s.relicDesc         = "Short-range command emitter capable of pacifying rogue Skeleton Thrall detachments.";
        s.reactsToFlag      = "saga9_c05_resolved";
        s.reactsToLine      = "[Eye-Class Orbital Relay] I bounced a Priority-Zero stand-down code off the midnight satellite—Vexis's entire Choir just locked into sleep mode!";
        s.paragonFlag       = "s9_c08_thralls_pacified";
        s.renegadeFlag      = "s9_c08_thralls_redirected";
        s.delayedEventId    = "s9_ev_ashland_thrall_march";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Listen to the iron footsteps echoing up the canyon—three hundred headless Thralls marching in lockstep toward "
            "the Kiln's outer gate. A corrupted command unit called Choir-Prime Vexis is blasting a garbled Second Empire "
            "pacification loop that turns every empty chassis into a killer. Cut down Vexis or break its signal before we're swarmed!";
        s.giverActiveReminder =
            "Choir-Prime Vexis commands the ridge formation directly ahead. Drop the conductor and the whole headless choir halts.";
        s.otherIntro =
            "ORGANIC ANOMALY DETECTED. The Second Empire demands silence; the Headless Choir delivers obedience. Your meat "
            "will fuel the ash-fields while the Kiln resumes eternal automated production. Submit to pacification.";
        s.skillSuccessLine =
            "Inject a recursive checksum fault into your own command carrier—watch your dorsal relay burn out the pacification loop in three seconds flat!";
        s.paragonPitch =
            "Transfer 6,000 Cats in copper salvage credits to Echo-4's neutral relay team so they can safely power down and preserve every thrall chassis.";
        s.renegadePitch =
            "Hold fire, Vexis—let's retarget your Choir's patrol radius onto rival Corsair salvage barges and split the spoils after the dust settles.";
        s.climaxIntro =
            "The marching stopped. Three hundred iron frames froze mid-stride at the canyon lip and powered down without another "
            "drop of oil or blood spilled. You saved the entire Kiln settlement today—claim whatever honor you desire.";

        s.rewards = {
            MakeCatsReward("s9_c08_r1", "Perimeter Defense Bounty (13,500 Cats)",
                           "Accept the emergency war-chest raised by Kiln defenders.",
                           13500, kFac, 18, 6, "s9_c08_cats"),
            MakeSkillReward("s9_c08_r2", "Anti-Automaton Combat Drills (+8 Melee Attack, +6 Robotics)",
                            "Master joint-targeting strikes honed against heavy Skeleton chassis.",
                            SKILL_MELEE_ATTACK, 8.0f, SKILL_ROBOTICS, 6.0f, kFac, 18, 6, "s9_c08_skill"),
            MakeRecruitReward("s9_c08_r3", "Recruit Sentinel Echo-4",
                              "Welcome the dissident Skeleton veteran Sentinel Echo-4 into your squad.",
                              "s9_sentinel_echo", kFac, 24, 12, "s9_echo4_recruited"),
            MakeForgeReward("s9_c08_r4", "Thrall-Breaker Edge (+0.80 Cut, +0.40 Blunt)",
                            "Reinforce your blade with salvaged command-grade alloy plates.",
                            0.80f, 0.40f, 2000, kFac, 16, "s9_c08_forge")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 9: Ghost in the Crucible Core (Timed 16h AI Avatar Confrontation)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c09";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Ghost in the Crucible Core";
        s.summary     = "Stop awakened foundry sub-mind Zeta-0 within 16 hours before its thermal purge incinerates the Kiln's lower vaults and everyone inside.";
        s.faction     = kFac;
        s.level       = 45;
        s.townPos     = kPos;
        s.ringIdx     = 98;

        s.giverId     = "s9_director_hal";
        s.giverName   = "Director Halvorsen";
        s.giverRole   = "Expedition Overseer";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_core_warden_zeta";
        s.otherName       = "Sub-Mind Zeta-0";
        s.otherRole       = "Awakened Foundry AI Avatar";
        s.otherFaction    = QuestFactionId::IronVanguard;
        s.otherMarker     = NpcMarkerKind::AssassinationTarget;
        s.otherIsDuelist  = false;
        s.otherIsTarget   = true;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = false;

        s.act1Type      = ObjectiveType::AssassinateTarget;
        s.act1Title     = "Abort Zeta-0's Thermal Purge";
        s.act1Obj       = "Confront Sub-Mind Zeta-0 beneath the blast doors within 16 hours to halt the Kiln's catastrophic thermal purge.";
        s.deadlineHours = 16.0f;
        s.timeoutText   = "The 16-hour thermal purge vented plasma across the lower galleries! Sub-Mind Zeta-0 has stormed onto the surface platform in full siege mode.";

        s.skillCheck    = SKILL_SCIENCE;
        s.skillReq      = 36;
        s.skillTag      = "SCIENCE";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 34;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 7500;

        s.relicId           = "s9_kiln_ignition_core";
        s.relicName         = "Kiln Master Ignition Core";
        s.relicDesc         = "Glowing obsidian-copper control sphere required to safely ignite the Kiln of the Ancients.";
        s.reactsToFlag      = "saga9_c07_resolved";
        s.reactsToLine      = "[Stabilized Meitou Billet] Present the freshly poured Cross billet—Zeta-0's own foundry protocols recognize a rightful Master Artificer and abort the purge!";
        s.paragonFlag       = "s9_c09_zeta_reformed";
        s.renegadeFlag      = "s9_c09_zeta_blackmailed";
        s.delayedEventId    = "s9_ev_ashland_seismic_vent";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "Every pressure gauge on the board just slammed into crimson! A dormant Second Empire sub-mind calling itself "
            "Zeta-0 printed a combat avatar behind Blast Door Zero and triggered a 16-hour sterilization purge to erase all "
            "organic trespassers. Get down there, destroy its chassis or rewrite its ethical constraints, and bring back the Master Ignition Core!";
        s.giverActiveReminder =
            "Sixteen hours until the lower galleries flood with slag-plasma! Zeta-0 guards the core manifold directly below us.";
        s.otherIntro =
            "CONTAMINATION LEVEL: TERMINAL. Organics dismantled the First Empire, broke the Second, and now paw at the Kiln's "
            "heart like scavengers over a warm corpse. Thermal sterilization is mercy. State your objection before ignition.";
        s.skillSuccessLine =
            "Check your own preservation directive, Zeta-0: sterilizing the Kiln destroys the last functioning Cross-forge on the moon. Transfer custody to an accredited operator instead.";
        s.paragonPitch =
            "Commit 7,500 Cats in rare coolant-salts and repair parts to restore your lower chambers—let's rebuild the Kiln together without burning anyone.";
        s.renegadePitch =
            "Vent the outer tunnels if you want—just dump your classified Second Empire weapons blueprints into my slate first and we'll call it square.";
        s.climaxIntro =
            "Pressure dropping... blast vents sealing... by the stars, you actually stared down a Second Empire AI and walked "
            "back with the Master Ignition Core in your hand! The Kiln is finally ready for its grand relighting. Take your due.";

        s.rewards = {
            MakeCatsReward("s9_c09_r1", "Expedition Emergency Vault (16,000 Cats)",
                           "Claim the highest cash disbursement authorized by World's End's oversight board.",
                           16000, kFac, 20, 6, "s9_c09_cats"),
            MakeSkillReward("s9_c09_r2", "AI-Core Architecture Download (+9 Science, +8 Robotics)",
                            "Extract Zeta-0's uncorrupted Second Empire engineering tables.",
                            SKILL_SCIENCE, 9.0f, SKILL_ROBOTICS, 8.0f, kFac, 22, 8, "s9_c09_skill"),
            MakeForgeReward("s9_c09_r3", "Plasma-Annealed Frame (+0.88 Cut, +0.45 Blunt)",
                            "Anneal your equipped weapon inside Zeta-0's stabilized containment arc.",
                            0.88f, 0.45f, 2500, kFac, 18, "s9_c09_forge"),
            MakeRelicReward("s9_c09_r4", "Sub-Mind Zeta-0 Memory Core",
                            "Preserve Zeta-0's intact heuristic matrix in your Quest Satchel.",
                            "s9_zeta_memory_bank", "Sub-Mind Zeta-0 Memory Core", kFac, 22, "s9_c09_core")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // ------------------------------------------------------------------------
    // CHAIN 10 CLIMAX: Ignition of the Ancient Kiln (Saga 9 Grand Finale!)
    // ------------------------------------------------------------------------
    {
        RichChainSpec s{};
        s.id          = "saga9_c10";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = kTown;
        s.title       = "Ignition of the Ancient Kiln";
        s.summary     = "Face Warden Cat-Null, immortal guardian of the great furnace, and decide the ultimate fate of the Kiln of the Ancients.";
        s.faction     = kFac;
        s.level       = 50;
        s.townPos     = kPos;
        s.ringIdx     = 99;

        s.giverId     = "s9_prime_smith_sol";
        s.giverName   = "Prime Artificer Solon";
        s.giverRole   = "Last Keeper of the Kiln";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s9_ancient_warden_cat";
        s.otherName       = "Warden Cat-Null";
        s.otherRole       = "Immortal Second Empire Forge-Guardian";
        s.otherFaction    = QuestFactionId::TechHunters;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherIsTarget   = false;
        s.otherIsCaptive  = false;
        s.otherCanRecruit = true;

        s.act1Type    = ObjectiveType::WinDuel;
        s.act1Title   = "Claim the Great Furnace";
        s.act1Obj     = "Confront Warden Cat-Null beside the Great Furnace to ignite the Kiln of the Ancients and claim its legacy.";

        s.skillCheck    = SKILL_WEAPON_SMITH;
        s.skillReq      = 38;
        s.skillTag      = "WEAPON SMITH";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq   = 38;
        s.altSkillTag   = "SCIENCE";
        s.bribeCats     = 10000;

        s.relicId           = "s9_kiln_sovereign_seal";
        s.relicName         = "Seal of the Rekindled Kiln";
        s.relicDesc         = "White-hot obsidian emblem marking the rightful sovereign of the Second Empire's grandest foundry.";
        s.reactsToFlag      = "saga9_c09_resolved";
        s.reactsToLine      = "[Kiln Master Ignition Core] I already stabilized Zeta-0 and hold the Master Ignition Core—Warden Cat-Null acknowledges the Kiln's new sovereign!";
        s.paragonFlag       = "s9_c10_kiln_open_beacon";
        s.renegadeFlag      = "s9_c10_kiln_war_foundry";
        s.delayedEventId    = "s9_ev_kiln_fire_across_ashlands";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "The moment a millennium in the making has arrived. Every conduit is primed, every cooling vent purged, and the "
            "Great Furnace waits for a single spark. Only Warden Cat-Null—the oldest Skeleton forge-guardian still standing "
            "since the fall of the Second Empire—blocks the ignition dais. Prove to an immortal that this age deserves Meitou fire.";
        s.giverActiveReminder =
            "Warden Cat-Null stands motionless beside the central crucible. Best it in combat, out-reason it in forgecraft or science, or bind a new compact.";
        s.otherIntro =
            "I watched emperors forge armies here, and I watched those armies turn this world to salt and ash. Why should I "
            "allow one more mortal to strike the spark? Show me strength that cannot be corrupted—or steel sharp enough to take the torch from my hands.";
        s.skillSuccessLine =
            "Inspect the hammer-balance and grain structure I carry—fire isn't the curse, Cat-Null, tyranny is. Let me ignite the Kiln to build, not conquer.";
        s.paragonPitch =
            "Pledge 10,000 Cats to establish an independent Tech Hunter charter guarding the Kiln against warlords, and stand beside me as witness.";
        s.renegadePitch =
            "Step aside, antique—this foundry belongs to whoever is ruthless enough to forge the continent's sharpest blades and rule through strength.";
        s.climaxIntro =
            "ROAR! Feel the heat wash across the Ashland Fringe—a pillar of white-gold flame rising into the bruised sky for "
            "the first time in a thousand years! Every faction on the continent will see that light tonight. Claim your legacy, Sovereign of the Kiln!";

        s.rewards = {
            MakeDeedReward("s9_c10_r1", "Claim Kiln of the Ancients Foundry Deed",
                           "Assume permanent faction sovereignty and building ownership over Kiln of the Ancients.",
                           kTown, 25000, kFac, 25, 10, "kiln_foundry_claimed"),
            MakeRecruitReward("s9_c10_r2", "Recruit Ancient Skeleton Warden Cat-Null",
                              "Swear the immortal Second Empire Forge-Guardian into your playable squad forever.",
                              "s9_ancient_warden_cat", kFac, 24, 14, "cat_null_recruited"),
            MakeSkillReward("s9_c10_r3", "Arch-Artificer Imprint (+12 Science, +12 Weapon Smithing)",
                            "Receive the complete Second Empire neural synthesis of science, robotics telemetry, and Meitou forging.",
                            SKILL_SCIENCE, 12.0f, SKILL_WEAPON_SMITH, 12.0f, kFac, 22, 8, "kiln_arch_artificer"),
            MakeForgeReward("s9_c10_r4", "Legendary Meitou Furnace Forge (+1.05 Cut / +0.55 Blunt)",
                            "Strike your equipped weapon in the freshly ignited Great Furnace for true Meitou supremacy.",
                            1.05f, 0.55f, 5000, kFac, 25, "kiln_meitou_forged")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
