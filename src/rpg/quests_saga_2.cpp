#include "rpg/quest_builder_helpers.h"

namespace bfp {

void PopulateSaga2_AshbornOrder(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;
    constexpr auto kFac = QuestFactionId::AshbornOrder;
    const std::string kSaga = "Order of the Ashborn";
    const std::string kRegion = "Cinder Spire Monastery";

    // =========================================================================
    // CHAIN 1 (saga2_c01): Bare-Handed Trial of the Five Palms (1v1 Honor Duel)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c01";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Trial of the Five Palms";
        s.summary = "Step onto Cinder Spire's volcanic courtyard and face Initiate Raiden in the bare-handed Trial of the Five Palms to earn the Order's trust.";
        s.faction = kFac;
        s.level = 15;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 20;

        s.giverId = "s2_abbot_kuro";
        s.giverName = "Abbot Kuro";
        s.giverRole = "Gatekeeper of the Five Palms";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_novice_raiden";
        s.otherName = "Initiate Raiden";
        s.otherRole = "Five-Palm Trial Champion";
        s.otherFaction = kFac;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Win the Bare-Handed Five Palms Duel";
        s.act1Obj = "Defeat Initiate Raiden in the courtyard of Cinder Spire Monastery using martial skill, dodge discipline, or honor combat.";

        s.skillCheck = SKILL_MARTIAL_ARTS;
        s.skillReq = 22;
        s.skillTag = "MARTIAL ARTS";
        s.altSkillCheck = SKILL_DODGE;
        s.altSkillReq = 20;
        s.altSkillTag = "DODGE";
        s.bribeCats = 2400;

        s.relicId = "relic_s2_cinder_bead";
        s.relicName = "Ash-Glass Prayer Bead";
        s.relicDesc = "A warm obsidian bead worn by pilgrims who survived the Trial of the Five Palms without yielding.";

        s.paragonFlag = "s2_c01_paragon";
        s.renegadeFlag = "s2_c01_renegade";
        s.delayedEventId = "ev_s2_five_palms_echo";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "You climbed Deadlands Ridge through acid mist to stand at Cinder Spire's threshold, traveler. Steel is heavy up here, and heavy hearts slip into the caldera. "
            "Before the inner doors open to an outsider, our tradition demands the Trial of the Five Palms. "
            "Face Initiate Raiden in the volcanic ring. Show us whether your breath is steady when knuckles strike stone.";
        s.giverActiveReminder =
            "Initiate Raiden awaits on the ash-ring terrace. Best him cleanly in a 1v1 honor duel — or demonstrate form so pure he bows without a drop of blood spilled.";
        s.otherIntro =
            "Breathe deep, stranger — the ridge air burns lungs that panic. "
            "Five stances: Ash, Wind, Ember, Iron, and Silence. Most drifters flail like starving dust-bandits and eat basalt in ten seconds. "
            "Show me your guard and let's see if you belong on this mountain!";
        s.skillSuccessLine =
            "Watch your weight transfer on the third palm-thrust, Raiden — your rear heel lifts off the ash before your guard closes. If I step inside that arc, your ribs are mine.";
        s.paragonPitch =
            "Accept this temple offering of Cats for the novices' rice stores and let us bow as fellow students of the ridge rather than bruising our hands before the acid squall hits.";
        s.renegadePitch =
            "Take a dive on the second exchange so I clear the Abbot's test fast, and I'll slip you half the gamblers' purse from the ridge caravans.";
        s.climaxIntro =
            "The courtyard bell has rung — Initiate Raiden bows with dust on his sleeves and fire in his eyes. "
            "Cinder Spire welcomes you as a sworn friend of the Ashborn. Choose your gift from the cloister.";

        s.rewards = {
            MakeCatsReward("s2_c01_r1", "Pilgrim's Tribute (4,600 Cats)",
                           "Accept a pouch of weathered silver donated by travelers sheltered at Cinder Spire.",
                           4600, kFac, 12, 4, "s2_c01_cats"),
            MakeSkillReward("s2_c01_r2", "Five-Palm Stance Instruction (+5 Martial Arts, +4 Dodge)",
                            "Receive direct courtyard coaching from Abbot Kuro in open-palm striking and ash-step evasion.",
                            SKILL_MARTIAL_ARTS, 5.0f, SKILL_DODGE, 4.0f, kFac, 15, 6, "s2_c01_skill"),
            MakeRecruitReward("s2_c01_r3", "Recruit Initiate Raiden",
                              "Invite the eager martial-arts prodigy to hone his fists alongside your squad.",
                              "s2_novice_raiden", kFac, 18, 10, "s2_c01_raiden_recruited"),
            MakeRelicReward("s2_c01_r4", "Basalt-Weave Knuckle Wraps",
                            "Claim a pair of blessed volcanic-ash hand wraps revered by temple initiates.",
                            "relic_s2_palm_wraps", "Basalt-Weave Knuckle Wraps", kFac, 15, "s2_c01_relic")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 2 (saga2_c02): Dawn Meditation Relic (05:00-09:00 window)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c02";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Vigil of the Red Dawn";
        s.summary = "Ascend the ridge shrine during the 05:00-09:00 morning clearing window to recover the Ember-Lotus Dawn Censer from a reclusive Tech Hunter ascetic.";
        s.faction = kFac;
        s.level = 18;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 21;

        s.giverId = "s2_sister_mei";
        s.giverName = "Sister Mei-Lin";
        s.giverRole = "Keeper of the Ash Bell";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_hermit_solan";
        s.otherName = "Hermit Solan";
        s.otherRole = "Ridge-Shrine Ascetic";
        s.otherFaction = QuestFactionId::TechHunters;
        s.otherMarker = NpcMarkerKind::RelicBroker;

        s.act1Type = ObjectiveType::WaitForTimeWindow;
        s.act1Title = "Retrieve the Dawn Censer (05:00-09:00)";
        s.act1Obj = "Meet Hermit Solan at the eastern spire shrine between 05:00 and 09:00 while the sulfur clouds part and reclaim the Ember-Lotus Dawn Censer.";
        s.windowStart = 5;
        s.windowEnd = 9;

        s.skillCheck = SKILL_PERCEPTION;
        s.skillReq = 24;
        s.skillTag = "PERCEPTION";
        s.altSkillCheck = SKILL_ATHLETICS;
        s.altSkillReq = 22;
        s.altSkillTag = "ATHLETICS";
        s.bribeCats = 2800;

        s.relicId = "relic_s2_dawn_censer";
        s.relicName = "Ember-Lotus Dawn Censer";
        s.relicDesc = "A perforated copper incense burner that filters toxic Deadlands fumes during dawn breathing exercises.";

        s.paragonFlag = "s2_c02_paragon";
        s.renegadeFlag = "s2_c02_renegade";
        s.delayedEventId = "ev_s2_dawn_omen";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Every sunrise between 05:00 and 09:00, the thermal updrafts off Deadlands Ridge lift the acid fog for four precious hours. "
            "That is when our novices practice breath-control using the Ember-Lotus Dawn Censer — only Hermit Solan, a wandering Tech Hunter, walked off with it last week claiming it contains an ancient atmospheric filter! "
            "Meet him on the ridge during the dawn window and bring our censer home before the fog thickens.";
        s.giverActiveReminder =
            "Wait for the 05:00-09:00 dawn window when Solan emerges from his cliffside shelter to calibrate his instruments. Reason with him, out-climb him, or settle it by hand.";
        s.otherIntro =
            "Don't touch that brass vessel! Do you realize what these monks have been swinging like a prayer-toy? "
            "It's a pre-collapse catalytic air-scrubber disguised as a lotus! World's End would pay ten years' rations for its core — why should I hand it back to bare-handed mystics?";
        s.skillSuccessLine =
            "Look closer at the hairline fracture along the base seam, Solan. The catalytic mesh is fused solid to the copper shell — pry it open at World's End and it crumbles to dust. Only the monks' volcanic resin keeps it working.";
        s.paragonPitch =
            "Take these Cats to fund your own atmospheric sampler at World's End and return the censer intact. The novices need clean air up here more than a university shelf needs another curiosity.";
        s.renegadePitch =
            "Keep the catalytic core for your buyers and give me a forged tin replica to hand back to Sister Mei-Lin — just cut me in on your Tech Hunter payday.";
        s.climaxIntro =
            "Sweet cedar and filtered mountain air fill the cloister once more! The young monks can breathe without blistering their throats at sunrise. "
            "May the Red Dawn sharpen your eyes as you choose your reward.";

        s.rewards = {
            MakeCatsReward("s2_c02_r1", "Sanctuary Offering (5,400 Cats)",
                           "Accept a generous purse of Cats from Sister Mei-Lin's bell-tower coffer.",
                           5400, kFac, 14, 5, "s2_c02_cats"),
            MakeSkillReward("s2_c02_r2", "Dawn Breath & Wind-Step (+5 Perception, +5 Dodge)",
                            "Meditate at sunrise with Sister Mei-Lin to heighten spatial awareness and reflexive footwork.",
                            SKILL_PERCEPTION, 5.0f, SKILL_DODGE, 5.0f, kFac, 16, 6, "s2_c02_skill"),
            MakeRelicReward("s2_c02_r3", "Ember-Lotus Pocket Censer",
                            "Receive a miniature catalytic ash-filter relic crafted from the monastery's spare brass.",
                            "relic_s2_dawn_censer", "Ember-Lotus Dawn Censer", kFac, 16, "s2_c02_relic"),
            MakeForgeReward("s2_c02_r4", "Volcanic Vent Tempering (+0.20 Cut, +0.20 Blunt, +1,200 Cats)",
                            "Let the monastery smith heat-treat your weapon over a pure sulfur fumarole.",
                            0.20f, 0.20f, 1200, kFac, 14, "s2_c02_forge")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 3 (saga2_c03): Rogue Disciple Assassination / Redemption (Reacts to s2_c01_paragon!)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c03";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "The Fallen Lotus";
        s.summary = "Hunt down exiled disciple Kael Ash-Fist, who crippled two monastery wardens to sell forbidden Ashborn strike-forms to Swamp Syndicate pit-fighters.";
        s.faction = kFac;
        s.level = 21;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 22;

        s.giverId = "s2_elder_jin";
        s.giverName = "Elder Jin";
        s.giverRole = "Master of Internal Discipline";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_rogue_kael";
        s.otherName = "Kael Ash-Fist";
        s.otherRole = "Exiled Rogue Disciple";
        s.otherFaction = QuestFactionId::SwampSyndicate;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::AssassinateTarget;
        s.act1Title = "Confront Exiled Disciple Kael Ash-Fist";
        s.act1Obj = "Track Kael Ash-Fist along the lower volcanic switchbacks and silence his betrayal — or turn him back from the Swamp Syndicate.";

        s.skillCheck = SKILL_MARTIAL_ARTS;
        s.skillReq = 28;
        s.skillTag = "MARTIAL ARTS";
        s.altSkillCheck = SKILL_ASSASSINATION;
        s.altSkillReq = 26;
        s.altSkillTag = "ASSASSINATION";
        s.bribeCats = 3400;

        s.relicId = "relic_s2_broken_seal";
        s.relicName = "Shattered Lotus Medallion";
        s.relicDesc = "Kael's cracked bronze discipline-disc, bearing the thumbprint of an Ashborn master.";

        s.reactsToFlag = "s2_c01_paragon";
        s.reactsToLine = "[FIVE PALMS HONOR] I walked the courtyard ring with honor — Kael recognized the pure Ashborn stance and laid down his Syndicate contract before blood was shed!";

        s.paragonFlag = "s2_c03_paragon";
        s.renegadeFlag = "s2_c03_renegade";
        s.delayedEventId = "ev_s2_lotus_reckoning";
        s.delayedEventHours = 9.0f;

        s.giverPitch =
            "Not every ember burns clean. Three moons ago my finest pupil, Kael Ash-Fist, shattered two wardens' knees and stole down into the lowlands to sell our lethal pressure-point forms to Swamp Syndicate pit-bosses. "
            "If criminals learn how to cave in a chestplate with bare knuckles, no caravan on the border will survive. "
            "Find Kael at his ridge hideout. End his spree — or if a spark of conscience remains in him, drag him back to the light.";
        s.giverActiveReminder =
            "Kael camps beneath the blackened basalt overhang east of the spire. Beware his throat-strike — he fights dirty now.";
        s.otherIntro =
            "Elder Jin sent an outsider to clean up his dirty laundry? Figures — the old fools preach detachment while letting half the continent starve below their cliffs! "
            "The Syndicate pays gold for broken ribs and dead champions. Step closer and I'll teach you the Sixth Palm they hide from novices!";
        s.skillSuccessLine =
            "Your 'Sixth Palm' is half-learned garbage, Kael — you drop your elbow and leave your solar plexus wide open. One counter-palm drops you cold before your knuckles touch leather.";
        s.paragonPitch =
            "Here are the Cats to buy out your debt to the Swamp Syndicate pit-bosses. Tear up their contract and walk back up the mountain with your soul still whole.";
        s.renegadePitch =
            "Keep selling the forbidden strike-forms to the Syndicate pits — just funnel thirty percent of the fight purses through me and I'll tell Elder Jin you fell into a lava fissure.";
        s.climaxIntro =
            "Whether by iron fist or bitter redemption, the Syndicate will not corrupt our ancient forms today. "
            "Elder Jin bows deeply. Receive the gratitude of the Discipline Hall.";

        s.rewards = {
            MakeCatsReward("s2_c03_r1", "Discipline Hall Bounty (6,800 Cats)",
                           "Accept the monastery's containment bounty for resolving Kael's betrayal.",
                           6800, kFac, 14, 4, "s2_c03_cats"),
            MakeRecruitReward("s2_c03_r2", "Recruit Kael Ash-Fist",
                              "Take the humbled rogue disciple under your wing as a lethal bare-handed striker.",
                              "s2_rogue_kael", kFac, 18, 10, "s2_c03_kael_recruited"),
            MakeSkillReward("s2_c03_r3", "Pressure-Point Kata (+6 Martial Arts, +4 Assassination)",
                            "Learn Elder Jin's nerve-cluster strikes and silent knockout techniques.",
                            SKILL_MARTIAL_ARTS, 6.0f, SKILL_ASSASSINATION, 4.0f, kFac, 16, 4, "s2_c03_skill"),
            MakeForgeReward("s2_c03_r4", "Lotus-Balance Hone (+0.24 Cut, +0.22 Blunt, +1,500 Cats)",
                            "Have the monastery artificers balance your weapon for swift follow-up combos.",
                            0.24f, 0.22f, 1500, kFac, 15, "s2_c03_forge")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 4 (saga2_c04): Enslaved Monk Liberation
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c04";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Shackles on the Pilgrim Road";
        s.summary = "Rescue Sister Sora, an Ashborn monastery healer seized by Traders Guild manhunters below Deadlands Ridge before she reaches Saltbone Penal Colony.";
        s.faction = kFac;
        s.level = 24;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 23;

        s.giverId = "s2_brother_tashi";
        s.giverName = "Brother Tashi";
        s.giverRole = "Pilgrim Escort Monk";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_captive_sora";
        s.otherName = "Sister Sora";
        s.otherRole = "Enslaved Ashborn Healer";
        s.otherFaction = kFac;
        s.otherMarker = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::FreeSlave;
        s.act1Title = "Liberate Sister Sora from Manhunters";
        s.act1Obj = "Free Sister Sora from the slaver chain-post below Deadlands Ridge via stealth lockpicking, ransom, or combat.";

        s.skillCheck = SKILL_LOCKPICKING;
        s.skillReq = 28;
        s.skillTag = "LOCKPICKING";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq = 26;
        s.altSkillTag = "STEALTH";
        s.bribeCats = 3900;

        s.relicId = "relic_s2_broken_collar";
        s.relicName = "Shattered Pilgrim Collar";
        s.relicDesc = "A heavy iron slave-shackle cracked cleanly in two — carried as a badge of defiance along the Deadlands trails.";

        s.paragonFlag = "s2_c04_paragon";
        s.renegadeFlag = "s2_c04_renegade";
        s.delayedEventId = "ev_s2_manhunter_hunt";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "Forgive my bloodied robes — we were carrying clean bandages to sick refugees along the Deadlands margin when Traders Guild manhunters netted us in the fog! "
            "I broke clear with a cracked rib, but they bolted Sister Sora into iron shackles and chained her to a pack-post to march her north to Saltbone Prison. "
            "She has sworn never to strike in anger — she cannot fight her way out alone. Please, break her chains!";
        s.giverActiveReminder =
            "The manhunters halted in the lee of the basalt ridge to wait out the acid squall. Pick Sora's collar, buy her freedom, or shatter the wardens' knees.";
        s.otherIntro =
            "Peace to you, friend... please be careful, the slaver overseer keeps a crossbow trained on the post! "
            "They broke my prayer beads and bound my wrists with double iron. If I reach Saltbone Penal Colony, I will never see Cinder Spire again.";
        s.skillSuccessLine =
            "Stay calm, Sister — two light clicks on the spring-latch and the collar falls open without waking the overseer. Follow my footprints through the ash-drift.";
        s.paragonPitch =
            "I'll pay the overseer's blood-price in silver right here so nobody else gets cut down on the pilgrim road. Take off her irons immediately.";
        s.renegadePitch =
            "I'll unlock your shackles, Sora, but you owe me the monastery's emergency herb-stash and a cut of every caravan donation you touch.";
        s.climaxIntro =
            "Sister Sora is already tending the scorched pilgrims in the west cloister — her hands didn't even tremble when she picked up the bandages. "
            "The Ashborn never forget a liberator. Choose your blessing.";

        s.rewards = {
            MakeCatsReward("s2_c04_r1", "Liberator's Purse (7,400 Cats)",
                           "Accept the pooled pilgrim alms offered in thanks for freeing Sister Sora.",
                           7400, kFac, 16, 10, "s2_c04_cats"),
            MakeRecruitReward("s2_c04_r2", "Recruit Sister Sora",
                              "Welcome the devoted Ashborn healer and agile monk permanently into your squad.",
                              "s2_captive_sora", kFac, 20, 12, "s2_c04_sora_recruited"),
            MakeSkillReward("s2_c04_r3", "Monastic Healing & Evasion (+7 Field Medic, +5 Dodge)",
                            "Train with Sister Sora in combat bandaging and pacifist footwork that turns blades aside.",
                            SKILL_MEDIC, 7.0f, SKILL_DODGE, 5.0f, kFac, 16, 8, "s2_c04_skill"),
            MakeRelicReward("s2_c04_r4", "Shattered Pilgrim Collar",
                            "Carry Sora's broken iron collar as a symbol honored by Anti-Slavers and Ashborn monks alike.",
                            "relic_s2_broken_collar", "Shattered Pilgrim Collar", kFac, 18, "s2_c04_relic")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 5 (saga2_c05): Volcanic Ash-Herb Turn-In (3x First Aid Kit)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c05";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Tonic of the Sulfur Springs";
        s.summary = "Supply Apothecary Yun with 3x First Aid Kit to brew acid-burn salves for Cinder Spire's injured novices, or pry hoarded medicines from a black-market distiller.";
        s.faction = kFac;
        s.level = 26;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 24;

        s.giverId = "s2_herbalist_yun";
        s.giverName = "Apothecary Yun";
        s.giverRole = "Monastery Alchemist";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_distiller_bork";
        s.otherName = "Bork the Vat-Keeper";
        s.otherRole = "Black-Market Medicinal Hoarder";
        s.otherFaction = QuestFactionId::SwampSyndicate;
        s.otherMarker = NpcMarkerKind::RelicBroker;

        s.act1Type = ObjectiveType::TurnInItems;
        s.act1Title = "Deliver 3x First Aid Kit or Confront Bork";
        s.act1Obj = "Bring 3x First Aid Kit to Apothecary Yun at Cinder Spire Monastery, or force Bork the Vat-Keeper to release his hoarded medical crates.";
        s.turnInItem = "First Aid Kit";
        s.turnInCount = 3;

        s.skillCheck = SKILL_MEDIC;
        s.skillReq = 30;
        s.skillTag = "MEDIC";
        s.altSkillCheck = SKILL_SCIENCE;
        s.altSkillReq = 26;
        s.altSkillTag = "SCIENCE";
        s.bribeCats = 4200;

        s.relicId = "relic_s2_sulfur_salve";
        s.relicName = "Ashborn Sulfur-Root Salve";
        s.relicDesc = "A clay jar of thick volcanic ointment that hardens skin against acid rain and accelerates deep-tissue clotting.";

        s.paragonFlag = "s2_c05_paragon";
        s.renegadeFlag = "s2_c05_renegade";
        s.delayedEventId = "ev_s2_plague_cured";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Last night's acid gale tore the slate shutters off our east dormitory — twelve initiates caught chemical burns across their arms and lungs! "
            "My volcanic ash-roots neutralize the burn, but I am completely out of sterile linen and antiseptic tinctures. "
            "Bring me three First Aid Kits — or visit Bork the Vat-Keeper down the canyon road, who bought up every medical pack from here to Flats Lagoon to gouge desperate travelers.";
        s.giverActiveReminder =
            "Three First Aid Kits will save every scorched lung in the dormitory. If you don't carry them, Bork's smuggling camp sits just beyond the sulfur vents.";
        s.otherIntro =
            "First Aid Kits? Oh, I've got crates of 'em stacked right behind my stills — fresh cotton, clean splints, the whole works! "
            "Course, acid-storm season doubles the price, and monks never tip. What's a pack of blistered acolytes worth to you, stranger?";
        s.skillSuccessLine =
            "You're storing sterile gauze next to leaky swamp-ferment vats, Bork — half those crates are already molding with black spores! Hand over the three sealed kits before your whole stockpile rots worthless.";
        s.paragonPitch =
            "Take four thousand two hundred Cats — triple wholesale — and send the clean kits up the ridge immediately. Let the novices keep their sight.";
        s.renegadePitch =
            "Keep gouging the pilgrims on the main road, slip me three kits for free so I collect Yun's reward, and I'll tip you off before the next acid storm hits.";
        s.climaxIntro =
            "The sulfur-root poultices are steaming and every burned initiate is resting without fever! "
            "Medicine is a quieter martial art, yet just as decisive. Select your reward from my apothecary shelves.";

        s.rewards = {
            MakeCatsReward("s2_c05_r1", "Apothecary Compensation (8,000 Cats)",
                           "Claim a full silver reimbursement from Cinder Spire's infirmary fund.",
                           8000, kFac, 15, 6, "s2_c05_cats"),
            MakeSkillReward("s2_c05_r2", "Acid-Ash Hardening (+6 Toughness, +6 Field Medic)",
                            "Undergo Yun's volcanic poultice conditioning to toughen skin and sharpen trauma care.",
                            SKILL_TOUGHNESS, 6.0f, SKILL_MEDIC, 6.0f, kFac, 16, 8, "s2_c05_skill"),
            MakeRelicReward("s2_c05_r3", "Ashborn Sulfur-Root Salve",
                            "Receive a rare jar of Yun's master-grade volcanic healing balm.",
                            "relic_s2_sulfur_salve", "Ashborn Sulfur-Root Salve", kFac, 16, "s2_c05_relic"),
            MakeForgeReward("s2_c05_r4", "Acid-Etched Steel Coating (+0.22 Cut, +0.28 Blunt, +1,800 Cats)",
                            "Coat and re-quench your weapon with alchemical sulfur compounds for brutal armor impact.",
                            0.22f, 0.28f, 1800, kFac, 15, "s2_c05_forge")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 6 (saga2_c06): Volcanic Grog Ritual Turn-In (2x Grog + Cross-Chain Reactivity!)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c06";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Spirit of the Boiling Cup";
        s.summary = "Deliver 2x Grog to Master Bo of the Cracked Jar for the Swaying-Palm solstice rite, or reclaim the monastery's hijacked kegs from a corsair smuggler.";
        s.faction = kFac;
        s.level = 29;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 25;

        s.giverId = "s2_drunken_bo";
        s.giverName = "Master Bo of the Cracked Jar";
        s.giverRole = "Drunken-Fist Instructor";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_smuggler_vesk";
        s.otherName = "Vesk Salt-Tongue";
        s.otherRole = "Corsair Caravan Hijacker";
        s.otherFaction = QuestFactionId::RedSandsCorsairs;
        s.otherMarker = NpcMarkerKind::RelicBroker;

        s.act1Type = ObjectiveType::TurnInItems;
        s.act1Title = "Deliver 2x Grog or Confront Vesk Salt-Tongue";
        s.act1Obj = "Bring 2x Grog to Master Bo at Cinder Spire Monastery, or intercept Vesk Salt-Tongue who stole the monastery's solstice barrels.";
        s.turnInItem = "Grog";
        s.turnInCount = 2;

        s.skillCheck = SKILL_DODGE;
        s.skillReq = 34;
        s.skillTag = "DODGE";
        s.altSkillCheck = SKILL_DEXTERITY;
        s.altSkillReq = 32;
        s.altSkillTag = "DEXTERITY";
        s.bribeCats = 4600;

        s.relicId = "relic_s2_jade_gourd";
        s.relicName = "Iron-Banded Ash Gourd";
        s.relicDesc = "Master Bo's weighted drinking gourd — balanced like a war-flail and smelling faintly of wheat-spirit and volcanic ash.";

        s.reactsToFlag = "saga2_c04_resolved";
        s.reactsToLine = "[SISTER SORA'S RESCUE] Word of how we shattered the slavers on the pilgrim road already spooked Vesk Salt-Tongue — he dumped the Grog kegs at our gate and bolted for the coast!";

        s.paragonFlag = "s2_c06_paragon";
        s.renegadeFlag = "s2_c06_renegade";
        s.delayedEventId = "ev_s2_drunken_brawl";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Hic—! Don't let the grey beard fool you, youngster! The Swaying-Palm form requires limp joints, razor reflexes, and two honest jugs of strong Grog to grease the solstice rite! "
            "Only Vesk Salt-Tongue and his red-sands pirates lifted our fermented grain-kegs right off the lower lift! "
            "Fetch me two jugs of Grog — or dance around Vesk's cutlass until he hands back my spirits!";
        s.giverActiveReminder =
            "Two bottles of Grog — no watered-down swamp piss! Vesk is drinking my reserve behind the southern boulders if you'd rather take it straight from his table.";
        s.otherIntro =
            "Bwaha! Look who climbed down off the ash-heap — the drunkard's errand boy! "
            "Your old master's Grog hits smoother than Sho-Battai silk! If you want two bottles back, let's see if you can dodge a corsair saber without spilling a drop!";
        s.skillSuccessLine =
            "Too slow, Vesk — I swayed inside your cutlass arc, lifted two corked jugs right off your crate, and tapped your chin with the empty cup before you even recovered your stance.";
        s.paragonPitch =
            "Here's four thousand six hundred Cats to buy your crew their own barrel at Flats Lagoon. Hand over the monastery's two solstice jugs intact.";
        s.renegadePitch =
            "Water down two empty jugs with ridge-spring brine for Bo, sell the prime Grog to the Heng nobles, and split the coin with me right now.";
        s.climaxIntro =
            "Ahhh — liquid lightning! Watch how the knees bend like desert reeds when the fire hits the belly! "
            "You've got the rhythm of the Swaying Palm in your boots already. Pick your prize, drinking-buddy!";

        s.rewards = {
            MakeCatsReward("s2_c06_r1", "Solstice Wager Pot (8,800 Cats)",
                           "Pocket the generous silver wagered by pilgrims watching Master Bo's exhibition.",
                           8800, kFac, 16, 4, "s2_c06_cats"),
            MakeSkillReward("s2_c06_r2", "Swaying-Palm Footwork (+7 Dodge, +6 Dexterity)",
                            "Train with Master Bo in deceptive drunken weaves and lightning-fast wrist snaps.",
                            SKILL_DODGE, 7.0f, SKILL_DEXTERITY, 6.0f, kFac, 18, 6, "s2_c06_skill"),
            MakeRecruitReward("s2_c06_r3", "Recruit Master Bo of the Cracked Jar",
                              "Invite the legendary drunken-fist master to bring chaos and laughter to your squad.",
                              "s2_drunken_bo", kFac, 20, 10, "s2_c06_bo_recruited"),
            MakeRelicReward("s2_c06_r4", "Iron-Banded Ash Gourd",
                            "Receive Master Bo's prized weighted gourd as a token of drunken-style mastery.",
                            "relic_s2_jade_gourd", "Iron-Banded Ash Gourd", kFac, 16, "s2_c06_relic")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 7 (saga2_c07): Iron-Body Toughness Trial
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c07";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Crucible of the Iron Body";
        s.summary = "Endure the brutal Iron-Body Toughness Trial against Krag Stone-Breaker, a visiting Shek champion testing whether Ashborn discipline can withstand a fragment axe.";
        s.faction = kFac;
        s.level = 32;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 26;

        s.giverId = "s2_anvil_dorn";
        s.giverName = "Brother Dorn the Anvil";
        s.giverRole = "Iron-Body Conditioning Master";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_shek_krag";
        s.otherName = "Krag Stone-Breaker";
        s.otherRole = "Visiting Shek Hundred-Guardian";
        s.otherFaction = QuestFactionId::ShekWarriors;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Survive Krag Stone-Breaker's Iron-Body Trial";
        s.act1Obj = "Face Krag Stone-Breaker in the basalt crucible and prove your toughness and power can break a Shek veteran's assault.";

        s.skillCheck = SKILL_TOUGHNESS;
        s.skillReq = 36;
        s.skillTag = "TOUGHNESS";
        s.altSkillCheck = SKILL_STRENGTH;
        s.altSkillReq = 34;
        s.altSkillTag = "STRENGTH";
        s.bribeCats = 5800;

        s.relicId = "relic_s2_basalt_bracer";
        s.relicName = "Anvil-Struck Basalt Bracer";
        s.relicDesc = "A cracked forearm guard worn during the Crucible of the Iron Body, scarred by a Shek fragment axe.";

        s.paragonFlag = "s2_c07_paragon";
        s.renegadeFlag = "s2_c07_renegade";
        s.delayedEventId = "ev_s2_iron_body_fame";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "A fist that strikes like thunder is useless if the bones shatter when the enemy strikes back! "
            "Krag Stone-Breaker, a horn-scarred Hundred-Guardian from Squin, marched up our ridge laughing that Ashborn monks are brittle sticks who dodge because they cannot bleed. "
            "Step into the Crucible of the Iron Body. Take Krag's fiercest blow without folding and put the Shek giant on the ash!";
        s.giverActiveReminder =
            "Krag waits beside the basalt monolith with a blunted training maul heavy enough to crack a gate. Meet him in single combat or match his iron endurance head-on.";
        s.otherIntro =
            "Hmph! Another flatskin monk stepping into the bone-pit? At least you don't look like you'll snap in the wind! "
            "In Squin we judge warriors by how many shattered ribs they fight through. Brace your chest, little shadow — let's hear your bones sing!";
        s.skillSuccessLine =
            "Hit me with your best shoulder-charge, Krag — I took it square on the sternum and didn't even slide an inch in the ash! Your turn to catch an Iron-Body palm.";
        s.paragonPitch =
            "Take five thousand eight hundred Cats to fund a warriors' feast for your Squin bannermen and trade stances with our monks in friendship — both our peoples respect scars earned honestly.";
        s.renegadePitch =
            "Rig the crucible match so we split the Shek-vs-Monk betting pool from Heng and Squin — take a dive in round three and walk away richer than a Noble.";
        s.climaxIntro =
            "By the volcanic heart — Krag's laugh shook dust off the bell-tower rafters when you stood firm! "
            "You have forged flesh harder than rusted plate. Claim your reward from the Conditioning Crucible.";

        s.rewards = {
            MakeCatsReward("s2_c07_r1", "Crucible Champion's Purse (9,600 Cats)",
                           "Accept the honor-bounty pooled by Cinder Spire and visiting Shek observers.",
                           9600, kFac, 16, 4, "s2_c07_cats"),
            MakeSkillReward("s2_c07_r2", "Iron-Body Temperament (+8 Toughness, +6 Strength)",
                            "Complete Brother Dorn's basalt-striking regimen to permanently harden bone and sinew.",
                            SKILL_TOUGHNESS, 8.0f, SKILL_STRENGTH, 6.0f, kFac, 18, 6, "s2_c07_skill"),
            MakeRecruitReward("s2_c07_r3", "Recruit Krag Stone-Breaker",
                              "Earn the Shek Hundred-Guardian's fierce respect and recruit him permanently into your squad.",
                              "s2_shek_krag", kFac, 20, 10, "s2_c07_krag_recruited"),
            MakeForgeReward("s2_c07_r4", "Bone-Crusher Heavy Forge (+0.26 Cut, +0.36 Blunt, +2,200 Cats)",
                            "Have Dorn and Krag weight your weapon for devastating blunt trauma against heavy plate.",
                            0.26f, 0.36f, 2200, kFac, 16, "s2_c07_forge")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 8 (saga2_c08): Midnight Scroll Theft (22:00-05:00 + 14h deadline)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c08";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Shadows of the Midnight Scroll";
        s.summary = "Intercept Gilded Conclave phantom-thief Virex in the bell-tower between 22:00 and 05:00 within 14 hours before he flees with the Scroll of the Thousand Strikes.";
        s.faction = kFac;
        s.level = 35;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 27;

        s.giverId = "s2_librarian_faye";
        s.giverName = "Archivist Faye";
        s.giverRole = "Scroll-Vault Custodian";
        s.giverMarker = NpcMarkerKind::RelicBroker;

        s.otherId = "s2_phantom_virex";
        s.otherName = "Virex the Whisper";
        s.otherRole = "Gilded Conclave Shadow-Thief";
        s.otherFaction = QuestFactionId::GildedConclave;
        s.otherMarker = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::WaitForTimeWindow;
        s.act1Title = "Intercept Virex at Midnight (22:00-05:00, 14h Limit)";
        s.act1Obj = "Ambush Virex the Whisper near Cinder Spire's bell-tower between 22:00 and 05:00 before the 14-hour escape deadline expires.";
        s.windowStart = 22;
        s.windowEnd = 5;
        s.deadlineHours = 14.0f;
        s.timeoutText = "Fourteen hours slipped away and Virex descended the cliff-ropes! Hunt him down on the lower trail before he reaches Glass Market!";

        s.skillCheck = SKILL_STEALTH;
        s.skillReq = 38;
        s.skillTag = "STEALTH";
        s.altSkillCheck = SKILL_THIEVING;
        s.altSkillReq = 35;
        s.altSkillTag = "THIEVING";
        s.bribeCats = 6800;

        s.relicId = "relic_s2_thousand_strikes";
        s.relicName = "Scroll of the Thousand Strikes";
        s.relicDesc = "An ancient silk-and-wire treatise detailing lightning-chain bare-handed counters passed down since the First Ash.";

        s.paragonFlag = "s2_c08_paragon";
        s.renegadeFlag = "s2_c08_renegade";
        s.delayedEventId = "ev_s2_conclave_retaliation";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "Our inner scroll-vault seal was cut with diamond wire an hour ago! The Scroll of the Thousand Strikes — three centuries of counter-strike wisdom — is gone! "
            "Tracks in the ash lead straight to the cliffside bell-tower where Virex the Whisper, a Glass Market shadow-thief, waits for his nocturnal extraction rope. "
            "He moves only between 22:00 and 05:00, and his Conclave runners depart in fourteen hours. Catch him in the dark and bring our scroll back!";
        s.giverActiveReminder =
            "Watch the clock: 14 hours before Virex's extraction team vanishes into the desert, and he only shows himself during the 22:00-05:00 night window. Out-stalk the ghost!";
        s.otherIntro =
            "Impressive — not even a crunch of cinder beneath your boots. The monks hired a real hunter this time. "
            "Still, the Gilded Conclave already paid a king's ransom for the Scroll of the Thousand Strikes. Drop your stance, friend — I've got smoke-bombs and a drop-line ready!";
        s.skillSuccessLine =
            "Don't reach for your drop-line, Virex — I already cut the anchor hemp on the belfry beam and lifted the silk tube from your sash while you were watching the door.";
        s.paragonPitch =
            "Take six thousand eight hundred Cats to settle your Conclave contract penalty and leave the Scroll of the Thousand Strikes untouched. Walk down the cliff alive.";
        s.renegadePitch =
            "Hand me a quick charcoal rubbing of the secret forms before you disappear with the Conclave gold — we'll both profit and Faye will never know a page was copied.";
        s.climaxIntro =
            "Every silk stitch intact — not a single line smudged by Conclave hands! "
            "You moved quieter than the mountain wind itself. Choose your honor from the Scroll-Vault.";

        s.rewards = {
            MakeCatsReward("s2_c08_r1", "Vault Recovery Grant (11,000 Cats)",
                           "Accept a master bounty from Archivist Faye's relic preservation fund.",
                           11000, kFac, 18, 6, "s2_c08_cats"),
            MakeRelicReward("s2_c08_r2", "Annotated Copy: Scroll of the Thousand Strikes",
                            "Receive Faye's personally transcribed field-copy of the legendary martial manuscript.",
                            "relic_s2_thousand_strikes", "Scroll of the Thousand Strikes", kFac, 20, "s2_c08_relic"),
            MakeSkillReward("s2_c08_r3", "Belfry Shadow-Art (+7 Stealth, +6 Assassination)",
                            "Study nocturnal sentry-evasion and vault-security counters with Archivist Faye.",
                            SKILL_STEALTH, 7.0f, SKILL_ASSASSINATION, 6.0f, kFac, 18, 4, "s2_c08_skill"),
            MakeDeedReward("s2_c08_r4", "Cinder Spire Bell-Tower Annex Deed",
                           "Claim private sanctuary ownership of a stone tower building in Cinder Spire Monastery (or 12,000 Cats fallback).",
                           "cinder_spire", 12000, kFac, 20, 8, "s2_c08_deed")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 9 (saga2_c09): Blind Grandmaster Duel (Reacts to saga2_c07_resolved!)
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c09";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.title = "Echo of the Blind Grandmaster";
        s.summary = "Enter the smoke-filled inner sanctum to duel Grandmaster Hakon the Blind, whose hearing and bare-handed precision have remained undefeated for forty years.";
        s.faction = kFac;
        s.level = 39;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 28;

        s.giverId = "s2_warden_ren";
        s.giverName = "Warden Ren";
        s.giverRole = "Keeper of the Inner Sanctum";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_blind_hakon";
        s.otherName = "Grandmaster Hakon the Blind";
        s.otherRole = "Living Legend of the Ash";
        s.otherFaction = kFac;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherCanRecruit = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Duel Grandmaster Hakon the Blind";
        s.act1Obj = "Face Grandmaster Hakon the Blind inside the incense sanctum and earn his Silent Salute in single combat or supreme martial mastery.";

        s.skillCheck = SKILL_MARTIAL_ARTS;
        s.skillReq = 42;
        s.skillTag = "MARTIAL ARTS";
        s.altSkillCheck = SKILL_DODGE;
        s.altSkillReq = 40;
        s.altSkillTag = "DODGE";
        s.bribeCats = 7800;

        s.relicId = "relic_s2_blindfold_silk";
        s.relicName = "Ash-Silk Blindfold of Perception";
        s.relicDesc = "A soot-darkened silk ribbon worn by Grandmaster Hakon during forty winters of sightless duels.";

        s.reactsToFlag = "saga2_c07_resolved";
        s.reactsToLine = "[IRON-BODY CRUCIBLE] Hakon heard my bones ring like temple bronze against Krag Stone-Breaker — he already lowered his staff and offered the Silent Salute of an equal!";

        s.paragonFlag = "s2_c09_paragon";
        s.renegadeFlag = "s2_c09_renegade";
        s.delayedEventId = "ev_s2_blind_master_blessing";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Only one trial stands between you and Master Shen's war-council: the Inner Sanctum of Grandmaster Hakon the Blind. "
            "Acid rain took Hakon's eyes forty years ago during the Deadlands exodus, yet no swordsman, Shek, or cybernetic assassin has touched his chest since. "
            "Step into the smoke-hall. If you can hold your breath steady and match his hands, the entire monastery will answer your call.";
        s.giverActiveReminder =
            "Grandmaster Hakon waits motionless amid the incense braziers. Do not telegraph your footwork — he reads the whisper of cloth faster than sight.";
        s.otherIntro =
            "Your heartbeat is calm... strong ribs, calloused knuckles, and dust from far horizons on your soles. "
            "Forty years I have listened to braggarts announce their strikes with loud breath and loud boots. "
            "Come, wanderer. Strike through the smoke and show an old blind man the future of the continent!";
        s.skillSuccessLine =
            "Silence answers silence, Grandmaster — I stepped between your breath-beats, deflected your palm-wave by a hair's breadth, and stopped my knuckles one inch from your temple.";
        s.paragonPitch =
            "Accept this temple endowment of seven thousand eight hundred Cats to shelter blinded Deadlands refugees in your name, Grandmaster — let our duel be one of charity rather than bruises.";
        s.renegadePitch =
            "Kick over the incense braziers to choke the sanctum air while I sweep Hakon's legs — victory is victory, and the betting syndicates down in Heng pay double for an upset.";
        s.climaxIntro =
            "Grandmaster Hakon struck the sanctuary gong with open palm — the Silent Salute has not been granted in seventeen years! "
            "Warden Ren bows to one knee. Select your supreme honor before ascending to Master Shen.";

        s.rewards = {
            MakeCatsReward("s2_c09_r1", "Sanctum Endowment (13,000 Cats)",
                           "Accept a royal tribute from Cinder Spire's oldest meditation treasury.",
                           13000, kFac, 20, 6, "s2_c09_cats"),
            MakeSkillReward("s2_c09_r2", "Sightless Counter-Mastery (+8 Martial Arts, +8 Dodge)",
                            "Receive direct one-on-one enlightenment from Grandmaster Hakon in blindfolded combat flow.",
                            SKILL_MARTIAL_ARTS, 8.0f, SKILL_DODGE, 8.0f, kFac, 22, 10, "s2_c09_skill"),
            MakeRecruitReward("s2_c09_r3", "Recruit Grandmaster Hakon the Blind",
                              "Hakon ties his ash-silk blindfold tight and joins your squad as a living martial-arts legend.",
                              "s2_blind_hakon", kFac, 24, 12, "s2_c09_hakon_recruited"),
            MakeRelicReward("s2_c09_r4", "Ash-Silk Blindfold of Perception",
                            "Receive Grandmaster Hakon's personal training blindfold, imbued with forty years of legend.",
                            "relic_s2_blindfold_silk", "Ash-Silk Blindfold of Perception", kFac, 20, "s2_c09_relic")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // =========================================================================
    // CHAIN 10 CLIMAX (saga2_c10): Ascension of Cinder Spire
    // =========================================================================
    {
        RichChainSpec s{};
        s.id = "saga2_c10";
        s.sagaName = kSaga;
        s.regionName = kRegion;
        s.townId = "cinder_spire";
        s.title = "Ascension of Cinder Spire";
        s.summary = "Defend the volcanic caldera of Cinder Spire against cyber-augmented Warlord Malakor the Iron-Fist and claim the Ashborn Order's ultimate legacy.";
        s.faction = kFac;
        s.level = 44;
        s.townPos = kPosCinderSpire;
        s.ringIdx = 29;

        s.giverId = "s2_master_shen";
        s.giverName = "Master Shen";
        s.giverRole = "Supreme Grandmaster of the Ashborn";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId = "s2_warlord_malakor";
        s.otherName = "Warlord Malakor the Iron-Fist";
        s.otherRole = "Cyber-Limb Raider Usurper";
        s.otherFaction = QuestFactionId::RedSandsCorsairs;
        s.otherMarker = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist = true;
        s.otherIsTarget = true;

        s.act1Type = ObjectiveType::WinDuel;
        s.act1Title = "Defeat Warlord Malakor Atop the Caldera";
        s.act1Obj = "Confront Warlord Malakor the Iron-Fist within 24 hours at Cinder Spire's caldera bridge and shatter his cyber-limb raiders.";
        s.deadlineHours = 24.0f;
        s.timeoutText = "Twenty-four hours expired and Malakor's raiders stormed the outer cloister! Defeat Warlord Malakor inside the sanctuary before Cinder Spire burns!";

        s.skillCheck = SKILL_MARTIAL_ARTS;
        s.skillReq = 46;
        s.skillTag = "MARTIAL ARTS";
        s.altSkillCheck = SKILL_TOUGHNESS;
        s.altSkillReq = 44;
        s.altSkillTag = "TOUGHNESS";
        s.bribeCats = 10000;

        s.relicId = "relic_s2_ashborn_mantle";
        s.relicName = "Mantle of the Eternal Cinder";
        s.relicDesc = "The volcanic-weave ceremonial mantle bestowed upon the savior and sovereign guardian of Cinder Spire Monastery.";

        s.reactsToFlag = "saga2_c09_resolved";
        s.reactsToLine = "[HAKON'S SILENT SALUTE] Every master and initiate on Cinder Spire rallied behind Hakon's salute — our synchronized palm-wall threw Malakor's vanguard off the bridge before the duel even began!";

        s.paragonFlag = "s2_c10_paragon";
        s.renegadeFlag = "s2_c10_renegade";
        s.delayedEventId = "ev_s2_spire_ascended";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "The caldera trembles beneath steel boots, champion. Warlord Malakor — once a bitter dropout of our mountain, now grafted with stolen industrial lifter-arms — has brought an army of Red Sands Corsairs up Deadlands Ridge. "
            "He intends to crush our bells, burn the scroll-vault, and declare himself tyrant of the Deadlands within twenty-four hours. "
            "Stand beside me at the caldera bridge. Prove to this broken world that living spirit breaks dead chrome!";
        s.giverActiveReminder =
            "Warlord Malakor waits on the volcanic bridge daring any Ashborn champion to face his hydraulic fists. End his tyranny before the 24-hour assault overwhelms our walls!";
        s.otherIntro =
            "Master Shen sends his prized pet to die on the bridge! Look at these hydraulic piston-fists, flesh-bag — industrial servos that punch straight through samurai plate! "
            "Your dusty meditation cannot stop raw torque! Step onto the basalt and let me grind Cinder Spire into gravel!";
        s.skillSuccessLine =
            "Your pistons are loud, slow, and top-heavy, Malakor! One fluid Ashborn palm-redirect turns your own hydraulic torque against your shoulder-joints and sends your iron arms sparking into the ash!";
        s.paragonPitch =
            "Take ten thousand Cats in salvage tribute to pay off your corsairs and walk away from Cinder Spire before our mountain becomes your graveyard. Even broken metal deserves a second chance.";
        s.renegadePitch =
            "Keep your corsairs raiding the lowland trade caravans while I claim the Spire's upper vault — share your plunder with me and the Ashborn won't lift a finger against your crews.";
        s.climaxIntro =
            "Warlord Malakor's shattered gauntlets lie cooling in the volcanic ash, and the great bronze bell of Cinder Spire rings across the entire Deadlands Ridge! "
            "From this dawn forward, your name is carved beside the First Grandmasters. Choose the pinnacle reward of our Order: transcendent martial training, my own oath as your companion, the Sanctuary Deed of Cinder Spire, or our volcanic kiln master-forge!";

        s.rewards = {
            MakeSkillReward("s2_c10_r1", "Ascendant Ashborn Mastery (+14 Martial Arts, +12 Dodge)",
                            "Receive Master Shen's supreme esoteric transmission, permanently granting +14 Martial Arts and +12 Dodge!",
                            SKILL_MARTIAL_ARTS, 14.0f, SKILL_DODGE, 12.0f, kFac, 25, 10, "s2_ascendant_mastery"),
            MakeRecruitReward("s2_c10_r2", "Recruit Master Shen",
                              "Supreme Grandmaster Shen entrusts the Spire to the elders and joins your playable squad permanently.",
                              "s2_master_shen", kFac, 25, 12, "s2_shen_recruited"),
            MakeDeedReward("s2_c10_r3", "Cinder Spire Sanctuary Deed",
                           "Claim sovereign sanctuary ownership and building deeds in Cinder Spire Monastery (or 18,000 Cats fallback).",
                           "cinder_spire", 18000, kFac, 25, 10, "s2_spire_sovereign"),
            MakeForgeReward("s2_c10_r4", "Volcanic Caldera Master-Forge (+0.45 Cut, +0.48 Blunt, +5,000 Cats)",
                            "Reforge your active weapon in Cinder Spire's subterranean lava-kiln to mythical masterwork power.",
                            0.45f, 0.48f, 5000, kFac, 24, "s2_caldera_forged")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
