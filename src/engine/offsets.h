#pragma once
#include <cstdint>
#include <cstring>
#include <string>

namespace bfp {

// ============================================================================
// MSVC 2010 (v100) x64 ABI-compatible POD structures for zero-overhead interop
// with kenshi_x64.exe without needing the v100 compiler.
// ============================================================================

struct alignas(8) MsvcString {
    union {
        char buf[16];
        char* ptr;
    };
    uint64_t size = 0;
    uint64_t capacity = 15;
    uint64_t alvalPad = 0; // MSVC 2010 _String_val::_Alval (1B + 7B tail pad -> 40 bytes total)

    MsvcString() {
        buf[0] = '\0';
        size = 0;
        capacity = 15;
        alvalPad = 0;
    }

    // Safe short-string constructor (<= 15 chars, zero heap allocation!)
    explicit MsvcString(const char* s) {
        size_t len = s ? std::strlen(s) : 0;
        if (len < 16) {
            if (s && len > 0) std::memcpy(buf, s, len);
            buf[len] = '\0';
            size = len;
            capacity = 15;
        } else {
            // For strings >= 16 chars, point to static/caller buffer (read-only interop)
            ptr = const_cast<char*>(s);
            size = len;
            capacity = len;
        }
        alvalPad = 0;
    }

    const char* c_str() const {
        if (capacity >= 16) {
            uintptr_t v = reinterpret_cast<uintptr_t>(ptr);
            return (v >= 0x10000ULL && v < 0x00007FFFFFFFFFFFULL) ? ptr : "";
        }
        return buf;
    }
};
static_assert(sizeof(MsvcString) == 40, "MSVC 2010 std::string x64 must be 40 bytes");

template <typename T>
struct Lektor {
    uint64_t unk0;   // +0x00 (vtable or allocator pad)
    uint32_t count;  // +0x08
    uint32_t cap;    // +0x0C
    T*       stuff;  // +0x10
};

// Exact 32-byte layout of Kenshi's `hand` (verified @ 0x6AE520 CameraClass::followObject & 0x791830 showTradeWindow)
struct Hand {
    uint64_t vftable         = 0;  // +0x00 (Kenshi hand has a virtual destructor vtable!)
    uint32_t type            = 11; // +0x08 (itemType: 0=BUILDING, 1=CHARACTER, 4=ITEM, 11=NULL_ITEM)
    uint32_t container       = 0;  // +0x0C (platoon / zone index)
    uint32_t containerSerial = 0;  // +0x10 (platoon serial — identical across squadmates!)
    uint32_t index           = 0;  // +0x14 (actual entity index)
    uint32_t serial          = 0;  // +0x18 (actual entity serial)
    uint32_t pad             = 0;  // +0x1C

