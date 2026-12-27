#include "rpg/fp_inventory.h"
#include "camera/fp_camera.h"
#include "core/config.h"
#include "core/log.h"
#include "core/sigscan.h"
#include "engine/kenshi_api.h"
#include "engine/mygui_bridge.h"
#include "engine/offsets.h"
#include "input/input_manager.h"

#include <windows.h>
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_set>

namespace bfp {

namespace {

// ============================================================================
// Verified Steam Kenshi 1.0.68 ("Newland" x64) Inventory, Item, Cats & Shop Offsets
// Directly verified against kenshi_x64.exe (1.0.68) disassembly + KenshiLib headers.
// ============================================================================
namespace InvOff {
    // Globals (RVAs relative to kenshi_x64.exe base)
    constexpr uintptr_t RVA_INVGUI_TRADERS_HEAD = 0x2132BE8; // std::map<InventoryGUI*, InventoryTradeData>::_Myhead
    constexpr uintptr_t RVA_INVGUI_TRADERS_SIZE = 0x2132BF0; // std::map<InventoryGUI*, InventoryTradeData>::_Mysize

    // PlayerInterface & Faction & Ownerships (verified in CharacterHuman::getMoney @ 0x791660)
    constexpr uintptr_t PI_PARTICIPANT          = 0x2A0;     // Faction*
    constexpr uintptr_t FAC_OWNERSHIPS          = 0x80;      // Ownerships*
    constexpr uintptr_t FAC_NAME                = 0x1A8;     // MsvcString
    constexpr uintptr_t OWN_MONEY               = 0x88;      // int32_t Cats

    // Character & CharStats
    constexpr uintptr_t CHAR_INVENTORY          = 0x2E8;     // Inventory* (verified @ 0x5E1EE0)
    constexpr uintptr_t STATS_STRENGTH          = 0x80;      // float _strength
    constexpr uintptr_t STATS_ENCUMBRANCE_MULT  = 0x190;     // float encumbranceMult

    // RootObject / RootObjectBase (ShopTrader: trader +0xC0, inventory +0xC8; vtable getInventory +0x160)
    constexpr uintptr_t RO_OWNER_FACTION        = 0x10;      // Faction*
    constexpr uintptr_t RO_DISPLAY_NAME         = 0x18;      // MsvcString
    constexpr uintptr_t RO_GAMEDATA             = 0x40;      // GameData*
    constexpr uintptr_t GD_NAME                 = 0x28;      // GameData::name (MsvcString)
    constexpr size_t    RO_VT_GET_MONEY         = 0x1B8 / 8; // int getMoney()

    // Inventory (verified in _addToList @ 0x746BC0 & getTotalWeight @ 0x7473D0)
    constexpr uintptr_t INV_ALL_ITEMS           = 0x10;      // Lektor<Item*>
    constexpr uintptr_t INV_SECTIONS_ORDER      = 0x68;      // Lektor<InventorySection*>
    constexpr uintptr_t INV_TOTAL_WEIGHT        = 0x90;      // float

    // InventorySection (verified in autoArrange @ 0x749D30 & getTotalWeight @ 0x7473D0)
    constexpr uintptr_t SEC_NAME                = 0x08;      // MsvcString
    constexpr uintptr_t SEC_ITEMS_BEGIN         = 0x40;      // SectionItem* begin
    constexpr uintptr_t SEC_ITEMS_END           = 0x48;      // SectionItem* end
    constexpr uintptr_t SEC_IS_EQUIP            = 0xB4;      // bool
    constexpr uintptr_t SEC_ENABLED             = 0xD0;      // bool

    // InventoryItemBase (verified in getItemWeight @ 0xD2130 & getValueAll @ 0x7915B0)
    constexpr uintptr_t ITEM_MANUF_DATA         = 0xC0;      // GameData*
    constexpr uintptr_t ITEM_MAT_DATA           = 0xC8;      // GameData*
    constexpr uintptr_t ITEM_SECTION_STR        = 0xE8;      // MsvcString
    constexpr uintptr_t ITEM_SLOT_TYPE          = 0x110;     // AttachSlot (int)
    constexpr uintptr_t ITEM_CHARGES_MAX        = 0x114;     // float
    constexpr uintptr_t ITEM_CHARGES_LEFT       = 0x118;     // float
    constexpr uintptr_t ITEM_QUALITY            = 0x11C;     // float
    constexpr uintptr_t ITEM_WEIGHT             = 0x120;     // float
    constexpr uintptr_t ITEM_FUNCTION           = 0x124;     // ItemFunction (int)
    constexpr uintptr_t ITEM_IS_TRADE           = 0x128;     // bool
    constexpr uintptr_t ITEM_IS_EQUIPPED        = 0x129;     // bool
    constexpr uintptr_t ITEM_IS_UNIQUE          = 0x12A;     // bool
    constexpr uintptr_t ITEM_QUANTITY           = 0x12C;     // int
    constexpr uintptr_t ITEM_WIDTH              = 0x130;     // int
    constexpr uintptr_t ITEM_HEIGHT             = 0x134;     // int
    constexpr uintptr_t ITEM_OBJECT_TYPE        = 0x13C;     // itemType (int)

    // Item virtual table slots (verified @ Item/Sword/Armour vtables in 1.0.68)
    constexpr size_t    ITEM_VT_WEIGHT_ALL      = 0x250 / 8; // float getItemWeight()
    constexpr size_t    ITEM_VT_VALUE_SINGLE    = 0x288 / 8; // int getValueSingle(bool isPlayer)
    constexpr size_t    ITEM_VT_VALUE_ALL       = 0x290 / 8; // int getValueAll(bool isPlayer)
    constexpr size_t    ITEM_VT_IS_GEAR         = 0x2C0 / 8; // Gear* isGear()
    constexpr size_t    ITEM_VT_IS_CROSSBOW     = 0x2D8 / 8; // Crossbow* isCrossbow()
    constexpr size_t    ITEM_VT_IS_ARMOUR       = 0x2E0 / 8; // Armour* isArmour()
    constexpr size_t    ITEM_VT_IS_WEAPON       = 0x2E8 / 8; // Weapon* isWeapon()
    constexpr size_t    WEAP_VT_IS_SWORD        = 0x370 / 8; // Sword* Weapon::isSword()

    // ContainerItem (Backpack) — verified @ ContainerItem::getInventory 0x76BE60
    constexpr uintptr_t CONT_ATHLETICS_MULT     = 0x238;     // float
    constexpr uintptr_t CONT_WEIGHT_MULT        = 0x23C;     // float
    constexpr uintptr_t CONT_COMBAT_SPEED_MULT  = 0x240;     // float
    constexpr uintptr_t CONT_COMBAT_SKILL_BONUS = 0x244;     // int
    constexpr uintptr_t CONT_STEALTH_MULT       = 0x248;     // float
    constexpr uintptr_t CONT_INVENTORY          = 0x290;     // Inventory*

    // Gear (verified @ Sword/Armour::getValueSingle)
    constexpr uintptr_t GEAR_VALUE              = 0x1F0;     // int
    constexpr uintptr_t GEAR_CRAFTER            = 0x1F8;     // MsvcString
    constexpr uintptr_t GEAR_LEVEL_0_100        = 0x224;     // int

    // Weapon & Sword
    constexpr uintptr_t WEAP_BLEED              = 0x228;     // float
    constexpr uintptr_t WEAP_MOD_ATTACK         = 0x22C;     // int
    constexpr uintptr_t WEAP_COMBAT_WEIGHT      = 0x230;     // float
    constexpr uintptr_t WEAP_CATEGORY           = 0x234;     // WeaponCategory (int)
    constexpr uintptr_t SWORD_CUT               = 0x240;     // float
    constexpr uintptr_t SWORD_BLUNT             = 0x244;     // float
    constexpr uintptr_t SWORD_MIN_CUT           = 0x248;     // float
    constexpr uintptr_t SWORD_MOD_DEFENCE       = 0x24C;     // int
    constexpr uintptr_t SWORD_MOD_INDOORS       = 0x250;     // int

    // Armour
    constexpr uintptr_t ARM_CUT_RES             = 0x228;     // float
    constexpr uintptr_t ARM_BLUNT_RES           = 0x22C;     // float
    constexpr uintptr_t ARM_PIERCE_RES          = 0x230;     // float
    constexpr uintptr_t ARM_MIN_CUT_RES         = 0x234;     // float
    constexpr uintptr_t ARM_CUT_TO_STUN         = 0x238;     // float
    constexpr uintptr_t ARM_MAT_TYPE            = 0x23C;     // ArmourType (int)
    constexpr uintptr_t ARM_CLASS_ENUM          = 0x240;     // ArmourClass (int)
    constexpr uintptr_t ARM_ATHLETICS_MULT      = 0x248;     // float
    constexpr uintptr_t ARM_ATTK_BONUS          = 0x24C;     // int
    constexpr uintptr_t ARM_DEF_BONUS           = 0x250;     // int
    constexpr uintptr_t ARM_PERC_BONUS          = 0x254;     // int
    constexpr uintptr_t ARM_COMBAT_SPD_MULT     = 0x258;     // float
    constexpr uintptr_t ARM_STEALTH_MULT        = 0x25C;     // float
    constexpr uintptr_t ARM_DODGE_MULT          = 0x26C;     // float
    constexpr uintptr_t ARM_UNARMED_BONUS       = 0x270;     // int
    constexpr uintptr_t ARM_WEATHER_PROT        = 0x278;     // float

    // InventoryGUI & std::map<InventoryGUI*, InventoryTradeData> node (verified @ 0x70E2D0)
    constexpr size_t    INVGUI_VT_GET_INV       = 0x70 / 8;  // Inventory* getInventory()
    constexpr size_t    INVGUI_VT_GET_CB_CHAR   = 0x78 / 8;  // Character* getCallbackCharacter()
    constexpr size_t    INVGUI_VT_GET_CB_OBJ    = 0x80 / 8;  // RootObject* getCallbackObject()

    constexpr uintptr_t MAP_NODE_LEFT           = 0x00;
    constexpr uintptr_t MAP_NODE_PARENT         = 0x08;
    constexpr uintptr_t MAP_NODE_RIGHT          = 0x10;
    constexpr uintptr_t MAP_NODE_KEY_INVGUI     = 0x18;      // InventoryGUI*
    constexpr uintptr_t MAP_NODE_VAL_PAYMENT    = 0x28;      // InventoryTradeData::paymentRequired (bool)
    constexpr uintptr_t MAP_NODE_VAL_ISPLAYER   = 0x2A;      // InventoryTradeData::isPlayer (bool)
    constexpr uintptr_t MAP_NODE_ISNIL          = 0x51;      // bool _Isnil
}

struct SectionItemRaw {
    void*    item;
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
};
static_assert(sizeof(SectionItemRaw) == 16, "InventorySection::SectionItem must be 16 bytes");

// MyGUI minimal dynamic symbol bindings (self-contained so we never edit mygui_bridge.h)
struct LocalMyGui {
    using FnGetGui       = void* (*)();
    using FnGetChildCnt  = size_t (*)(void*);
    using FnGetChildAt   = void* (*)(void*, size_t);
    using FnGetName      = const MsvcString* (*)(void*);
    using FnGetVisible   = bool (*)(void*);

    bool          resolved = false;
    FnGetGui      getGui = nullptr;
    FnGetChildCnt getChildCnt = nullptr;
    FnGetChildAt  getChildAt = nullptr;
    FnGetName     getName = nullptr;
    FnGetVisible  getVisible = nullptr;

