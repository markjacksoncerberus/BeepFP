#include "rpg/quest_builder_helpers.h"

namespace bfp {

void PopulateSaga4_UnboundHive(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;
    const QuestFactionId kFac = QuestFactionId::HiveExiles;
    const std::string kSaga   = "The Unbound Hive";
    const std::string kRegion = "New Hivehaven";

    // =========================================================================
    // CHAIN 1 (saga4_c01): Before the Fog Takes Them — Timed Rescue (18h Deadline)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c01";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Before the Fog Takes Them";
        s.summary     = "Race the 18-hour midnight deadline to rescue exiled Hiver worker Chitin from Fogmen and slavers on the Vain rim.";
        s.faction     = kFac;
        s.level       = 16;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 40;

        s.giverId     = "s4_g01";
        s.giverName   = "Flick-Wire";
        s.giverRole   = "Unbound Scout & Disciple of Beep";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s4_o01";
        s.otherName       = "Worker-Drone Chitin";
        s.otherRole       = "Shackled Hiver Exile";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive  = true;
        s.otherCanRecruit = true;

        s.act1Type      = ObjectiveType::FreeSlave;
        s.act1Title     = "Midnight Fog-Rim Extraction";
        s.act1Obj       = "Rescue Worker-Drone Chitin within 18 hours before Fogmen or slavers drag them into the deathyards.";
        s.deadlineHours = 18.0f;
        s.timeoutText   = "Midnight struck and the Fogmen closed in! Tear Chitin off the prisoner pole before it's too late.";

        s.skillCheck    = SKILL_ATHLETICS;
        s.skillReq      = 24;
        s.skillTag      = "ATHLETICS";
        s.altSkillCheck = SKILL_LOCKPICKING;
        s.altSkillReq   = 22;
        s.altSkillTag   = "LOCKPICKING";
        s.bribeCats     = 2200;

        s.relicId       = "s4_relic_broken_tag";
        s.relicName     = "Shattered Queen-Tag";
        s.relicDesc     = "A snapped Western Hive collar-tag kept as a badge of freedom by every Unbound exile.";
        s.paragonFlag   = "s4_drones_rescued";
        s.renegadeFlag  = "s4_drones_abandoned";
        s.delayedEventId    = "s4_ev_fog_feast";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Click-clack! Listen fast, tall-friend — Beep always swore no Hiver exile gets left to the blue-skinned "
            "cannibals! Slavers netted Worker-Drone Chitin out on the Fog-Vain border, and the Fogmen are already "
            "wailing around their camp. You've got eighteen hours before midnight when the mist thickens and the poles "
            "come out. Pull Chitin free!";
        s.giverActiveReminder =
            "Eighteen hours — don't stall! Outrun the Fogmen, snap the shackle lock, or smash the slaver guards "
            "watching Chitin's cage.";
        s.otherIntro =
            "Worker-Drone Chitin rattles iron cuffs against a rain-slicked pole, antennae twitching frantically toward "
            "the mist. \"Wreeee! They're chanting in the fog! Please, strong warrior — the Queen threw me out, the "
            "slavers chained me up, and the Fogmen smell my limbs! Break these locks and I'll build New Hivehaven with "
            "my bare claws!\"";
        s.skillSuccessLine =
            "Sprint straight through the mist-line faster than the blue princes can react, wrench the shackle bolt loose, and haul Chitin clear!";
        s.paragonPitch =
            "Throw 2,200 Cats at the panicked slaver guard to drop the keys and bolt before the Fogmen swarm.";
        s.renegadePitch =
            "Leave the drone as Fogmen bait while I strip the slaver wagon's strongbox clean — survival comes first.";
        s.climaxIntro =
            "Flick-Wire clacks both mandibles in jubilant rhythm as Chitin gulps warm ration-broth by the gate fire. "
            "\"Another free mind under our roof! Beep would be proud of that sprint — pick your reward, liberator!\"";

        s.rewards = {
            MakeCatsReward("s4_c01_cats", "Exile Sanctuary Purse (5,800 Cats)",
                           "Accept a bundle of Cats pooled by New Hivehaven's grateful freed drones.",
                           5800, kFac, 14, 10, "s4_drones_rescued"),
            MakeSkillReward("s4_c01_skill", "Fog-Runner Footwork (+7 Athletics / +6 Dodge)",
                            "Train high-speed Vain-jungle sprinting and evasive footwork with Flick-Wire.",
                            SKILL_ATHLETICS, 7.0f, SKILL_DODGE, 6.0f, kFac, 16, 12, "s4_drones_rescued"),
            MakeRecruitReward("s4_c01_recruit", "Recruit Worker-Drone Chitin",
                              "Rescued from the Fogmen poles, the fiercely loyal Hiver exile joins your squad.",
                              "s4_o01", kFac, 18, 15, "s4_drones_rescued"),
            MakeForgeReward("s4_c01_forge", "Vain-Resin Chitin Grip Wrap",
                            "Re-balance your weapon hilt with cured hive-resin for faster strike recovery.",
                            0.25f, 0.14f, 1200, kFac, 14, "s4_drones_rescued")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 2 (saga4_c02): Kits for the Chrome-Limbed — 2x Skeleton Repair Kit
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c02";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Kits for the Chrome-Limbed";
        s.summary     = "Smuggle 2x Skeleton Repair Kits to Doc Click-Spanner's cyber-limb clinic or out-haggle a Tech Hunter supplier.";
        s.faction     = kFac;
        s.level       = 20;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 41;

        s.giverId     = "s4_g02";
        s.giverName   = "Doc Click-Spanner";
        s.giverRole   = "Cyber-Hiver Limb Surgeon";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId      = "s4_o02";
        s.otherName    = "Quartermaster Brass";
        s.otherRole    = "Tech Hunter Black-Market Supplier";
        s.otherFaction = QuestFactionId::TechHunters;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Cybernetic Clinic Resupply";
        s.act1Obj     = "Deliver 2x Skeleton Repair Kits to Doc Click-Spanner, or claim the seized crate from Quartermaster Brass.";
        s.turnInItem  = "Skeleton Repair Kit";
        s.turnInCount = 2;

        s.skillCheck    = SKILL_ROBOTICS;
        s.skillReq      = 26;
        s.skillTag      = "ROBOTICS";
        s.altSkillCheck = SKILL_MEDIC;
        s.altSkillReq   = 24;
        s.altSkillTag   = "MEDIC";
        s.bribeCats     = 2800;

        s.relicId       = "s4_relic_servo_grease";
        s.relicName     = "Second-Empire Servo Lubricant";
        s.relicDesc     = "Rare violet hydraulic oil that keeps Scout-Legs and KLR-Arms silent in Vain's acid rain.";
        s.paragonFlag   = "s4_kits_delivered";
        s.renegadeFlag  = "s4_kits_scalped";
        s.delayedEventId    = "s4_ev_clinic_shortage";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Every second exile who limps into New Hivehaven lost a leg to a Beak Thing or an arm to a Paladin's "
            "cleaver. We graft salvaged chrome onto them — just like Cyber-Beep! — but Vain's acid rain eats cheap "
            "servos alive. Bring me 2x Skeleton Repair Kits, or pry our paid shipment out of Quartermaster Brass's "
            "camp before he jacks the price to triple.";
        s.giverActiveReminder =
            "Two Skeleton Repair Kits will keep ten cyber-Hivers walking through the acid squalls. If Brass tries to "
            "gouge you, remind him who maps his Vain ruin runs.";
        s.otherIntro =
            "Quartermaster Brass taps a steel medical footlocker with his boot. \"Skeleton Repair Kits are worth "
            "their weight in AI Cores out here on the Vain border. Your bug-doctor can either pay double the agreed "
            "invoice or watch his tin-legged patients seize up in the mud.\"";
        s.skillSuccessLine =
            "Half your crate has corroded pressure-seals — without Click-Spanner's neutralizing bath those kits will brick in six hours. Hand them over.";
        s.paragonPitch =
            "Take 2,800 Cats on the barrelhead, honor the original invoice, and keep supplying New Hivehaven's clinic.";
        s.renegadePitch =
            "Hold the kits back one more day, Brass — we'll split the desperation surcharge when the clinic runs dry.";
        s.climaxIntro =
            "Doc Click-Spanner cracks open the hydraulic repair seals as three cyber-limbed scouts flex their newly "
            "oiled steel arms with synchronized clicks. \"Smooth as silk! Chrome beats flesh every time — pick your reward!\"";

        s.rewards = {
            MakeCatsReward("s4_c02_cats", "Clinic Supply Refund (7,200 Cats)",
                           "Take the clinic's saved procurement Cats with Click-Spanner's thanks.",
                           7200, kFac, 14, 6, "s4_kits_delivered"),
            MakeSkillReward("s4_c02_skill", "Cyber-Hiver Prosthetics Lore (+8 Robotics / +7 Medic)",
                            "Learn neural-socket grafting and battlefield limb stabilization from Click-Spanner.",
                            SKILL_ROBOTICS, 8.0f, SKILL_MEDIC, 7.0f, kFac, 16, 8, "s4_kits_delivered"),
            MakeForgeReward("s4_c02_forge", "Hydraulic Servo-Balanced Hilt",
                            "Fit precision robotic counterweights into your weapon for razor-clean strikes.",
                            0.28f, 0.20f, 1500, kFac, 14, "s4_kits_delivered"),
            MakeRecruitReward("s4_c02_recruit", "Recruit Doc Click-Spanner",
                              "The eccentric cyber-limb surgeon joins your squad as field medic and robotics expert.",
                              "s4_g02", kFac, 18, 10, "s4_kits_delivered")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 3 (saga4_c03): Blade of the Western Prince — Western Hive Enforcer Duel
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c03";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Blade of the Western Prince";
        s.summary     = "Answer a polearm honor duel from Western Hive Enforcer Prince Zek demanding the return of New Hivehaven's exiles.";
        s.faction     = kFac;
        s.level       = 24;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 42;

        s.giverId     = "s4_g03";
        s.giverName   = "Tink-Spear";
        s.giverRole   = "Exile Wall-Captain";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s4_o03";
        s.otherName       = "Prince-Enforcer Zek";
        s.otherRole       = "Western Hive Reclamation Duelist";
        s.otherFaction    = QuestFactionId::TradersGuild;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherCanRecruit = true;

        s.act1Type   = ObjectiveType::WinDuel;
        s.act1Title  = "Honor Duel at the Red Gate";
        s.act1Obj    = "Face Prince-Enforcer Zek outside New Hivehaven's red-clay gate and break his reclamation claim.";

        s.skillCheck    = SKILL_POLEARMS;
        s.skillReq      = 30;
        s.skillTag      = "POLEARMS";
        s.altSkillCheck = SKILL_KATANAS;
        s.altSkillReq   = 28;
        s.altSkillTag   = "KATANAS";
        s.bribeCats     = 3200;

        s.relicId       = "s4_relic_prince_crest";
        s.relicName     = "Western Enforcer Crest-Pin";
        s.relicDesc     = "Polished bone-and-brass rank insignia surrendered by a defeated Western Hive Prince.";
        s.paragonFlag   = "s4_prince_beaten";
        s.renegadeFlag  = "s4_prince_extorted";
        s.delayedEventId    = "s4_ev_hive_enforcers";
        s.delayedEventHours = 7.0f;

        s.giverPitch =
            "Look outside the mud-brick gate! A Western Hive Enforcer Prince named Zek just marched up with a "
            "gleaming Naginata and a reclamation scroll. He calls our whole settlement 'rogue property' and says if "
            "our best warrior can't beat him in single combat, he's calling down every Hive Soldier caravan in Vain.";
        s.giverActiveReminder =
            "Zek is whip-fast — typical Hive Prince reflexes with a long polearm reach. Beat him in the mud ring or "
            "dismantle his stance so cleanly he questions the Queen's own leash.";
        s.otherIntro =
            "Prince-Enforcer Zek spins a gleaming Naginata overhead before planting its butt-spike in the red rain-mud. "
            "\"Defective drones playing at freedom! You cannot survive without the Queen's voice! Step forward, "
            "champion of the Hiveless, and let true Hive discipline carve sense into your shell!\"";
        s.skillSuccessLine =
            "Slip inside his Naginata's sweet spot on the second thrust, lock the shaft under your forearm, and hold your edge to his throat.";
        s.paragonPitch =
            "Take 3,200 Cats as a clean trade indemnity for the Western Hive and recognize New Hivehaven as an independent caravan partner.";
        s.renegadePitch =
            "Forget the duel, Prince — I know you're skimming Lantern-of-Radiance profits. Pay me off or I tell the Western traders.";
        s.climaxIntro =
            "Tink-Spear bangs his spear-butt against the gate shield while a dozen exiles erupt into clacking cheers. "
            "\"A Western Prince humbled in front of the whole valley! Nobody calls New Hivehaven weak again — take your due!\"";

        s.rewards = {
            MakeCatsReward("s4_c03_cats", "Gate-Champion's Purse (8,400 Cats)",
                           "Claim the caravan tolls saved from Western Hive reclamation tariffs.",
                           8400, kFac, 15, 4),
            MakeSkillReward("s4_c03_skill", "Vain Polearm & Reflex Drills (+8 Polearms / +7 Dexterity)",
                            "Absorb lightning-quick Hive Prince reach control and parrying rhythm.",
                            SKILL_POLEARMS, 8.0f, SKILL_DEXTERITY, 7.0f, kFac, 17, 6),
            MakeRecruitReward("s4_c03_recruit", "Recruit Prince-Enforcer Zek (Defected!)",
                              "Shaken by your victory, the elite Hive Prince breaks from the Queen and joins your squad.",
                              "s4_o03", kFac, 18, 10),
            MakeForgeReward("s4_c03_forge", "Western-Alloy Edge Honing",
                            "Re-grind your weapon with Western Hive smithing stones for vicious cutting reach.",
                            0.34f, 0.16f, 1800, kFac, 15)
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 4 (saga4_c04): Silence the Pheromone Inquisitor — Assassination
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c04";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Silence the Pheromone Inquisitor";
        s.summary     = "Eliminate or neutralize Hive Pheromone Inquisitor Syrinx before his upwind scent-censers break exile minds.";
        s.faction     = kFac;
        s.level       = 28;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 43;

        s.giverId     = "s4_g04";
        s.giverName   = "Whisper-Mandible";
        s.giverRole   = "Unbound Counter-Intelligence";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s4_o04";
        s.otherName     = "Inquisitor Syrinx";
        s.otherRole     = "Queen's Pheromone Handler";
        s.otherFaction  = QuestFactionId::TradersGuild;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type   = ObjectiveType::AssassinateTarget;
        s.act1Title  = "Neutralize the Pheromone Handler";
        s.act1Obj    = "Track Inquisitor Syrinx upwind of New Hivehaven and end his chemical mind-control operation.";

        s.skillCheck    = SKILL_ASSASSINATION;
        s.skillReq      = 34;
        s.skillTag      = "ASSASSINATION";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 32;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 3800;

        s.reactsToFlag  = "s4_drones_rescued";
        s.reactsToLine  = "[WORLD MEMORY] The rescued Fog-rim drones already pinpointed Syrinx's hidden censer vent — choke his fumes and capture him cold!";

        s.relicId       = "s4_relic_scent_vial";
        s.relicName     = "Sealed Queen-Pheromone Canister";
        s.relicDesc     = "Pressurized glass flask of raw Hive Queen scent — lethal leverage if handled carefully.";
        s.paragonFlag   = "s4_inquisitor_silenced";
        s.renegadeFlag  = "s4_inquisitor_spared";
        s.delayedEventId    = "s4_ev_pheromone_plague";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Three of our newest exiles collapsed weeping at dawn, clawing at their own skulls and begging for the "
            "Queen. That isn't homesickness — it's chemical warfare! A Hive Pheromone Inquisitor named Syrinx is "
            "burning concentrated Queen-musk upwind of our valley to break our free will. Shut his censer down for good.";
        s.giverActiveReminder =
            "Approach Syrinx from downwind so his guards don't smell you coming. Drop him cold, smash his flask, "
            "or force him to pack up his poison.";
        s.otherIntro =
            "Inquisitor Syrinx swings a smoking brass censer, purple vapor curling into the damp Vain breeze. "
            "\"Ah, the outsider who plays shepherd to broken toys. One breath of pure Queen-musk and your precious "
            "rebellion crawls back into line on its knees. Why fight biology?\"";
        s.skillSuccessLine =
            "Circle behind the vapor-cloud in dead silence, snap a pressure-hold across his neck, and crush the brass censer underfoot.";
        s.paragonPitch =
            "Take 3,800 Cats to buy out the Queen's scent stock, seal the canister permanently, and leave Vain tonight.";
        s.renegadePitch =
            "Keep burning it at half-strength and sell me the excess vials — desperate drones work for half wages.";
        s.climaxIntro =
            "Whisper-Mandible inhales the clean rain-scented air and bows low. \"The haze lifted inside the hour. "
            "Every drone in New Hivehaven thinks with their own mind tonight — claim what you earned.\"";

        s.rewards = {
            MakeCatsReward("s4_c04_cats", "Counter-Intel Bounty (9,600 Cats)",
                           "Collect the discreet black-fund payout set aside for eliminating Syrinx.",
                           9600, kFac, 16, 4, "s4_inquisitor_silenced"),
            MakeSkillReward("s4_c04_skill", "Downwind Silent Takedowns (+9 Assassination / +7 Stealth)",
                            "Train quiet neutralization and scent-masking stalk routes with Whisper-Mandible.",
                            SKILL_ASSASSINATION, 9.0f, SKILL_STEALTH, 7.0f, kFac, 18, 4, "s4_inquisitor_silenced"),
            MakeRelicReward("s4_c04_relic", "Pheromone-Null Respirator",
                            "An Unbound charcoal-and-copper filter mask that blocks gas, acid haze, and Hive musk.",
                            "s4_relic_null_filter", "Pheromone-Null Respirator", kFac, 18, "s4_inquisitor_silenced"),
            MakeRecruitReward("s4_c04_recruit", "Recruit Whisper-Mandible",
                              "The lethal Unbound shadow-operative pledges his stealth and blades to your squad.",
                              "s4_g04", kFac, 18, 6, "s4_inquisitor_silenced")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 5 (saga4_c05): The Limbs of Cyber-Beep — Robotic Limb Lab Heist
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c05";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "The Limbs of Cyber-Beep";
        s.summary     = "Infiltrate a sealed Second-Empire robotics lab using [ROBOTICS] and [SCIENCE] to recover Masterwork Cyber-Limb schematics.";
        s.faction     = kFac;
        s.level       = 32;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 44;

        s.giverId     = "s4_g05";
        s.giverName   = "Artificer Clank-Joy";
        s.giverRole   = "Masterwork Prosthetics Architect";
        s.giverMarker = NpcMarkerKind::RelicBroker;

        s.otherId      = "s4_o05";
        s.otherName    = "Overseer Valen-9";
        s.otherRole    = "Skeleton Lab Vault-Keeper";
        s.otherFaction = QuestFactionId::TechHunters;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type   = ObjectiveType::AcquireQuestRelic;
        s.act1Title  = "Second-Empire Limb Lab Heist";
        s.act1Obj    = "Bypass Overseer Valen-9's vault protocols and extract the Masterwork Cyber-Limb Blueprints.";

        s.skillCheck    = SKILL_ROBOTICS;
        s.skillReq      = 38;
        s.skillTag      = "ROBOTICS";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq   = 36;
        s.altSkillTag   = "SCIENCE";
        s.bribeCats     = 4400;

        s.relicId       = "s4_relic_cyber_blueprints";
        s.relicName     = "Cyber-Beep Masterwork Limb Blueprints";
        s.relicDesc     = "Holographic neural-interface schematics for indestructible KLR-Arms and Scout-Legs.";
        s.paragonFlag   = "s4_limb_lab_unlocked";
        s.renegadeFlag  = "s4_limb_lab_sold";
        s.delayedEventId    = "s4_ev_lab_lockdown";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Every exile knows the legend of Cyber-Beep — the greatest warrior who traded fragile sticks for glorious "
            "chrome! Half a day's march from New Hivehaven sits a buried Second-Empire prosthetics vault guarded by "
            "an ancient Skeleton named Overseer Valen-9. Get inside, out-code his robotics locks, and bring us the "
            "Masterwork Limb Blueprints so every Unbound fighter can rise in steel!";
        s.giverActiveReminder =
            "Valen-9 respects technical precision more than brute force. Bring sharp Robotics or Science instincts — "
            "or a heavy blade if his security spiders wake up.";
        s.otherIntro =
            "Overseer Valen-9's optical lenses whirr with pale cyan light behind a blast-door console. \"Organic "
            "intruder detected. Class-A neural prosthetics schematics are restricted to Second-Empire medical officers. "
            "Present diagnostic credentials, purchase archive access, or prepare for defensive disassembly.\"";
        s.skillSuccessLine =
            "Re-route the neural-bus diagnostics through port four, clear Valen-9's corrupted memory-parity fault, and download the blueprints cleanly.";
        s.paragonPitch =
            "Transfer 4,400 Cats in research-archive endowment fees and register New Hivehaven as an accredited cybernetic clinic.";
        s.renegadePitch =
            "Copy the blueprints for Black Desert City's black-market brokers and wipe the local terminal — twice the coin, zero witnesses.";
        s.climaxIntro =
            "Artificer Clank-Joy projects the glowing blueprint holo across the workshop ceiling, bouncing on two "
            "hydraulic Scout-Legs. \"MASTERWORK KLR ACTUATORS! WE SHALL ALL BE UNSTOPPABLE CYBORG LEGENDS! Pick your prize!\"";

        s.rewards = {
            MakeCatsReward("s4_c05_cats", "Tech-Vault Grant (11,500 Cats)",
                           "Claim the spare ancient trade-scrip recovered from the robotics vault.",
                           11500, kFac, 16, 4, "s4_limb_lab_unlocked"),
            MakeSkillReward("s4_c05_skill", "Second-Empire Cybernetics (+9 Robotics / +9 Science)",
                            "Decode authentic Second-Empire prosthetics engineering and micro-servo architecture.",
                            SKILL_ROBOTICS, 9.0f, SKILL_SCIENCE, 9.0f, kFac, 18, 6, "s4_limb_lab_unlocked"),
            MakeForgeReward("s4_c05_forge", "KLR-Alloy Micro-Serration",
                            "Edge your weapon with reclaimed KLR prosthetic titanium-carbide inserts.",
                            0.38f, 0.24f, 2200, kFac, 16, "s4_limb_lab_unlocked"),
            MakeRelicReward("s4_c05_relic", "Masterwork KLR Servo Actuator",
                            "A gleaming prototype servo-core built to the legendary standard of Cyber-Beep.",
                            "s4_relic_klr_actuator", "Masterwork KLR Servo Actuator", kFac, 18, "s4_limb_lab_unlocked")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 6 (saga4_c06): Drills of the Unbound Militia — Militia Sparring Duel
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c06";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Drills of the Unbound Militia";
        s.summary     = "Test Cyber-Brawler Captain Clack-Fist in the sparring pit to forge the Unbound Drone Militia into real warriors.";
        s.faction     = kFac;
        s.level       = 35;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 45;

        s.giverId     = "s4_g06";
        s.giverName   = "Drillmaster Skitter-Steel";
        s.giverRole   = "Unbound Militia Commander";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s4_o06";
        s.otherName       = "Champion Clack-Fist";
        s.otherRole       = "Cyber-Brawler Sparring Captain";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherCanRecruit = true;

        s.act1Type   = ObjectiveType::WinDuel;
        s.act1Title  = "Mud-Pit Militia Trial";
        s.act1Obj    = "Step into the New Hivehaven training pit and test Champion Clack-Fist's cyber-brawling guard.";

        s.skillCheck    = SKILL_MARTIAL_ARTS;
        s.skillReq      = 38;
        s.skillTag      = "MARTIAL ARTS";
        s.altSkillCheck = SKILL_DODGE;
        s.altSkillReq   = 36;
        s.altSkillTag   = "DODGE";
        s.bribeCats     = 4200;

        s.reactsToFlag  = "s4_kits_delivered";
        s.reactsToLine  = "[WORLD MEMORY] With freshly oiled repair-kit servos, lead the whole militia through synchronized blitz drills!";

        s.relicId       = "s4_relic_militia_band";
        s.relicName     = "Unbound Militia Iron Armband";
        s.relicDesc     = "Dented scrap-iron bracer etched with the battle-cry of New Hivehaven's first defenders.";
        s.paragonFlag   = "s4_militia_forged";
        s.renegadeFlag  = "s4_militia_brutalized";
        s.delayedEventId    = "s4_ev_militia_crackdown";
        s.delayedEventHours = 7.0f;

        s.giverPitch =
            "Half our militia used to haul copper or stir mud-brick mortar — they've got heart, not combat nerve. "
            "When Holy Nation scouts appear on the ridge, they still flinch! Step into the training pit against our "
            "toughest cyber-brawler, Champion Clack-Fist, and show fifty watching drones that Hivers can stand toe-to-toe "
            "with giants.";
        s.giverActiveReminder =
            "Clack-Fist fights bare-handed with twin industrial lifter-arms — hits like a falling wall! Show him "
            "clean Martial Arts or Dodge mastery and the whole garrison will roar.";
        s.otherIntro =
            "Champion Clack-Fist bangs two heavy robotic forearms together with a ringing metallic BOOM, splashing mud "
            "across the sparring ring. \"No holding back, hero! The rookies are watching! Hit me hard enough to dent "
            "my servos — let's prove Unbound steel doesn't crack!\"";
        s.skillSuccessLine =
            "Slip under his twin industrial haymakers, pivot off his knee-joint, and drop him cleanly onto the training mats to roaring applause.";
        s.paragonPitch =
            "Donate 4,200 Cats for full militia padding and iron helmets so every recruit drills without broken shells.";
        s.renegadePitch =
            "Switch to live blades in the pit — weed out the weak drones right now and pocket the survivors' wager pool.";
        s.climaxIntro =
            "Fifty exiled drones slam their fists against their chests in a deafening wave of iron and chitin. "
            "Drillmaster Skitter-Steel salutes crisply: \"You just turned frightened runaways into an army. Choose your reward!\"";

        s.rewards = {
            MakeCatsReward("s4_c06_cats", "Garrison War-Chest Bonus (12,000 Cats)",
                           "Draw a commander's stipend from the newly funded militia treasury.",
                           12000, kFac, 16, 4, "s4_militia_forged"),
            MakeSkillReward("s4_c06_skill", "Cyber-Pit Brawling Mastery (+9 Martial Arts / +8 Dodge)",
                            "Internalize explosive close-quarters strikes and sidestepping instincts.",
                            SKILL_MARTIAL_ARTS, 9.0f, SKILL_DODGE, 8.0f, kFac, 18, 6, "s4_militia_forged"),
            MakeRecruitReward("s4_c06_recruit", "Recruit Champion Clack-Fist",
                              "Thrilled by your sparring victory, the cyber-armed Hiver powerhouse joins your squad.",
                              "s4_o06", kFac, 18, 10, "s4_militia_forged"),
            MakeForgeReward("s4_c06_forge", "Militia-Captain's Battle Grind",
                            "Hone and weight your weapon on the garrison's heavy whetstone wheel.",
                            0.42f, 0.24f, 2400, kFac, 16, "s4_militia_forged")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 7 (saga4_c07): Night of the Pheromone Jammers — 21:00-05:00 Night Op
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c07";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Night of the Pheromone Jammers";
        s.summary     = "Deploy acoustic pheromone-jamming pylons between 21:00 and 05:00 while dodging a Fog-border tracker.";
        s.faction     = kFac;
        s.level       = 38;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 46;

        s.giverId     = "s4_g07";
        s.giverName   = "Signal-Weaver Zizz";
        s.giverRole   = "Acoustic & Chem-Wave Engineer";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s4_o07";
        s.otherName     = "Scout-Stalker Mourn";
        s.otherRole     = "Fog-Border Pheromone Tracker";
        s.otherFaction  = QuestFactionId::SwampSyndicate;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type    = ObjectiveType::WaitForTimeWindow;
        s.act1Title   = "Nocturnal Jammer Deployment (21:00-05:00)";
        s.act1Obj     = "Plant the three pheromone-jamming pylons between 21:00 and 05:00 and deal with Scout-Stalker Mourn.";
        s.windowStart = 21;
        s.windowEnd   = 5;

        s.skillCheck    = SKILL_STEALTH;
        s.skillReq      = 42;
        s.skillTag      = "STEALTH";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq   = 40;
        s.altSkillTag   = "SCIENCE";
        s.bribeCats     = 4800;

        s.relicId       = "s4_relic_jammer_node";
        s.relicName     = "Resonant Pheromone Jammer";
        s.relicDesc     = "A palm-sized ultrasonic coil that scrambles Hive Queen signals and Fogmen scent trails.";
        s.paragonFlag   = "s4_jammers_active";
        s.renegadeFlag  = "s4_jammers_weaponized";
        s.delayedEventId    = "s4_ev_fog_stampede";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Every time the Western Hive sends scent-hounds or Fogmen drift too close, our perimeter shakes. I built "
            "three ultrasonic Pheromone Jammers that scramble both Queen-signals and Fogmen shrieks — but they only "
            "calibrate in cool night air between 21:00 and 05:00, and a hired tracker named Scout-Stalker Mourn is "
            "hunting our relay team along the ridge.";
        s.giverActiveReminder =
            "Wait for the 21:00-05:00 night window so the acoustic coils lock frequency cleanly. Watch the wet ferns — "
            "Mourn tracks by sound.";
        s.otherIntro =
            "Scout-Stalker Mourn steps out from behind a towering Vain red-tree, twin curved blades gleaming in the "
            "moonlight. \"Click-clack goes the little jammer box. My syndicate buyers pay very well to keep New "
            "Hivehaven vulnerable to raids. Drop the pylon and walk back to your mud huts.\"";
        s.skillSuccessLine =
            "Use the night rain's patter to mask your footsteps, plant the final jammer coil behind Mourn's blind side, and trigger a deafening ultrasonic pulse.";
        s.paragonPitch =
            "Take 4,800 Cats to cancel your syndicate contract and let the acoustic shield protect the exiles in peace.";
        s.renegadePitch =
            "Invert the jammer's polarity with me — drive the Fogmen straight onto rival trade caravans and loot the wreckage.";
        s.climaxIntro =
            "A faint, crystalline hum ripples across the Vain ridgeline as all three jammers lock into chorus. "
            "Signal-Weaver Zizz claps excitedly: \"Not a single Hive hound can smell us now! Take your prize, night-walker!\"";

        s.rewards = {
            MakeCatsReward("s4_c07_cats", "Acoustic Shield Stipend (13,500 Cats)",
                           "Accept the defensive engineering fund unlocked by your night deployment.",
                           13500, kFac, 16, 4),
            MakeSkillReward("s4_c07_skill", "Nocturnal Frequency Craft (+9 Stealth / +8 Science)",
                            "Master silent rain-stalking and ultrasonic field calibration with Zizz.",
                            SKILL_STEALTH, 9.0f, SKILL_SCIENCE, 8.0f, kFac, 18, 6),
            MakeForgeReward("s4_c07_forge", "Resonant-Edge Blade Tuning",
                            "Harmonic-temper your weapon's spine so every strike sings clean through heavy armor.",
                            0.44f, 0.24f, 2600, kFac, 16),
            MakeRelicReward("s4_c07_relic", "Unbound Sonic Crest",
                            "A humming relic emitter that wards off ambushes in the dead of night.",
                            "s4_relic_sonic_crest", "Unbound Sonic Crest", kFac, 18)
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 8 (saga4_c08): Refugees of the Red Rain — Timed Southern Hive Rescue
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c08";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Refugees of the Red Rain";
        s.summary     = "Liberate Southern Hive defector Crimson-Drone Vexx within 20 hours before slavers haul her cage toward Rebirth.";
        s.faction     = kFac;
        s.level       = 41;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 47;

        s.giverId     = "s4_g08";
        s.giverName   = "Lantern-Bearer Krik";
        s.giverRole   = "Underground Hive Guide";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s4_o08";
        s.otherName       = "Crimson-Drone Vexx";
        s.otherRole       = "Southern Hive Defector Scout";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive  = true;
        s.otherCanRecruit = true;

        s.act1Type      = ObjectiveType::FreeSlave;
        s.act1Title     = "Intercept the Rebirth Slave-Train";
        s.act1Obj       = "Free Crimson-Drone Vexx within 20 hours before the slaver escort crosses into Okranite territory.";
        s.deadlineHours = 20.0f;
        s.timeoutText   = "The slave-train hit the canyon pass! Ambush the iron cage before the Paladins close the gate.";

        s.skillCheck    = SKILL_LOCKPICKING;
        s.skillReq      = 44;
        s.skillTag      = "LOCKPICKING";
        s.altSkillCheck = SKILL_ATHLETICS;
        s.altSkillReq   = 42;
        s.altSkillTag   = "ATHLETICS";
        s.bribeCats     = 5200;

        s.reactsToFlag  = "s4_inquisitor_silenced";
        s.reactsToLine  = "[WORLD MEMORY] With Inquisitor Syrinx gone, the slaver escort has no scent-hounds — ghost the wagon and free Vexx untouched!";

        s.relicId       = "s4_relic_crimson_chitin";
        s.relicName     = "Southern Chitin Medallion";
        s.relicDesc     = "A rare deep-crimson chitin plate marking brotherhood between Western and Southern exiles.";
        s.paragonFlag   = "s4_southern_allied";
        s.renegadeFlag  = "s4_southern_sold";
        s.delayedEventId    = "s4_ev_southern_wrath";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "This never happens — a pink-armored Southern Hive scout broke free of King's bloody cult and crossed half "
            "the continent looking for New Hivehaven! Her name is Crimson-Drone Vexx, and slavers netted her in the "
            "acid rains just north of our border. You have twenty hours to smash her cage before they march her to Rebirth.";
        s.giverActiveReminder =
            "Don't let Vexx reach the Okranite quarry — a Southern Hive veteran knows combat tricks none of our "
            "Western workers have ever seen.";
        s.otherIntro =
            "Crimson-Drone Vexx glares fiercely through the acid-pitted iron bars, crimson carapace scarred from a "
            "hundred southern battles. \"Western soft-shells sent a rescuer? Hmph! Break these chains fast — I did "
            "not survive King's slaughterhouse just to haul rocks for smooth-skin zealots!\"";
        s.skillSuccessLine =
            "Pop the triple-tumbler Rebirth transport shackles in three rapid clicks and kick the wagon door open right into the driver's jaw.";
        s.paragonPitch =
            "Slam 5,200 Cats into the slaver captain's palm to buy Vexx's chain-deed and snap her shackles on the spot.";
        s.renegadePitch =
            "Rare Southern Hivers fetch triple bounty at the Holy Mines — double-lock her cage and split the sale with the slavers.";
        s.climaxIntro =
            "Lantern-Bearer Krik holds up a green rain-lantern as Western and Southern exiles clasp forearms for the "
            "first time in history. \"No Western, no Southern — only the Unbound! Claim your reward, friend!\"";

        s.rewards = {
            MakeCatsReward("s4_c08_cats", "Underground Railroad Fund (15,000 Cats)",
                           "Accept the emergency liberation treasury raised by freed Hivers across Vain.",
                           15000, kFac, 18, 12, "s4_southern_allied"),
            MakeSkillReward("s4_c08_skill", "Acid-Rain Endurance (+10 Athletics / +9 Toughness)",
                            "Harden your stride and pain threshold under Crimson-Drone Vexx's ruthless survival drills.",
                            SKILL_ATHLETICS, 10.0f, SKILL_TOUGHNESS, 9.0f, kFac, 18, 12, "s4_southern_allied"),
            MakeRecruitReward("s4_c08_recruit", "Recruit Crimson-Drone Vexx",
                              "The battle-scarred Southern Hive veteran joins your squad with ferocious combat stats.",
                              "s4_o08", kFac, 20, 15, "s4_southern_allied"),
            MakeRelicReward("s4_c08_relic", "Southern Chitin Medallion",
                            "A rare crimson relic crest revered by every exile who escaped the Southern Hive.",
                            "s4_relic_crimson_chitin", "Southern Chitin Medallion", kFac, 18, "s4_southern_allied")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 9 (saga4_c09): Iron Heart of the Unbound — 3x Iron Plates & Paladin Siege
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c09";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Iron Heart of the Unbound";
        s.summary     = "Deliver 3x Iron Plates to armor New Hivehaven's beacon spire or confront Okranite Purge Commander Dareth.";
        s.faction     = kFac;
        s.level       = 44;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 48;

        s.giverId     = "s4_g09";
        s.giverName   = "Forgemaster Chink-Iron";
        s.giverRole   = "Cyber-Hiver Armory Smith";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s4_o09";
        s.otherName     = "High Inquisitor Dareth";
        s.otherRole     = "Okranite Purge Commander";
        s.otherFaction  = QuestFactionId::IronVanguard;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Fortify the Beacon Spire";
        s.act1Obj     = "Bring 3x Iron Plates to Forgemaster Chink-Iron, or break High Inquisitor Dareth's purge vanguard.";
        s.turnInItem  = "Iron Plates";
        s.turnInCount = 3;

        s.skillCheck    = SKILL_WEAPON_SMITH;
        s.skillReq      = 44;
        s.skillTag      = "WEAPON SMITH";
        s.altSkillCheck = SKILL_TOUGHNESS;
        s.altSkillReq   = 42;
        s.altSkillTag   = "TOUGHNESS";
        s.bribeCats     = 6000;

        s.reactsToFlag  = "s4_limb_lab_unlocked";
        s.reactsToLine  = "[WORLD MEMORY] Bolt the salvaged Second-Empire lab armor plates directly onto the spire — Paladin cleavers won't even scratch it!";

        s.relicId       = "s4_relic_okran_cross";
        s.relicName     = "Shattered Paladin's Cross-Guard";
        s.relicDesc     = "A cleaved piece of Okranite battle-steel kept as proof that chrome endures the flame.";
        s.paragonFlag   = "s4_beacon_fortified";
        s.renegadeFlag  = "s4_beacon_compromised";
        s.delayedEventId    = "s4_ev_paladin_retaliation";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Word reached Blister Hill that we're grafting Skeleton steel onto Hivers, and High Inquisitor Dareth "
            "just marched a purge column into the Vain hills screaming 'Darkness!' Bring me 3x heavy Iron Plates to "
            "armor our central beacon spire — or ride out and shatter Dareth's vanguard before his cleavers hit our walls.";
        s.giverActiveReminder =
            "Three Iron Plates will seal the spire's turret ring. If you confront Dareth directly, beware his "
            "Paladin's Cross — it's forged to chew straight through robotic limbs.";
        s.otherIntro =
            "High Inquisitor Dareth raises a gleaming Paladin's Cross skyward as acid rain steams off his white breastplate. "
            "\"Abominations of Narko! Skeleton-limbed beasts mocking Okran's light! Stand aside, wayward soul, or be "
            "purged alongside the steel-grafted vermin!\"";
        s.skillSuccessLine =
            "Your Paladin's Cross has a hairline stress fracture two inches above the fuller from sloppy Blister Hill quenching — one parry and it snaps!";
        s.paragonPitch =
            "Take 6,000 Cats in frontier tithes for your wounded men, declare this acid-swamp beyond Okran's border, and march home alive.";
        s.renegadePitch =
            "Leave the cyber-clinic unlocked at midnight and split the confiscated robotics scrap with my fence.";
        s.climaxIntro =
            "Forgemaster Chink-Iron hammers the final glowing rivet into New Hivehaven's armored beacon tower. "
            "\"Let the zealots come! Our heart is iron and our limbs are chrome — pick your share from the armory!\"";

        s.rewards = {
            MakeCatsReward("s4_c09_cats", "Armory Reserve Payout (17,000 Cats)",
                           "Collect the steel-smithing bounty funded by New Hivehaven's defense council.",
                           17000, kFac, 18, 6, "s4_beacon_fortified"),
            MakeSkillReward("s4_c09_skill", "Cyber-Hiver Metallurgy (+10 Weapon Smith / +9 Armour Smith)",
                            "Master high-carbon folding and acid-proof plate forging beside Chink-Iron.",
                            SKILL_WEAPON_SMITH, 10.0f, SKILL_ARMOUR_SMITH, 9.0f, kFac, 18, 8, "s4_beacon_fortified"),
            MakeForgeReward("s4_c09_forge", "Okran-Bane Cyber-Temper",
                            "Re-temper your weapon to cleave cleanly through heavy Paladin breastplates.",
                            0.48f, 0.30f, 3200, kFac, 18, "s4_beacon_fortified"),
            MakeRecruitReward("s4_c09_recruit", "Recruit Forgemaster Chink-Iron",
                              "The master cyber-Hiver smith and heavy frontline bruiser joins your squad.",
                              "s4_g09", kFac, 20, 10, "s4_beacon_fortified")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 10 CLIMAX (saga4_c10): Crown of New Hivehaven
    // =========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga4_c10";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = "new_hivehaven";
        s.title       = "Crown of New Hivehaven";
        s.summary     = "Stand beside Cyber-Champion Krik-Prime against Praetorian Skrax to found sovereign New Hivehaven — Beep's legacy realized!";
        s.faction     = kFac;
        s.level       = 50;
        s.townPos     = kPosNewHivehaven;
        s.ringIdx     = 49;

        s.giverId     = "s4_g10";
        s.giverName   = "Cyber-Champion Krik-Prime";
        s.giverRole   = "First Sword of the Unbound & Herald of Beep";
        s.giverMarker = NpcMarkerKind::CompanionCandidate;

        s.otherId        = "s4_o10";
        s.otherName      = "Praetorian Queen-Guard Skrax";
        s.otherRole      = "Apex Hive Reclamation Champion";
        s.otherFaction   = QuestFactionId::TradersGuild;
        s.otherMarker    = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;

        s.act1Type   = ObjectiveType::WinDuel;
        s.act1Title  = "Battle for the Unbound Crown";
        s.act1Obj    = "Defeat Praetorian Queen-Guard Skrax at the gates of New Hivehaven and crown the Unbound Hive!";

        s.skillCheck    = SKILL_DEXTERITY;
        s.skillReq      = 50;
        s.skillTag      = "DEXTERITY";
        s.altSkillCheck = SKILL_KATANAS;
        s.altSkillReq   = 48;
        s.altSkillTag   = "KATANAS";
        s.bribeCats     = 8500;

        s.reactsToFlag  = "s4_militia_forged";
        s.reactsToLine  = "[WORLD MEMORY] Signal the Unbound Drone Militia — fifty chrome-limbed fighters charge chanting 'BEEP!' and shatter Skrax's flank!";

        s.relicId       = "s4_relic_unbound_crown";
        s.relicName     = "Circlet of the Unbound Hive";
        s.relicDesc     = "Woven from salvaged servo-wire and crimson chitin — symbol of the free Hiver nation.";
        s.paragonFlag   = "s4_hivehaven_crowned";
        s.renegadeFlag  = "s4_hivehaven_iron_rule";
        s.delayedEventId    = "s4_ev_unbound_renaissance";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "This is the hour every exile dreamed of, champion! Praetorian Queen-Guard Skrax — the deadliest blade "
            "ever bred in the Hive vaults — just arrived with an army to erase New Hivehaven from the map. You saved "
            "our drones from the Fog, unlocked the cyber-labs, silenced the Inquisitors, and forged our militia. "
            "Stand beside me in the red rain! When Skrax falls, New Hivehaven becomes an eternal free nation — "
            "the living monument to Cyber-Beep himself!";
        s.giverActiveReminder =
            "Praetorian Skrax moves like lightning wrapped in black chitin. Match his speed, break his Katana guard, "
            "and let the whole continent hear the Unbound Hive roar!";
        s.otherIntro =
            "Praetorian Queen-Guard Skrax towers over the rain-slicked plaza, black-lacquered Nodachi singing as it "
            "clears its scabbard. \"A city of defectives worshipping a mythical chrome-legged fool? The Queen "
            "commands erasure! Kneel before the true Hive, outsider, or die beside your broken insects!\"";
        s.skillSuccessLine =
            "Step inside the arc of Skrax's blur-fast Nodachi, deflect the spine with blinding dexterity, and drive him to one knee before the roaring exiles.";
        s.paragonPitch =
            "Offer 8,500 Cats in permanent border-peace tribute and declare New Hivehaven a sovereign free-city recognized by all Hives.";
        s.renegadePitch =
            "Crush Skrax's reclamation guard without mercy and take their Meitou-grade war-spoils — the Unbound answer to no Queen and no law!";
        s.climaxIntro =
            "Thunder rolls across the Vain canopy as a hundred cyber-Hivers lift their blades skyward, chanting "
            "\"BEEP! BEEP! UNBOUND!\" Cyber-Champion Krik-Prime kneels on one gleaming Scout-Leg and offers you the "
            "Circlet of New Hivehaven. \"You gave the Hiveless a homeland. Claim your eternal legend — our city's "
            "charter deed, my blade at your side, Cyber-Beep's velocity, or our Meitou relic forge!\"";

        s.rewards = {
            MakeDeedReward("s4_c10_deed", "Charter Deed of New Hivehaven",
                           "Found and claim sovereign ownership over New Hivehaven's stronghold (or 32,000 Cats).",
                           "new_hivehaven", 32000, kFac, 25, 15, "s4_hivehaven_crowned"),
            MakeRecruitReward("s4_c10_recruit", "Recruit Cyber-Champion Krik-Prime",
                              "The apex Cyber-Hiver Champion and Herald of Beep joins your squad permanently!",
                              "s4_g10", kFac, 25, 15, "s4_krik_recruited"),
            MakeSkillReward("s4_c10_skill", "Cyber-Beep's Unbound Velocity (+12 Dexterity / +12 Athletics)",
                            "Permanent peak-tier speed and blade-reflex ascension forged by the Unbound Hive.",
                            SKILL_DEXTERITY, 12.0f, SKILL_ATHLETICS, 12.0f, kFac, 22, 12, "s4_beep_velocity"),
            MakeForgeReward("s4_c10_forge", "Meitou Relic Forge Tempering",
                            "Ascend your equipped weapon in New Hivehaven's cyber-crucible (+0.60 Cut / +0.40 Blunt + 12,000 Cats).",
                            0.60f, 0.40f, 12000, kFac, 22, "s4_meitou_forged")
        };
        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