    bool IsValid() const { return type != 11 && serial != 0; }
    bool Equals(const Hand& o) const {
        return IsValid() && o.IsValid() &&
               type == o.type &&
               container == o.container &&
               containerSerial == o.containerSerial &&
               index == o.index &&
               serial == o.serial;
    }
};
static_assert(sizeof(Hand) == 32, "Kenshi hand must be 32 bytes");

// Layout-identical to Kenshi::Damages (0x18 bytes)
struct KenshiDamages {
    float cut = 0.0f;              // +0x00
    float blunt = 0.0f;            // +0x04
    float pierce = 0.0f;           // +0x08
    float extraStun = 0.0f;        // +0x0C
    float bleedMult = 1.0f;        // +0x10
    float armourPenetration = 0.0f;// +0x14
};

enum CutDirection : int {
    CUT_DEFAULT = 0,
    CUT_DOWNWARD = 1,
    CUT_LEFT = 2,
    CUT_RIGHT = 3,
    CUT_THRUST = 4,
    CUT_UPWARD = 5,
    CUT_LOW = 6
};

enum AttackDirEnum : int {
    ATKDIR_FRONT = 0x1,
    ATKDIR_BACK = 0x2,
    ATKDIR_LEFT = 0x4,
    ATKDIR_RIGHT = 0x8,
    ATKDIR_TOP = 0x10,
    ATKDIR_BOTTOM = 0x20
};

enum PartTypeEnum : int {
    PART_TORSO = 0,
    PART_LEG   = 1,
    PART_ARM   = 2,
    PART_HEAD  = 3
};

// Matches Kenshi::LeftRight (Enums.h)
enum LeftRightEnum : int {
    SIDE_NEITHER = 0,
    SIDE_LEFT    = 1,
    SIDE_RIGHT   = 2,
    SIDE_BOTH    = 3
};

// ============================================================================
// Verified Steam Kenshi 1.0.68 ("Newland" x64) RVAs & Struct Offsets
// Every RVA below was directly verified against local kenshi_x64.exe (1.0.68)
// and also supports runtime pattern-scan verification in sigscan.cpp.
// ============================================================================
struct EngineRVAs {
    // Core loop & camera
    uintptr_t mainLoop              = 0x788A00; // GameWorld::mainLoop_GPUSensitiveStuff(float dt)
    uintptr_t camUpdate             = 0x6B0F90; // CameraClass::update(bool controlEnabled)
    uintptr_t camUpdateAudio        = 0x6B0140; // CameraClass::updateAudio() -> Wwise SetListenerPosition + RTPCs + Reverb!
    uintptr_t camFollowObject       = 0x6AE520; // CameraClass::followObject(const hand&)
    uintptr_t camStopFollow         = 0x6AE560; // CameraClass::stopFollowing()
    uintptr_t camManualSetOZ        = 0x6AE8E0; // CameraClass::manuallySetOrientationAndZoom
    uintptr_t camInstancePtr        = 0x2133310;// *(CameraClass**)(base + rva)
    uintptr_t playerIfacePtr        = 0x2134690;// *(PlayerInterface**)(base + rva)
    uintptr_t forgottenGuiObj       = 0x21337B0;// ForgottenGUI static instance at (base + rva)

    // Character, Skeleton & Movement
    uintptr_t getBoneWorldPos       = 0x440360; // Character::getBoneWorldPosition(out*, MsvcString&)
    uintptr_t setDirectMove         = 0x333300; // CharMovement::setDirectMovement(Vec3&, float limit)
    uintptr_t charMoveSetMode       = 0x65F110; // CharMovement::setMovementMode(int mode: 0=NORMAL,1=COMBAT,2=DIRECT)
    uintptr_t manualMove            = 0x65DE00; // CharMovement::manualMovement(Vec3&)
    uintptr_t charMoveUpdate        = 0x65FFA0; // CharMovement::update (override after mover sync!)
    uintptr_t animSetPosDir         = 0x5B18F0; // AnimationClass::setPositionAndDirection(pos&, dir&)
    uintptr_t charTeleport          = 0x5C84E0; // Character teleport+facing placement (commit jump landing)
    uintptr_t faceDirection         = 0x665250; // CharMovement::faceDirection(Vec3&)
    uintptr_t xpRunning             = 0x8C6660; // CharStats::xpRunning(float dt, float speed)
    uintptr_t xpFirstAid            = 0x8C6130; // CharStats::xpFirstAid(Character* patient, float time, StatsEnumerated stat)
    uintptr_t raycast               = 0x9B39D0; // Physics raycast
    uintptr_t keyPressed            = 0x82B010; // OIS KeyListener::keyPressed

    // Squad switching, World Spatial Query, Jobs & RPG Interactables (Verified 1.0.68!)
    uintptr_t piSelectPlayerChar    = 0x7F90B0; // PlayerInterface::selectPlayerCharacter(int idx, bool mod, bool track)
    uintptr_t piCycleChar           = 0x7F9130; // PlayerInterface::cycleCharacter(int delta)
    uintptr_t piRecruitLektor       = 0x7FF8B0; // PlayerInterface::recruit(const Lektor<Character*>&, bool editor)
    uintptr_t gwObjectsInSphere     = 0x7861A0; // GameWorld::getObjectsWithinSphere(out, pos, rad, type, max, skip)
    uintptr_t fgShowTradeWindow     = 0x791830; // ForgottenGUI::showTradeWindow(hand& a, hand& b, int tradeType)
    uintptr_t charAddJob            = 0x5C8DA0; // Character::addJob(taskType, obj, shift, addDontClear, pos&)
    uintptr_t charRemoveJob         = 0x5C8EB0; // Character::removeJob(taskType)
    uintptr_t charGetPermajobCount  = 0x5C8F30; // Character::getPermajobCount()
    uintptr_t charGetStandingOrder  = 0x5C96C0; // Character::getStandingOrder(int order)
    uintptr_t charSetStandingOrder  = 0x5CAA50; // Character::setStandingOrder(int order, bool on)
    uintptr_t charIsSlave           = 0x5C8AA0; // Character::isSlave()
    uintptr_t ctxMenuShow           = 0x7A6BC0; // ContextMenu::showContextMenu(bool show, RootObject* obj)