    bool EnsureInit() {
        if (resolved) return (getGui && getChildCnt && getChildAt && getName && getVisible);
        HMODULE mod = GetModuleHandleA("MyGUIEngine_x64.dll");
        if (!mod) return false;
        getGui      = reinterpret_cast<FnGetGui>(GetProcAddress(mod, "?getInstancePtr@?$Singleton@VGui@MyGUI@@@MyGUI@@SAPEAVGui@2@XZ"));
        getChildCnt = reinterpret_cast<FnGetChildCnt>(GetProcAddress(mod, "?getChildCount@Widget@MyGUI@@QEAA_KXZ"));
        getChildAt  = reinterpret_cast<FnGetChildAt>(GetProcAddress(mod, "?getChildAt@Widget@MyGUI@@QEAAPEAV12@_K@Z"));
        getName     = reinterpret_cast<FnGetName>(GetProcAddress(mod, "?getName@Widget@MyGUI@@QEBAAEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@XZ"));
        getVisible  = reinterpret_cast<FnGetVisible>(GetProcAddress(mod, "?getVisible@Widget@MyGUI@@QEBA_NXZ"));
        resolved = true;
        return (getGui && getChildCnt && getChildAt && getName && getVisible);
    }
};

LocalMyGui  g_localMg;
FPInventory g_fpInv;
bool        s_prevFastNativeOpen = false;

// Validate that an object's vtable lies inside kenshi_x64.exe before invoking any virtual method
inline bool HasValidGameVTable(const void* obj, void*** outVtbl = nullptr) {
    if (!IsValidPtr(obj)) return false;
    void** vtbl = ReadField<void**>(obj, 0, nullptr);
    if (!IsValidPtr(vtbl)) return false;
    uintptr_t base = GetGameBase();
    uintptr_t va = reinterpret_cast<uintptr_t>(vtbl);
    if (base != 0 && (va < base || va >= base + 0x2600000ULL)) {
        return false;
    }
    if (outVtbl) *outVtbl = vtbl;
    return true;
}

inline std::string ReadMsvcStringSafe(const void* base, uintptr_t offset) {
    if (!IsValidPtr(base)) return {};
    const auto* s = reinterpret_cast<const MsvcString*>(
        reinterpret_cast<const uint8_t*>(base) + offset);
    if (s->size == 0 || s->size > 256 || s->capacity > 4096 || s->size > s->capacity) {
        return {};
    }
    const char* src = nullptr;
    if (s->capacity >= 16) {
        if (!IsValidPtr(s->ptr)) return {};
        src = s->ptr;
    } else {
        src = s->buf;
    }
    std::string out;
    out.reserve(static_cast<size_t>(s->size));
    for (uint64_t i = 0; i < s->size; ++i) {
        unsigned char c = static_cast<unsigned char>(src[i]);
        if (c == 0) break;
        if (c >= 0x20 && c < 0x7F) out.push_back(static_cast<char>(c));
    }
    return out;
}

inline float SafeFloat(float v, float fallback = 0.0f, float minV = -1e6f, float maxV = 1e6f) {
    return (std::isfinite(v) && v >= minV && v <= maxV) ? v : fallback;
}

std::string ToLowerCopy(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

std::string FormatCats(int cats) {
    bool neg = cats < 0;
    long long v = neg ? -static_cast<long long>(cats) : static_cast<long long>(cats);
    std::string raw = std::to_string(v);
    std::string out;
    int count = 0;
    for (int i = static_cast<int>(raw.size()) - 1; i >= 0; --i) {
        if (count > 0 && (count % 3) == 0) out.push_back(',');
        out.push_back(raw[static_cast<size_t>(i)]);
        ++count;
    }
    if (neg) out.push_back('-');
    std::reverse(out.begin(), out.end());
    return "c. " + out;
}

const char* WeaponCategoryName(int cat) {
    switch (cat) {
        case 0: return "Katana";
        case 1: return "Sabre";
        case 2: return "Blunt";
        case 3: return "Heavy Weapon";
        case 4: return "Hacker";
        case 5: return "Unarmed";
        case 6: return "Crossbow";
        case 7: return "Turret";
        case 8: return "Polearm";
        default: return "Weapon";
    }
}

const char* ArmourClassName(int cls) {
    switch (cls) {
        case 0: return "Cloth";
        case 1: return "Light Armour";
        case 2: return "Medium Armour";
        case 3: return "Heavy Armour";
        default: return "Armour";
    }
}

const char* ArmourMaterialName(int mat) {
    switch (mat) {
        case 0: return "Cloth";
        case 1: return "Leather";
        case 2: return "Chain";
        case 3: return "Plate";
        default: return "Unknown";
    }
}

const char* ItemFunctionName(int fn) {
    switch (fn) {
        case 1:  return "First Aid";
        case 2:  return "Splint Kit";
        case 3:  return "Food";
        case 4:  return "Backpack";
        case 5:  return "Weapon";
        case 6:  return "Clothing / Armour";
        case 8:  return "Narcotic";
        case 9:  return "Tool";
        case 11: return "Blueprint";
        case 12: return "Skeleton Repair";
        case 13: return "Book / Research";
        case 14: return "Currency";
        case 15: return "Animal Food";
        case 16: return "Crossbow Bolts";
        case 17: return "Severed Limb";
        default: return "Item";
    }
}

std::string PrettySectionLabel(const std::string& sec, bool inBag, bool isShop) {
    if (isShop) return "Shop Stock";
    if (inBag)  return "Backpack";
    if (sec == "back")            return "Weapon I";
    if (sec == "hip")             return "Weapon II";
    if (sec == "head")            return "Head";
    if (sec == "armour")          return "Armour";
    if (sec == "shirt")           return "Shirt";
    if (sec == "legs")            return "Legs";
    if (sec == "boots")           return "Boots";
    if (sec == "belt")            return "Belt";
    if (sec == "backpack_attach") return "Pack Slot";
    if (sec == "main")            return "Inventory";
    if (sec == "backpack_content")return "Container";
    return sec.empty() ? "Pack" : sec;
}

int SectionSortRank(const FPItemSnapshot& it) {
    if (it.sectionName == "back")            return 1;
    if (it.sectionName == "hip")             return 2;
    if (it.sectionName == "head")            return 3;
    if (it.sectionName == "armour")          return 4;
    if (it.sectionName == "shirt")           return 5;
    if (it.sectionName == "legs")            return 6;
    if (it.sectionName == "boots")           return 7;
    if (it.sectionName == "belt")            return 8;
    if (it.sectionName == "backpack_attach") return 9;
    if (!it.inBackpack)                      return 20;
    return 30;
}

ImVec4 QualityColor(const FPItemSnapshot& it) {
    if (it.isGear && it.level0to100 > 0) {
        if (it.level0to100 >= 90) return ImVec4(1.00f, 0.82f, 0.25f, 1.0f); // Meitou / Masterwork
        if (it.level0to100 >= 70) return ImVec4(0.45f, 0.86f, 0.98f, 1.0f); // Edge / Specialist
        if (it.level0to100 >= 50) return ImVec4(0.50f, 0.88f, 0.52f, 1.0f); // Catun / High
        if (it.level0to100 >= 30) return ImVec4(0.93f, 0.88f, 0.78f, 1.0f); // Standard
        return ImVec4(0.76f, 0.52f, 0.40f, 1.0f);                           // Shoddy / Rusted
    }
    if (it.category == FPItemCategory::Medical) return ImVec4(0.50f, 0.92f, 0.64f, 1.0f);
    if (it.category == FPItemCategory::Food)    return ImVec4(0.96f, 0.76f, 0.42f, 1.0f);
    if (it.isContainer)                         return ImVec4(0.84f, 0.70f, 0.45f, 1.0f);
    return ImVec4(0.92f, 0.87f, 0.77f, 1.0f);
}

ImVec4 LimbBarColor(float frac, bool robotic) {
    if (frac <= 0.0f) return ImVec4(0.55f, 0.14f, 0.14f, 1.0f);
    if (frac < 0.35f) return ImVec4(0.88f, 0.24f, 0.20f, 1.0f);
    if (frac < 0.70f) return ImVec4(0.90f, 0.68f, 0.20f, 1.0f);
    if (robotic)      return ImVec4(0.32f, 0.78f, 0.92f, 1.0f);
    return ImVec4(0.34f, 0.78f, 0.42f, 1.0f);
}

// Safely read Player Cats via PlayerInterface -> Faction(participant) -> Ownerships -> money
int ReadPlayerCatsSafe() {
    void* pi = GetKenshi().GetPlayerInterface();
    if (!IsValidPtr(pi)) return 0;
    void* fac = ReadField<void*>(pi, InvOff::PI_PARTICIPANT, nullptr);
    if (!IsValidPtr(fac)) return 0;
    void* own = ReadField<void*>(fac, InvOff::FAC_OWNERSHIPS, nullptr);
    if (!IsValidPtr(own)) return 0;
    int cats = ReadField<int>(own, InvOff::OWN_MONEY, 0);
    return (cats >= -100000000 && cats <= 2000000000) ? cats : 0;
}

// Safely query RootObject::getMoney() via validated vtable
int ReadObjectMoneySafe(void* rootObj) {
    void** vtbl = nullptr;
    if (!HasValidGameVTable(rootObj, &vtbl)) return 0;
    using FnGetMoney = int (*)(const void*);
    auto fn = reinterpret_cast<FnGetMoney>(vtbl[InvOff::RO_VT_GET_MONEY]);
    if (!IsValidPtr(reinterpret_cast<void*>(fn))) return 0;
    int m = fn(rootObj);
    return (m >= 0 && m <= 2000000000) ? m : 0;
}

// Safely populate an FPItemSnapshot from a live Kenshi Item*
bool ReadItemSnapshot(void* itemPtr, const std::string& fallbackSec, bool inBackpack, bool isFromShop, FPItemSnapshot& out) {
    void** vtbl = nullptr;
    if (!HasValidGameVTable(itemPtr, &vtbl)) return false;

    out = FPItemSnapshot{};
    out.itemId = reinterpret_cast<uintptr_t>(itemPtr);
    out.inBackpack = inBackpack;
    out.isFromShop = isFromShop;

    // Name: prefer RootObjectBase::displayName (+0x18), fallback to GameData::name (+0x40 -> +0x28)
    out.name = ReadMsvcStringSafe(itemPtr, InvOff::RO_DISPLAY_NAME);
    if (out.name.empty()) {
        void* gd = ReadField<void*>(itemPtr, InvOff::RO_GAMEDATA, nullptr);
        out.name = ReadMsvcStringSafe(gd, InvOff::GD_NAME);
    }
    if (out.name.empty()) {
        out.name = "Unknown Item";
    }

    // Section & attach slot
    std::string itemSec = ReadMsvcStringSafe(itemPtr, InvOff::ITEM_SECTION_STR);
    out.sectionName = !fallbackSec.empty() ? fallbackSec : itemSec;
    out.rawAttachSlot   = ReadField<int>(itemPtr, InvOff::ITEM_SLOT_TYPE, 7);
    out.rawItemFunction = ReadField<int>(itemPtr, InvOff::ITEM_FUNCTION, 0);
    out.rawObjectType   = ReadField<int>(itemPtr, InvOff::ITEM_OBJECT_TYPE, 4);

    out.chargesMax  = SafeFloat(ReadField<float>(itemPtr, InvOff::ITEM_CHARGES_MAX, 0.0f), 0.0f, 0.0f, 100000.0f);
    out.chargesLeft = SafeFloat(ReadField<float>(itemPtr, InvOff::ITEM_CHARGES_LEFT, 0.0f), 0.0f, 0.0f, 100000.0f);
    out.quality     = SafeFloat(ReadField<float>(itemPtr, InvOff::ITEM_QUALITY, 0.0f), 0.0f, 0.0f, 1000.0f);
    out.weightSingle = SafeFloat(ReadField<float>(itemPtr, InvOff::ITEM_WEIGHT, 0.0f), 0.0f, 0.0f, 10000.0f);
    out.isTradeItem = ReadField<uint8_t>(itemPtr, InvOff::ITEM_IS_TRADE, 0) != 0;
    out.isEquipped  = ReadField<uint8_t>(itemPtr, InvOff::ITEM_IS_EQUIPPED, 0) != 0;
    out.isUnique    = ReadField<uint8_t>(itemPtr, InvOff::ITEM_IS_UNIQUE, 0) != 0;

    int qty = ReadField<int>(itemPtr, InvOff::ITEM_QUANTITY, 1);
    out.quantity = (qty >= 1 && qty <= 99999) ? qty : 1;
    out.gridW = std::clamp(ReadField<int>(itemPtr, InvOff::ITEM_WIDTH, 1), 1, 20);
    out.gridH = std::clamp(ReadField<int>(itemPtr, InvOff::ITEM_HEIGHT, 1), 1, 20);

    // Manufacturer / Material grade names
    void* manuf = ReadField<void*>(itemPtr, InvOff::ITEM_MANUF_DATA, nullptr);
    void* mat   = ReadField<void*>(itemPtr, InvOff::ITEM_MAT_DATA, nullptr);
    std::string manufName = ReadMsvcStringSafe(manuf, InvOff::GD_NAME);
    std::string matName   = ReadMsvcStringSafe(mat, InvOff::GD_NAME);
    if (!manufName.empty() && !matName.empty() && manufName != matName) {
        out.gradeLabel = manufName + " / " + matName;
    } else if (!manufName.empty()) {
        out.gradeLabel = manufName;
    } else if (!matName.empty()) {
        out.gradeLabel = matName;
    }

    // Query dynamic RTTI-free virtual type probes (validated against kenshi_x64.exe vtable)
    using FnPtrProbe  = void* (*)(void*);
    using FnValProbe  = int   (*)(const void*, bool);
    using FnWtProbe   = float (*)(const void*);

    auto callPtr = [&](size_t slot) -> void* {
        auto fn = reinterpret_cast<FnPtrProbe>(vtbl[slot]);
        return IsValidPtr(reinterpret_cast<void*>(fn)) ? fn(itemPtr) : nullptr;
    };

    void* gearPtr  = callPtr(InvOff::ITEM_VT_IS_GEAR);
    void* weapPtr  = callPtr(InvOff::ITEM_VT_IS_WEAPON);
    void* xbowPtr  = callPtr(InvOff::ITEM_VT_IS_CROSSBOW);
    void* armPtr   = callPtr(InvOff::ITEM_VT_IS_ARMOUR);

    out.isGear     = IsValidPtr(gearPtr);
    out.isWeapon   = IsValidPtr(weapPtr);
    out.isCrossbow = IsValidPtr(xbowPtr);
    out.isArmour   = IsValidPtr(armPtr);
    out.isContainer = (out.rawObjectType == 46 /* CONTAINER */ || out.rawItemFunction == 4 /* ITEM_CONTAINER */);

    // Total weight via virtual getItemWeight()
    auto fnWtAll = reinterpret_cast<FnWtProbe>(vtbl[InvOff::ITEM_VT_WEIGHT_ALL]);
    if (IsValidPtr(reinterpret_cast<void*>(fnWtAll))) {
        out.weightTotal = SafeFloat(fnWtAll(itemPtr), out.weightSingle * out.quantity, 0.0f, 100000.0f);
    } else {
        out.weightTotal = out.weightSingle * static_cast<float>(out.quantity);
    }

    // Live Cats value via virtual getValueSingle(bool isPlayer) / getValueAll(bool isPlayer)
    auto fnValSingle = reinterpret_cast<FnValProbe>(vtbl[InvOff::ITEM_VT_VALUE_SINGLE]);
    auto fnValAll    = reinterpret_cast<FnValProbe>(vtbl[InvOff::ITEM_VT_VALUE_ALL]);
    if (IsValidPtr(reinterpret_cast<void*>(fnValSingle))) {
        int vSell = fnValSingle(itemPtr, true);
        int vBuy  = fnValSingle(itemPtr, false);
        out.valueSingle    = (vSell >= 0 && vSell < 100000000) ? vSell : 0;
        out.buyValueSingle = (vBuy  >= 0 && vBuy  < 100000000) ? vBuy  : out.valueSingle;
    }
    if (IsValidPtr(reinterpret_cast<void*>(fnValAll))) {
        int vAll = fnValAll(itemPtr, !isFromShop);
        out.valueTotal = (vAll >= 0 && vAll < 100000000) ? vAll : (out.valueSingle * out.quantity);
    } else {
        out.valueTotal = (isFromShop ? out.buyValueSingle : out.valueSingle) * out.quantity;
    }

    // Gear details
    if (out.isGear) {
        out.crafter     = ReadMsvcStringSafe(gearPtr, InvOff::GEAR_CRAFTER);
        out.level0to100 = std::clamp(ReadField<int>(gearPtr, InvOff::GEAR_LEVEL_0_100, 0), 0, 100);
        if (out.valueSingle == 0) {
            int gv = ReadField<int>(gearPtr, InvOff::GEAR_VALUE, 0);
            if (gv > 0 && gv < 100000000) {
                out.valueSingle = gv;
                out.buyValueSingle = gv;
                out.valueTotal = gv * out.quantity;
            }
        }
    }

    // Weapon / Sword details
    if (out.isWeapon) {
        out.bleedDamage    = SafeFloat(ReadField<float>(weapPtr, InvOff::WEAP_BLEED, 0.0f), 0.0f, 0.0f, 100.0f);
        out.modAttack      = std::clamp(ReadField<int>(weapPtr, InvOff::WEAP_MOD_ATTACK, 0), -100, 100);
        out.combatWeight   = SafeFloat(ReadField<float>(weapPtr, InvOff::WEAP_COMBAT_WEIGHT, 0.0f), 0.0f, 0.0f, 500.0f);
        out.weaponCategory = ReadField<int>(weapPtr, InvOff::WEAP_CATEGORY, 5);

        if (!out.isCrossbow) {
            void* swordPtr = callPtr(InvOff::WEAP_VT_IS_SWORD);
            if (IsValidPtr(swordPtr)) {
                out.cutDamage    = SafeFloat(ReadField<float>(swordPtr, InvOff::SWORD_CUT, 0.0f), 0.0f, 0.0f, 500.0f);
                out.bluntDamage  = SafeFloat(ReadField<float>(swordPtr, InvOff::SWORD_BLUNT, 0.0f), 0.0f, 0.0f, 500.0f);
                out.minCutDamage = SafeFloat(ReadField<float>(swordPtr, InvOff::SWORD_MIN_CUT, 0.0f), 0.0f, 0.0f, 500.0f);
                out.modDefence   = std::clamp(ReadField<int>(swordPtr, InvOff::SWORD_MOD_DEFENCE, 0), -100, 100);
                out.modIndoors   = std::clamp(ReadField<int>(swordPtr, InvOff::SWORD_MOD_INDOORS, 0), -100, 100);
            }
        }
    }

    // Armour details
    if (out.isArmour) {
        out.cutResist             = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_CUT_RES, 0.0f), 0.0f, 0.0f, 200.0f);
        out.bluntResist           = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_BLUNT_RES, 0.0f), 0.0f, 0.0f, 200.0f);
        out.pierceResist          = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_PIERCE_RES, 0.0f), 0.0f, 0.0f, 200.0f);
        out.minCutResist          = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_MIN_CUT_RES, 0.0f), 0.0f, 0.0f, 200.0f);
        out.cutToStun             = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_CUT_TO_STUN, 0.0f), 0.0f, 0.0f, 200.0f);
        out.armourMaterial        = ReadField<int>(armPtr, InvOff::ARM_MAT_TYPE, 0);
        out.armourClass           = ReadField<int>(armPtr, InvOff::ARM_CLASS_ENUM, 0);
        out.athleticsMult         = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_ATHLETICS_MULT, 1.0f), 1.0f, 0.0f, 5.0f);
        out.armourAttackBonus     = std::clamp(ReadField<int>(armPtr, InvOff::ARM_ATTK_BONUS, 0), -100, 100);
        out.armourDefBonus        = std::clamp(ReadField<int>(armPtr, InvOff::ARM_DEF_BONUS, 0), -100, 100);
        out.armourPerceptionBonus = std::clamp(ReadField<int>(armPtr, InvOff::ARM_PERC_BONUS, 0), -100, 100);
        out.combatSpeedMult       = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_COMBAT_SPD_MULT, 1.0f), 1.0f, 0.0f, 5.0f);
        out.stealthMult           = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_STEALTH_MULT, 1.0f), 1.0f, 0.0f, 5.0f);
        out.dodgeMult             = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_DODGE_MULT, 1.0f), 1.0f, 0.0f, 5.0f);
        out.armourUnarmedBonus    = std::clamp(ReadField<int>(armPtr, InvOff::ARM_UNARMED_BONUS, 0), -100, 100);
        out.weatherProtection     = SafeFloat(ReadField<float>(armPtr, InvOff::ARM_WEATHER_PROT, 0.0f), 0.0f, 0.0f, 2.0f);
    }

    // Container / Backpack details
    if (out.isContainer) {
        out.athleticsMult     = SafeFloat(ReadField<float>(itemPtr, InvOff::CONT_ATHLETICS_MULT, 1.0f), 1.0f, 0.0f, 5.0f);
        out.bagWeightMult     = SafeFloat(ReadField<float>(itemPtr, InvOff::CONT_WEIGHT_MULT, 1.0f), 1.0f, 0.0f, 5.0f);
        out.combatSpeedMult   = SafeFloat(ReadField<float>(itemPtr, InvOff::CONT_COMBAT_SPEED_MULT, 1.0f), 1.0f, 0.0f, 5.0f);
        out.armourAttackBonus = std::clamp(ReadField<int>(itemPtr, InvOff::CONT_COMBAT_SKILL_BONUS, 0), -100, 100);
        out.stealthMult       = SafeFloat(ReadField<float>(itemPtr, InvOff::CONT_STEALTH_MULT, 1.0f), 1.0f, 0.0f, 5.0f);
        void* bagInv = ReadField<void*>(itemPtr, InvOff::CONT_INVENTORY, nullptr);
        if (IsValidPtr(bagInv)) {
            out.bagContentsWeight = SafeFloat(ReadField<float>(bagInv, InvOff::INV_TOTAL_WEIGHT, 0.0f), 0.0f, 0.0f, 100000.0f);
        }
    }

    // Classify into RPG filter category + readable type label
    if (out.isWeapon || out.isCrossbow || out.rawItemFunction == 5 /* ITEM_WEAPON */ || out.rawItemFunction == 16 /* ITEM_AMMO */) {
        out.category = FPItemCategory::Weapons;
        if (out.isCrossbow)                    out.typeLabel = "Crossbow";
        else if (out.rawItemFunction == 16)    out.typeLabel = "Crossbow Bolts";
        else                                   out.typeLabel = WeaponCategoryName(out.weaponCategory);
    } else if (out.isArmour || out.rawItemFunction == 6 /* ITEM_CLOTHING */) {
        out.category = FPItemCategory::Armour;
        out.typeLabel = ArmourClassName(out.armourClass);
    } else if (out.rawItemFunction == 1 /* FIRSTAID */ || out.rawItemFunction == 2 /* MEDRIGGING */ ||
               out.rawItemFunction == 12 /* ROBOTREPAIR */ || out.rawObjectType == 111 /* LIMB_REPLACEMENT */) {
        out.category = FPItemCategory::Medical;
        out.typeLabel = (out.rawObjectType == 111) ? "Robotic Limb" : ItemFunctionName(out.rawItemFunction);
    } else if (out.rawItemFunction == 3 /* FOOD */ || out.rawItemFunction == 15 /* FOOD_RESTRICTED */) {
        out.category = FPItemCategory::Food;
        out.typeLabel = ItemFunctionName(out.rawItemFunction);
    } else {
        out.category = FPItemCategory::Misc;
        out.typeLabel = out.isContainer ? "Backpack" : ItemFunctionName(out.rawItemFunction);
    }

    // Mark equipped status accurately for character equip slots
    if (!inBackpack && !isFromShop &&
        (out.sectionName == "back" || out.sectionName == "hip" || out.sectionName == "head" ||
         out.sectionName == "armour" || out.sectionName == "shirt" || out.sectionName == "legs" ||
         out.sectionName == "boots" || out.sectionName == "belt" || out.sectionName == "backpack_attach")) {
        out.isEquipped = true;
    }

    out.slotLabel = PrettySectionLabel(out.sectionName, inBackpack, isFromShop);
    return true;
}

