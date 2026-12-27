#pragma once
#include <cstdint>
#include <mutex>
#include <atomic>
#include <string>
#include <vector>

namespace bfp {

// High-level item categories for First-Person RPG filtering
enum class FPItemCategory : int {
    All     = 0,
    Weapons = 1,
    Armour  = 2,
    Medical = 3,
    Food    = 4,
    Misc    = 5
};

enum class FPItemSort : int {
    Section = 0,
    Name    = 1,
    Value   = 2,
    Weight  = 3,
    Type    = 4
};

// Snapshot of a single character body part / robotic prosthetic limb
struct FPLimbSnapshot {
    std::string label;
    std::string robotLimbName;
    float health     = 100.0f;
    float stun       = 0.0f;
    float maxHealth  = 100.0f;
    bool  isRobotic  = false;
    int   partType   = 0;
    int   side       = 0;
};

// Snapshot of a single inventory or shop item (100% value-type, safe across threads)
struct FPItemSnapshot {
    uintptr_t      itemId = 0;         // Raw Item* address used strictly as an opaque UI selection ID
    std::string    name;
    std::string    sectionName;        // e.g. "back", "armour", "main", "backpack_content"
    std::string    slotLabel;          // Human-readable slot/location label
    std::string    gradeLabel;         // Manufacturer / material / armour grade
    std::string    crafter;
    std::string    typeLabel;          // e.g. "Katana", "Heavy Armour", "First Aid", "Food"

    FPItemCategory category = FPItemCategory::Misc;
    int            rawObjectType = 0;
    int            rawItemFunction = 0;
    int            rawAttachSlot = 7;  // ATTACH_NONE

    int            quantity = 1;
    int            valueSingle = 0;    // Cats for 1 unit (live market/sell value)
    int            valueTotal = 0;     // Cats for full stack
    int            buyValueSingle = 0; // Estimated buy price when viewing trader stock
    float          weightSingle = 0.0f;
    float          weightTotal = 0.0f;
    float          chargesLeft = 0.0f;
    float          chargesMax = 0.0f;
    float          quality = 0.0f;
    int            level0to100 = 0;
    int            gridW = 1;
    int            gridH = 1;

    bool           isEquipped = false;
    bool           inBackpack = false;
    bool           isTradeItem = false;
    bool           isUnique = false;
    bool           isFromShop = false;
    bool           isGear = false;
    bool           isWeapon = false;
    bool           isCrossbow = false;
    bool           isArmour = false;
    bool           isContainer = false;

    // Weapon / Sword stats
    int            weaponCategory = 5;
    float          cutDamage = 0.0f;
    float          bluntDamage = 0.0f;
    float          minCutDamage = 0.0f;
    float          bleedDamage = 0.0f;
    float          combatWeight = 0.0f;
    int            modAttack = 0;
    int            modDefence = 0;
    int            modIndoors = 0;

    // Armour stats
    int            armourClass = 0;    // 0=Cloth, 1=Light, 2=Medium, 3=Heavy
    int            armourMaterial = 0; // 0=Cloth, 1=Leather, 2=Chain, 3=Metal Plate
    float          cutResist = 0.0f;
    float          bluntResist = 0.0f;
    float          pierceResist = 0.0f;
    float          minCutResist = 0.0f;
    float          cutToStun = 0.0f;
    float          athleticsMult = 1.0f;
    float          stealthMult = 1.0f;
    float          dodgeMult = 1.0f;
    float          combatSpeedMult = 1.0f;
    int            armourAttackBonus = 0;
    int            armourDefBonus = 0;
    int            armourUnarmedBonus = 0;
    int            armourPerceptionBonus = 0;
    float          weatherProtection = 0.0f;

    // Backpack / Container stats
    float          bagWeightMult = 1.0f;
    int            bagItemCount = 0;
    float          bagContentsWeight = 0.0f;
};

// Complete frame snapshot consumed by DrawOverlay()
struct FPInventorySnapshot {
    bool        valid = false;
    std::string charName;
    std::string factionName;
    int         playerCats = 0;
    float       carryWeight = 0.0f;
    float       maxCarryWeight = 40.0f;
    float       encumbranceMult = 1.0f;
    float       strength = 1.0f;
    float       blood = 100.0f;
    bool        hasBackpack = false;
    std::string backpackName;

    // Native window & Trade / Loot detection
    bool        shopOpen = false;
    bool        lootOpen = false;
    bool        nativeCharInvOpen = false;
    bool        nativeAnyInvOpen = false;
    std::string partnerName;
    std::string partnerModeLabel; // "TRADER" or "LOOT"
    int         partnerCats = 0;
    bool        paymentRequired = false;

    std::vector<FPLimbSnapshot> limbs;
    std::vector<FPItemSnapshot> playerItems;
    std::vector<FPItemSnapshot> partnerItems;
};

class FPInventory {
public:
    // Called once per game frame from mainLoop (main thread).
    // Handles I / Tab / Esc hotkeys, live shop/loot detection, and safe memory reads.
    void Update(float dt);

    // Called from D3D11 Present inside ImGui frame to render the 3-pane Kenshi RPG overlay.
    void DrawOverlay();

    // True while our custom FP Inventory / Shop panel is open
    // (camera & combat should release mouse capture and show cursor while true).
    bool IsOpen() const { return open_.load(std::memory_order_acquire); }
    void SetOpen(bool open);
    void Toggle();

    // Live native UI / Shop / Loot status queries
    bool IsShopOpen() const { return shopOpen_.load(std::memory_order_acquire); }
    bool IsLootOpen() const { return lootOpen_.load(std::memory_order_acquire); }
    bool IsNativeInventoryOpen() const { return nativeInvOpen_.load(std::memory_order_acquire); }
    int  GetPlayerCats() const { return playerCats_.load(std::memory_order_acquire); }

    // Request forwarding 'I' to Kenshi so the user can use native drag-and-drop / trade grid
    void RequestOpenNativeGrid();

    // Clear all cached UI/shop/inventory state cleanly on world unload / New Game
    void ResetOnWorldUnload();

private:
    void RefreshSnapshot(void* playerChar);
    void DetectNativeWindowsAndTrade(FPInventorySnapshot& out, void* playerChar);
    void SendNativeInventoryKey();

    std::atomic<bool> open_{false};
    std::atomic<bool> shopOpen_{false};
    std::atomic<bool> lootOpen_{false};
    std::atomic<bool> nativeInvOpen_{false};
    std::atomic<int>  playerCats_{0};
    std::atomic<bool> searchFocused_{false};
    std::atomic<bool> pendingNativeOpen_{false};
    std::atomic<bool> pendingForceRefresh_{false};

    bool  ignoreNextIKey_ = false;
    float refreshAccum_ = 0.0f;
    bool  prevShopOpen_ = false;
    bool  prevLootOpen_ = false;

    // UI state (render thread)
    FPItemCategory filterCat_ = FPItemCategory::All;
    FPItemSort     sortBy_ = FPItemSort::Section;
    bool           sortAsc_ = true;
    bool           viewingPartner_ = false;
    uintptr_t      selectedItemId_ = 0;
    char           searchBuf_[64] = {};

    mutable std::mutex  snapMutex_;
    FPInventorySnapshot snapshot_;
};

FPInventory& GetFPInventory();

} // namespace bfp