    // Combat & Medical (Verified 1.0.68 callgraph!)
    uintptr_t hitByMeleeAttack      = 0x4394F0; // Character::hitByMeleeAttack(dir, Damages&, who, tech, combo)
    uintptr_t startStumble          = 0x4391F0; // Character::_startStumble(dir, Damages&, bodyPart, attacker)
    uintptr_t medAddWound           = 0x6508D0; // MedicalSystem::addWound(...)
    uintptr_t medApplyDamage        = 0x64F300; // MedicalSystem::applyDamage(part, dmg, loading, canSever, force)
    uintptr_t medAmputate           = 0x64EDC0; // MedicalSystem::amputate(limb, createItem, force)
    uintptr_t medUpdate             = 0x652000; // MedicalSystem::medicalUpdate(float dt)
    uintptr_t combatIHitYou         = 0x665FA0; // CombatClass::_iHitYouAreYouHit(dir, dmg, who)
    uintptr_t combatGetHit          = 0x665490; // CombatClass::_getHit(dir, dmg, who, stumble)
    uintptr_t combatBlockHit        = 0x665540; // CombatClass::_blockHit(dir, dmg, who)
    uintptr_t combatGo              = 0x60CF60; // CombatClass::go(float dt)
    uintptr_t getCombatClass        = 0x5C92B0; // Character::getCombatClass()

    // Animation & CombatTechniqueData globals (Verified 1.0.68!)
    uintptr_t animPlayTechnique     = 0x5B7600; // AnimationClass::playTechnique(tech, speed, suffix)
    uintptr_t techAttackList        = 0x2011F78;// Lektor<CombatTechniqueData*> attacks (count +8, arr +10)
    uintptr_t techDefenseList       = 0x2011F90;// Lektor<CombatTechniqueData*> blocks/dodges (count +8, arr +10)
};

// Struct field offsets (version-stable across 1.0.65 / 1.0.68)
namespace Off {
    // GameWorld
    constexpr uintptr_t GW_PLAYER              = 0x580; // PlayerInterface*
    constexpr uintptr_t GW_FRAME_SPEED_MULT    = 0x700; // float
    constexpr uintptr_t GW_CHAR_UPDATE_LIST    = 0x750; // ogre_unordered_set<Character*>
    constexpr uintptr_t GW_PAUSED              = 0x8B9; // bool

    // PlayerInterface (verified against docs/ref_headers/PlayerInterface.h & 1.0.68)
    constexpr uintptr_t PI_CONTEXT_MENU        = 0x48;  // ContextMenu (embedded)
    constexpr uintptr_t PI_CONTEXT_MENU_GUI    = 0x90;  // ContextMenu::menuGUI (MyGUI::Widget*)
    constexpr uintptr_t PI_SELECTED_CHAR_HAND  = 0xF0;  // Hand selectedCharacter (32B)
    constexpr uintptr_t PI_CURRENT_FLOOR       = 0x1E4; // int
    constexpr uintptr_t PI_SELECTED_OBJ_HAND   = 0x248; // Hand selectedObject (32B)
    constexpr uintptr_t PI_TRACKED_CHAR_HAND   = 0x270; // Hand trackedCharacterHandle (32B)
    constexpr uintptr_t PI_FACTION             = 0x2A0; // Faction* participant
    constexpr uintptr_t PI_PLAYER_CHARS        = 0x2B0; // Lektor<Character*>
    constexpr uintptr_t PI_PLACEMENT_OBJ       = 0x2E8; // Building* placementObject (non-null in Build Mode!)
    constexpr uintptr_t PI_CHAR_EDITOR_MODE    = 0x2F0; // bool characterEditorMode