// Safely collect all items from an Inventory* (walking sections first for exact slot names,
// then recursively descending into equipped ContainerItem backpacks, plus _allItems fallback).
void CollectInventoryItems(
    void* invPtr,
    bool inBackpack,
    bool isFromShop,
    std::vector<FPItemSnapshot>& outItems,
    std::unordered_set<uintptr_t>& seen,
    FPInventorySnapshot* ownerMeta = nullptr)
{
    if (!IsValidPtr(invPtr)) return;

    // 1. Walk Inventory::sectionsInSearchOrder (+0x68)
    auto* secList = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(invPtr) + InvOff::INV_SECTIONS_ORDER);
    if (IsValidPtr(secList) && IsValidPtr(secList->stuff) && secList->count > 0 && secList->count <= 64) {
        for (uint32_t s = 0; s < secList->count; ++s) {
            void* sec = secList->stuff[s];
            if (!IsValidPtr(sec)) continue;
            if (ReadField<uint8_t>(sec, InvOff::SEC_ENABLED, 1) == 0) continue;

            std::string secName = ReadMsvcStringSafe(sec, InvOff::SEC_NAME);
            bool isEquipSec = ReadField<uint8_t>(sec, InvOff::SEC_IS_EQUIP, 0) != 0;

            const auto* beg = ReadField<const SectionItemRaw*>(sec, InvOff::SEC_ITEMS_BEGIN, nullptr);
            const auto* end = ReadField<const SectionItemRaw*>(sec, InvOff::SEC_ITEMS_END, nullptr);
            if (!IsValidPtr(beg) || !IsValidPtr(end) || end < beg) continue;

            size_t nItems = static_cast<size_t>(end - beg);
            if (nItems > 512) nItems = 512;

            for (size_t i = 0; i < nItems; ++i) {
                void* itemPtr = beg[i].item;
                if (!IsValidPtr(itemPtr)) continue;
                uintptr_t key = reinterpret_cast<uintptr_t>(itemPtr);
                if (!seen.insert(key).second) continue;

                FPItemSnapshot snap;
                if (ReadItemSnapshot(itemPtr, secName, inBackpack, isFromShop, snap)) {
                    if (isEquipSec && !inBackpack && !isFromShop) snap.isEquipped = true;

                    // If this item is an equipped backpack (ContainerItem), also collect its contents!
                    if (!inBackpack && snap.isContainer) {
                        void* bagInv = ReadField<void*>(itemPtr, InvOff::CONT_INVENTORY, nullptr);
                        if (IsValidPtr(bagInv)) {
                            size_t before = outItems.size();
                            if (ownerMeta && secName == "backpack_attach") {
                                ownerMeta->hasBackpack = true;
                                ownerMeta->backpackName = snap.name;
                            }
                            outItems.push_back(snap);
                            size_t bagSnapIdx = before;
                            CollectInventoryItems(bagInv, true, isFromShop, outItems, seen, nullptr);
                            outItems[bagSnapIdx].bagItemCount = static_cast<int>(outItems.size() - bagSnapIdx - 1);
                            continue;
                        }
                    }

                    outItems.push_back(std::move(snap));
                }
            }
        }
    }

    // 2. Fallback sweep over Inventory::_allItems (+0x10) so no item is ever missed
    auto* allItems = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(invPtr) + InvOff::INV_ALL_ITEMS);
    if (IsValidPtr(allItems) && IsValidPtr(allItems->stuff) && allItems->count > 0 && allItems->count <= 1024) {
        for (uint32_t i = 0; i < allItems->count; ++i) {
            void* itemPtr = allItems->stuff[i];
            if (!IsValidPtr(itemPtr)) continue;
            uintptr_t key = reinterpret_cast<uintptr_t>(itemPtr);
            if (!seen.insert(key).second) continue;

            FPItemSnapshot snap;
            if (ReadItemSnapshot(itemPtr, "", inBackpack, isFromShop, snap)) {
                outItems.push_back(std::move(snap));
            }
        }
    }
}

