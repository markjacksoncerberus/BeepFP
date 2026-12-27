#include "rpg/quest_builder_helpers.h"

namespace bfp {

void PopulateSaga5_GildedConclave(
    std::vector<QuestPersonaDef>& outPersonas,
    std::vector<QuestDef>& outQuests)
{
    using namespace qbuild;

    const std::string kSaga   = "Saga V: The Gilded Conclave";
    const std::string kRegion = "Glass Market";
    constexpr QuestFactionId kFac = QuestFactionId::GildedConclave;

    // ========================================================================
    // Chain 1: The Velvet Masquerade Vault (Night Window 22:00-05:00 Heist)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c01";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "The Velvet Masquerade Vault";
        s.summary     = "Slip into the Glass Market's upper bullion gallery during the 22:00-05:00 Masquerade shift change and lift the Gilded Cipher Mask before Traders Guild auditors seal it.";
        s.faction     = kFac;
        s.level       = 14;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 50;

        s.giverId     = "s5_lady_vesper";
        s.giverName   = "Lady Vesper";
        s.giverRole   = "Conclave Night-Mistress";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId      = "s5_warden_kestrel";
        s.otherName    = "Vault-Warden Kestrel";
        s.otherRole    = "Glass Vault Sentinel";
        s.otherFaction = QuestFactionId::TradersGuild;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type    = ObjectiveType::WaitForTimeWindow;
        s.act1Title   = "Midnight Masquerade Infiltration";
        s.act1Obj     = "Infiltrate Vault-Warden Kestrel's gallery in Glass Market between 22:00 and 05:00 to claim the Gilded Cipher Mask.";
        s.windowStart = 22;
        s.windowEnd   = 5;

        s.skillCheck    = SKILL_THIEVING;
        s.skillReq      = 20;
        s.skillTag      = "THIEVING";
        s.altSkillCheck = SKILL_LOCKPICKING;
        s.altSkillReq   = 22;
        s.altSkillTag   = "LOCKPICKING";
        s.bribeCats     = 2200;
        s.relicId       = "s5_cipher_mask";
        s.relicName     = "Gilded Cipher Mask";
        s.relicDesc     = "Etched with micro-grooves that decode the Conclave's nocturnal vault tumblers.";
        s.paragonFlag   = "s5_masquerade_heist";
        s.renegadeFlag  = "s5_vault_burned";
        s.delayedEventId    = "s5_ev_vault_lockdown";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "Keep your voice beneath the glass-chimes, drifter. Tonight the Glass Market wears silk and lacquer "
            "for the Masquerade, and between 22:00 and 05:00 the Traders Guild rotates the sentries on its mirror-vault. "
            "Inside sits the Gilded Cipher Mask — our Conclave's stolen seal. Lift it cleanly, and the night-salons will remember your name.";
        s.giverActiveReminder =
            "Vault-Warden Kestrel watches the upper gallery like a starved skimmer. Wait for the 22:00-05:00 window, "
            "pick the secondary tumbler or lift the key from his sash, and bring me that Cipher Mask without waking the whole bazaar.";
        s.otherIntro =
            "Halt! No unmasked drifters past the obsidian stanchion — Masquerade or not. You've got the quiet tread "
            "of Lady Vesper's night-birds, haven't you? State your business before I ring the bronze bell.";
        s.paragonPitch =
            "Take 2,200 Cats, step out to the courtyard balcony for ten minutes, and nobody bleeds on the marble tonight.";
        s.renegadePitch =
            "Lady Vesper pays pennies for silence. Pay me instead and I'll hand you her safehouse ledger along with a forged mask.";
        s.skillSuccessLine =
            "Brush past Kestrel's velvet cloak, palm the vault key off his brass chain, and swap the Cipher Mask with a weighted decoy.";
        s.climaxIntro =
            "The Gilded Cipher Mask — cold, unmarked, and back under silk where it belongs. You move like smoke through "
            "lantern-light, drifter. Choose your payment from the Conclave's velvet ledger.";

        s.rewards = {
            MakeCatsReward("s5_c01_cats", "Masquerade Vault Cut (4,500 Cats)",
                           "Clean silver drawn straight from the Glass Market night-coffers.",
                           4500, kFac, 12, 0, "s5_masquerade_heist"),
            MakeSkillReward("s5_c01_skill", "Velvet-Finger Drills (+6 Thieving / +6 Lockpicking)",
                            "Lady Vesper's master burglars tutor you on silent tumblers and sleeve-palming.",
                            SKILL_THIEVING, 6.0f, SKILL_LOCKPICKING, 6.0f, kFac, 14, 4, "s5_masquerade_heist"),
            MakeForgeReward("s5_c01_forge", "Glass-Etched Edge (+0.16 Cut / +0.04 Blunt)",
                            "Conclave silversmiths hone your blade with razor-glass filigree (+1,200 Cats).",
                            0.16f, 0.04f, 1200, kFac, 12, "s5_masquerade_heist"),
            MakeRelicReward("s5_c01_relic", "Velvet Skeleton Key",
                            "A whisper-quiet master tension wrench revered by Glass Market second-story crews.",
                            "s5_velvet_skeleton_key", "Velvet Skeleton Key", kFac, 15, "s5_masquerade_heist")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 2: Charter of Ash and Hash (Forged Charter Smuggling — 3x Hashish)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c02";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Charter of Ash and Hash";
        s.summary     = "Smuggle 3x Hashish into Glass Market to grease a forged Imperial caravan charter, or neutralize Customs Inspector Orlo before his seal voids the shipment.";
        s.faction     = kFac;
        s.level       = 16;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 51;

        s.giverId     = "s5_factor_marrow";
        s.giverName   = "Factor Marrow";
        s.giverRole   = "Forged-Charter Purveyor";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s5_customs_orlo";
        s.otherName     = "Inspector Orlo";
        s.otherRole     = "Imperial Customs Auditor";
        s.otherFaction  = QuestFactionId::TradersGuild;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Smuggle 3x Hashish or Silence Orlo";
        s.act1Obj     = "Deliver 3x Hashish to Factor Marrow in Glass Market, or confront Customs Inspector Orlo directly.";
        s.turnInItem  = "Hashish";
        s.turnInCount = 3;

        s.skillCheck    = SKILL_STEALTH;
        s.skillReq      = 22;
        s.skillTag      = "STEALTH";
        s.altSkillCheck = SKILL_THIEVING;
        s.altSkillReq   = 24;
        s.altSkillTag   = "THIEVING";
        s.bribeCats     = 2600;
        s.relicId       = "s5_forged_charter";
        s.relicName     = "Counterfeit Imperial Charter";
        s.relicDesc     = "Bearing an impossibly convincing Traders Guild wax crest.";
        s.reactsToFlag  = "saga5_c01_resolved";
        s.reactsToLine  = "[WORLD MEMORY] Lady Vesper's vault heist already threw customs into chaos — stamp the charter right now!";
        s.paragonFlag   = "s5_charter_smuggled";
        s.renegadeFlag  = "s5_orlo_tipped";
        s.delayedEventId    = "s5_ev_customs_raid";
        s.delayedEventHours = 7.0f;

        s.giverPitch =
            "Every noble caravan entering the Glass Market runs on wax seals and convenient blindness. "
            "I've drafted a pristine forged charter to move Conclave silk past Heng's tariffs, but the gatehouse clerks "
            "demand three bricks of uncut Swamp Hashish — or Inspector Orlo's sudden absence.";
        s.giverActiveReminder =
            "Bring me 3x Hashish from the south road, or corner Inspector Orlo by the weigh-scales before he compares "
            "my calligraphy against the Guild register.";
        s.otherIntro =
            "Step away from the customs ledger! That wax crest smells of shark-swamp resin, not Sho-Battai beeswax. "
            "Factor Marrow sent an errand-runner to muzzle me, did he? Let's see how brave you are under Guild law.";
        s.paragonPitch =
            "Here's 2,600 Cats for the dock-clerk widows' fund. Stamp the manifest as 'spices' and let the working porters eat.";
        s.renegadePitch =
            "I don't care about Marrow's silk. Pay me a finder's fee and I'll testify where his contraband crates are buried.";
        s.skillSuccessLine =
            "Slip behind the weigh-scale curtain, swap Orlo's official brass stamp for Marrow's counterfeit die, and vanish unseen.";
        s.climaxIntro =
            "Stamped, countersigned, and cleared through the south arch without a single tariff Cat paid! "
            "You have a smuggler's grace, friend. Take your cut from the charter profits.";

        s.rewards = {
            MakeCatsReward("s5_c02_cats", "Smuggler's Charter Dividend (5,500 Cats)",
                           "Tax-free silver skimmed off the cleared Glass Market silk caravan.",
                           5500, kFac, 12, 0, "s5_charter_smuggled"),
            MakeSkillReward("s5_c02_skill", "Alley-Runner Conditioning (+6 Stealth / +5 Athletics)",
                            "Factor Marrow's night-porters teach you silent roof-strides and customs evasion.",
                            SKILL_STEALTH, 6.0f, SKILL_ATHLETICS, 5.0f, kFac, 12, 3, "s5_charter_smuggled"),
            MakeRecruitReward("s5_c02_recruit", "Recruit Factor Marrow",
                              "Bring Factor Marrow — master forger and caravan runner — into your squad.",
                              "s5_factor_marrow", kFac, 16, 6, "s5_charter_smuggled"),
            MakeForgeReward("s5_c02_forge", "Smuggler's Concealed Balance (+0.18 Cut / +0.06 Blunt)",
                            "Rebalance your weapon for tight alley strikes (+1,500 Cats).",
                            0.18f, 0.06f, 1500, kFac, 10, "s5_charter_smuggled")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 3: The Nightshade Vintage (Poisoner's Grog Brew — 2x Grog)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c03";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "The Nightshade Vintage";
        s.summary     = "Supply Apothecary Nyx with 2x Grog to distill an untraceable banquet toxin, or negotiate with Vintner Daro to swap the cask for a non-lethal emetic.";
        s.faction     = kFac;
        s.level       = 18;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 52;

        s.giverId     = "s5_apothecary_nyx";
        s.giverName   = "Apothecary Nyx";
        s.giverRole   = "Conclave Master Poisoner";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId      = "s5_vintner_daro";
        s.otherName    = "Vintner Daro";
        s.otherRole    = "Noble Cellar Steward";
        s.otherFaction = QuestFactionId::SwampSyndicate;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type    = ObjectiveType::TurnInItems;
        s.act1Title   = "Deliver 2x Grog or Intercept the Cellar";
        s.act1Obj     = "Bring 2x Grog to Apothecary Nyx in Glass Market, or confront Vintner Daro in the cellar vaults.";
        s.turnInItem  = "Grog";
        s.turnInCount = 2;

        s.skillCheck    = SKILL_SCIENCE;
        s.skillReq      = 24;
        s.skillTag      = "SCIENCE";
        s.altSkillCheck = SKILL_MEDIC;
        s.altSkillReq   = 22;
        s.altSkillTag   = "MEDIC";
        s.bribeCats     = 2800;
        s.relicId       = "s5_nightshade_vial";
        s.relicName     = "Distilled Nightshade Vial";
        s.relicDesc     = "Colorless blood-spider distillate cut with high-proof wheat grog.";
        s.paragonFlag   = "s5_vintage_emetic";
        s.renegadeFlag  = "s5_vintage_lethal";
        s.delayedEventId    = "s5_ev_banquet_scandal";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "A crude blade leaves blood on the carpets; a refined vintage leaves only polite obituaries. "
            "The Swamp Syndicate's envoy hosts a midnight toast in the Glass Market cellar. Bring me two casks of pure Grog "
            "to suspend my spider-venom distillate — or deal with Vintner Daro before he pours the first glass.";
        s.giverActiveReminder =
            "Two bottles of clean Grog are all my alembic needs. If you prefer subtler politics, Vintner Daro tends "
            "the Syndicate casks beneath the crystal arch.";
        s.otherIntro =
            "Easy with the lantern — the fumes off these casks ignite fast. You smell of Apothecary Nyx's bitter herbs. "
            "If you're here to poison my patron's banquet, know that twenty hired tasters stand one staircase up.";
        s.paragonPitch =
            "Take 2,800 Cats and pour a harmless sleeping-draught instead. Your patron loses face, not life, and Nyx gets her leverage.";
        s.renegadePitch =
            "Double-dose the whole cask and sell me the antidote list — we'll bleed the surviving nobles dry by sunrise.";
        s.skillSuccessLine =
            "Recalibrate the sulfur-alkali ratio right at the bung-hole, turning lethal venom into a precise truth-serum.";
        s.climaxIntro =
            "Exquisite chemistry — the envoy confessed three shipping routes before his goblet even hit the tiles! "
            "You have a delicate hand, drifter. Choose how the Conclave rewards your craft.";

        s.rewards = {
            MakeCatsReward("s5_c03_cats", "Apothecary's Retainer (6,000 Cats)",
                           "Coin paid in spotless desert silver from Nyx's private cabinet.",
                           6000, kFac, 12, 0),
            MakeSkillReward("s5_c03_skill", "Toxicology & Triage (+7 Science / +6 Medic)",
                            "Apothecary Nyx opens her forbidden pharmacopoeia on venoms and counter-agents.",
                            SKILL_SCIENCE, 7.0f, SKILL_MEDIC, 6.0f, kFac, 14, 5),
            MakeRelicReward("s5_c03_relic", "Conclave Antivenom Signet",
                            "A hollow onyx ring packed with universal blood-spider and swamp-blight charcoal.",
                            "s5_antivenom_signet", "Conclave Antivenom Signet", kFac, 15),
            MakeForgeReward("s5_c03_forge", "Alchemical Acid-Etch (+0.22 Cut / +0.03 Blunt)",
                            "Micro-serrate your weapon edge in Nyx's glass-acid bath (+1,800 Cats).",
                            0.22f, 0.03f, 1800, kFac, 12)
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 4: Duel of the Velvet Blade (1v1 Honor Duel + Recruitable Duelist)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c04";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Duel of the Velvet Blade";
        s.summary     = "Answer a Conclave salon blood-debt by challenging Ser Varrik the Silk-Edge to a 1-on-1 lantern-lit honor duel in Glass Market.";
        s.faction     = kFac;
        s.level       = 21;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 53;

        s.giverId     = "s5_duelist_solene";
        s.giverName   = "Mistress Solene";
        s.giverRole   = "Conclave Blade-Patron";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s5_ser_varrik";
        s.otherName       = "Ser Varrik the Silk-Edge";
        s.otherRole       = "Velvet Blade Champion";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherCanRecruit = true;

        s.act1Type  = ObjectiveType::WinDuel;
        s.act1Title = "Best Ser Varrik in a 1v1 Honor Duel";
        s.act1Obj   = "Defeat Ser Varrik the Silk-Edge in a 1-on-1 duel in Glass Market, or outread his blade-form.";

        s.skillCheck    = SKILL_KATANAS;
        s.skillReq      = 28;
        s.skillTag      = "KATANAS";
        s.altSkillCheck = SKILL_DODGE;
        s.altSkillReq   = 26;
        s.altSkillTag   = "DODGE";
        s.bribeCats     = 3400;
        s.paragonFlag   = "s5_varrik_honored";
        s.renegadeFlag  = "s5_varrik_rigged";
        s.delayedEventId    = "s5_ev_salon_wager";
        s.delayedEventHours = 6.0f;

        s.giverPitch =
            "In the Glass Market, when two houses dispute a seat on the Night Council, we do not waste mercenaries — "
            "we summon the Velvet Blade. Ser Varrik has held our undefeated sash for four winters and now holds my house's "
            "proxy hostage. Step onto the glass courtyard and break his streak.";
        s.giverActiveReminder =
            "Ser Varrik waits beside the crimson lanterns. Fight him cleanly in a 1-on-1 honor duel, or show footwork "
            "sharp enough to force a respectful yield.";
        s.otherIntro =
            "Ah — Mistress Solene's fresh champion. Look at the sheen on these glass flagstones: one careless pivot and "
            "your boots slide straight into my tip. Salute the lanterns and show me whether you carry steel or ornaments.";
        s.paragonPitch =
            "Hold steel — take 3,400 Cats to clear Solene's proxy bond with honor intact, and save your blade for real enemies.";
        s.renegadePitch =
            "Throw the second exchange after I bet against myself at the rail — we'll split the aristocrats' wager pot.";
        s.skillSuccessLine =
            "Mirror Varrik's high-guard draw in a half-beat, tapping the flat of your edge across his collar before his wrist turns.";
        s.climaxIntro =
            "The silk sash falls, and every noble on the balcony just learned your name! Varrik himself bowed to your "
            "form. Name your prize from my house's treasury.";

        s.rewards = {
            MakeCatsReward("s5_c04_cats", "Courtyard Wager Purse (7,200 Cats)",
                           "The full aristocrats' side-pot won on your courtyard victory.",
                           7200, kFac, 14, 0, "s5_varrik_honored"),
            MakeSkillReward("s5_c04_skill", "Velvet-Court Swordplay (+8 Katanas / +6 Dodge)",
                            "Master the Glass Market's whisper-step feints and counter-draws.",
                            SKILL_KATANAS, 8.0f, SKILL_DODGE, 6.0f, kFac, 14, 6, "s5_varrik_honored"),
            MakeRecruitReward("s5_c04_recruit", "Recruit Ser Varrik the Silk-Edge",
                              "Humbled by your mastery, Ser Varrik pledges his katana to your squad.",
                              "s5_ser_varrik", kFac, 18, 10, "s5_varrik_honored"),
            MakeForgeReward("s5_c04_forge", "Silk-Edge Folding (+0.26 Cut / +0.04 Blunt)",
                            "Solene's duel-smiths water-quench and fold your weapon edge (+2,000 Cats).",
                            0.26f, 0.04f, 2000, kFac, 12, "s5_varrik_honored")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 5: Ghost in the Slave-Cage (Enslaved Spy Extraction — 20h Deadline!)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c05";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Ghost in the Slave-Cage";
        s.summary     = "Extract captured Conclave cipher-spy Agent Lira from Traders Guild slavers before her deportation caravan leaves Glass Market in 20 hours.";
        s.faction     = kFac;
        s.level       = 23;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 54;

        s.giverId     = "s5_handler_corvus";
        s.giverName   = "Handler Corvus";
        s.giverRole   = "Glass Market Whisper-Chief";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s5_agent_lira";
        s.otherName       = "Agent Lira";
        s.otherRole       = "Captured Conclave Cipher-Spy";
        s.otherFaction    = kFac;
        s.otherMarker     = NpcMarkerKind::EnslavedCaptive;
        s.otherIsCaptive  = true;
        s.otherCanRecruit = true;

        s.act1Type      = ObjectiveType::FreeSlave;
        s.act1Title     = "Extract Agent Lira Within 20 Hours";
        s.act1Obj       = "Free Agent Lira from her slaver cage in Glass Market before the 20-hour deportation deadline expires.";
        s.deadlineHours = 20.0f;
        s.timeoutText   = "The 20-hour caravan horn blew! Slaver enforcers locked down the Glass Market stockade around Agent Lira — break her out by force or hard bargaining!";

        s.skillCheck    = SKILL_LOCKPICKING;
        s.skillReq      = 26;
        s.skillTag      = "LOCKPICKING";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 28;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 3800;
        s.relicId       = "s5_lira_microfilm";
        s.relicName     = "Lira's Cipher Cylinder";
        s.relicDesc     = "Brass needle-scroll listing every double-agent inside the Glass Market.";
        s.paragonFlag   = "s5_lira_rescued";
        s.renegadeFlag  = "s5_lira_sold";
        s.delayedEventId    = "s5_ev_slaver_bounty";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "We have a blown cover and a ticking hourglass, drifter. Traders Guild manhunters snatched my finest "
            "cipher-spy, Agent Lira, off the glass rooftops an hour ago. Her iron caravan rolls east in exactly 20 hours. "
            "If she reaches Saltbone alive with our code-cylinder in her boot, half the Conclave hangs.";
        s.giverActiveReminder =
            "Twenty hours — not a minute more! Pick Lira's shackles in the stockade, slip her out in the shadows, "
            "or pay off the caravan master before the chain-gang marches.";
        s.otherIntro =
            "Psst — over here, behind the rusting cage bars! Don't look directly at the guards. Tell Corvus the cipher "
            "cylinder is still tucked inside my heel, and my wrists are raw from these Guild cuffs. Get me loose!";
        s.paragonPitch =
            "Drop 3,800 Cats into the slaver warden's palm as a 'mistaken identity release' and walk Lira straight out the gate.";
        s.renegadePitch =
            "Hand over the cipher cylinder first, Lira — I'll sell your safe passage to the highest bidder once I've copied the names.";
        s.skillSuccessLine =
            "Tension the double-tumbler Guild shackle with two silent clicks and drape a merchant cloak over Lira's shoulders.";
        s.climaxIntro =
            "Lira is breathing free air and the cipher cylinder never reached the Guild inquisitors! You beat the clock "
            "when half my own cells froze. Pick your reward from the Whisper-Chief's vault.";

        s.rewards = {
            MakeCatsReward("s5_c05_cats", "Extraction Bounty (8,000 Cats)",
                           "Emergency operational silver authorized by the Whisper-Chief.",
                           8000, kFac, 14, 5, "s5_lira_rescued"),
            MakeSkillReward("s5_c05_skill", "Escape-Artist Tradecraft (+8 Lockpicking / +7 Stealth)",
                            "Agent Lira drills you in shackle-breaking and blind-spot exfiltration.",
                            SKILL_LOCKPICKING, 8.0f, SKILL_STEALTH, 7.0f, kFac, 14, 6, "s5_lira_rescued"),
            MakeRecruitReward("s5_c05_recruit", "Recruit Agent Lira",
                              "Burned in the Glass Market, Agent Lira joins your squad as a master infiltrator.",
                              "s5_agent_lira", kFac, 18, 12, "s5_lira_rescued"),
            MakeRelicReward("s5_c05_relic", "Conclave Safehouse Passkey",
                            "An ivory token granting safe passage through every hidden alley in Glass Market.",
                            "s5_shadow_passkey", "Conclave Safehouse Passkey", kFac, 15, "s5_lira_rescued")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 6: The Black Ledger Echoes (Syndicate Broker Extortion + black_ledger!)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c06";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "The Black Ledger Echoes";
        s.summary     = "Corner Swamp Syndicate Broker Kald in Glass Market to seize his blackmail folio — or leverage your memory of the Black Ledger to break his nerve.";
        s.faction     = kFac;
        s.level       = 25;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 55;

        s.giverId     = "s5_archivist_sable";
        s.giverName   = "Archivist Sable";
        s.giverRole   = "Blackmail Ledger Curator";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s5_broker_kald";
        s.otherName     = "Syndicate Broker Kald";
        s.otherRole     = "Swamp-Glass Intermediary";
        s.otherFaction  = QuestFactionId::SwampSyndicate;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type  = ObjectiveType::AcquireQuestRelic;
        s.act1Title = "Seize Kald's Blackmail Folio";
        s.act1Obj   = "Confront Syndicate Broker Kald in Glass Market and extract the Glass Market Blackmail Folio.";

        s.skillCheck    = SKILL_THIEVING;
        s.skillReq      = 30;
        s.skillTag      = "THIEVING";
        s.altSkillCheck = SKILL_PERCEPTION;
        s.altSkillReq   = 28;
        s.altSkillTag   = "PERCEPTION";
        s.bribeCats     = 4200;
        s.relicId       = "s5_debt_folio";
        s.relicName     = "Glass Market Blackmail Folio";
        s.relicDesc     = "Swamp-bound accounts detailing every secret debt owed by Glass Market aristocrats.";
        s.reactsToFlag  = "completed_chain4_black_ledger";
        s.reactsToLine  = "[WORLD MEMORY] I already broke open the Black Ledger in Shark and Heng — Kald's Syndicate masters are running scared!";
        s.paragonFlag   = "s5_folio_purged";
        s.renegadeFlag  = "s5_kald_extorted";
        s.delayedEventId    = "s5_ev_syndicate_squeeze";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Ink kills slower than steel, drifter, and it ruins three generations at once. A Swamp Syndicate fixer named "
            "Broker Kald has been buying up gambling markers and mistress-letters across the Glass Market, assembling a "
            "blackmail folio to kneel our Conclave to Shark. Bring me that folio — or bleed Kald until he begs.";
        s.giverActiveReminder =
            "Broker Kald holds court near the reed-lantern tea-house. Lift the folio off his person, expose his false "
            "marks, or shake him down until the Syndicate regrets crossing the border.";
        s.otherIntro =
            "Sit down, blade-hand, and mind the porcelain. Archivist Sable thinks she owns every secret in this bazaar? "
            "I hold signed debts from four Glass Market lords. Try to take my folio and you'll find Swamp knives in your ribs.";
        s.paragonPitch =
            "Buy out the innocent debtors' markers for 4,200 Cats, burn the personal letters in front of me, and walk away whole.";
        s.renegadePitch =
            "Forget Sable — empty your strongbox into my satchel and cut me in for half the monthly blackmail skim.";
        s.skillSuccessLine =
            "Spot the false lining in Kald's lacquer tea-box and lift the real Blackmail Folio while his bodyguards watch the door.";
        s.climaxIntro =
            "Every gilded neck in the Market breathes easier tonight — and Kald's Syndicate masters just lost their "
            "sharpest leash. Claim your due from the Archive's secret drawer.";

        s.rewards = {
            MakeCatsReward("s5_c06_cats", "Blackmail Settlement (9,500 Cats)",
                           "Generous silence-fees pooled by grateful Glass Market patricians.",
                           9500, kFac, 15, 0, "s5_folio_purged"),
            MakeSkillReward("s5_c06_skill", "Broker's Cold Read (+8 Thieving / +7 Perception)",
                            "Archivist Sable trains your eye to spot hidden ledgers, tells, and false pockets.",
                            SKILL_THIEVING, 8.0f, SKILL_PERCEPTION, 7.0f, kFac, 14, 4, "s5_folio_purged"),
            MakeRelicReward("s5_c06_relic", "Archivist's Blackmail Seal",
                            "A carved obsidian stamp that commands instant deference from Glass Market factors.",
                            "s5_blackmail_seal", "Archivist's Blackmail Seal", kFac, 16, "s5_folio_purged"),
            MakeForgeReward("s5_c06_forge", "Syndicate-Bane Hone (+0.28 Cut / +0.08 Blunt)",
                            "Weighted balance-rivets and an obsidian edge finish (+2,500 Cats).",
                            0.28f, 0.08f, 2500, kFac, 12, "s5_folio_purged")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 7: The Senator's Glass Throat (Assassination / Live Capture / Double-Cross!)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c07";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "The Senator's Glass Throat";
        s.summary     = "Slip into High Senator Malcor's nocturnal pavilion (22:00-05:00) to assassinate him, capture him alive with a nerve-strike, or double-cross Chancellor Vanez.";
        s.faction     = kFac;
        s.level       = 28;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 56;

        s.giverId     = "s5_chancellor_vanez";
        s.giverName   = "Chancellor Vanez";
        s.giverRole   = "Shadow-Council Whip";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s5_senator_malcor";
        s.otherName     = "High Senator Malcor";
        s.otherRole     = "Imperial Tariff Magnate";
        s.otherFaction  = QuestFactionId::TradersGuild;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type    = ObjectiveType::AssassinateTarget;
        s.act1Title   = "Eliminate, Capture, or Flip Senator Malcor";
        s.act1Obj     = "Infiltrate High Senator Malcor's Glass Market pavilion (22:00-05:00) — assassinate him, knock him out alive, or negotiate a double-cross.";
        s.windowStart = 22;
        s.windowEnd   = 5;

        s.skillCheck    = SKILL_ASSASSINATION;
        s.skillReq      = 32;
        s.skillTag      = "ASSASSINATION";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 30;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 5000;
        s.relicId       = "s5_malcor_warrant";
        s.relicName     = "Malcor's Annexation Warrant";
        s.relicDesc     = "Signed Imperial writ ordering the seizure of the Glass Market's free vaults.";
        s.reactsToFlag  = "s5_masquerade_heist";
        s.reactsToLine  = "[WORLD MEMORY] I still hold the Gilded Cipher Mask from Vesper's heist — I can walk straight into Malcor's guard rotation!";
        s.paragonFlag   = "s5_malcor_captured";
        s.renegadeFlag  = "s5_malcor_doublecross";
        s.delayedEventId    = "s5_ev_senate_purge";
        s.delayedEventHours = 10.0f;

        s.giverPitch =
            "High Senator Malcor arrived from Heng with twenty gilded samurai and an annexation warrant sewn into his silk "
            "collar. By week's end he plans to tax the Glass Market into dust. Enter his pavilion between 22:00 and 05:00: "
            "slit his throat, capture him alive for interrogation, or break his warrant by any means — just end his decree.";
        s.giverActiveReminder =
            "Malcor dismisses his heavy escorts between 22:00 and 05:00 to count tribute alone. Bring me his annexation "
            "warrant — soaked in blood or signed in terror, I care not which.";
        s.otherIntro =
            "How in Okran's ash did you pass my mirror-guards?! Wait — hold your steel! Chancellor Vanez sent you, "
            "didn't he? Look at the gold on this table. A dead senator brings Imperial legions; a living senator signs treaties!";
        s.paragonPitch =
            "Surrender the annexation warrant and pay 5,000 Cats into the free-bazaar bond — you leave Glass Market alive tonight.";
        s.renegadePitch =
            "Vanez thinks he's clever. Double his purse right now and I'll deliver your fabricated death-report while you ambush him.";
        s.skillSuccessLine =
            "Deliver a razor-clean carotid nerve-pinch — dropping Malcor unconscious without spilling a drop, then lift his warrant.";
        s.climaxIntro =
            "Malcor's annexation warrant lies torn across the Shadow-Council table, and Heng's clerks are scrambling in "
            "the dark! Choose your reward, assassin — you earned the Council's deepest respect.";

        s.rewards = {
            MakeCatsReward("s5_c07_cats", "Shadow-Council Blood-Purse (12,000 Cats)",
                           "Untraceable platinum ingots from Chancellor Vanez's private war-chest.",
                           12000, kFac, 16, -4),
            MakeSkillReward("s5_c07_skill", "Silent-Throat Doctrine (+9 Assassination / +7 Stealth)",
                            "Master pressure-point takedowns and nocturnal pavilion infiltration.",
                            SKILL_ASSASSINATION, 9.0f, SKILL_STEALTH, 7.0f, kFac, 16, 4),
            MakeForgeReward("s5_c07_forge", "Glass-Throat Stiletto Temper (+0.32 Cut / +0.06 Blunt)",
                            "Obsidian-folded balance crafted for fatal precision (+3,200 Cats).",
                            0.32f, 0.06f, 3200, kFac, 14),
            MakeRelicReward("s5_c07_relic", "Malcor's Obsidian Signet",
                            "The High Senator's personal seal — opens doors and closes mouths across the Great Desert.",
                            "s5_senator_signet", "Malcor's Obsidian Signet", kFac, 16)
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 8: Auction of Stolen Names (Night Window + 16h Deadline + s5 Reactivity)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c08";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Auction of Stolen Names";
        s.summary     = "Crash Lord Joren's clandestine midnight auction (22:00-05:00) within 16 hours before he sells the Conclave's undercover roster to rival spymasters.";
        s.faction     = kFac;
        s.level       = 30;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 57;

        s.giverId     = "s5_auctioneer_vel";
        s.giverName   = "Auctioneer Vel";
        s.giverRole   = "Midnight Velvet Broker";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId      = "s5_mask_joren";
        s.otherName    = "Lord Joren the Faceless";
        s.otherRole    = "Rival Spymaster";
        s.otherFaction = QuestFactionId::SwampSyndicate;
        s.otherMarker  = NpcMarkerKind::RelicBroker;

        s.act1Type      = ObjectiveType::WaitForTimeWindow;
        s.act1Title     = "Disrupt the Midnight Auction (16h Limit)";
        s.act1Obj       = "Confront Lord Joren the Faceless during the 22:00-05:00 auction window within 16 hours to recover the Witness Dossier.";
        s.windowStart   = 22;
        s.windowEnd     = 5;
        s.deadlineHours = 16.0f;
        s.timeoutText   = "The auction gavel fell! Lord Joren is packing the Witness Dossier for departure — intercept him now before the buyers scatter!";

        s.skillCheck    = SKILL_PERCEPTION;
        s.skillReq      = 34;
        s.skillTag      = "PERCEPTION";
        s.altSkillCheck = SKILL_LOCKPICKING;
        s.altSkillReq   = 32;
        s.altSkillTag   = "LOCKPICKING";
        s.bribeCats     = 5500;
        s.relicId       = "s5_dossier_key";
        s.relicName     = "Conclave Witness Dossier";
        s.relicDesc     = "Wax-sealed list of every Conclave sleeper agent from Sho-Battai to Shark.";
        s.reactsToFlag  = "s5_lira_rescued";
        s.reactsToLine  = "[WORLD MEMORY] Agent Lira already handed me Joren's dead-drop ciphers — his auction is dead before the first bid!";
        s.paragonFlag   = "s5_auction_broken";
        s.renegadeFlag  = "s5_names_copied";
        s.delayedEventId    = "s5_ev_spymaster_feud";
        s.delayedEventHours = 9.0f;

        s.giverPitch =
            "Every secret has a hammer price, drifter, and tonight Lord Joren the Faceless is auctioning the true names "
            "of forty Conclave informants under the crystal dome. The bidding opens at 22:00 and closes forever in 16 hours. "
            "Break his auction and recover the Witness Dossier before our whole desert network burns!";
        s.giverActiveReminder =
            "Sixteen hours on the sand-glass! Enter the 22:00-05:00 bidding floor, crack Joren's iron bid-box, or outbid "
            "every masked lord in the hall.";
        s.otherIntro =
            "Going once for the identities of six Heng magistrates... ah! An uninvited bidder with mud on their boots. "
            "Auctioneer Vel must be desperate. Care to raise the paddle, or are you here to spill blood on my velvet?";
        s.paragonPitch =
            "Put down 5,500 Cats as the winning bid, take the Witness Dossier intact, and spare every informant on those pages.";
        s.renegadePitch =
            "Keep the gavel going — let me copy the names first, then we'll blackmail both Vel and the buyers together.";
        s.skillSuccessLine =
            "Read the mirrored lens in Joren's mask to spot his decoy courier, intercepting the real dossier chest at the side door.";
        s.climaxIntro =
            "The Witness Dossier is back in ashes and safe memory, and Joren fled the glass steps empty-handed! "
            "You saved forty lives tonight. Choose your prize from the Midnight Velvet ledger.";

        s.rewards = {
            MakeCatsReward("s5_c08_cats", "Auction House Seizure (13,500 Cats)",
                           "Forfeited bid-deposits confiscated from Joren's fleeing buyers.",
                           13500, kFac, 16, 4, "s5_auction_broken"),
            MakeSkillReward("s5_c08_skill", "Spymaster's Sight (+9 Perception / +8 Thieving)",
                            "Auctioneer Vel teaches you to spot forged bids, hidden couriers, and telltale hands.",
                            SKILL_PERCEPTION, 9.0f, SKILL_THIEVING, 8.0f, kFac, 15, 5, "s5_auction_broken"),
            MakeRecruitReward("s5_c08_recruit", "Recruit Auctioneer Vel",
                              "Ready to trade the gavel for the frontier road, Vel joins your squad.",
                              "s5_auctioneer_vel", kFac, 18, 8, "s5_auction_broken"),
            MakeRelicReward("s5_c08_relic", "Gilded Spyglass Monocle",
                            "A precision ground-crystal ocular that reveals hidden marks at fifty paces.",
                            "s5_gilded_monocle", "Gilded Spyglass Monocle", kFac, 16, "s5_auction_broken")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 9: Knives in the Mirror Hall (Counter-Spy Duel + Recruitable Phantom)
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c09";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.title       = "Knives in the Mirror Hall";
        s.summary     = "Hunt down contract assassin Ren the Glass Phantom inside the Mirror Hall before he finishes purging the Conclave's inner council.";
        s.faction     = kFac;
        s.level       = 33;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 58;

        s.giverId     = "s5_inquisitor_talia";
        s.giverName   = "Inquisitor Talia";
        s.giverRole   = "Conclave Counter-Spy";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId         = "s5_phantom_ren";
        s.otherName       = "Ren the Glass Phantom";
        s.otherRole       = "Contract Wetwork Master";
        s.otherFaction    = QuestFactionId::SwampSyndicate;
        s.otherMarker     = NpcMarkerKind::DuelChampion;
        s.otherIsDuelist  = true;
        s.otherCanRecruit = true;

        s.act1Type  = ObjectiveType::WinDuel;
        s.act1Title = "Defeat Ren the Glass Phantom";
        s.act1Obj   = "Confront and defeat Ren the Glass Phantom in the Mirror Hall of Glass Market.";

        s.skillCheck    = SKILL_ASSASSINATION;
        s.skillReq      = 36;
        s.skillTag      = "ASSASSINATION";
        s.altSkillCheck = SKILL_MELEE_DEFENCE;
        s.altSkillReq   = 34;
        s.altSkillTag   = "MELEE DEFENCE";
        s.bribeCats     = 6200;
        s.reactsToFlag  = "saga5_c07_resolved";
        s.reactsToLine  = "[WORLD MEMORY] I know who hired Ren after Malcor fell — spring my counter-ambush in the Mirror Hall!";
        s.paragonFlag   = "s5_ren_turned";
        s.renegadeFlag  = "s5_ren_hired_dark";
        s.delayedEventId    = "s5_ev_mirror_retaliation";
        s.delayedEventHours = 8.0f;

        s.giverPitch =
            "Three council locks cut from the inside, zero alarms tripped, and a sliver of smoked glass left on each pillow. "
            "Ren the Glass Phantom is hunting inside our Mirror Hall — hired by whoever wants the Conclave leaderless "
            "before the Grand Audit. Flush him out of the reflections and break his contract!";
        s.giverActiveReminder =
            "Watch your reflection in the polished glass panels, not the shadows. Ren strikes from the blind pillar — "
            "meet him steel-to-steel or counter-ambush his stalk.";
        s.otherIntro =
            "Impressive — most hunters stare at my third reflection until my edge opens their ribs. Inquisitor Talia "
            "finally found someone with quick eyes. My employer paid in advance, drifter — give me a reason not to collect.";
        s.paragonPitch =
            "Match his retainer with 6,200 Cats and buy out his contract cleanly — turn the Phantom against the usurpers instead.";
        s.renegadePitch =
            "Let's cut out both Talia and your employer. Pay me to look away tonight and split the vault keys at dawn.";
        s.skillSuccessLine =
            "Throw a shard of silver at the false reflection, sidestep Ren's lunging feint, and pin his blade-wrist against the glass.";
        s.climaxIntro =
            "The Mirror Hall is quiet again, and the Phantom's shadow no longer hangs over the Council doors! "
            "With the hall secure, Master Spy Oriana is ready to move on the final coup. Claim your due.";

        s.rewards = {
            MakeCatsReward("s5_c09_cats", "Counter-Spy War Bounty (15,000 Cats)",
                           "Emergency silver released from Inquisitor Talia's black budget.",
                           15000, kFac, 16, 4, "s5_ren_turned"),
            MakeSkillReward("s5_c09_skill", "Mirror-Hall Counters (+10 Melee Defence / +8 Assassination)",
                            "Learn to read feints in glass reflections and counter lethal ambushes.",
                            SKILL_MELEE_DEFENCE, 10.0f, SKILL_ASSASSINATION, 8.0f, kFac, 16, 5, "s5_ren_turned"),
            MakeRecruitReward("s5_c09_recruit", "Recruit Ren the Glass Phantom",
                              "Respecting the only fighter to outread his reflections, Ren joins your squad.",
                              "s5_phantom_ren", kFac, 20, 8, "s5_ren_turned"),
            MakeForgeReward("s5_c09_forge", "Smoked-Glass Edge (+0.36 Cut / +0.08 Blunt)",
                            "Re-temper your blade in smoked obsidian glass for deadly armor-slicing (+4,000 Cats).",
                            0.36f, 0.08f, 4000, kFac, 14, "s5_ren_turned")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }

    // ========================================================================
    // Chain 10 (CLIMAX): Coup of the Glass Market!
    // ========================================================================
    {
        RichChainSpec s{};
        s.id          = "saga5_c10";
        s.sagaName    = kSaga;
        s.regionName  = kRegion;
        s.townId      = "glass_market";
        s.title       = "Coup of the Glass Market";
        s.summary     = "Execute the midnight coup beneath the crystal dome (22:00-05:00) against Archon Cassian and decide who rules the Glass Market forever.";
        s.faction     = kFac;
        s.level       = 38;
        s.townPos     = kPosGlassMarket;
        s.ringIdx     = 59;

        s.giverId     = "s5_spymaster_oriana";
        s.giverName   = "Master Spy Oriana";
        s.giverRole   = "Shadow-Queen of the Glass Market";
        s.giverMarker = NpcMarkerKind::QuestAvailable;

        s.otherId       = "s5_archon_cassian";
        s.otherName     = "Archon Cassian";
        s.otherRole     = "Usurper of the Gilded Vaults";
        s.otherFaction  = QuestFactionId::TradersGuild;
        s.otherMarker   = NpcMarkerKind::AssassinationTarget;
        s.otherIsTarget = true;

        s.act1Type    = ObjectiveType::AssassinateTarget;
        s.act1Title   = "Depose Archon Cassian Beneath the Dome";
        s.act1Obj     = "Infiltrate the Gilded Vaults between 22:00 and 05:00 and depose Archon Cassian to complete the Coup of the Glass Market.";
        s.windowStart = 22;
        s.windowEnd   = 5;

        s.skillCheck    = SKILL_ASSASSINATION;
        s.skillReq      = 42;
        s.skillTag      = "ASSASSINATION";
        s.altSkillCheck = SKILL_STEALTH;
        s.altSkillReq   = 40;
        s.altSkillTag   = "STEALTH";
        s.bribeCats     = 8000;
        s.relicId       = "s5_conclave_crown_seal";
        s.relicName     = "Seal of the Gilded Conclave";
        s.relicDesc     = "The supreme platinum signet granting sovereignty over the Glass Market's vaults.";
        s.reactsToFlag  = "saga5_c09_resolved";
        s.reactsToLine  = "[WORLD MEMORY] With Ren neutralised in the Mirror Hall, Oriana's sleeper guards already unlocked the inner glass dome!";
        s.paragonFlag   = "s5_coup_bloodless";
        s.renegadeFlag  = "s5_coup_ruthless";
        s.delayedEventId    = "s5_ev_conclave_ascendant";
        s.delayedEventHours = 12.0f;

        s.giverPitch =
            "Every mask falls at midnight, drifter. Archon Cassian sold our free-bazaar charters to the Traders Guild "
            "and fortified the inner crystal dome with bought samurai. Between 22:00 and 05:00 my sleeper agents will cut "
            "the lantern oil. Enter the dome, strip Cassian of the Conclave Seal, and the Glass Market belongs to us!";
        s.giverActiveReminder =
            "Wait for the 22:00-05:00 shadow bell. Take down Archon Cassian cleanly, force his abdication, or shatter "
            "his guard in open steel — then return to claim the crown of the Glass Market.";
        s.otherIntro =
            "So Oriana finally stopped whispering behind curtains and sent her sharpest dagger! Look around this dome — "
            "every trade road from Heng to Shark pays tribute here. Kill me, and you inherit a viper's pit. Deal with me, "
            "and we crush Oriana before dawn!";
        s.paragonPitch =
            "Post an 8,000 Cat exile bond and sign over the Seal of the Gilded Conclave — you keep your life, and the Market stays free.";
        s.renegadePitch =
            "Sign the Seal over to me personally and empty the Guild bullion chest — Oriana and Heng can both bow to the new boss.";
        s.skillSuccessLine =
            "Drop silently from the stained-glass rafters, press cold steel beneath Cassian's jaw, and lift the Seal before his guard blinks.";
        s.climaxIntro =
            "Dawn breaks over a free Glass Market, and every gilded banner now answers to our shadow-court! "
            "You orchestrated the finest coup in a century, partner. Claim your grand reward — the Market deed, my own blade "
            "at your side, supreme shadow-mastery, or thirty thousand Cats in pure vault silver.";

        s.rewards = {
            MakeDeedReward("s5_c10_deed", "Claim the Glass Market Deed",
                           "Take direct building ownership & sovereign control of Glass Market under your banner!",
                           "glass_market", 18000, kFac, 25, 10, "s5_glass_market_claimed"),
            MakeRecruitReward("s5_c10_recruit", "Recruit Master Spy Oriana",
                              "Master Spy Oriana steps down from the shadows to join your squad as an elite companion.",
                              "s5_spymaster_oriana", kFac, 25, 12, "s5_oriana_recruited"),
            MakeSkillReward("s5_c10_skill", "Grandmaster of Shadows (+12 Assassination / +12 Stealth)",
                            "Receive the Gilded Conclave's forbidden grandmaster manuals of stealth and lethal strikes.",
                            SKILL_ASSASSINATION, 12.0f, SKILL_STEALTH, 12.0f, kFac, 22, 6, "s5_shadow_grandmaster"),
            MakeCatsReward("s5_c10_cats", "The Gilded Vault Payout (30,000 Cats)",
                           "Empty the Archon's seized treasury — thirty thousand Cats in untraceable silver.",
                           30000, kFac, 20, -5, "s5_vault_emptied")
        };

        EmitRichChain(s, outPersonas, outQuests);
    }
}

} // namespace bfp