    // ForgottenGUI (static instance at gameBase + 0x21337B0; verified @ 0x6E2DF0..0x6E2E30 & 0x791830)
    constexpr uintptr_t FG_SHOW_TRADE_MSG      = 0x58;  // int TradeWindowType (non-zero on frame 0 of trade/loot!)
    constexpr uintptr_t FG_OPEN_INV_COUNT      = 0xC0;  // uint64_t inventoryWindowsOpen._Mysize (verified @ 0x6E2E00!)
    constexpr uintptr_t FG_CHAR_EDITOR         = 0x1C0; // CharacterEditWindow*
    constexpr uintptr_t FG_STATS_BEG           = 0x1C8; // CharacterStatsWindow** begin (verified @ 0x6E2E20!)
    constexpr uintptr_t FG_STATS_END           = 0x1D0; // CharacterStatsWindow** end
    constexpr uintptr_t FG_SELECTED_OBJ_HAND   = 0x2A0; // Hand selectedObject
    constexpr uintptr_t FG_SELECTED_PLAYER_HAND= 0x2C0; // Hand selectedPlayerCharacter

    // CameraClass
    constexpr uintptr_t CAM_YAW                = 0x18;  // float
    constexpr uintptr_t CAM_PITCH              = 0x1C;  // float
    constexpr uintptr_t CAM_FOLLOW_HAND        = 0x28;  // Hand
    constexpr uintptr_t CAM_CENTER_NODE        = 0x58;  // Ogre::SceneNode*
    constexpr uintptr_t CAM_ALTITUDE           = 0x60;  // float
    constexpr uintptr_t CAM_OGRE_CAMERA        = 0x68;  // Ogre::Camera*
    constexpr uintptr_t CAM_NODE               = 0x70;  // Ogre::SceneNode*
    constexpr uintptr_t CAM_IN_BUILDING        = 0x80;  // Hand isInsideBuilding
    constexpr uintptr_t CAM_FREE_MODE          = 0xBF;  // bool

    // RootObject / Character (verified against docs/ref_headers/Character.h & 1.0.68)
    constexpr uintptr_t CHAR_NAME              = 0x18;  // MsvcString (RootObject::name)
    constexpr uintptr_t CHAR_HANDLE            = 0x58;  // Hand
    constexpr uintptr_t CHAR_INSIDE_BUILDING   = 0x80;  // Hand isInsideBuilding
    constexpr uintptr_t CHAR_FACTION           = 0x10;  // Faction* (RootObject::owner)
    constexpr uintptr_t CHAR_STEALTH_MODE      = 0xD4;  // bool
    constexpr uintptr_t CHAR_PRONE_STATE       = 0xE0;  // int
    constexpr uintptr_t CHAR_WANTS_GETUP       = 0xEC;  // bool
    constexpr uintptr_t CHAR_STATE_BROADCAST   = 0x1A0; // StateBroadcastData* (*(int*) = SlaveStateEnum 0..3)
    constexpr uintptr_t CHAR_VIS_NEAR          = 0x1A8; // bool
    constexpr uintptr_t CHAR_USING_TURRET      = 0x258; // Hand isUsingTurret (32B)
    constexpr uintptr_t CHAR_GETTING_UP        = 0x278; // bool isCurrentlyGettingUp
    constexpr uintptr_t CHAR_GETTING_EATEN     = 0x279; // uint8_t isGettingEaten
    constexpr uintptr_t CHAR_IN_SOMETHING      = 0x2F8; // int UseStuffState (0=NONE, 1=IN_BED, 2=IN_PRISON)
    constexpr uintptr_t CHAR_IN_WHAT           = 0x300; // Hand inWhat (bed or cage handle)
    constexpr uintptr_t CHAR_IS_CHAINED        = 0x320; // bool isChained (shackled)
    constexpr uintptr_t CHAR_SLAVE_OWNER       = 0x328; // Hand slaveOwner
    constexpr uintptr_t CHAR_IS_CARRYING       = 0x348; // bool isCarryingSomething
    constexpr uintptr_t CHAR_CARRYING_LEFT     = 0x378; // bool isCarryingLeftSide
    constexpr uintptr_t CHAR_CARRYING_OBJ      = 0x380; // Hand carryingObject
    constexpr uintptr_t CHAR_IS_BEING_CARRIED  = 0x3D4; // bool _isBeingCarried (kidnapped/carried!)
    constexpr uintptr_t CHAR_ANIM              = 0x448; // AnimationClass*
    constexpr uintptr_t CHAR_STATS             = 0x450; // CharStats*
    constexpr uintptr_t CHAR_MEDICAL           = 0x458; // MedicalSystem (embedded!)
    constexpr uintptr_t CHAR_MOVEMENT          = 0x640; // CharMovement*
    constexpr uintptr_t CHAR_AI                = 0x650; // AI*
    constexpr uintptr_t CHAR_WEAPON_IN_HANDS   = 0x6D8; // Weapon* (CharacterHuman::weaponInHands)