// Walk MSVC 2010 std::map<InventoryGUI*, InventoryTradeData> safely (capped at 32 nodes)
struct ActiveTradePartner {
    void* invGui = nullptr;
    void* callbackObj = nullptr;
    void* callbackChar = nullptr;
    void* inventory = nullptr;
    bool  paymentRequired = false;
    bool  isPlayer = false;
};

std::vector<ActiveTradePartner> ReadActiveTradePartnersSafe() {
    std::vector<ActiveTradePartner> out;
    uintptr_t base = GetGameBase();
    if (!base) return out;

    uint64_t mapSize = ReadField<uint64_t>(reinterpret_cast<void*>(base), InvOff::RVA_INVGUI_TRADERS_SIZE, 0);
    if (mapSize == 0 || mapSize > 32) return out;

    void* head = ReadField<void*>(reinterpret_cast<void*>(base), InvOff::RVA_INVGUI_TRADERS_HEAD, nullptr);
    if (!IsValidPtr(head)) return out;

    // MSVC 2010 _Tree: head->_Left is leftmost node; head->_Isnil == 1
    void* node = ReadField<void*>(head, InvOff::MAP_NODE_LEFT, nullptr);
    int safetySteps = 0;

    while (IsValidPtr(node) && node != head && safetySteps < 64) {
        ++safetySteps;
        if (ReadField<uint8_t>(node, InvOff::MAP_NODE_ISNIL, 1) != 0) break;

        void* invGui = ReadField<void*>(node, InvOff::MAP_NODE_KEY_INVGUI, nullptr);
        if (IsValidPtr(invGui)) {
            ActiveTradePartner tp{};
            tp.invGui          = invGui;
            tp.paymentRequired = ReadField<uint8_t>(node, InvOff::MAP_NODE_VAL_PAYMENT, 0) != 0;
            tp.isPlayer        = ReadField<uint8_t>(node, InvOff::MAP_NODE_VAL_ISPLAYER, 0) != 0;

            void** vtbl = nullptr;
            if (HasValidGameVTable(invGui, &vtbl)) {
                using FnPtr = void* (*)(void*);
                auto fnGetInv  = reinterpret_cast<FnPtr>(vtbl[InvOff::INVGUI_VT_GET_INV]);
                auto fnGetChar = reinterpret_cast<FnPtr>(vtbl[InvOff::INVGUI_VT_GET_CB_CHAR]);
                auto fnGetObj  = reinterpret_cast<FnPtr>(vtbl[InvOff::INVGUI_VT_GET_CB_OBJ]);
                if (IsValidPtr(reinterpret_cast<void*>(fnGetInv)))  tp.inventory    = fnGetInv(invGui);
                if (IsValidPtr(reinterpret_cast<void*>(fnGetChar))) tp.callbackChar = fnGetChar(invGui);
                if (IsValidPtr(reinterpret_cast<void*>(fnGetObj)))  tp.callbackObj  = fnGetObj(invGui);
            }
            out.push_back(tp);
        }

        // Standard RB-tree in-order successor (matching disassembly @ 0x70E333)
        void* right = ReadField<void*>(node, InvOff::MAP_NODE_RIGHT, nullptr);
        if (IsValidPtr(right) && ReadField<uint8_t>(right, InvOff::MAP_NODE_ISNIL, 1) == 0) {
            node = right;
            int guard = 0;
            while (guard++ < 32) {
                void* left = ReadField<void*>(node, InvOff::MAP_NODE_LEFT, nullptr);
                if (!IsValidPtr(left) || ReadField<uint8_t>(left, InvOff::MAP_NODE_ISNIL, 1) != 0) break;
                node = left;
            }
        } else {
            void* parent = ReadField<void*>(node, InvOff::MAP_NODE_PARENT, nullptr);
            int guard = 0;
            while (IsValidPtr(parent) && ReadField<uint8_t>(parent, InvOff::MAP_NODE_ISNIL, 1) == 0 &&
                   node == ReadField<void*>(parent, InvOff::MAP_NODE_RIGHT, nullptr) && guard++ < 32) {
                node = parent;
                parent = ReadField<void*>(parent, InvOff::MAP_NODE_PARENT, nullptr);
            }
            node = parent;
        }
    }
    return out;
}

} // namespace

FPInventory& GetFPInventory() { return g_fpInv; }

void FPInventory::SetOpen(bool open) {
    bool prev = open_.exchange(open, std::memory_order_acq_rel);
    if (prev == open) return;

    if (open) {
        pendingForceRefresh_.store(true, std::memory_order_release);
        GetInput().SetCursorCaptured(false);
        GetMyGui().SetCursorVisible(true);
        LogInfo("[INV] FP Inventory & Shop Overlay OPENED (shop=%d loot=%d)",
                IsShopOpen() ? 1 : 0, IsLootOpen() ? 1 : 0);
    } else {
        searchFocused_.store(false, std::memory_order_release);
        LogInfo("[INV] FP Inventory & Shop Overlay CLOSED");
    }
}

void FPInventory::Toggle() {
    SetOpen(!IsOpen());
}

void FPInventory::RequestOpenNativeGrid() {
    pendingNativeOpen_.store(true, std::memory_order_release);
}

void FPInventory::SendNativeInventoryKey() {
    ignoreNextIKey_ = true;
    INPUT inputs[2] = {};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = 'I';
    inputs[0].ki.wScan = static_cast<WORD>(MapVirtualKeyA('I', MAPVK_VK_TO_VSC));
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = 'I';
    inputs[1].ki.wScan = inputs[0].ki.wScan;
    inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, inputs, sizeof(INPUT));
}