    // Character / RootObjectBase vtable slots & Inventory / Faction offsets (Verified 1.0.68!)
    constexpr size_t    CHAR_VT_GET_POSITION   = 8;        // +0x40: Vec3* getPosition(this, out*)
    constexpr size_t    RO_VT_GET_TOWN         = 0x78 / 8; // +0x78: TownBase* getCurrentTownLocation()
    constexpr size_t    RO_VT_SET_FACTION      = 0xA0 / 8; // +0xA0: void setFaction(Faction*, ActivePlatoon*)
    constexpr size_t    CHAR_VT_GET_CUR_WEAPON = 0x3C0 / 8;// Weapon* getCurrentWeapon()
    constexpr uintptr_t CHAR_INVENTORY         = 0x2E8;    // Inventory*
    constexpr uintptr_t INV_ALL_ITEMS          = 0x10;     // Lektor<Item*>
    constexpr size_t    INV_VT_REMOVE_DESTROY  = 0x30 / 8; // bool removeItemAutoDestroy(Item*, int howmany)
    constexpr uintptr_t ITEM_GAMEDATA          = 0x40;     // GameData*
    constexpr uintptr_t ITEM_QUANTITY          = 0x12C;    // int
    constexpr uintptr_t GD_NAME                = 0x28;     // MsvcString
    constexpr uintptr_t FAC_OWNERSHIPS         = 0x80;     // Ownerships*
    constexpr uintptr_t FAC_NAME               = 0x1A8;    // MsvcString
    constexpr uintptr_t OWN_MONEY              = 0x88;     // int32_t Cats

    // AnimationClass
    constexpr uintptr_t ANIM_ENTITY            = 0xA8;  // Ogre::Entity*
    constexpr uintptr_t ANIM_SKELETON          = 0xB8;  // Ogre::OldSkeletonInstance*
    constexpr uintptr_t ANIM_APPEARANCE        = 0xE8;  // AppearanceHuman*
    constexpr uintptr_t ANIM_RAGDOLL_MASK      = 0x2F8; // uint32_t

    // MedicalSystem (relative to &char->medical)
    constexpr uintptr_t MED_BLOOD              = 0x70;  // float
    constexpr uintptr_t MED_LEFT_LEG           = 0x80;  // HealthPartStatus*
    constexpr uintptr_t MED_RIGHT_LEG          = 0x88;  // HealthPartStatus*
    constexpr uintptr_t MED_LEFT_ARM           = 0x90;  // HealthPartStatus*
    constexpr uintptr_t MED_RIGHT_ARM          = 0x98;  // HealthPartStatus*
    constexpr uintptr_t MED_CRIPPLED           = 0x160; // bool
    constexpr uintptr_t MED_UNCONSCIOUS        = 0x161; // bool
    constexpr uintptr_t MED_DEAD               = 0x164; // bool
    constexpr uintptr_t MED_ANATOMY            = 0x190; // Lektor<HealthPartStatus*>

    // HealthPartStatus
    constexpr uintptr_t HPS_GAMEDATA           = 0x00;  // GameData*
    constexpr uintptr_t HPS_PART_TYPE          = 0x08;  // PartTypeEnum (int)
    constexpr uintptr_t HPS_MEDICAL            = 0x10;  // MedicalSystem*
    constexpr uintptr_t HPS_CHAR               = 0x18;  // Character*
    constexpr uintptr_t HPS_SIDE               = 0x20;  // LeftRightEnum (int)
    constexpr uintptr_t HPS_ROBOT_LIMB         = 0x28;  // RobotLimbItem*
    constexpr uintptr_t HPS_HITCHANCE          = 0x38;  // float
    constexpr uintptr_t HPS_HITCHANCE_MULT     = 0x3C;  // float
    constexpr uintptr_t HPS_FLESH              = 0x40;  // float
    constexpr uintptr_t HPS_FLESH_STUN         = 0x44;  // float
    constexpr uintptr_t HPS_WEAR_DAMAGE        = 0x50;  // float
    constexpr uintptr_t HPS_MAX_HEALTH         = 0x54;  // float