void FPInventory::Update(float dt) {
    auto& input  = GetInput();
    auto& cfg    = GetConfig();
    auto& fpCam  = GetFPCamera();
    auto& kenshi = GetKenshi();

    // NOTE (DISABLED BY DESIGN): Custom FP Inventory UI is disabled while cfg.enableCustomInventory == false
    // so Kenshi's native inventory, loot, and shop windows work with zero cursor/UI conflict.
    // All custom inventory code below is intentionally preserved intact for future opt-in.
    // We STILL keep fast native-window detection running here so FP camera unlocks the mouse cursor cleanly
    // whenever you open native inventory (I), loot a body, or trade with a shopkeeper!
    if (!cfg.enableCustomInventory) {
        if (IsOpen()) SetOpen(false);
        ignoreNextIKey_ = false;
        // O(1) per-frame native modal/inventory/trade check (ZERO 80ms cursor-snap gap on Dialogue->Shop!)
        bool fastNativeOpen = kenshi.IsAnyNativeUiModalOpen();
        bool fastFallingEdge = (s_prevFastNativeOpen && !fastNativeOpen);
        s_prevFastNativeOpen = fastNativeOpen;
        if (fastNativeOpen) {
            nativeInvOpen_.store(true, std::memory_order_release);
        }
        refreshAccum_ += (std::isfinite(dt) && dt > 0.0f && dt < 0.5f) ? dt : 0.016f;
        if (fastFallingEdge || refreshAccum_ >= 0.08f) {
            refreshAccum_ = 0.0f;
            FPInventorySnapshot snap{};
            DetectNativeWindowsAndTrade(snap, kenshi.GetControlledCharacter());
            nativeInvOpen_.store(fastNativeOpen || snap.nativeAnyInvOpen || snap.shopOpen || snap.lootOpen,
                                 std::memory_order_release);
            shopOpen_.store(snap.shopOpen, std::memory_order_release);
            lootOpen_.store(snap.lootOpen, std::memory_order_release);
        }
        return;
    }

    // Handle deferred "Open Native Grid / Trade" button click from ImGui render thread
    if (pendingNativeOpen_.exchange(false, std::memory_order_acq_rel)) {
        bool alreadyNative = nativeInvOpen_.load(std::memory_order_acquire) ||
                             shopOpen_.load(std::memory_order_acquire) ||
                             lootOpen_.load(std::memory_order_acquire);
        SetOpen(false);
        GetInput().SetCursorCaptured(false);
        GetMyGui().SetCursorVisible(true);
        if (!alreadyNative) {
            SendNativeInventoryKey();
        }
        LogInfo("[INV] Switched to Kenshi native inventory/trade grid (alreadyNative=%d)", alreadyNative ? 1 : 0);
    }

    const bool inFp = fpCam.IsEnabled();
    const bool f10Open = cfg.showOverlayMenu;
    const bool isOpen = IsOpen();

    // Close automatically if player exits First-Person mode or opens F10 config menu
    if (isOpen && (!inFp || f10Open)) {
        SetOpen(false);
    }

    // Hotkey handling: I or Tab toggles FP Inventory in FP mode (when F10 menu is closed)
    if (inFp && !f10Open) {
        bool iPressed   = input.WasKeyPressed('I');
        bool tabPressed = input.WasKeyPressed(VK_TAB);
        bool escPressed = input.WasKeyPressed(VK_ESCAPE);

        if (iPressed && ignoreNextIKey_) {
            ignoreNextIKey_ = false;
            iPressed = false;
        }

        const bool typingInSearch = isOpen && searchFocused_.load(std::memory_order_acquire);

        if (isOpen && escPressed) {
            SetOpen(false);
        } else if ((!typingInSearch && iPressed) || tabPressed) {
            Toggle();
        }
    } else {
        ignoreNextIKey_ = false;
    }

    // While FP Inventory is open, keep mouse cursor unlocked & visible
    if (IsOpen()) {
        input.SetCursorCaptured(false);
        GetMyGui().SetCursorVisible(true);
    }

    // Refresh live Kenshi inventory, gear, limbs, Cats & shop/loot status
    // Fast refresh (10 Hz) while open, lightweight poll (4 Hz) while closed for instant shop detection
    refreshAccum_ += (std::isfinite(dt) && dt > 0.0f && dt < 0.5f) ? dt : 0.016f;
    float interval = IsOpen() ? 0.10f : 0.25f;
    if (pendingForceRefresh_.exchange(false, std::memory_order_acq_rel) || refreshAccum_ >= interval) {
        refreshAccum_ = 0.0f;
        void* playerChar = kenshi.GetControlledCharacter();
        RefreshSnapshot(playerChar);
    }
}

void FPInventory::DetectNativeWindowsAndTrade(FPInventorySnapshot& out, void* playerChar) {
    out.shopOpen = false;
    out.lootOpen = false;
    out.nativeCharInvOpen = false;
    out.nativeAnyInvOpen = false;
    out.partnerName.clear();
    out.partnerModeLabel.clear();
    out.partnerCats = 0;
    out.paymentRequired = false;
    out.partnerItems.clear();

    // ------------------------------------------------------------------------
    // Layer A: MyGUI root widget walk (detects InventoryTraderWindow,
    // InventoryGenericWindow, InventoryCharacterWindow, and child markers!)
    // ------------------------------------------------------------------------
    int visibleCharInvWindows = 0;
    bool myguiTraderVisible = false;
    bool myguiGenericLootVisible = false;
    bool myguiNonLootModalVisible = false;

    if (g_localMg.EnsureInit()) {
        void* gui = g_localMg.getGui();
        if (IsValidPtr(gui)) {
            void** beg = ReadField<void**>(gui, 0x28, nullptr);
            void** end = ReadField<void**>(gui, 0x30, nullptr);
            if (IsValidPtr(beg) && IsValidPtr(end) && end >= beg && (end - beg) <= 4096) {
                size_t rootCount = static_cast<size_t>(end - beg);
                for (size_t i = 0; i < rootCount; ++i) {
                    void* root = beg[i];
                    if (!IsValidPtr(root) || !g_localMg.getVisible(root)) continue;

                    bool hasTraderMarker = false;
                    bool hasCharMarker = false;
                    bool hasGenericMarker = false;
                    bool hasNonLootModalMarker = false;

                    auto scan = [&](auto&& self, void* w, int depth) -> void {
                        if (!IsValidPtr(w) || depth > 2) return;
                        if (depth > 0 && !g_localMg.getVisible(w)) return; // Skip hidden child markers!
                        const MsvcString* nm = g_localMg.getName(w);
                        const char* name = nm ? nm->c_str() : "";
                        if (name && *name) {
                            if (std::strstr(name, "InventoryTraderWindow") ||
                                std::strstr(name, "scrollview_backpack_content")) {
                                hasTraderMarker = true;
                            }
                            if (std::strstr(name, "InventoryCharacterWindow") ||
                                std::strstr(name, "backpack_attach") ||
                                std::strstr(name, "OpenBagButton")) {
                                hasCharMarker = true;
                            }
                            if (std::strstr(name, "InventoryGenericWindow") ||
                                std::strstr(name, "InventoryGenericFixedWindow") ||
                                std::strstr(name, "InventoryAnimalWindow") ||
                                std::strstr(name, "InventoryResearchWindow") ||
                                std::strstr(name, "GenericBuildingWindow") ||
                                std::strstr(name, "LimbReplacementWindow") ||
                                std::strstr(name, "CapacityText")) {
                                hasGenericMarker = true;
                            }
                            if (std::strstr(name, "OverviewWindow") ||
                                std::strstr(name, "BuildWindow") ||
                                std::strstr(name, "ProspectingWindow") ||
                                std::strstr(name, "MessageBox") ||
                                std::strstr(name, "MainMenuPopupPanel") ||
                                std::strstr(name, "MainMenuPopup")) {
                                hasNonLootModalMarker = true;
                            }
                        }
                        if (depth < 2) {
                            size_t nKids = g_localMg.getChildCnt(w);
                            if (nKids <= 128) {
                                for (size_t k = 0; k < nKids; ++k) {
                                    self(self, g_localMg.getChildAt(w, k), depth + 1);
                                }
                            }
                        }
                    };
                    scan(scan, root, 0);

                    if (hasTraderMarker)       myguiTraderVisible = true;
                    if (hasCharMarker)         ++visibleCharInvWindows;
                    if (hasGenericMarker && !hasTraderMarker && !hasCharMarker) myguiGenericLootVisible = true;
                    if (hasNonLootModalMarker) myguiNonLootModalVisible = true;
                }
            }
        }
    }

    out.nativeCharInvOpen = (visibleCharInvWindows >= 1);
    out.nativeAnyInvOpen  = (visibleCharInvWindows >= 1 || myguiTraderVisible || myguiGenericLootVisible || myguiNonLootModalVisible);
    if (myguiTraderVisible) out.shopOpen = true;
    if (myguiGenericLootVisible || visibleCharInvWindows >= 2) out.lootOpen = true;

    // Layer B: Kenshi native InventoryGUI::traders static map (only collect full items when custom inventory is enabled!)
    if (!GetConfig().enableCustomInventory) {
        auto partners = ReadActiveTradePartnersSafe();
        if (!partners.empty()) {
            out.nativeAnyInvOpen = true;
            for (const auto& tp : partners) {
                bool isSelf = (tp.callbackChar == playerChar || tp.callbackObj == playerChar);
                if (isSelf || tp.isPlayer) continue;
                if (tp.paymentRequired || myguiTraderVisible) out.shopOpen = true;
                else out.lootOpen = true;
                break;
            }
        }
        return;
    }

    auto partners = ReadActiveTradePartnersSafe();
    if (!partners.empty()) {
        out.nativeAnyInvOpen = true;
        for (const auto& tp : partners) {
            // Skip our own player character's window; inspect the partner!
            bool isSelf = (tp.callbackChar == playerChar || tp.callbackObj == playerChar);
            if (isSelf || tp.isPlayer) continue;

            if (tp.paymentRequired || myguiTraderVisible) {
                out.shopOpen = true;
                out.paymentRequired = true;
                out.partnerModeLabel = "TRADER";
            } else {
                out.lootOpen = true;
                out.partnerModeLabel = "LOOT";
            }

            // Read partner name (prefer callbackChar, then callbackObj)
            if (IsValidPtr(tp.callbackChar)) {
                out.partnerName = ReadMsvcStringSafe(tp.callbackChar, InvOff::RO_DISPLAY_NAME);
            }
            if (out.partnerName.empty() && IsValidPtr(tp.callbackObj)) {
                out.partnerName = ReadMsvcStringSafe(tp.callbackObj, InvOff::RO_DISPLAY_NAME);
            }
            if (out.partnerName.empty()) {
                out.partnerName = out.shopOpen ? "Shopkeeper" : "Container / Body";
            }

            // Read trader Cats
            if (IsValidPtr(tp.callbackObj)) {
                out.partnerCats = ReadObjectMoneySafe(tp.callbackObj);
            } else if (IsValidPtr(tp.callbackChar)) {
                out.partnerCats = ReadObjectMoneySafe(tp.callbackChar);
            }

            // Collect live partner / shop stock items safely
            if (IsValidPtr(tp.inventory)) {
                std::unordered_set<uintptr_t> seenPartner;
                CollectInventoryItems(tp.inventory, false, out.shopOpen, out.partnerItems, seenPartner, nullptr);
            }
            break;
        }
    }

    if (out.shopOpen && out.partnerName.empty()) {
        out.partnerName = "Merchant";
        out.partnerModeLabel = "TRADER";
    } else if (out.lootOpen && out.partnerName.empty()) {
        out.partnerName = "Loot Container";
        out.partnerModeLabel = "LOOT";
    }
}

void FPInventory::RefreshSnapshot(void* playerChar) {
    FPInventorySnapshot snap{};

    // Always detect native shop/loot state & player Cats even before character check
    snap.playerCats = ReadPlayerCatsSafe();
    DetectNativeWindowsAndTrade(snap, playerChar);

    if (IsValidPtr(playerChar)) {
        snap.valid = true;
        snap.charName = ReadMsvcStringSafe(playerChar, InvOff::RO_DISPLAY_NAME);
        if (snap.charName.empty()) snap.charName = "Drifter";

        void* fac = ReadField<void*>(playerChar, InvOff::RO_OWNER_FACTION, nullptr);
        snap.factionName = ReadMsvcStringSafe(fac, InvOff::FAC_NAME);
        if (snap.factionName.empty()) snap.factionName = "Nameless";

        // Stats: Strength & Encumbrance
        void* stats = ReadField<void*>(playerChar, Off::CHAR_STATS, nullptr);
        if (IsValidPtr(stats)) {
            snap.strength = SafeFloat(ReadField<float>(stats, InvOff::STATS_STRENGTH, 1.0f), 1.0f, 0.0f, 500.0f);
            snap.encumbranceMult = SafeFloat(ReadField<float>(stats, InvOff::STATS_ENCUMBRANCE_MULT, 1.0f), 1.0f, 0.0f, 2.0f);
            // Kenshi max unencumbered carry capacity is approximately 20 + 2 * Strength (kg)
            snap.maxCarryWeight = std::max(10.0f, 20.0f + snap.strength * 2.0f);
        }

        // MedicalSystem: Blood & all Body Parts + Robotic Prosthetic Limbs
        void* med = GetKenshi().GetMedicalSystem(playerChar);
        if (IsValidPtr(med)) {
            snap.blood = SafeFloat(ReadField<float>(med, Off::MED_BLOOD, 100.0f), 100.0f, -100.0f, 300.0f);
        }
        auto parts = GetKenshi().GetHealthParts(playerChar);
        snap.limbs.reserve(parts.size());
        for (const auto& p : parts) {
            FPLimbSnapshot ls{};
            ls.label     = p.label ? p.label : "Limb";
            ls.health    = SafeFloat(p.flesh, 100.0f, -200.0f, 500.0f);
            ls.stun      = SafeFloat(p.stun, 0.0f, 0.0f, 500.0f);
            ls.maxHealth = SafeFloat(p.maxHealth, 100.0f, 1.0f, 500.0f);
            ls.partType  = static_cast<int>(p.partType);
            ls.side      = static_cast<int>(p.side);

            if (IsValidPtr(p.partPtr)) {
                void* robotLimb = ReadField<void*>(p.partPtr, Off::HPS_ROBOT_LIMB, nullptr);
                if (IsValidPtr(robotLimb)) {
                    ls.isRobotic = true;
                    ls.robotLimbName = ReadMsvcStringSafe(robotLimb, InvOff::RO_DISPLAY_NAME);
                    if (ls.robotLimbName.empty()) {
                        void* gd = ReadField<void*>(robotLimb, InvOff::RO_GAMEDATA, nullptr);
                        ls.robotLimbName = ReadMsvcStringSafe(gd, InvOff::GD_NAME);
                    }
                    if (ls.robotLimbName.empty()) ls.robotLimbName = "Robotic Prosthetic";
                }
            }
            snap.limbs.push_back(std::move(ls));
        }

        // Character Inventory (equipped weapons, armor, belt, backpack + all backpack contents!)
        void* invPtr = ReadField<void*>(playerChar, InvOff::CHAR_INVENTORY, nullptr);
        if (IsValidPtr(invPtr)) {
            snap.carryWeight = SafeFloat(ReadField<float>(invPtr, InvOff::INV_TOTAL_WEIGHT, 0.0f), 0.0f, 0.0f, 100000.0f);
            std::unordered_set<uintptr_t> seen;
            CollectInventoryItems(invPtr, false, false, snap.playerItems, seen, &snap);

            // If cached totalWeight was 0 while items exist, compute sum cleanly
            if (snap.carryWeight <= 0.001f && !snap.playerItems.empty()) {
                float sumW = 0.0f;
                for (const auto& it : snap.playerItems) {
                    if (!it.inBackpack) sumW += it.weightTotal;
                }
                snap.carryWeight = sumW;
            }
        }
    }

    // Update atomic status flags & log transitions
    playerCats_.store(snap.playerCats, std::memory_order_release);
    shopOpen_.store(snap.shopOpen, std::memory_order_release);
    lootOpen_.store(snap.lootOpen, std::memory_order_release);
    nativeInvOpen_.store(snap.nativeAnyInvOpen, std::memory_order_release);

    if (snap.shopOpen && !prevShopOpen_) {
        LogInfo("[INV] Shop/Trader detected: \"%s\" (traderCats=%d, stock=%zu)",
                snap.partnerName.c_str(), snap.partnerCats, snap.partnerItems.size());
    } else if (snap.lootOpen && !prevLootOpen_) {
        LogInfo("[INV] Loot window detected: \"%s\" (items=%zu)",
                snap.partnerName.c_str(), snap.partnerItems.size());
    }
    prevShopOpen_ = snap.shopOpen;
    prevLootOpen_ = snap.lootOpen;

    std::lock_guard<std::mutex> lock(snapMutex_);
    snapshot_ = std::move(snap);
}