    // Sword / Weapon
    constexpr uintptr_t SWORD_CUT_DAMAGE       = 0x240; // float
    constexpr uintptr_t SWORD_BLUNT_DAMAGE     = 0x244; // float

    // CharStats (verified against docs/ref_headers/CharStats.h)
    constexpr uintptr_t STATS_BONUS_ATTACK      = 0x20;  // int
    constexpr uintptr_t STATS_BONUS_UNARMED     = 0x2C;  // int
    constexpr uintptr_t STATS_BONUS_PERCEPTION  = 0x30;  // int
    constexpr uintptr_t STATS_SKILL_MULT_RANGED = 0x50;  // float
    constexpr uintptr_t STATS_STRENGTH          = 0x80;  // float
    constexpr uintptr_t STATS_DEXTERITY        = 0x88;  // float
    constexpr uintptr_t STATS_PERCEPTION       = 0x8C;  // float
    constexpr uintptr_t STATS_TOUGHNESS        = 0x90;  // float
    constexpr uintptr_t STATS_ATHLETICS        = 0x94;  // float
    constexpr uintptr_t STATS_MEDIC            = 0x98;  // float
    constexpr uintptr_t STATS_STEALTH          = 0xA4;  // float
    constexpr uintptr_t STATS_THIEVING         = 0xAC;  // float
    constexpr uintptr_t STATS_LOCKPICKING      = 0xB0;  // float
    constexpr uintptr_t STATS_ASSASSIN         = 0xB8;  // float
    constexpr uintptr_t STATS_WEAPON_SMITH     = 0xD0;  // float
    constexpr uintptr_t STATS_ARMOUR_SMITH     = 0xD4;  // float
    constexpr uintptr_t STATS_ROBOTICS         = 0xDC;  // float
    constexpr uintptr_t STATS_SCIENCE          = 0xE0;  // float
    constexpr uintptr_t STATS_DODGE            = 0xF0;  // float
    constexpr uintptr_t STATS_FRIENDLY_FIRE    = 0xF4;  // float (Precision Shooting)
    constexpr uintptr_t STATS_KATANAS          = 0xF8;  // float
    constexpr uintptr_t STATS_SABRES           = 0xFC;  // float
    constexpr uintptr_t STATS_HACKERS          = 0x100; // float
    constexpr uintptr_t STATS_BLUNT            = 0x104; // float
    constexpr uintptr_t STATS_HEAVY_WEAPONS    = 0x108; // float
    constexpr uintptr_t STATS_UNARMED          = 0x10C; // float (Martial Arts!)
    constexpr uintptr_t STATS_BOWS             = 0x110; // float
    constexpr uintptr_t STATS_POLEARMS         = 0x118; // float
    constexpr uintptr_t STATS_MELEE_ATTACK     = 0x120; // float
    constexpr uintptr_t STATS_MELEE_DEFENCE    = 0x124; // float

    // CombatClass
    constexpr uintptr_t CC_CURRENT_TECH        = 0x150; // CombatTechniqueData*
    constexpr uintptr_t CC_TECH_FINISHED       = 0x158; // bool

    // CombatTechniqueData
    constexpr uintptr_t CTD_ANIM_NAME          = 0x00;  // MsvcString
    constexpr uintptr_t CTD_ANIM_SPEED         = 0x28;  // float
    constexpr uintptr_t CTD_IS_BLOCK           = 0x2C;  // bool
    constexpr uintptr_t CTD_IS_DODGE           = 0x2D;  // bool
    constexpr uintptr_t CTD_STUMBLE_DODGE      = 0x2E;  // bool
    constexpr uintptr_t CTD_LOW_STRIKE         = 0x31;  // bool
    constexpr uintptr_t CTD_MIN_SKILL          = 0x44;  // float
    constexpr uintptr_t CTD_SKILL_TYPES        = 0x98;  // bool[0x16]
    constexpr uintptr_t CTD_IMPACT_POINTS      = 0xB0;  // Lektor<ImpactPoint>
}

} // namespace bfp