void FPInventory::DrawOverlay() {
    // DISABLED BY DESIGN: Stick to Kenshi native inventory/loot/shop UI unless explicitly opted in.
    if (!GetConfig().enableCustomInventory) return;

    FPInventorySnapshot snap;
    {
        std::lock_guard<std::mutex> lock(snapMutex_);
        snap = snapshot_;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const float sw = io.DisplaySize.x;
    const float sh = io.DisplaySize.y;

    // Subtle non-intrusive Shop / Loot banner when FP overlay is closed & native trader/loot is open
    if (!IsOpen()) {
        if (GetFPCamera().IsEnabled() && (snap.shopOpen || snap.lootOpen)) {
            ImDrawList* dl = ImGui::GetForegroundDrawList();
            char msg[192];
            if (snap.shopOpen) {
                std::snprintf(msg, sizeof(msg),
                              "SHOP: %s  |  Your Cats: %s  |  Trader: %s  |  Press [Tab] for FP Inspector",
                              snap.partnerName.c_str(),
                              FormatCats(snap.playerCats).c_str(),
                              FormatCats(snap.partnerCats).c_str());
            } else {
                std::snprintf(msg, sizeof(msg),
                              "LOOTING: %s (%zu items)  |  Press [Tab] for FP Inspector",
                              snap.partnerName.c_str(), snap.partnerItems.size());
            }
            ImVec2 tsz = ImGui::CalcTextSize(msg);
            float bx = (sw - tsz.x) * 0.5f - 14.0f;
            float by = 42.0f;
            ImU32 bgCol = IM_COL32(22, 18, 14, 225);
            ImU32 bdCol = snap.shopOpen ? IM_COL32(204, 158, 72, 235) : IM_COL32(188, 92, 68, 235);
            ImU32 txCol = IM_COL32(244, 230, 198, 255);
            dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + tsz.x + 28.0f, by + tsz.y + 14.0f), bgCol, 5.0f);
            dl->AddRect(ImVec2(bx, by), ImVec2(bx + tsz.x + 28.0f, by + tsz.y + 14.0f), bdCol, 5.0f, 1.5f);
            dl->AddText(ImVec2(bx + 14.0f, by + 7.0f), txCol, msg);
        }
        return;
    }

    // Dim backdrop behind the RPG inventory panel
    ImDrawList* bgDl = ImGui::GetBackgroundDrawList();
    bgDl->AddRectFilled(ImVec2(0, 0), ImVec2(sw, sh), IM_COL32(6, 5, 4, 145));

    // Kenshi Dark-Bronze & Burnished Gold Palette (scoped cleanly with Push/Pop)
    const ImVec4 colBgMain     (0.075f, 0.066f, 0.056f, 0.95f);
    const ImVec4 colBgPane     (0.108f, 0.094f, 0.078f, 0.96f);
    const ImVec4 colGold       (0.80f,  0.62f,  0.29f,  1.00f);
    const ImVec4 colGoldDim    (0.55f,  0.42f,  0.20f,  0.80f);
    const ImVec4 colBronzeBtn  (0.20f,  0.16f,  0.11f,  0.95f);
    const ImVec4 colBronzeHov  (0.32f,  0.25f,  0.15f,  0.98f);
    const ImVec4 colBronzeAct  (0.45f,  0.34f,  0.17f,  1.00f);
    const ImVec4 colTextMain   (0.93f,  0.88f,  0.78f,  1.00f);
    const ImVec4 colTextMuted  (0.67f,  0.60f,  0.50f,  1.00f);
    const ImVec4 colCatsGold   (0.99f,  0.83f,  0.32f,  1.00f);
    const ImVec4 colHeaderSel  (0.36f,  0.27f,  0.14f,  0.90f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 6.0f));

    ImGui::PushStyleColor(ImGuiCol_WindowBg, colBgMain);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, colBgPane);
    ImGui::PushStyleColor(ImGuiCol_Border, colGoldDim);
    ImGui::PushStyleColor(ImGuiCol_Text, colTextMain);
    ImGui::PushStyleColor(ImGuiCol_Button, colBronzeBtn);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colBronzeHov);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, colBronzeAct);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.15f, 0.13f, 0.10f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.22f, 0.18f, 0.13f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_Header, colHeaderSel);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.42f, 0.32f, 0.17f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, colBronzeAct);
    ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, ImVec4(0.16f, 0.13f, 0.09f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, ImVec4(0.13f, 0.11f, 0.09f, 0.45f));
    ImGui::PushStyleColor(ImGuiCol_Separator, colGoldDim);

    float winW = std::clamp(sw * 0.84f, 880.0f, 1460.0f);
    float winH = std::clamp(sh * 0.80f, 540.0f, 920.0f);
    ImGui::SetNextWindowPos(ImVec2((sw - winW) * 0.5f, (sh - winH) * 0.5f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);

    ImGuiWindowFlags wflags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                              ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse;

    if (ImGui::Begin("##BeepFP_InventoryShop", nullptr, wflags)) {
        // ====================================================================
        // TOP HEADER BAR: Title, Live Cats, Shop/Loot Status, Native Grid Button
        // ====================================================================
        ImGui::TextColored(colGold, "INVENTORY & GEAR");
        ImGui::SameLine(0.0f, 16.0f);
        ImGui::TextColored(colTextMain, "%s", snap.charName.empty() ? "No Character" : snap.charName.c_str());
        if (!snap.factionName.empty()) {
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::TextColored(colTextMuted, "[%s]", snap.factionName.c_str());
        }

        ImGui::SameLine(0.0f, 22.0f);
        ImGui::TextColored(colCatsGold, "CATS: %s", FormatCats(snap.playerCats).c_str());

        if (snap.shopOpen || snap.lootOpen) {
            ImGui::SameLine(0.0f, 20.0f);
            ImVec4 badgeCol = snap.shopOpen ? ImVec4(0.95f, 0.78f, 0.30f, 1.0f) : ImVec4(0.92f, 0.45f, 0.36f, 1.0f);
            if (snap.shopOpen) {
                ImGui::TextColored(badgeCol, "|  SHOP: %s (%s)",
                                   snap.partnerName.c_str(), FormatCats(snap.partnerCats).c_str());
            } else {
                ImGui::TextColored(badgeCol, "|  LOOT: %s (%zu items)",
                                   snap.partnerName.c_str(), snap.partnerItems.size());
            }
        }

        // Right-aligned action buttons
        float btnAreaW = 310.0f;
        float rightEdgeX = ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x;
        if (ImGui::GetCursorPosX() + btnAreaW < rightEdgeX) {
            ImGui::SameLine(rightEdgeX - btnAreaW);
        } else {
            ImGui::SameLine();
        }
        const char* nativeLabel = (snap.shopOpen || snap.lootOpen)
                                      ? "Open Native Trade / Loot"
                                      : "Open Native Grid (I)";
        if (ImGui::Button(nativeLabel, ImVec2(195.0f, 26.0f))) {
            RequestOpenNativeGrid();
        }
        ImGui::SameLine();
        if (ImGui::Button("Close [Tab]", ImVec2(105.0f, 26.0f))) {
            SetOpen(false);
        }

        ImGui::Separator();

        // If partner closed, switch back to player items automatically
        if (viewingPartner_ && !snap.shopOpen && !snap.lootOpen) {
            viewingPartner_ = false;
        }

        const float bodyH = ImGui::GetContentRegionAvail().y - 4.0f;
        const float fullW = ImGui::GetContentRegionAvail().x;
        const float leftW  = fullW * 0.25f;
        const float rightW = fullW * 0.30f;
        const float midW   = fullW - leftW - rightW - 16.0f;

        // ====================================================================
        // LEFT PANE: Character Stats, Encumbrance, Limb Vitals & Equipped Slots
        // ====================================================================
        if (ImGui::BeginChild("##LeftPane", ImVec2(leftW, bodyH), true)) {
            ImGui::TextColored(colGold, "CHARACTER VITALS");
            ImGui::Separator();

            // Encumbrance / Carry Weight
            float wtFrac = std::clamp(snap.carryWeight / std::max(1.0f, snap.maxCarryWeight), 0.0f, 1.0f);
            float encPct = std::clamp((1.0f - snap.encumbranceMult) * 100.0f, 0.0f, 100.0f);
            ImVec4 wtCol = (wtFrac > 0.90f) ? ImVec4(0.92f, 0.32f, 0.26f, 1.0f)
                         : (wtFrac > 0.65f) ? ImVec4(0.92f, 0.72f, 0.26f, 1.0f)
                                            : ImVec4(0.44f, 0.80f, 0.48f, 1.0f);
            ImGui::TextColored(colTextMuted, "Carry Weight   (STR %.0f)", snap.strength);
            char wtOverlay[64];
            std::snprintf(wtOverlay, sizeof(wtOverlay), "%.1f / %.0f kg  (Enc %.0f%%)",
                          snap.carryWeight, snap.maxCarryWeight, encPct);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, wtCol);
            ImGui::ProgressBar(wtFrac, ImVec2(-1.0f, 16.0f), wtOverlay);
            ImGui::PopStyleColor();

            // Blood bar
            float bloodFrac = std::clamp(snap.blood / 100.0f, 0.0f, 1.0f);
            char bloodOverlay[48];
            std::snprintf(bloodOverlay, sizeof(bloodOverlay), "Blood  %.0f", snap.blood);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.75f, 0.16f, 0.16f, 1.0f));
            ImGui::ProgressBar(bloodFrac, ImVec2(-1.0f, 14.0f), bloodOverlay);
            ImGui::PopStyleColor();

            ImGui::Spacing();
            ImGui::TextColored(colGold, "BODY & ROBOTIC LIMBS");
            ImGui::Separator();

            for (const auto& limb : snap.limbs) {
                float frac = std::clamp(limb.health / std::max(1.0f, limb.maxHealth), 0.0f, 1.0f);
                ImVec4 lcol = LimbBarColor(frac, limb.isRobotic);
                ImGui::Text("%s", limb.label.c_str());
                if (limb.isRobotic) {
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.38f, 0.86f, 0.98f, 1.0f), "[CYBER]");
                }
                char hpTxt[48];
                std::snprintf(hpTxt, sizeof(hpTxt), "%.0f / %.0f", limb.health, limb.maxHealth);
                ImGui::PushStyleColor(ImGuiCol_PlotHistogram, lcol);
                ImGui::ProgressBar(frac, ImVec2(-1.0f, 12.0f), hpTxt);
                ImGui::PopStyleColor();
                if (limb.isRobotic && !limb.robotLimbName.empty()) {
                    ImGui::TextColored(ImVec4(0.45f, 0.78f, 0.90f, 0.95f), "  %s", limb.robotLimbName.c_str());
                }
            }

            ImGui::Spacing();
            ImGui::TextColored(colGold, "EQUIPPED LOADOUT");
            ImGui::Separator();

            static const struct { const char* sec; const char* title; } kEquipSlots[] = {
                {"back",            "Weapon I"},
                {"hip",             "Weapon II"},
                {"head",            "Head"},
                {"armour",          "Armour"},
                {"shirt",           "Shirt"},
                {"legs",            "Legs"},
                {"boots",           "Boots"},
                {"belt",            "Belt"},
                {"backpack_attach", "Backpack"}
            };

            for (const auto& slot : kEquipSlots) {
                const FPItemSnapshot* found = nullptr;
                for (const auto& it : snap.playerItems) {
                    if (!it.inBackpack && it.sectionName == slot.sec) {
                        found = &it;
                        break;
                    }
                }
                char rowLabel[128];
                if (found) {
                    std::snprintf(rowLabel, sizeof(rowLabel), "%-9s: %s##eq_%s",
                                  slot.title, found->name.c_str(), slot.sec);
                    bool sel = (!viewingPartner_ && selectedItemId_ == found->itemId);
                    ImGui::PushStyleColor(ImGuiCol_Text, QualityColor(*found));
                    if (ImGui::Selectable(rowLabel, sel)) {
                        viewingPartner_ = false;
                        selectedItemId_ = found->itemId;
                    }
                    ImGui::PopStyleColor();
                } else {
                    ImGui::TextColored(colTextMuted, "%-9s: --", slot.title);
                }
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // ====================================================================
        // CENTER PANE: Source Tabs, Category Pills, Search/Sort & Item Table
        // ====================================================================
        const auto& activeSource = viewingPartner_ ? snap.partnerItems : snap.playerItems;

        if (ImGui::BeginChild("##CenterPane", ImVec2(midW, bodyH), true)) {
            // Source switcher when a Shop or Loot window is open
            if (snap.shopOpen || snap.lootOpen) {
                auto drawSourceTab = [&](const char* label, bool isPartnerTab) {
                    bool active = (viewingPartner_ == isPartnerTab);
                    if (active) ImGui::PushStyleColor(ImGuiCol_Button, colBronzeAct);
                    if (ImGui::Button(label, ImVec2((midW - 26.0f) * 0.5f, 26.0f))) {
                        viewingPartner_ = isPartnerTab;
                    }
                    if (active) ImGui::PopStyleColor();
                };
                char myTab[64], partnerTab[96];
                std::snprintf(myTab, sizeof(myTab), "My Gear & Pack (%zu)", snap.playerItems.size());
                std::snprintf(partnerTab, sizeof(partnerTab), "%s: %s (%zu)",
                              snap.shopOpen ? "Shop" : "Loot",
                              snap.partnerName.c_str(), snap.partnerItems.size());
                drawSourceTab(myTab, false);
                ImGui::SameLine();
                drawSourceTab(partnerTab, true);
                ImGui::Spacing();
            }

            // Category filter pills with live counts
            int catCounts[6] = {};
            catCounts[0] = static_cast<int>(activeSource.size());
            for (const auto& it : activeSource) {
                int ci = static_cast<int>(it.category);
                if (ci >= 1 && ci <= 5) ++catCounts[ci];
            }

            static const char* const kCatNames[6] = {
                "All", "Weapons", "Armour", "Medical", "Food", "Misc"
            };
            for (int c = 0; c < 6; ++c) {
                if (c > 0) ImGui::SameLine(0.0f, 5.0f);
                bool active = (static_cast<int>(filterCat_) == c);
                if (active) {
                    ImGui::PushStyleColor(ImGuiCol_Button, colBronzeAct);
                    ImGui::PushStyleColor(ImGuiCol_Text, colCatsGold);
                }
                char pill[48];
                std::snprintf(pill, sizeof(pill), "%s (%d)##cat%d", kCatNames[c], catCounts[c], c);
                if (ImGui::Button(pill)) {
                    filterCat_ = static_cast<FPItemCategory>(c);
                }
                if (active) ImGui::PopStyleColor(2);
            }

            // Search bar + Sort controls
            ImGui::SetNextItemWidth(midW * 0.44f);
            ImGui::InputTextWithHint("##InvSearch", "Filter items by name or type...", searchBuf_, sizeof(searchBuf_));
            searchFocused_.store(ImGui::IsItemActive(), std::memory_order_release);

            ImGui::SameLine();
            ImGui::TextColored(colTextMuted, "Sort:");
            ImGui::SameLine();
            static const char* const kSortNames[] = {"Slot", "Name", "Value", "Weight", "Type"};
            int sortIdx = static_cast<int>(sortBy_);
            ImGui::SetNextItemWidth(95.0f);
            if (ImGui::Combo("##InvSort", &sortIdx, kSortNames, 5)) {
                sortBy_ = static_cast<FPItemSort>(sortIdx);
            }
            ImGui::SameLine();
            if (ImGui::Button(sortAsc_ ? "Asc" : "Desc", ImVec2(48.0f, 0.0f))) {
                sortAsc_ = !sortAsc_;
            }

            // Build filtered & sorted view of activeSource
            std::string needle = ToLowerCopy(searchBuf_);
            std::vector<const FPItemSnapshot*> filtered;
            filtered.reserve(activeSource.size());
            for (const auto& it : activeSource) {
                if (filterCat_ != FPItemCategory::All && it.category != filterCat_) continue;
                if (!needle.empty()) {
                    std::string hn = ToLowerCopy(it.name);
                    std::string ht = ToLowerCopy(it.typeLabel);
                    std::string hg = ToLowerCopy(it.gradeLabel);
                    if (hn.find(needle) == std::string::npos &&
                        ht.find(needle) == std::string::npos &&
                        hg.find(needle) == std::string::npos) {
                        continue;
                    }
                }
                filtered.push_back(&it);
            }

            std::sort(filtered.begin(), filtered.end(), [&](const FPItemSnapshot* a, const FPItemSnapshot* b) {
                int cmp = 0;
                switch (sortBy_) {
                    case FPItemSort::Section:
                        cmp = SectionSortRank(*a) - SectionSortRank(*b);
                        if (cmp == 0) cmp = a->name.compare(b->name);
                        break;
                    case FPItemSort::Name:
                        cmp = a->name.compare(b->name);
                        break;
                    case FPItemSort::Value: {
                        int va = viewingPartner_ ? a->buyValueSingle : a->valueTotal;
                        int vb = viewingPartner_ ? b->buyValueSingle : b->valueTotal;
                        cmp = (va < vb) ? -1 : (va > vb ? 1 : 0);
                        break;
                    }
                    case FPItemSort::Weight:
                        cmp = (a->weightTotal < b->weightTotal) ? -1 : (a->weightTotal > b->weightTotal ? 1 : 0);
                        break;
                    case FPItemSort::Type:
                        cmp = a->typeLabel.compare(b->typeLabel);
                        if (cmp == 0) cmp = a->name.compare(b->name);
                        break;
                }
                return sortAsc_ ? (cmp < 0) : (cmp > 0);
            });

            // Auto-select first visible item if selection is empty/missing
            bool foundSelected = false;
            for (const auto* it : filtered) {
                if (it->itemId == selectedItemId_) { foundSelected = true; break; }
            }
            if (!foundSelected && !filtered.empty()) {
                selectedItemId_ = filtered.front()->itemId;
            }

            // Scrollable RPG item table
            ImGuiTableFlags tflags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                                     ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable |
                                     ImGuiTableFlags_SizingStretchProp;
            if (ImGui::BeginTable("##ItemTable", 5, tflags, ImVec2(0.0f, ImGui::GetContentRegionAvail().y))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Item",     ImGuiTableColumnFlags_WidthStretch, 3.0f);
                ImGui::TableSetupColumn("Location", ImGuiTableColumnFlags_WidthFixed,   86.0f);
                ImGui::TableSetupColumn("Qty",      ImGuiTableColumnFlags_WidthFixed,   38.0f);
                ImGui::TableSetupColumn("Wt",       ImGuiTableColumnFlags_WidthFixed,   54.0f);
                ImGui::TableSetupColumn("Value",    ImGuiTableColumnFlags_WidthFixed,   76.0f);
                ImGui::TableHeadersRow();

                for (size_t idx = 0; idx < filtered.size(); ++idx) {
                    const FPItemSnapshot& it = *filtered[idx];
                    bool isSel = (it.itemId == selectedItemId_);

                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();

                    char rowId[192];
                    const char* prefix = it.isEquipped ? "[EQ] " : (it.inBackpack ? "[BAG] " : "");
                    std::snprintf(rowId, sizeof(rowId), "%s%s##row_%zu_%llx",
                                  prefix, it.name.c_str(), idx, static_cast<unsigned long long>(it.itemId));

                    ImGui::PushStyleColor(ImGuiCol_Text, QualityColor(it));
                    if (ImGui::Selectable(rowId, isSel, ImGuiSelectableFlags_SpanAllColumns)) {
                        selectedItemId_ = it.itemId;
                    }
                    ImGui::PopStyleColor();

                    ImGui::TableNextColumn();
                    ImGui::TextColored(colTextMuted, "%s", it.slotLabel.c_str());

                    ImGui::TableNextColumn();
                    if (it.quantity > 1) {
                        ImGui::Text("x%d", it.quantity);
                    } else if (it.chargesMax > 0.01f) {
                        ImGui::Text("%.0f%%", std::clamp(it.chargesLeft / it.chargesMax * 100.0f, 0.0f, 100.0f));
                    } else {
                        ImGui::TextColored(colTextMuted, "1");
                    }

                    ImGui::TableNextColumn();
                    ImGui::Text("%.1fkg", it.weightTotal);

                    ImGui::TableNextColumn();
                    int dispVal = viewingPartner_ ? (it.buyValueSingle * it.quantity) : it.valueTotal;
                    ImGui::TextColored(colCatsGold, "%s", FormatCats(dispVal).c_str());
                }
                ImGui::EndTable();
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // ====================================================================
        // RIGHT PANE: Full Item Inspector, Stats Breakdown & Shop Actions
        // ====================================================================
        const FPItemSnapshot* selItem = nullptr;
        for (const auto& it : activeSource) {
            if (it.itemId == selectedItemId_) {
                selItem = &it;
                break;
            }
        }

        if (ImGui::BeginChild("##RightPane", ImVec2(rightW, bodyH), true)) {
            ImGui::TextColored(colGold, "ITEM INSPECTOR");
            ImGui::Separator();

            if (!selItem) {
                ImGui::Spacing();
                ImGui::TextColored(colTextMuted, "Select any item from your equipment,\nbackpack, or trader stock to inspect.");
            } else {
                const FPItemSnapshot& it = *selItem;

                // Title & Grade
                ImGui::TextColored(QualityColor(it), "%s", it.name.c_str());
                if (!it.gradeLabel.empty()) {
                    ImGui::TextColored(colTextMuted, "%s  |  %s", it.typeLabel.c_str(), it.gradeLabel.c_str());
                } else {
                    ImGui::TextColored(colTextMuted, "%s  |  %s", it.typeLabel.c_str(), it.slotLabel.c_str());
                }
                if (it.isGear && it.level0to100 > 0) {
                    ImGui::TextColored(colGold, "Quality Grade: %d / 100", it.level0to100);
                }
                if (!it.crafter.empty()) {
                    ImGui::TextColored(colTextMuted, "Crafted by: %s", it.crafter.c_str());
                }

                ImGui::Separator();

                // Core Metrics Table
                if (ImGui::BeginTable("##Metrics", 2, ImGuiTableFlags_SizingStretchSame)) {
                    auto metricRow = [&](const char* k, const char* v, ImVec4 vc) {
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextColored(colTextMuted, "%s", k);
                        ImGui::TableNextColumn();
                        ImGui::TextColored(vc, "%s", v);
                    };

                    char buf[64];
                    if (it.isFromShop) {
                        metricRow("Buy Price (Each)", FormatCats(it.buyValueSingle).c_str(), colCatsGold);
                        metricRow("Buy Price (Stack)", FormatCats(it.buyValueSingle * it.quantity).c_str(), colCatsGold);
                    } else {
                        metricRow("Sell Value (Each)", FormatCats(it.valueSingle).c_str(), colCatsGold);
                        if (it.quantity > 1) {
                            metricRow("Sell Value (Stack)", FormatCats(it.valueTotal).c_str(), colCatsGold);
                        }
                    }

                    std::snprintf(buf, sizeof(buf), "%.2f kg (Total %.2f kg)", it.weightSingle, it.weightTotal);
                    metricRow("Weight", buf, colTextMain);

                    std::snprintf(buf, sizeof(buf), "%d  (%dx%d grid)", it.quantity, it.gridW, it.gridH);
                    metricRow("Quantity / Size", buf, colTextMain);

                    metricRow("Location", it.slotLabel.c_str(), it.isEquipped ? ImVec4(0.55f, 0.90f, 0.58f, 1.0f) : colTextMain);
                    ImGui::EndTable();
                }

                // Charges bar (First Aid, Robot Repair, Splint, Food, etc.)
                if (it.chargesMax > 0.01f) {
                    ImGui::Spacing();
                    float cFrac = std::clamp(it.chargesLeft / it.chargesMax, 0.0f, 1.0f);
                    char cTxt[64];
                    std::snprintf(cTxt, sizeof(cTxt), "Charges: %.1f / %.1f", it.chargesLeft, it.chargesMax);
                    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.42f, 0.80f, 0.54f, 1.0f));
                    ImGui::ProgressBar(cFrac, ImVec2(-1.0f, 15.0f), cTxt);
                    ImGui::PopStyleColor();
                }

                // Weapon / Sword Stat Breakdown
                if (it.isWeapon) {
                    ImGui::Spacing();
                    ImGui::TextColored(colGold, "COMBAT STATS");
                    ImGui::Separator();
                    if (!it.isCrossbow) {
                        ImGui::Text("Cut Damage:     %.2f  (Min %.2f)", it.cutDamage, it.minCutDamage);
                        ImGui::Text("Blunt Damage:   %.2f", it.bluntDamage);
                    }
                    ImGui::Text("Bleed Mult:     %.2fx", it.bleedDamage);
                    ImGui::Text("Attack Bonus:   %+d", it.modAttack);
                    if (!it.isCrossbow) {
                        ImGui::Text("Defence Bonus:  %+d", it.modDefence);
                        ImGui::Text("Indoors Mod:    %+d", it.modIndoors);
                    }
                    if (it.combatWeight > 0.01f) {
                        ImGui::TextColored(colTextMuted, "Combat Weight:  %.1f kg", it.combatWeight);
                    }
                }

                // Armour Stat Breakdown
                if (it.isArmour) {
                    ImGui::Spacing();
                    ImGui::TextColored(colGold, "PROTECTION & MODIFIERS");
                    ImGui::Separator();
                    ImGui::TextColored(colTextMuted, "Material: %s  (%s)",
                                       ArmourMaterialName(it.armourMaterial), ArmourClassName(it.armourClass));

                    auto resBar = [](const char* lbl, float val, ImVec4 col) {
                        char t[48];
                        std::snprintf(t, sizeof(t), "%s: %.0f%%", lbl, val);
                        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, col);
                        ImGui::ProgressBar(std::clamp(val / 100.0f, 0.0f, 1.0f), ImVec2(-1.0f, 13.0f), t);
                        ImGui::PopStyleColor();
                    };
                    resBar("Cut Resist",    it.cutResist,    ImVec4(0.76f, 0.36f, 0.30f, 1.0f));
                    resBar("Blunt Resist",  it.bluntResist,  ImVec4(0.72f, 0.56f, 0.30f, 1.0f));
                    resBar("Pierce Resist", it.pierceResist, ImVec4(0.45f, 0.65f, 0.80f, 1.0f));
                    if (it.cutToStun > 0.01f) {
                        ImGui::Text("Cut Efficiency: %.0f%%", it.cutToStun);
                    }
                    if (std::fabs(it.athleticsMult - 1.0f) > 0.005f) ImGui::Text("Athletics:      %.2fx", it.athleticsMult);
                    if (std::fabs(it.stealthMult - 1.0f) > 0.005f)   ImGui::Text("Stealth:        %.2fx", it.stealthMult);
                    if (std::fabs(it.dodgeMult - 1.0f) > 0.005f)     ImGui::Text("Dodge:          %.2fx", it.dodgeMult);
                    if (std::fabs(it.combatSpeedMult - 1.0f) > 0.005f) ImGui::Text("Combat Speed:   %.2fx", it.combatSpeedMult);
                    if (it.armourAttackBonus != 0)     ImGui::Text("Attack Bonus:   %+d", it.armourAttackBonus);
                    if (it.armourDefBonus != 0)        ImGui::Text("Defence Bonus:  %+d", it.armourDefBonus);
                    if (it.armourUnarmedBonus != 0)    ImGui::Text("Martial Arts:   %+d", it.armourUnarmedBonus);
                    if (it.armourPerceptionBonus != 0) ImGui::Text("Perception:     %+d", it.armourPerceptionBonus);
                    if (it.weatherProtection > 0.01f)  ImGui::Text("Weather Prot:   %.0f%%", it.weatherProtection * 100.0f);
                }

                // Backpack / Container Breakdown
                if (it.isContainer) {
                    ImGui::Spacing();
                    ImGui::TextColored(colGold, "BACKPACK STATS");
                    ImGui::Separator();
                    float wtRed = std::clamp((1.0f - it.bagWeightMult) * 100.0f, 0.0f, 100.0f);
                    ImGui::Text("Weight Reduction: %.0f%%", wtRed);
                    ImGui::Text("Stored Items:     %d  (%.1f kg)", it.bagItemCount, it.bagContentsWeight);
                    if (std::fabs(it.stealthMult - 1.0f) > 0.005f)     ImGui::Text("Stealth Mult:     %.2fx", it.stealthMult);
                    if (std::fabs(it.combatSpeedMult - 1.0f) > 0.005f) ImGui::Text("Combat Speed:     %.2fx", it.combatSpeedMult);
                    if (it.armourAttackBonus != 0)                     ImGui::Text("Combat Penalty:   %+d", it.armourAttackBonus);
                }

                // Shop / Trade Context Actions
                ImGui::Spacing();
                ImGui::Separator();
                if (snap.shopOpen) {
                    ImGui::TextColored(colGold, "TRADER ACTIONS");
                    if (it.isFromShop) {
                        bool canAfford = (snap.playerCats >= it.buyValueSingle);
                        ImGui::TextColored(canAfford ? ImVec4(0.48f, 0.88f, 0.52f, 1.0f)
                                                     : ImVec4(0.92f, 0.36f, 0.32f, 1.0f),
                                           canAfford ? "Affordable (%s available)"
                                                     : "Need %s more Cats",
                                           FormatCats(canAfford ? snap.playerCats
                                                                : (it.buyValueSingle - snap.playerCats)).c_str());
                    } else {
                        bool traderAffords = (snap.partnerCats >= it.valueSingle);
                        ImGui::TextColored(traderAffords ? ImVec4(0.48f, 0.88f, 0.52f, 1.0f)
                                                         : ImVec4(0.92f, 0.70f, 0.30f, 1.0f),
                                           "Trader Purse: %s", FormatCats(snap.partnerCats).c_str());
                    }
                    if (ImGui::Button("Open Native Trade Window (Buy / Sell)", ImVec2(-1.0f, 28.0f))) {
                        RequestOpenNativeGrid();
                    }
                } else if (snap.lootOpen) {
                    ImGui::TextColored(colGold, "LOOT ACTIONS");
                    if (ImGui::Button("Open Native Loot Grid (Take / Transfer)", ImVec2(-1.0f, 28.0f))) {
                        RequestOpenNativeGrid();
                    }
                } else {
                    if (ImGui::Button("Open Native Grid (Equip / Drop / Arrange)", ImVec2(-1.0f, 28.0f))) {
                        RequestOpenNativeGrid();
                    }
                }
            }

            // Bottom keybind footer
            float remY = ImGui::GetContentRegionAvail().y;
            if (remY > 28.0f) ImGui::Dummy(ImVec2(0.0f, remY - 22.0f));
            ImGui::TextColored(colTextMuted, "[I / Tab / Esc] Close   |   [RAlt] Exit FP");
        }
        ImGui::EndChild();
    }
    ImGui::End();

    ImGui::PopStyleColor(15);
    ImGui::PopStyleVar(6);
}

void FPInventory::ResetOnWorldUnload() {
    open_.store(false, std::memory_order_release);
    shopOpen_.store(false, std::memory_order_release);
    lootOpen_.store(false, std::memory_order_release);
    nativeInvOpen_.store(false, std::memory_order_release);
    playerCats_.store(0, std::memory_order_release);
    searchFocused_.store(false, std::memory_order_release);
    pendingNativeOpen_.store(false, std::memory_order_release);
    pendingForceRefresh_.store(false, std::memory_order_release);
    ignoreNextIKey_ = false;
    refreshAccum_ = 0.0f;
    prevShopOpen_ = false;
    prevLootOpen_ = false;
    s_prevFastNativeOpen = false;
    viewingPartner_ = false;
    selectedItemId_ = 0;
    searchBuf_[0] = '\0';
    std::lock_guard<std::mutex> lock(snapMutex_);
    snapshot_ = {};
}

} // namespace bfp
