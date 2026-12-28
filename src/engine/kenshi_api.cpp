#include "engine/kenshi_api.h"
#include "core/config.h"
#include "core/sigscan.h"
#include "core/log.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace bfp {

static KenshiAPI g_kenshi;
KenshiAPI& GetKenshi() { return g_kenshi; }

bool KenshiAPI::Init() {
    if (!VerifyAndResolveRVAs(rva)) {
        LogError("KenshiAPI::Init failed to verify core RVAs");
        return false;
    }
    activeChars_.reserve(256);
    LogInfo("KenshiAPI initialized cleanly");
    return true;
}

void* KenshiAPI::GetCameraClass() const {
    uintptr_t base = GetGameBase();
    return ReadField<void*>(reinterpret_cast<void*>(base), rva.camInstancePtr, nullptr);
}

void* KenshiAPI::GetOgreCamera() const {
    void* cam = GetCameraClass();
    return cam ? ReadField<void*>(cam, Off::CAM_OGRE_CAMERA, nullptr) : nullptr;
}

void* KenshiAPI::GetPlayerInterface() const {
    if (IsValidPtr(gameWorld)) {
        void* pi = ReadField<void*>(gameWorld, Off::GW_PLAYER, nullptr);
        if (IsValidPtr(pi)) return pi;
    }
    uintptr_t base = GetGameBase();
    return ReadField<void*>(reinterpret_cast<void*>(base), rva.playerIfacePtr, nullptr);
}

void* KenshiAPI::GetForgottenGUI() const {
    uintptr_t base = GetGameBase();
    if (!base) return nullptr;
    return reinterpret_cast<void*>(base + rva.forgottenGuiObj);
}

bool KenshiAPI::IsGamePaused() const {
    if (!IsValidPtr(gameWorld)) return false;
    return ReadField<uint8_t>(gameWorld, Off::GW_PAUSED, 0) != 0;
}

float KenshiAPI::GetFrameSpeedMult() const {
    if (!IsValidPtr(gameWorld)) return 1.0f;
    float s = ReadField<float>(gameWorld, Off::GW_FRAME_SPEED_MULT, 1.0f);
    return (std::isfinite(s) && s >= 0.0f && s <= 20.0f) ? s : 1.0f;
}

bool KenshiAPI::IsWorldTransitioning() const {
    if (worldTransitioning_.load(std::memory_order_acquire)) return true;
    // Verified in GameWorld::reset (0x36CC03): GameWorld+0x8BA = 1 while resetting/clearing world!
    if (IsValidPtr(gameWorld) && ReadField<uint8_t>(gameWorld, 0x8BA, 0) != 0) return true;
    return false;
}

bool KenshiAPI::IsInCharacterEditor() const {
    void* fg = GetForgottenGUI();
    if (IsValidPtr(fg) && IsValidPtr(ReadField<void*>(fg, Off::FG_CHAR_EDITOR, nullptr))) return true;
    void* pi = GetPlayerInterface();
    if (IsValidPtr(pi) && ReadField<uint8_t>(pi, Off::PI_CHAR_EDITOR_MODE, 0) != 0) return true;
    return false;
}

void KenshiAPI::SanitizeNativeStateBeforeWorldReset() const {
    // Prevent stale queued shop window from old save firing into freshly loaded/new world
    void* fg = GetForgottenGUI();
    if (IsValidPtr(fg)) {
        WriteField<int>(fg, Off::FG_SHOW_TRADE_MSG, 0);
    }
    // Clear CameraClass::objectCurrentlyFollowing WITHOUT touching its vftable (+0x00)!
    // C++ operator= never overwrites a polymorphic object's vptr; zeroing +0x00 poisons the vtable
    // permanently and crashes ActivePlatoon::addCharacter (kenshi_x64.exe+0x7972CC) when loading the next save!
    void* cam = GetCameraClass();
    if (IsValidPtr(cam)) {
        ClearHandPreserveVtable(cam, Off::CAM_FOLLOW_HAND);
    }
    // Restore MOVE_NORMAL (0) on controlled character so CharMovement teardown never sees manual override state
    void* ch = GetControlledCharacter();
    if (IsValidPtr(ch)) {
        ClearCombatMovementLock(ch);
        SetMovementMode(ch, 0 /* MOVE_NORMAL */);
    }
}

bool KenshiAPI::IsAnyNativeUiModalOpen() const {
    void* fg = GetForgottenGUI();
    if (IsValidPtr(fg)) {
        // 1. Trade / Loot window message queued on frame 0 (eliminates Dialogue->Shop 80ms cursor snap!)
        if (ReadField<int>(fg, Off::FG_SHOW_TRADE_MSG, 0) != 0) return true;
        // 2. Any inventory window open (Character, Trader, Animal, Research, Building, Backpack, Corpse!)
        if (ReadField<uint64_t>(fg, Off::FG_OPEN_INV_COUNT, 0) != 0) return true;
        // 3. Plastic surgeon / Character editor window
        if (IsValidPtr(ReadField<void*>(fg, Off::FG_CHAR_EDITOR, nullptr))) return true;
        // 4. Character stats window vector non-empty (verified @ 0x6E2E20)
        void* sb = ReadField<void*>(fg, Off::FG_STATS_BEG, nullptr);
        void* se = ReadField<void*>(fg, Off::FG_STATS_END, nullptr);
        if (sb != se && IsValidPtr(sb) && IsValidPtr(se)) return true;
    }
    void* pi = GetPlayerInterface();
    if (IsValidPtr(pi)) {
        // 5. Native right-click ContextMenu open
        if (IsValidPtr(ReadField<void*>(pi, Off::PI_CONTEXT_MENU_GUI, nullptr))) return true;
        // 6. Base Building placement mode active
        if (IsValidPtr(ReadField<void*>(pi, Off::PI_PLACEMENT_OBJ, nullptr))) return true;
        // 7. Character editor mode flag
        if (ReadField<uint8_t>(pi, Off::PI_CHAR_EDITOR_MODE, 0) != 0) return true;
    }
    return false;
}

void* KenshiAPI::GetControlledCharacter() const {
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi)) return nullptr;

    auto* listPtr = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(pi) + Off::PI_PLAYER_CHARS);
    if (!IsValidPtr(listPtr) || !IsValidPtr(listPtr->stuff) || listPtr->count == 0 || listPtr->count > 512) {
        return nullptr;
    }

    auto matchSquadByHand = [&](const Hand& want) -> void* {
        if (!want.IsValid()) return nullptr;
        for (uint32_t i = 0; i < listPtr->count; ++i) {
            void* ch = listPtr->stuff[i];
            if (!IsValidPtr(ch)) continue;
            Hand h = ReadField<Hand>(ch, Off::CHAR_HANDLE);
            if (h.Equals(want)) return ch;
        }
        return nullptr;
    };

    // Priority 1: PlayerInterface::selectedCharacter (+0xF0) — updated immediately by 1-9, portraits, cycleCharacter!
    if (void* ch = matchSquadByHand(ReadField<Hand>(pi, Off::PI_SELECTED_CHAR_HAND))) {
        return ch;
    }

    // Priority 2: ForgottenGUI::selectedPlayerCharacter (+0x2C0)
    void* fg = GetForgottenGUI();
    if (IsValidPtr(fg)) {
        if (void* ch = matchSquadByHand(ReadField<Hand>(fg, Off::FG_SELECTED_PLAYER_HAND))) {
            return ch;
        }
    }

    // Priority 3: CameraClass::objectCurrentlyFollowing (+0x28)
    void* cam = GetCameraClass();
    if (IsValidPtr(cam)) {
        if (void* ch = matchSquadByHand(ReadField<Hand>(cam, Off::CAM_FOLLOW_HAND))) {
            return ch;
        }
    }

    // Fallback: prefer conscious "Beep" if present, else first conscious player char, else first valid
    void* firstValid = nullptr;
    void* firstConscious = nullptr;
    for (uint32_t i = 0; i < listPtr->count; ++i) {
        void* ch = listPtr->stuff[i];
        if (!IsValidPtr(ch)) continue;
        if (!firstValid) firstValid = ch;
        bool alive = !IsCharacterUnconsciousOrDead(ch);
        if (alive && !firstConscious) firstConscious = ch;
        const char* nm = GetCharacterName(ch);
        if (nm && std::strcmp(nm, "Beep") == 0 && alive) {
            return ch;
        }
    }
    return firstConscious ? firstConscious : firstValid;
}

bool KenshiAPI::SelectPlayerCharacterIndex(int index) const {
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi) || index < 0 || !rva.piSelectPlayerChar) return false;
    using FnSel = void (*)(void*, int, bool, bool);
    auto fn = reinterpret_cast<FnSel>(GetGameBase() + rva.piSelectPlayerChar);
    fn(pi, index, false, true);
    void* ch = GetControlledCharacter();
    if (IsValidPtr(ch)) FollowCharacter(ch);
    return IsValidPtr(ch);
}

bool KenshiAPI::CyclePlayerCharacter(int delta) const {
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi) || delta == 0 || !rva.piCycleChar) return false;
    using FnCycle = void (*)(void*, int);
    auto fn = reinterpret_cast<FnCycle>(GetGameBase() + rva.piCycleChar);
    fn(pi, delta);
    void* ch = GetControlledCharacter();
    if (IsValidPtr(ch)) FollowCharacter(ch);
    return IsValidPtr(ch);
}

void KenshiAPI::FollowCharacter(void* ch) const {
    if (!IsValidPtr(ch) || !rva.camFollowObject) return;
    void* cam = GetCameraClass();
    if (!IsValidPtr(cam)) return;
    Hand h = ReadField<Hand>(ch, Off::CHAR_HANDLE);
    if (!h.IsValid()) return;
    using FnFollow = void (*)(void*, const Hand*);
    auto fn = reinterpret_cast<FnFollow>(GetGameBase() + rva.camFollowObject);
    fn(cam, &h);
}

std::vector<void*> KenshiAPI::GetObjectsWithinSphere(const Vec3& center, float radius, int itemType, void* skip) const {
    std::vector<void*> out;
    if (!IsValidPtr(gameWorld) || !rva.gwObjectsInSphere || !center.IsFinite() || radius <= 0.0f) return out;

    // Pre-size stack buffer with cap=1024 so Kenshi's Lektor::push_back writes in-place without
    // allocating from Kenshi's CRT heap (avoiding cross-CRT free completely!).
    void* stackBuf[1024];
    Lektor<void*> lek{};
    lek.unk0 = 0;
    lek.count = 0;
    lek.cap = 1024;
    lek.stuff = stackBuf;

    using FnSphere = void (*)(void*, Lektor<void*>*, const Vec3*, float, int, int, void*);
    auto fn = reinterpret_cast<FnSphere>(GetGameBase() + rva.gwObjectsInSphere);
    fn(gameWorld, &lek, &center, radius, itemType, 512, skip);

    uint32_t n = std::min<uint32_t>(lek.count, 512u);
    if (IsValidPtr(lek.stuff) && n > 0) {
        out.reserve(n);
        for (uint32_t i = 0; i < n; ++i) {
            if (IsValidPtr(lek.stuff[i])) out.push_back(lek.stuff[i]);
        }
    }
    return out;
}

void* KenshiAPI::ResolveHandleObject(const Hand& h) const {
    if (!h.IsValid()) return nullptr;
    if (h.type == 1) {
        void* pi = GetPlayerInterface();
        if (IsValidPtr(pi)) {
            auto* listPtr = reinterpret_cast<const Lektor<void*>*>(
                reinterpret_cast<const uint8_t*>(pi) + Off::PI_PLAYER_CHARS);
            if (IsValidPtr(listPtr) && IsValidPtr(listPtr->stuff) && listPtr->count <= 512) {
                for (uint32_t i = 0; i < listPtr->count; ++i) {
                    void* c = listPtr->stuff[i];
                    if (IsValidPtr(c) && ReadField<Hand>(c, Off::CHAR_HANDLE).Equals(h)) return c;
                }
            }
        }
    }
    void* ctrl = GetControlledCharacter();
    if (!IsValidPtr(ctrl)) return nullptr;
    Vec3 p = GetCharacterPosition(ctrl);
    auto objs = GetObjectsWithinSphere(p, 120.0f, static_cast<int>(h.type), nullptr);
    for (void* o : objs) {
        if (IsValidPtr(o) && ReadField<Hand>(o, Off::CHAR_HANDLE).Equals(h)) return o;
    }
    return nullptr;
}

CharRpgState KenshiAPI::GetCharRpgState(void* ch) const {
    CharRpgState st{};
    if (!IsValidPtr(ch)) return st;

    int inSome = ReadField<int>(ch, Off::CHAR_IN_SOMETHING, 0);
    st.inBed  = (inSome == 1);
    st.inCage = (inSome == 2);
    st.inWhat = ReadField<Hand>(ch, Off::CHAR_IN_WHAT);

    st.isBeingCarried = (ReadField<uint8_t>(ch, Off::CHAR_IS_BEING_CARRIED, 0) != 0);
    st.isCarrying     = (ReadField<uint8_t>(ch, Off::CHAR_IS_CARRYING, 0) != 0);
    st.carryingLeft   = (ReadField<uint8_t>(ch, Off::CHAR_CARRYING_LEFT, 0) != 0);
    st.carryingObj    = ReadField<Hand>(ch, Off::CHAR_CARRYING_OBJ);
    st.isChained      = (ReadField<uint8_t>(ch, Off::CHAR_IS_CHAINED, 0) != 0);
    // CRITICAL: Character::isGettingEaten (+0x279) is a 3-bit bitfield (bits 0..2 only!).
    // Character::Character() initializes it via `and byte ptr [rdi+0x279], 0xF8`, leaving bits 3..7
    // as uninitialized heap garbage — MUST mask with 0x07 (verified @ 0x412459, 0x4356FA, 0x5D00CB)!
    st.isGettingEaten = ((ReadField<uint8_t>(ch, Off::CHAR_GETTING_EATEN, 0) & 0x07u) != 0);
    st.isUsingTurret  = ReadField<Hand>(ch, Off::CHAR_USING_TURRET).IsValid();

    void* sb = ReadField<void*>(ch, Off::CHAR_STATE_BROADCAST, nullptr);
    if (IsValidPtr(sb)) {
        int ss = ReadField<int>(sb, 0, 0);
        if (ss >= 0 && ss <= 3) st.slaveState = ss;
    }

    st.jobsEnabled    = GetStandingOrder(ch, 15 /* M_SET_ORDER_CHASE = JOBS */);
    st.holdEnabled    = GetStandingOrder(ch, 12 /* HOLD */);
    st.passiveEnabled = GetStandingOrder(ch, 13 /* PASSIVE */);
    st.permajobCount  = GetPermajobCount(ch);
    return st;
}

bool KenshiAPI::GetStandingOrder(void* ch, int order) const {
    if (!IsValidPtr(ch) || !rva.charGetStandingOrder) return false;
    if (order == 15) {
        void* ai = ReadField<void*>(ch, Off::CHAR_AI, nullptr);
        if (!IsValidPtr(ai) || !IsValidPtr(ReadField<void*>(ai, 0x20, nullptr))) return false;
    } else if (!IsValidPtr(ReadField<void*>(ch, Off::CHAR_STATS, nullptr))) {
        return false;
    }
    using FnGetOrder = bool (*)(void*, int);
    auto fn = reinterpret_cast<FnGetOrder>(GetGameBase() + rva.charGetStandingOrder);
    return fn(ch, order);
}

void KenshiAPI::SetStandingOrder(void* ch, int order, bool on) const {
    if (!IsValidPtr(ch) || !rva.charSetStandingOrder) return;
    if (order == 15) {
        void* ai = ReadField<void*>(ch, Off::CHAR_AI, nullptr);
        if (!IsValidPtr(ai) || !IsValidPtr(ReadField<void*>(ai, 0x20, nullptr))) return;
    } else if (!IsValidPtr(ReadField<void*>(ch, Off::CHAR_STATS, nullptr))) {
        return;
    }
    using FnSetOrder = void (*)(void*, int, bool);
    auto fn = reinterpret_cast<FnSetOrder>(GetGameBase() + rva.charSetStandingOrder);
    fn(ch, order, on);
}

bool KenshiAPI::AddJob(void* ch, int taskType, void* targetObj, bool shift, bool addDontClear, const Vec3& pos) const {
    if (!IsValidPtr(ch) || !rva.charAddJob) return false;
    void* ai = ReadField<void*>(ch, Off::CHAR_AI, nullptr);
    if (!IsValidPtr(ai) || !IsValidPtr(ReadField<void*>(ai, 0x20, nullptr))) return false;
    if (!IsValidPtr(ReadField<void*>(ch, Off::CHAR_STATS, nullptr))) return false;
    using FnAddJob = void (*)(void*, int, void*, bool, bool, const Vec3*);
    auto fn = reinterpret_cast<FnAddJob>(GetGameBase() + rva.charAddJob);
    fn(ch, taskType, targetObj, shift, addDontClear, &pos);
    return true;
}

int KenshiAPI::GetPermajobCount(void* ch) const {
    if (!IsValidPtr(ch) || !rva.charGetPermajobCount) return 0;
    void* ai = ReadField<void*>(ch, Off::CHAR_AI, nullptr);
    if (!IsValidPtr(ai) || !IsValidPtr(ReadField<void*>(ai, 0x20, nullptr))) return 0;
    using FnCnt = int (*)(void*);
    auto fn = reinterpret_cast<FnCnt>(GetGameBase() + rva.charGetPermajobCount);
    int c = fn(ch);
    return (c >= 0 && c < 128) ? c : 0;
}

bool KenshiAPI::OpenShareInventory(void* charA, void* charB) const {
    void* fg = GetForgottenGUI();
    if (!IsValidPtr(fg) || !IsValidPtr(charA) || !IsValidPtr(charB) || !rva.fgShowTradeWindow) return false;
    Hand hA = ReadField<Hand>(charA, Off::CHAR_HANDLE);
    Hand hB = ReadField<Hand>(charB, Off::CHAR_HANDLE);
    if (!hA.IsValid() || !hB.IsValid()) return false;
    using FnShowTrade = void (*)(void*, const Hand*, const Hand*, int);
    auto fn = reinterpret_cast<FnShowTrade>(GetGameBase() + rva.fgShowTradeWindow);
    fn(fg, &hA, &hB, 2 /* TradeWindowType::TW_LOOTING */);
    return true;
}

bool KenshiAPI::ShowContextMenu(void* rootObj) const {
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi) || !IsValidPtr(rootObj) || !rva.ctxMenuShow) return false;
    void* ctxMenu = reinterpret_cast<uint8_t*>(pi) + Off::PI_CONTEXT_MENU;
    using FnShowCtx = void (*)(void*, bool, void*);
    auto fn = reinterpret_cast<FnShowCtx>(GetGameBase() + rva.ctxMenuShow);
    fn(ctxMenu, true, rootObj);
    return true;
}

void KenshiAPI::UpdateCameraAudio(void* camClass) const {
    if (!IsValidPtr(camClass) || !rva.camUpdateAudio) return;
    // Verified @ 0x6B0140: calls AK::SoundEngine::SetListenerPosition, Camera_Height/Time_of_Day RTPCs,
    // biome ambient/music switches, and indoor/outdoor reverb!
    using FnUpdateAudio = void (*)(void*);
    auto fn = reinterpret_cast<FnUpdateAudio>(GetGameBase() + rva.camUpdateAudio);
    fn(camClass);
}

bool KenshiAPI::IsPlayerCharacter(void* ch) const {
    if (!IsValidPtr(ch)) return false;
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi)) return false;
    auto* listPtr = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(pi) + Off::PI_PLAYER_CHARS);
    if (!IsValidPtr(listPtr) || !IsValidPtr(listPtr->stuff) || listPtr->count > 512) return false;
    for (uint32_t i = 0; i < listPtr->count; ++i) {
        if (listPtr->stuff[i] == ch) return true;
    }
    return false;
}

void KenshiAPI::RegisterActiveCharacter(void* ch) {
    if (!IsValidPtr(ch)) return;
    std::lock_guard<std::mutex> lock(activeCharsMutex_);
    for (auto& e : activeChars_) {
        if (e.ch == ch) {
            e.lastSeenFrame = frameCounter_;
            return;
        }
    }
    if (activeChars_.size() < 2048) {
        activeChars_.push_back({ch, frameCounter_});
    }
}

void KenshiAPI::PruneActiveCharacters() {
    std::lock_guard<std::mutex> lock(activeCharsMutex_);
    ++frameCounter_;
    activeChars_.erase(
        std::remove_if(activeChars_.begin(), activeChars_.end(),
            [this](const ActiveCharEntry& e) {
                return (frameCounter_ - e.lastSeenFrame) > 30;
            }),
        activeChars_.end());
}

void KenshiAPI::ClearActiveCharacters() {
    std::lock_guard<std::mutex> lock(activeCharsMutex_);
    activeChars_.clear();
}

std::vector<void*> KenshiAPI::GetNearbyCharacters(const Vec3& center, float maxDist, void* excludeChar) const {
    std::vector<void*> snapshot;
    {
        std::lock_guard<std::mutex> lock(activeCharsMutex_);
        snapshot.reserve(activeChars_.size());
        for (const auto& e : activeChars_) {
            if (IsValidPtr(e.ch) && e.ch != excludeChar) snapshot.push_back(e.ch);
        }
    }
    std::vector<void*> out;
    float maxDistSq = maxDist * maxDist;
    for (void* ch : snapshot) {
        Vec3 pos = GetCharacterPosition(ch);
        if (!pos.IsFinite()) continue;
        if ((pos - center).LengthSq() <= maxDistSq) {
            out.push_back(ch);
        }
    }
    return out;
}

bool KenshiAPI::IsCharacterHuman(void* ch) const {
    if (!IsValidPtr(ch)) return false;
    void** vtbl = ReadField<void**>(ch, 0, nullptr);
    if (!IsValidPtr(vtbl)) return false;
    // Verified in Character::hitByMeleeAttack @ 0x439BA8: vtable[+0x250] returns CharacterHuman* (nullptr for animals!)
    using FnAsHuman = void* (*)(void*);
    auto fn = reinterpret_cast<FnAsHuman>(vtbl[0x250 / sizeof(void*)]);
    if (!IsValidPtr(reinterpret_cast<void*>(fn))) return false;
    return fn(ch) != nullptr;
}

bool KenshiAPI::IsCharacterDead(void* ch) const {
    void* med = GetMedicalSystem(ch);
    if (!IsValidPtr(med)) return true;
    return ReadField<uint8_t>(med, Off::MED_DEAD, 0) != 0;
}

const char* KenshiAPI::GetCharacterName(void* ch) const {
    if (!IsValidPtr(ch)) return "";
    const auto* str = reinterpret_cast<const MsvcString*>(
        reinterpret_cast<const uint8_t*>(ch) + Off::CHAR_NAME);
    return str->c_str();
}

void* KenshiAPI::GetCharacterFaction(void* ch) const {
    return ReadField<void*>(ch, Off::CHAR_FACTION, nullptr);
}

bool KenshiAPI::AreSameFaction(void* a, void* b) const {
    void* fa = GetCharacterFaction(a);
    void* fb = GetCharacterFaction(b);
    return fa != nullptr && fa == fb;
}

Vec3 KenshiAPI::GetCharacterPosition(void* ch) const {
    if (!IsValidPtr(ch)) return {};
    void** vtbl = ReadField<void**>(ch, 0, nullptr);
    if (!IsValidPtr(vtbl)) return {};
    using FnGetPos = Vec3* (*)(void*, Vec3*);
    auto fn = reinterpret_cast<FnGetPos>(vtbl[Off::CHAR_VT_GET_POSITION]);
    if (!IsValidPtr(reinterpret_cast<void*>(fn))) return {};
    Vec3 out{};
    fn(ch, &out);
    return out;
}

bool KenshiAPI::GetBoneWorldPosition(void* ch, const char* boneName, Vec3& outPos) const {
    if (!IsValidPtr(ch) || !boneName || !rva.getBoneWorldPos) return false;
    void* anim = GetAnimationClass(ch);
    if (!IsValidPtr(anim)) return false;

    using FnGetBoneWorld = Vec3* (*)(void*, Vec3*, const MsvcString*);
    auto fn = reinterpret_cast<FnGetBoneWorld>(GetGameBase() + rva.getBoneWorldPos);
    MsvcString mstr(boneName);
    Vec3 res{};
    fn(ch, &res, &mstr);
    if (!res.IsFinite()) return false;
    // Guard against zero-return on missing bone
    if (res.LengthSq() < 1e-4f) return false;
    outPos = res;
    return true;
}

void* KenshiAPI::GetAnimationClass(void* ch) const {
    return ReadField<void*>(ch, Off::CHAR_ANIM, nullptr);
}

void* KenshiAPI::GetMovementClass(void* ch) const {
    return ReadField<void*>(ch, Off::CHAR_MOVEMENT, nullptr);
}

void* KenshiAPI::GetCombatClass(void* ch) const {
    if (!IsValidPtr(ch) || !rva.getCombatClass) return nullptr;
    using FnGetCC = void* (*)(void*);
    auto fn = reinterpret_cast<FnGetCC>(GetGameBase() + rva.getCombatClass);
    return fn(ch);
}

void* KenshiAPI::GetMedicalSystem(void* ch) const {
    if (!IsValidPtr(ch)) return nullptr;
    return reinterpret_cast<uint8_t*>(ch) + Off::CHAR_MEDICAL;
}

bool KenshiAPI::IsCharacterUnconsciousOrDead(void* ch) const {
    void* med = GetMedicalSystem(ch);
    if (!IsValidPtr(med)) return true;
    bool ko = ReadField<uint8_t>(med, Off::MED_UNCONSCIOUS, 0) != 0;
    bool dead = ReadField<uint8_t>(med, Off::MED_DEAD, 0) != 0;
    return ko || dead;
}

bool KenshiAPI::IsCharacterRagdolled(void* ch) const {
    void* anim = GetAnimationClass(ch);
    if (!IsValidPtr(anim)) return false;
    return ReadField<uint32_t>(anim, Off::ANIM_RAGDOLL_MASK, 0) != 0;
}

bool KenshiAPI::IsCharacterStumbling(void* ch) const {
    void* anim = GetAnimationClass(ch);
    if (!IsValidPtr(anim)) return false;
    // Verified in Character::_startStumble (0x439371) & AnimationClass::isMovementLocked (0x51C876):
    // anim + 0x228 holds the active stumble animation pointer whenever a character is staggered!
    return IsValidPtr(ReadField<void*>(anim, 0x228, nullptr));
}

void KenshiAPI::ClearCombatMovementLock(void* ch) const {
    if (!IsValidPtr(ch) || IsCharacterUnconsciousOrDead(ch) || IsCharacterRagdolled(ch) || IsCharacterStumbling(ch)) {
        return;
    }
    // Verified in CharMovement::update (0x66009E) & CharMovement::setMovementLocked (0x65E240):
    // Calling the REAL CharMovement::setMovementLocked(mov, false) clears mov+0x37C AND restores
    // the Havok character physics state [phys+0x88] via 0x144100 (whereas a raw byte write to
    // mov+0x37C alone leaves phys+0x88 stale!). AnimationClass::isMovementLocked (0x51C870) is
    // hooked per-player in dllmain.cpp so we never mutate shared AnimationData templates.
    void* mov = GetMovementClass(ch);
    if (IsValidPtr(mov)) {
        using FnSetLocked = void (*)(void*, bool);
        auto fnSetLocked = reinterpret_cast<FnSetLocked>(GetGameBase() + 0x65E240);
        fnSetLocked(mov, false);
    }
}

WeaponInfo KenshiAPI::GetWeaponInfo(void* ch) const {
    WeaponInfo info{};
    if (!IsValidPtr(ch)) return info;

    // Detect robotic arms independently so the FP viewmodel renders real cybernetic arms!
    void* med = GetMedicalSystem(ch);
    if (IsValidPtr(med)) {
        void* lArm = ReadField<void*>(med, Off::MED_LEFT_ARM, nullptr);
        void* rArm = ReadField<void*>(med, Off::MED_RIGHT_ARM, nullptr);
        if (IsValidPtr(lArm)) info.leftArmRobotic  = IsValidPtr(ReadField<void*>(lArm, Off::HPS_ROBOT_LIMB, nullptr));
        if (IsValidPtr(rArm)) info.rightArmRobotic = IsValidPtr(ReadField<void*>(rArm, Off::HPS_ROBOT_LIMB, nullptr));
    }

    const char* nm = GetCharacterName(ch);
    if (nm && (std::strstr(nm, "Beep") || std::strstr(nm, "beep") || std::strstr(nm, "Hive"))) {
        info.isHiver = true;
    }

    // CRITICAL: CHAR_WEAPON_IN_HANDS (+0x6D8) ONLY exists on CharacterHuman (sizeof(Character) == 0x6D8)!
    // Reading +0x6D8 on CharacterAnimal (Beak Thing, Bonedog, Garru) is an out-of-bounds read -> crash!
    bool isHuman = IsCharacterHuman(ch);
    void* unarmedDummy = ReadField<void*>(ch, 0x6D0, nullptr);
    void* inHands = isHuman ? ReadField<void*>(ch, Off::CHAR_WEAPON_IN_HANDS, nullptr) : nullptr;
    if (inHands == unarmedDummy) inHands = nullptr;
    void* cur = inHands;
    if (!IsValidPtr(cur) && isHuman) {
        void** vtbl = ReadField<void**>(ch, 0, nullptr);
        if (IsValidPtr(vtbl)) {
            using FnGetWeapon = void* (*)(void*);
            auto fn = reinterpret_cast<FnGetWeapon>(vtbl[Off::CHAR_VT_GET_CUR_WEAPON]);
            if (IsValidPtr(reinterpret_cast<void*>(fn))) {
                cur = fn(ch);
                if (cur == unarmedDummy) cur = nullptr;
            }
        }
    }

    if (IsValidPtr(cur)) {
        const auto* nameStr = reinterpret_cast<const MsvcString*>(
            reinterpret_cast<const uint8_t*>(cur) + 0x18);
        if (nameStr && nameStr->c_str() && nameStr->c_str()[0] != '\0') {
            info.weaponName = nameStr->c_str();
        }
        int cat = ReadField<int>(cur, 0x234, 5); // Weapon::category
        bool isMeleeSword = (cat >= 0 && cat <= 4) || (cat == 8);
        bool isCrossbowCat = (cat == 6);
        if (isCrossbowCat) {
            // Crossbow (+0x240 is GunClass*, NOT float cutDamage!)
            info.weaponPtr = cur;
            info.isDrawn = IsValidPtr(inHands) && (inHands == cur);
            info.rawCategory = 6;
            info.isCrossbow = true;
            info.crossbowModel = DetectCrossbowModel(info.weaponName.c_str());
            info.gunPtr = ReadField<void*>(cur, 0x240, nullptr);
            info.ammoLoaded = IsValidPtr(info.gunPtr) ? ReadField<int>(info.gunPtr, 0x20, 0) : 0;
            info.cutDamage = 0.0f;
            info.bluntDamage = 0.0f;
            info.estimatedLength = 9.0f;
            info.style = info.isDrawn ? WSTYLE_CROSSBOW : WSTYLE_UNARMED;
        } else if (isMeleeSword) {
            info.weaponPtr = cur;
            info.isDrawn = IsValidPtr(inHands) && (inHands == cur);
            info.rawCategory = cat;
            float cut = ReadField<float>(cur, Off::SWORD_CUT_DAMAGE, 0.0f);
            float blunt = ReadField<float>(cur, Off::SWORD_BLUNT_DAMAGE, 0.0f);
            if (std::isfinite(cut) && cut >= 0.0f && cut < 500.0f) info.cutDamage = cut;
            if (std::isfinite(blunt) && blunt >= 0.0f && blunt < 500.0f) info.bluntDamage = blunt;

            switch (cat) {
                case 0:  info.style = WSTYLE_KATANA;  info.estimatedLength = 13.5f; break;
                case 1:  info.style = WSTYLE_SABRE;   info.estimatedLength = 13.0f; break;
                case 2:  info.style = WSTYLE_BLUNT;   info.estimatedLength = 11.0f; break;
                case 3:  info.style = WSTYLE_HEAVY;   info.estimatedLength = 18.0f; break;
                case 4:  info.style = WSTYLE_HACKER;  info.estimatedLength = 13.5f; break;
                case 8:  info.style = WSTYLE_POLEARM; info.estimatedLength = 19.5f; break;
                default: info.style = WSTYLE_KATANA;  info.estimatedLength = 13.0f; break;
            }
            if (info.isDrawn) {
                void* stats = ReadField<void*>(ch, Off::CHAR_STATS, nullptr);
                if (IsValidPtr(stats)) {
                    float nativeLen = ReadField<float>(stats, 0x200, 0.0f);
                    if (std::isfinite(nativeLen) && nativeLen >= 6.0f && nativeLen <= 60.0f) {
                        info.estimatedLength = std::clamp(nativeLen * 0.62f, 5.5f, 24.0f);
                    }
                }
            } else {
                info.style = WSTYLE_UNARMED;
                info.estimatedLength = 2.2f;
            }
        } else {
            info.style = WSTYLE_UNARMED;
            info.cutDamage = 2.0f;
            info.bluntDamage = 14.0f;
            info.estimatedLength = 2.2f;
            info.isDrawn = false;
        }
    } else {
        info.style = WSTYLE_UNARMED;
        info.cutDamage = 2.0f;
        info.bluntDamage = 14.0f;
        info.estimatedLength = 2.2f;
        info.isDrawn = false;
    }
    info.skillLevel = GetWeaponSkillLevel(ch, info.style);
    return info;
}

float KenshiAPI::GetRangedSkillMult(void* ch) const {
    if (!IsValidPtr(ch)) return 1.0f;
    void* stats = ReadField<void*>(ch, Off::CHAR_STATS, nullptr);
    if (!IsValidPtr(stats)) return 1.0f;
    float mult = ReadField<float>(stats, Off::STATS_SKILL_MULT_RANGED, 1.0f);
    if (!std::isfinite(mult) || mult <= 0.0f) return 1.0f;
    return std::clamp(mult, 0.25f, 2.5f);
}

float KenshiAPI::GetWeaponSkillLevel(void* ch, WeaponStyle style) const {
    if (!IsValidPtr(ch)) return 0.0f;
    int dbgOverride = GetConfig().debugSkillLevelOverride;
    if (dbgOverride >= 0 && IsPlayerCharacter(ch)) {
        return std::clamp(static_cast<float>(dbgOverride), 0.0f, 150.0f);
    }
    void* stats = ReadField<void*>(ch, Off::CHAR_STATS, nullptr);
    if (!IsValidPtr(stats)) return 0.0f;

    float baseSkill = 0.0f;
    float mult = 1.0f;
    int bonus = 0;
    switch (style) {
        case WSTYLE_KATANA:
            baseSkill = ReadField<float>(stats, Off::STATS_KATANAS, 0.0f);
            bonus     = ReadField<int>(stats, Off::STATS_BONUS_ATTACK, 0);
            break;
        case WSTYLE_SABRE:
            baseSkill = ReadField<float>(stats, Off::STATS_SABRES, 0.0f);
            bonus     = ReadField<int>(stats, Off::STATS_BONUS_ATTACK, 0);
            break;
        case WSTYLE_HACKER:
            baseSkill = ReadField<float>(stats, Off::STATS_HACKERS, 0.0f);
            bonus     = ReadField<int>(stats, Off::STATS_BONUS_ATTACK, 0);
            break;
        case WSTYLE_BLUNT:
            baseSkill = ReadField<float>(stats, Off::STATS_BLUNT, 0.0f);
            bonus     = ReadField<int>(stats, Off::STATS_BONUS_ATTACK, 0);
            break;
        case WSTYLE_HEAVY:
            baseSkill = ReadField<float>(stats, Off::STATS_HEAVY_WEAPONS, 0.0f);
            bonus     = ReadField<int>(stats, Off::STATS_BONUS_ATTACK, 0);
            break;
        case WSTYLE_POLEARM:
            baseSkill = ReadField<float>(stats, Off::STATS_POLEARMS, 0.0f);
            bonus     = ReadField<int>(stats, Off::STATS_BONUS_ATTACK, 0);
            break;
        case WSTYLE_CROSSBOW:
            baseSkill = ReadField<float>(stats, Off::STATS_BOWS, 0.0f);
            mult      = GetRangedSkillMult(ch);
            break;
        case WSTYLE_UNARMED:
        default:
            baseSkill = ReadField<float>(stats, Off::STATS_UNARMED, 0.0f);
            bonus     = ReadField<int>(stats, Off::STATS_BONUS_UNARMED, 0);
            break;
    }
    if (!std::isfinite(baseSkill)) baseSkill = 0.0f;
    bonus = std::clamp(bonus, -40, 40);
    return std::clamp(baseSkill * mult + static_cast<float>(bonus), 0.0f, 150.0f);
}

namespace {
void* FindWeaponInInventorySlot(void* ch, const char* wantSlot) {
    if (!IsValidPtr(ch) || !wantSlot) return nullptr;
    void* inv = ReadField<void*>(ch, 0x2E8, nullptr);
    if (!IsValidPtr(inv)) return nullptr;

    auto* secList = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(inv) + 0x68);
    if (!IsValidPtr(secList) || !IsValidPtr(secList->stuff) || secList->count == 0 || secList->count > 64) {
        return nullptr;
    }
    struct SecItem { void* item; uint16_t x, y, w, h; };
    for (uint32_t s = 0; s < secList->count; ++s) {
        void* sec = secList->stuff[s];
        if (!IsValidPtr(sec)) continue;
        const auto* nm = reinterpret_cast<const MsvcString*>(
            reinterpret_cast<const uint8_t*>(sec) + 0x08);
        if (!nm || !nm->c_str() || std::strcmp(nm->c_str(), wantSlot) != 0) continue;

        const auto* beg = ReadField<const SecItem*>(sec, 0x40, nullptr);
        const auto* end = ReadField<const SecItem*>(sec, 0x48, nullptr);
        if (!IsValidPtr(beg) || !IsValidPtr(end) || end <= beg) continue;
        size_t n = std::min<size_t>(static_cast<size_t>(end - beg), 32);
        for (size_t i = 0; i < n; ++i) {
            if (IsValidPtr(beg[i].item)) return beg[i].item;
        }
    }
    return nullptr;
}
} // namespace

bool KenshiAPI::IsWeaponInHands(void* ch) const {
    if (!IsCharacterHuman(ch)) return false;
    void* inHands = ReadField<void*>(ch, Off::CHAR_WEAPON_IN_HANDS, nullptr);
    void* unarmedDummy = ReadField<void*>(ch, 0x6D0, nullptr);
    if (!IsValidPtr(inHands) || inHands == unarmedDummy) return false;
    int cat = ReadField<int>(inHands, 0x234, 5);
    return (cat >= 0 && cat <= 4) || (cat == 6) || (cat == 8);
}

bool KenshiAPI::HasWeaponInSlot(void* ch, const char* slotName) const {
    if (!IsCharacterHuman(ch)) return false;
    void* w = FindWeaponInInventorySlot(ch, slotName);
    if (!IsValidPtr(w)) return false;
    int cat = ReadField<int>(w, 0x234, 5);
    return (cat >= 0 && cat <= 4) || (cat == 6) || (cat == 8);
}

const char* KenshiAPI::GetDrawnWeaponSlot(void* ch) const {
    if (!IsWeaponInHands(ch)) return nullptr;
    void* inHands = ReadField<void*>(ch, Off::CHAR_WEAPON_IN_HANDS, nullptr);
    if (inHands == FindWeaponInInventorySlot(ch, "back")) return "back";
    if (inHands == FindWeaponInInventorySlot(ch, "hip"))  return "hip";
    // Fallback: read CharacterHuman::weaponSlotStr (+0x6E0)
    const auto* slotStr = reinterpret_cast<const MsvcString*>(
        reinterpret_cast<const uint8_t*>(ch) + 0x6E0);
    if (slotStr && slotStr->c_str()) {
        if (std::strcmp(slotStr->c_str(), "back") == 0) return "back";
        if (std::strcmp(slotStr->c_str(), "hip") == 0)  return "hip";
    }
    return nullptr;
}

bool KenshiAPI::DrawWeaponFromSlot(void* ch, const char* preferredSlot, const char** outSlotUsed, const char** outName) const {
    if (!IsCharacterHuman(ch)) return false;

    const char* order[2] = {"back", "hip"};
    if (preferredSlot && std::strcmp(preferredSlot, "hip") == 0) {
        order[0] = "hip";
        order[1] = "back";
    }

    void* bestWeap = nullptr;
    const char* bestSlot = nullptr;
    for (const char* s : order) {
        void* w = FindWeaponInInventorySlot(ch, s);
        if (IsValidPtr(w)) {
            int cat = ReadField<int>(w, 0x234, 5);
            if ((cat >= 0 && cat <= 4) || (cat == 6) || (cat == 8)) {
                bestWeap = w;
                bestSlot = s;
                break;
            }
        }
    }

    if (!IsValidPtr(bestWeap) || !bestSlot) {
        LogInfo("[WEAPON] DrawWeapon(ch=%p): no equipped weapon found in 'back' or 'hip'", ch);
        return false;
    }

    // CharacterHuman::drawWeapon(void* this, Weapon* weapon, MsvcString slotName) @ RVA 0x5DBF80
    // Both "back" and "hip" are SSO strings (< 16 chars, res=15), safe across CRT boundaries!
    using FnDrawWeapon = bool (*)(void*, void*, MsvcString*);
    auto fn = reinterpret_cast<FnDrawWeapon>(GetGameBase() + 0x5DBF80);
    MsvcString slotStr(bestSlot);
    bool ok = fn(ch, bestWeap, &slotStr);
    void* inHands = ReadField<void*>(ch, Off::CHAR_WEAPON_IN_HANDS, nullptr);
    int cat = IsValidPtr(inHands) ? ReadField<int>(inHands, 0x234, -1) : -1;
    void* stats = ReadField<void*>(ch, Off::CHAR_STATS, nullptr);
    float nativeLen = IsValidPtr(stats) ? ReadField<float>(stats, 0x200, 0.0f) : 0.0f;
    const char* wName = IsValidPtr(bestWeap)
        ? reinterpret_cast<const MsvcString*>(reinterpret_cast<const uint8_t*>(bestWeap) + 0x18)->c_str()
        : "?";
    if (outSlotUsed) *outSlotUsed = bestSlot;
    if (outName) *outName = wName ? wName : "Weapon";
    LogInfo("[WEAPON] DrawWeapon(ch=%p, weap=%p \"%s\", slot=\"%s\") -> ok=%d inHands=%p cat=%d nativeLen=%.1f",
            ch, bestWeap, wName ? wName : "?", bestSlot, ok ? 1 : 0, inHands, cat, nativeLen);
    return ok && IsValidPtr(inHands);
}

bool KenshiAPI::DrawWeapon(void* ch) const {
    return DrawWeaponFromSlot(ch, "back");
}

void KenshiAPI::SheatheWeapon(void* ch) const {
    if (!IsCharacterHuman(ch)) return;
    // CharacterHuman::sheatheWeapon(void* this) @ RVA 0x5CC820
    using FnSheathe = void (*)(void*);
    auto fn = reinterpret_cast<FnSheathe>(GetGameBase() + 0x5CC820);
    fn(ch);
    LogInfo("[WEAPON] SheatheWeapon(ch=%p) -> inHands=%p",
            ch, ReadField<void*>(ch, Off::CHAR_WEAPON_IN_HANDS, nullptr));
}

bool KenshiAPI::HasCrossbowAmmo(void* ch, void* gunPtr) const {
    if (!IsValidPtr(ch) || !IsValidPtr(gunPtr)) return false;
    if (ReadField<int>(gunPtr, 0x20, 0) > 0) return true;
    void* ammoData = ReadField<void*>(gunPtr, 0x58, nullptr);
    if (!IsValidPtr(ammoData)) return true;
    void** vtbl = ReadField<void**>(ch, 0, nullptr);
    if (!IsValidPtr(vtbl)) return false;
    using FnHasAmmo = bool (*)(void*, void*);
    auto fn = reinterpret_cast<FnHasAmmo>(vtbl[0x178 / sizeof(void*)]);
    if (!IsValidPtr(reinterpret_cast<void*>(fn))) return false;
    return fn(ch, ammoData);
}

void KenshiAPI::UpdateCrossbowTransform(void* ch, void* gunPtr) const {
    if (!IsValidPtr(ch) || !IsValidPtr(gunPtr)) return;

    // 1. Initialize GunClass mesh/chambered bolt/loaded bowstring if not yet built (0x435AD0)
    using FnPreFire = void (*)(void*);
    auto fnPreFire = reinterpret_cast<FnPreFire>(GetGameBase() + 0x435AD0);
    fnPreFire(gunPtr);

    // 2. CRITICAL: Call GunClassPersonal::update (vtable[+0x10] @ 0x4351F0) every frame!
    //    Updates gun+0xE4 (muzzlePos) and gun+0xF0 (muzzleOri) from the live 3D crossbow TagPoint!
    //    Without this, gun+0xE4 stays at (0,0,0) and bolts spawn 50 km away at world origin!
    void** vtbl = ReadField<void**>(gunPtr, 0, nullptr);
    if (IsValidPtr(vtbl)) {
        using FnGunUpdate = void (*)(void*, const Vec3*);
        auto fnUpdate = reinterpret_cast<FnGunUpdate>(vtbl[0x10 / sizeof(void*)]);
        if (IsValidPtr(reinterpret_cast<void*>(fnUpdate))) {
            Vec3 chPos = GetCharacterPosition(ch);
            if (chPos.IsFinite()) {
                fnUpdate(gunPtr, &chPos);
            }
        }
    }
}

bool KenshiAPI::TickCrossbowReload(void* ch, void* gunPtr, bool& outReloading, float& outReloadFrac, bool& outHasAmmo,
                                   float reloadSpeedMult, float dt) const {
    outReloading = false;
    outReloadFrac = 0.0f;
    outHasAmmo = false;
    if (!IsValidPtr(ch) || !IsValidPtr(gunPtr)) return false;

    UpdateCrossbowTransform(ch, gunPtr);
    outHasAmmo = HasCrossbowAmmo(ch, gunPtr);
    void* rc = ReadField<void*>(ch, 0x2F0, nullptr);
    if (!IsValidPtr(rc)) {
        bool loaded = ReadField<int>(gunPtr, 0x20, 0) > 0;
        outReloadFrac = loaded ? 1.0f : 0.0f;
        return loaded;
    }

    if (ReadField<void*>(rc, 0x28, nullptr) != gunPtr) {
        WriteField<void*>(rc, 0x28, gunPtr);
        WriteField<uint8_t>(rc, 0x80, 0);
    }
    WriteField<int>(rc, 0x30, 35); // STAT_CROSSBOWS
    WriteField<void*>(rc, 0x68, ch);

    // Apply WeaponMod reload speed multiplier cleanly before native reload tick!
    if (std::isfinite(reloadSpeedMult) && std::fabs(reloadSpeedMult - 1.0f) > 0.01f &&
        dt > 0.0f && dt < 0.25f && ReadField<uint8_t>(rc, 0x80, 0) != 0) {
        float totalPre = ReadField<float>(rc, 0x74, 0.0f);
        float leftPre  = ReadField<float>(rc, 0x78, 0.0f);
        if (std::isfinite(totalPre) && totalPre > 0.05f && std::isfinite(leftPre) && leftPre > 0.01f) {
            float clampedMult = std::clamp(reloadSpeedMult, 0.50f, 2.00f);
            float adjLeft = std::clamp(leftPre - dt * (clampedMult - 1.0f), 0.001f, totalPre);
            WriteField<float>(rc, 0x78, adjLeft);
        }
    }

    // Native RangedCombatClass::updateReload @ RVA 0x437CE0
    // Checks inventory & backpack bolts, ticks reload timer, animates drawback, consumes bolt,
    // awards Crossbows (35) + Perception (18) XP, and loads gun->ammo!
    using FnUpdateReload = bool (*)(void*);
    auto fnReload = reinterpret_cast<FnUpdateReload>(GetGameBase() + 0x437CE0);
    bool loaded = fnReload(rc);

    bool isRel = ReadField<uint8_t>(rc, 0x80, 0) != 0;
    float total = ReadField<float>(rc, 0x74, 0.0f);
    float left  = ReadField<float>(rc, 0x78, 0.0f);
    outReloading = isRel && !loaded;
    if (outReloading && std::isfinite(total) && total > 0.05f && std::isfinite(left)) {
        outReloadFrac = std::clamp(1.0f - (left / total), 0.0f, 1.0f);
    } else if (loaded) {
        outReloadFrac = 1.0f;
    }
    outHasAmmo = loaded || isRel || HasCrossbowAmmo(ch, gunPtr);
    return loaded;
}

bool KenshiAPI::FireCrossbowAt(
    void* ch,
    const Vec3& muzzleWorldPos,
    const Vec3& aimWorldPos,
    void* targetChar,
    bool isAds,
    float spreadMult,
    float overrideInaccDeg,
    float projSpeedMult,
    float rangeMult) const
{
    if (!IsValidPtr(ch)) return false;
    WeaponInfo wi = GetWeaponInfo(ch);
    if (!wi.isCrossbow || !IsValidPtr(wi.gunPtr)) return false;
    return FireCrossbowAt(ch, wi.gunPtr, targetChar, muzzleWorldPos, aimWorldPos,
                          isAds, spreadMult, overrideInaccDeg, projSpeedMult, rangeMult);
}

bool KenshiAPI::FireCrossbowAt(
    void* ch,
    void* gunPtr,
    void* targetChar,
    const Vec3& muzzleWorldPos,
    const Vec3& aimWorldPos,
    bool isAds,
    float spreadMult,
    float overrideInaccDeg,
    float projSpeedMult,
    float rangeMult) const
{
    if (!IsValidPtr(ch) || !IsValidPtr(gunPtr) || !aimWorldPos.IsFinite()) return false;
    if (ReadField<int>(gunPtr, 0x20, 0) <= 0) return false;

    // 1. Ensure crossbow mesh + live world muzzle transform are initialized & fresh!
    UpdateCrossbowTransform(ch, gunPtr);

    void** vtbl = ReadField<void**>(gunPtr, 0, nullptr);
    uint8_t gunInit = ReadField<uint8_t>(gunPtr, 0x60, 0);
    void*   boltMesh = ReadField<void*>(gunPtr, 0x70, nullptr);

    // 2. Sync gun+0xE4 (muzzlePos) so GunClassPersonal::getMuzzlePos (vtable[+0x48]) returns the EXACT
    //    real-world barrel tip (never stale (0,0,0)!), AND matches our FPS iron sights 1:1!
    //    Use dynamic height-safe 50u guard (2500.0f sq) so Eagle's Cross upward shots and tall
    //    Shek/Skeleton/Giant characters never snap bolt spawn down to their knees/waist!
    constexpr float kMaxMuzzleDistSq = 2500.0f;
    Vec3 chPos = GetCharacterPosition(ch);
    Vec3 desiredMuzzle = (muzzleWorldPos.IsFinite() && (muzzleWorldPos - chPos).LengthSq() < kMaxMuzzleDistSq)
        ? muzzleWorldPos
        : (chPos + Vec3{0.0f, 15.0f, 0.0f});

    if (gunInit != 0) {
        // getMuzzlePos returns (gun+0xE4) + (gun+0xF0).Rotate(gun+0x90)
        Quat muzzleOri = ReadField<Quat>(gunPtr, 0xF0, Quat{});
        Vec3 localOff  = ReadField<Vec3>(gunPtr, 0x90, Vec3{});
        Vec3 worldOff  = muzzleOri.Rotate(localOff);
        if (worldOff.IsFinite()) {
            WriteField<Vec3>(gunPtr, 0xE4, desiredMuzzle - worldOff);
        } else {
            WriteField<Vec3>(gunPtr, 0xE4, desiredMuzzle);
        }
    } else {
        WriteField<Vec3>(gunPtr, 0xE4, desiredMuzzle);
    }

    // 3. Aim barrel & temporarily apply exact skill-bloom inaccuracy + ballistic attachment multipliers.
    //    (Every native GunClass field is restored immediately after GunClass::fire!)
    const float savedRange      = ReadField<float>(gunPtr, 0x08, 0.0f);
    const float savedInacc      = ReadField<float>(gunPtr, 0x10, 0.1f);
    const float savedShootSpeed = ReadField<float>(gunPtr, 0x18, 0.0f);

    Vec3 effectiveAimPos = aimWorldPos;
    float writtenInacc = savedInacc;
    if (std::isfinite(overrideInaccDeg) && overrideInaccDeg >= 0.0f) {
        // Apply exact BeepFP skill+bloom+attachment angular cone directly to effectiveAimPos and set
        // native gun->inaccuracy to 0.0f during GunClass::fire (0x43A730). This eliminates native
        // skillT==1.0 zero-out at Lv 100 and guarantees 100% parity with ComputeCrossbowBloomDeg!
        float coneDeg = std::clamp(overrideInaccDeg, 0.0f, 18.0f);
        if (coneDeg > 1e-4f) {
            Vec3 toAim = aimWorldPos - desiredMuzzle;
            float dist = toAim.Length();
            if (dist > 0.25f) {
                Vec3 dir = toAim / dist;
                Vec3 refUp = (std::fabs(dir.y) < 0.92f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
                Vec3 basisX = dir.Cross(refUp).Normalized();
                Vec3 basisY = basisX.Cross(dir).Normalized();
                static uint64_t s_bloomRng = 0x9E3779B97F4A7C15ULL;
                s_bloomRng ^= static_cast<uint64_t>(GetTickCount64()) + 0x517CC1B727220A95ULL;
                auto nextF = [&]() -> float {
                    s_bloomRng ^= s_bloomRng >> 12;
                    s_bloomRng ^= s_bloomRng << 25;
                    s_bloomRng ^= s_bloomRng >> 27;
                    return static_cast<float>((s_bloomRng * 2685821657736338717ULL) >> 40) / 16777216.0f;
                };
                float rFrac = std::sqrt(std::clamp(nextF(), 0.0f, 1.0f));
                float phi   = nextF() * 2.0f * PI;
                float theta = rFrac * coneDeg * DEG2RAD;
                float sinT  = std::sin(theta);
                Vec3 spreadDir = (dir * std::cos(theta)
                                + (basisX * std::cos(phi) + basisY * std::sin(phi)) * sinT).Normalized();
                effectiveAimPos = desiredMuzzle + spreadDir * dist;
            }
        }
        writtenInacc = 0.0f;
        WriteField<float>(gunPtr, 0x10, 0.0f);
    } else {
        float modSpread = std::isfinite(spreadMult) ? std::clamp(spreadMult, 0.10f, 2.0f) : 1.0f;
        float fpsInaccMult = (isAds ? 0.10f : 0.35f) * modSpread;
        if (std::isfinite(savedInacc) && savedInacc > 0.0f && savedInacc < 50.0f) {
            writtenInacc = savedInacc * fpsInaccMult;
            WriteField<float>(gunPtr, 0x10, writtenInacc);
        }
    }

    const float clampedSpeedMult = std::isfinite(projSpeedMult) ? std::clamp(projSpeedMult, 0.5f, 2.0f) : 1.0f;
    const float clampedRangeMult = std::isfinite(rangeMult)     ? std::clamp(rangeMult, 0.5f, 2.0f)     : 1.0f;
    const bool modSpeed = (std::fabs(clampedSpeedMult - 1.0f) > 1e-4f) &&
                          std::isfinite(savedShootSpeed) && savedShootSpeed > 1.0f;
    const bool modRange = (std::fabs(clampedRangeMult - 1.0f) > 1e-4f) &&
                          std::isfinite(savedRange) && savedRange > 1.0f;
    if (modSpeed) WriteField<float>(gunPtr, 0x18, savedShootSpeed * clampedSpeedMult);
    if (modRange) WriteField<float>(gunPtr, 0x08, savedRange * clampedRangeMult);

    if (IsValidPtr(vtbl)) {
        using FnAimAt = void (*)(void*, const Vec3*);
        auto fnAimAt = reinterpret_cast<FnAimAt>(vtbl[0x28 / sizeof(void*)]);
        if (IsValidPtr(reinterpret_cast<void*>(fnAimAt))) {
            fnAimAt(gunPtr, &effectiveAimPos);
        }
    }

    // Read actual muzzle right before firing for diagnostic verification in BeepFP.log!
    Vec3 actualMuzzle = desiredMuzzle;
    if (IsValidPtr(vtbl)) {
        using FnGetMuzzle = Vec3* (*)(void*, Vec3*);
        auto fnGetMuzzle = reinterpret_cast<FnGetMuzzle>(vtbl[0x48 / sizeof(void*)]);
        if (IsValidPtr(reinterpret_cast<void*>(fnGetMuzzle))) {
            fnGetMuzzle(gunPtr, &actualMuzzle);
        }
    }

    // 4. Fire real 3D flying Kenshi bolt via HarpoonManager (GunClass::fire @ RVA 0x43A730)
    using FnFire = void (*)(void* gun, void* shooter, void* target, int statType, const Vec3* aimPos);
    auto fnFire = reinterpret_cast<FnFire>(GetGameBase() + 0x43A730);
    fnFire(gunPtr, ch, targetChar, 35 /* STAT_CROSSBOWS */, &effectiveAimPos);

    // Restore original weapon inaccuracy, projectile speed & range immediately!
    WriteField<float>(gunPtr, 0x10, savedInacc);
    if (modSpeed) WriteField<float>(gunPtr, 0x18, savedShootSpeed);
    if (modRange) WriteField<float>(gunPtr, 0x08, savedRange);

    // Play crisp local player Crossbow twang sound (never distance-culled!)
    SetSoundSwitch(ch, "Weapons", "Crossbow");
    PlayCharacterSound(ch, "Attack", 0u);

    void* rc = ReadField<void*>(ch, 0x2F0, nullptr);
    if (IsValidPtr(rc)) {
        WriteField<float>(rc, 0x70, 0.4f);
    }

    WeaponInfo wiLog = GetWeaponInfo(ch);
    LogInfo("[CROSSBOW] FIRED! ch=\"%s\" weap=\"%s\" gun=%p init=%u boltMesh=%p ads=%d spreadMult=%.2f inaccDeg=%.2f(written=%.2f) speedMult=%.2f rangeMult=%.2f muzzle=(%.1f,%.1f,%.1f) aim=(%.1f,%.1f,%.1f) target=\"%s\" ammoLeft=%d",
            GetCharacterName(ch), wiLog.weaponName.c_str(), gunPtr, (unsigned)gunInit, boltMesh, isAds ? 1 : 0,
            spreadMult, overrideInaccDeg, writtenInacc, clampedSpeedMult, clampedRangeMult,
            actualMuzzle.x, actualMuzzle.y, actualMuzzle.z,
            aimWorldPos.x, aimWorldPos.y, aimWorldPos.z,
            IsValidPtr(targetChar) ? GetCharacterName(targetChar) : "world",
            ReadField<int>(gunPtr, 0x20, 0));
    return true;
}

std::vector<HealthPartInfo> KenshiAPI::GetHealthParts(void* ch) const {
    std::vector<HealthPartInfo> parts;
    void* med = GetMedicalSystem(ch);
    if (!IsValidPtr(med)) return parts;

    auto* anat = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(med) + Off::MED_ANATOMY);
    if (!IsValidPtr(anat) || !IsValidPtr(anat->stuff) || anat->count == 0 || anat->count > 32) {
        return parts;
    }

    void* pLeftArm  = ReadField<void*>(med, Off::MED_LEFT_ARM,  nullptr);
    void* pRightArm = ReadField<void*>(med, Off::MED_RIGHT_ARM, nullptr);
    void* pLeftLeg  = ReadField<void*>(med, Off::MED_LEFT_LEG,  nullptr);
    void* pRightLeg = ReadField<void*>(med, Off::MED_RIGHT_LEG, nullptr);

    int torsoIdx = 0;
    for (uint32_t i = 0; i < anat->count; ++i) {
        void* p = anat->stuff[i];
        if (!IsValidPtr(p)) continue;

        HealthPartInfo hp{};
        hp.partPtr = p;
        hp.gameDataPtr = ReadField<void*>(p, Off::HPS_GAMEDATA, nullptr);
        hp.partType = static_cast<PartTypeEnum>(ReadField<int>(p, Off::HPS_PART_TYPE, 0));
        hp.side = static_cast<LeftRightEnum>(ReadField<int>(p, Off::HPS_SIDE, 0));
        hp.flesh = ReadField<float>(p, Off::HPS_FLESH, 100.0f);
        hp.stun = ReadField<float>(p, Off::HPS_FLESH_STUN, 0.0f);
        hp.maxHealth = ReadField<float>(p, Off::HPS_MAX_HEALTH, 100.0f);

        if (p == pLeftArm)       { hp.side = SIDE_LEFT;  hp.label = "Left Arm"; }
        else if (p == pRightArm) { hp.side = SIDE_RIGHT; hp.label = "Right Arm"; }
        else if (p == pLeftLeg)  { hp.side = SIDE_LEFT;  hp.label = "Left Leg"; }
        else if (p == pRightLeg) { hp.side = SIDE_RIGHT; hp.label = "Right Leg"; }
        else {
            switch (hp.partType) {
                case PART_HEAD:  hp.label = "Head"; break;
                case PART_TORSO: hp.label = (torsoIdx++ == 0) ? "Chest" : "Stomach"; break;
                case PART_ARM:   hp.label = (hp.side == SIDE_LEFT) ? "Left Arm" : "Right Arm"; break;
                case PART_LEG:   hp.label = (hp.side == SIDE_LEFT) ? "Left Leg" : "Right Leg"; break;
                default:         hp.label = "Limb"; break;
            }
        }
        parts.push_back(hp);
    }
    return parts;
}

void* KenshiAPI::FindHealthPart(void* ch, PartTypeEnum type, LeftRightEnum side, bool preferUpperTorso) const {
    void* med = GetMedicalSystem(ch);
    if (!IsValidPtr(med)) return nullptr;

    // Fast direct pointers on MedicalSystem for standard limbs
    if (type == PART_ARM) {
        void* p = ReadField<void*>(med, (side == SIDE_LEFT) ? Off::MED_LEFT_ARM : Off::MED_RIGHT_ARM, nullptr);
        if (IsValidPtr(p)) return p;
    } else if (type == PART_LEG) {
        void* p = ReadField<void*>(med, (side == SIDE_LEFT) ? Off::MED_LEFT_LEG : Off::MED_RIGHT_LEG, nullptr);
        if (IsValidPtr(p)) return p;
    }

    auto parts = GetHealthParts(ch);
    int torsoSeen = 0;
    void* fallback = nullptr;
    for (const auto& hp : parts) {
        if (hp.partType != type) continue;
        if (type == PART_HEAD) return hp.partPtr;
        if (type == PART_TORSO) {
            if (preferUpperTorso && torsoSeen == 0) return hp.partPtr;
            if (!preferUpperTorso && torsoSeen == 1) return hp.partPtr;
            fallback = hp.partPtr;
            ++torsoSeen;
        } else if (hp.side == side) {
            return hp.partPtr;
        } else if (!fallback) {
            fallback = hp.partPtr;
        }
    }
    return fallback;
}

bool KenshiAPI::ApplyTargetedLimbDamage(
    void* victimChar,
    void* targetHealthPart,
    void* attackerChar,
    const KenshiDamages& dmg,
    CutDirection cutDir,
    const Vec3& swingForce,
    bool triggerStumble)
{
    if (!IsValidPtr(victimChar) || !IsValidPtr(targetHealthPart) || IsCharacterDead(victimChar)) return false;
    if (!rva.medAddWound && !rva.medApplyDamage) return false;
    void* med = GetMedicalSystem(victimChar);
    if (!IsValidPtr(med)) return false;

    // Save original hitChances across anatomy ONLY if targetHealthPart is verified present in anat!
    auto* anat = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(med) + Off::MED_ANATOMY);
    std::vector<std::pair<void*, float>> savedChances;
    if (IsValidPtr(anat) && IsValidPtr(anat->stuff) && anat->count > 0 && anat->count <= 32) {
        bool targetInAnat = false;
        for (uint32_t i = 0; i < anat->count; ++i) {
            if (anat->stuff[i] == targetHealthPart) { targetInAnat = true; break; }
        }
        if (targetInAnat) {
            savedChances.reserve(anat->count);
            for (uint32_t i = 0; i < anat->count; ++i) {
                void* p = anat->stuff[i];
                if (!IsValidPtr(p)) continue;
                float hc = ReadField<float>(p, Off::HPS_HITCHANCE, 1.0f);
                savedChances.push_back({p, hc});
                WriteField<float>(p, Off::HPS_HITCHANCE, (p == targetHealthPart) ? 100000.0f : 0.0f);
            }
        }
    }

    // RAII scope guard guarantees hitChances & customHitCtx_ are ALWAYS restored cleanly!
    struct HitRestoreGuard {
        CustomHitContext& ctx;
        std::vector<std::pair<void*, float>>& saved;
        ~HitRestoreGuard() {
            ctx.active = false;
            ctx.armedTid = 0;
            ctx.forcedMedical = nullptr;
            ctx.forcedPart = nullptr;
            ctx.damageMult = 1.0f;
            ctx.bleedMult = 1.0f;
            ctx.apBonus = 0.0f;
            for (const auto& kv : saved) {
                WriteField<float>(kv.first, Off::HPS_HITCHANCE, kv.second);
            }
        }
    } guard{customHitCtx_, savedChances};

    // Arm our applyDamage hook override so the exact HealthPartStatus* AND 3D swingForce are guaranteed!
    customHitCtx_.active = true;
    customHitCtx_.armedTid = static_cast<uint32_t>(GetCurrentThreadId());
    customHitCtx_.forcedMedical = med;
    customHitCtx_.forcedPart = targetHealthPart;
    customHitCtx_.forcedForce = swingForce;
    customHitCtx_.damageMult = 1.0f;
    customHitCtx_.bleedMult = 1.0f;
    customHitCtx_.apBonus = 0.0f;

    KenshiDamages mutableDmg = dmg;
    int hitMat = 0;
    AttackDirEnum atkDir = ATKDIR_FRONT;
    void* hitBodyData = nullptr;

    if (rva.medAddWound) {
        using FnAddWound = void* (*)(void*, bool, CutDirection, KenshiDamages*, int*, void*, AttackDirEnum*, void*);
        auto fn = reinterpret_cast<FnAddWound>(GetGameBase() + rva.medAddWound);
        hitBodyData = fn(med, false, cutDir, &mutableDmg, &hitMat, attackerChar, &atkDir, nullptr);
    } else if (rva.medApplyDamage) {
        using FnApplyDmg = void (*)(void*, void*, const KenshiDamages*, bool, bool, const Vec3*);
        auto fn = reinterpret_cast<FnApplyDmg>(GetGameBase() + rva.medApplyDamage);
        fn(med, targetHealthPart, &mutableDmg, false, (mutableDmg.cut > 0.01f), &swingForce);
        hitBodyData = ReadField<void*>(targetHealthPart, Off::HPS_GAMEDATA, nullptr);
    }

    // Disarm context immediately after wound application (guard also ensures cleanup on exit)
    customHitCtx_.active = false;
    customHitCtx_.armedTid = 0;
    customHitCtx_.forcedMedical = nullptr;
    customHitCtx_.forcedPart = nullptr;
    customHitCtx_.damageMult = 1.0f;
    customHitCtx_.bleedMult = 1.0f;
    customHitCtx_.apBonus = 0.0f;

    if (triggerStumble && hitBodyData && !IsCharacterUnconsciousOrDead(victimChar)) {
        TriggerStumble(victimChar, cutDir, mutableDmg, hitBodyData, attackerChar);
    }

    // CRITICAL: Trigger Kenshi's FULL native retaliation, faction hostility, squadmate/guard alert,
    // & Assault crime pipeline — matching Character::hitByMeleeAttack @ 0x439596..0x4398F8!
    //   1) CombatClass::_getHit (0x665490) puts victim's CombatClass into active hit/defense response
    //   2) AI::onAttackedBy (0x999F00 on victim->ai +0x650) lowers faction relations, adds attacker
    //      as immediate combat target, alerts nearby squadmates & guards, interrupts peaceful AI
    //      tasks, and forces the NPC to draw their weapon and fight back!
    //   3) Character::onAttacked (0x6744A0, reason=4) + grudge events (0x673A20: 7 & 8) +
    //      Character::commitCrime (0x685070, crime=0xF ASSAULT) alert Town Guards & trigger bounties!
    if (IsValidPtr(attackerChar) && victimChar != attackerChar) {
        if (rva.combatGetHit) {
            void* victimCC = GetCombatClass(victimChar);
            if (IsValidPtr(victimCC)) {
                using FnCombatGetHit = void (*)(void*, CutDirection, const KenshiDamages*, void*, bool);
                auto fnGetHit = reinterpret_cast<FnCombatGetHit>(GetGameBase() + rva.combatGetHit);
                fnGetHit(victimCC, cutDir, &mutableDmg, attackerChar, triggerStumble);
            }
        }
        // Step 2: AI::onAttackedBy(victim->ai, attacker, true, false) — THE real retaliation trigger!
        void* victimAI = ReadField<void*>(victimChar, 0x650, nullptr);
        if (IsValidPtr(victimAI)) {
            using FnAiOnAttacked = void (*)(void*, void*, bool, bool);
            auto fnAiAttacked = reinterpret_cast<FnAiOnAttacked>(GetGameBase() + 0x999F00);
            fnAiAttacked(victimAI, attackerChar, true, false);
        }
        // Step 3: Character::onAttacked + grudge events + Assault crime reporting for town guards
        using FnOnAttacked = void (*)(void*, void*, int);
        auto fnOnAttacked = reinterpret_cast<FnOnAttacked>(GetGameBase() + 0x6744A0);
        fnOnAttacked(victimChar, attackerChar, 4);

        using FnDeclareEvent = void (*)(void*, void*, int);
        auto fnEvent = reinterpret_cast<FnDeclareEvent>(GetGameBase() + 0x673A20);
        void* attackerAI = ReadField<void*>(attackerChar, 0x650, nullptr);
        if (IsValidPtr(victimAI))   fnEvent(victimChar, attackerChar, 7);
        if (IsValidPtr(attackerAI)) fnEvent(attackerChar, victimChar, 8);

        if (IsValidPtr(ReadField<void*>(attackerChar, 0x280, nullptr))) {
            using FnCommitCrime = void (*)(void*, void*, int);
            auto fnCrime = reinterpret_cast<FnCommitCrime>(GetGameBase() + 0x685070);
            fnCrime(attackerChar, victimChar, 0xF); // 0xF = Assault!
        }

        // Step 4: Dispatch explicit MELEE_ATTACK (TaskType=5) order to victim & nearby same-faction allies/guards!
        // Necessary because in First-Person manual combat, the player doesn't have a vanilla RTS MELEE_ATTACK task
        // targeting the NPC, so neutral NPCs' DEFEND_SELF AI otherwise sees "no active attacker task" and walks off!
        using FnAddOrder = void (*)(void* ch, void* building, int taskType, void* targetObj,
                                    bool shift, bool clearQueue, const Vec3* worldPos);
        auto fnAddOrder = reinterpret_cast<FnAddOrder>(GetGameBase() + 0x5D20D0);
        Vec3 atkPos = GetCharacterPosition(attackerChar);
        if (IsValidPtr(victimAI) && !IsCharacterUnconsciousOrDead(victimChar)) {
            fnAddOrder(victimChar, nullptr, 5 /* MELEE_ATTACK */, attackerChar, false, true, &atkPos);
        }

        // Alert nearby living faction allies / guards / pack animals within 160 units to rush in and defend!
        int alliesAlerted = 0;
        auto witnesses = GetNearbyCharacters(GetCharacterPosition(victimChar), 160.0f, attackerChar);
        for (void* wit : witnesses) {
            if (!IsValidPtr(wit) || wit == victimChar || IsCharacterUnconsciousOrDead(wit)) continue;
            if (AreSameFaction(wit, attackerChar)) continue;
            if (!AreSameFaction(wit, victimChar)) continue;
            void* witAI = ReadField<void*>(wit, 0x650, nullptr);
            if (IsValidPtr(witAI)) {
                using FnAiOnAttacked = void (*)(void*, void*, bool, bool);
                auto fnAiAttacked = reinterpret_cast<FnAiOnAttacked>(GetGameBase() + 0x999F00);
                fnAiAttacked(witAI, attackerChar, true, false);
                fnAddOrder(wit, nullptr, 5 /* FOCUSED_MELEE_ATTACK */, attackerChar, false, true, &atkPos);
                ++alliesAlerted;
            }
        }

        LogInfo("[AGGRO] Triggered FULL retaliation & guard alert: victim=\"%s\" ai=%p attacker=\"%s\" alliesAlerted=%d",
                GetCharacterName(victimChar), victimAI, GetCharacterName(attackerChar), alliesAlerted);
    }
    return true;
}

void KenshiAPI::SetDirectMovement(void* ch, const Vec3& worldDir, float speedLimit) const {
    void* mov = GetMovementClass(ch);
    if (!IsValidPtr(mov) || !rva.setDirectMove) return;
    using FnSetDirect = void (*)(void*, const Vec3*, float);
    auto fn = reinterpret_cast<FnSetDirect>(GetGameBase() + rva.setDirectMove);
    fn(mov, &worldDir, speedLimit);
}

void KenshiAPI::SetMovementMode(void* ch, int mode) const {
    void* mov = GetMovementClass(ch);
    if (!IsValidPtr(mov) || !rva.charMoveSetMode) return;
    using FnSetMode = void (*)(void*, int);
    auto fn = reinterpret_cast<FnSetMode>(GetGameBase() + rva.charMoveSetMode);
    fn(mov, mode);
}

void KenshiAPI::ManualMove(void* ch, const Vec3& worldDelta) const {
    void* mov = GetMovementClass(ch);
    if (!IsValidPtr(mov) || !rva.manualMove) return;
    using FnManualMove = void (*)(void*, const Vec3*);
    auto fn = reinterpret_cast<FnManualMove>(GetGameBase() + rva.manualMove);
    fn(mov, &worldDelta);
}

void KenshiAPI::SetAnimPosAndDir(void* ch, const Vec3& worldPos, const Vec3& faceDir) const {
    void* anim = GetAnimationClass(ch);
    if (!IsValidPtr(anim) || !rva.animSetPosDir) return;
    using FnSetPosDir = void (*)(void*, const Vec3*, const Vec3*);
    auto fn = reinterpret_cast<FnSetPosDir>(GetGameBase() + rva.animSetPosDir);
    fn(anim, &worldPos, &faceDir);
}

void KenshiAPI::TeleportCharacter(void* ch, const Vec3& worldPos, const Quat& faceRot) const {
    if (!IsValidPtr(ch) || !rva.charTeleport) return;
    using FnTeleport = void (*)(void*, const Vec3*, const Quat*);
    auto fn = reinterpret_cast<FnTeleport>(GetGameBase() + rva.charTeleport);
    fn(ch, &worldPos, &faceRot);
}

bool KenshiAPI::RaycastWorld(const Vec3& origin, const Vec3& dir, Vec3& outHit, uint32_t mask) const {
    if (!rva.raycast) return false;
    float dlen = dir.Length();
    if (dlen < 1e-5f) return false;
    Vec3 dirN = dir / dlen;

    using FnRaycast = void (*)(Vec3*, const Vec3*, const Vec3*, uint32_t);
    auto fn = reinterpret_cast<FnRaycast>(GetGameBase() + rva.raycast);
    Vec3 hit{0.0f, 0.0f, 0.0f};
    fn(&hit, &origin, &dirN, mask);

    // 0x9B39D0 writes a sentinel (0,0,0) or huge negative constant on miss!
    // Verify the hit point is finite, non-zero, and genuinely in front of origin along dirN.
    if (!hit.IsFinite() || hit.LengthSq() < 1e-4f || std::fabs(hit.y) > 50000.0f) return false;
    Vec3 delta = hit - origin;
    float along = delta.Dot(dirN);
    if (along < -0.5f || along > 4000.0f) return false;
    // Also reject off-ray sentinel values (e.g. (-9999,-9999,-9999))
    Vec3 perp = delta - dirN * along;
    if (perp.LengthSq() > 4.0f) return false;

    outHit = hit;
    return true;
}

void KenshiAPI::FaceDirection(void* ch, const Vec3& worldDir) const {
    void* mov = GetMovementClass(ch);
    if (!IsValidPtr(mov) || !rva.faceDirection) return;
    using FnFaceDir = void (*)(void*, const Vec3*);
    auto fn = reinterpret_cast<FnFaceDir>(GetGameBase() + rva.faceDirection);
    fn(mov, &worldDir);
}

void KenshiAPI::AwardRunningXP(void* ch, float dt, float speed) const {
    void* stats = ReadField<void*>(ch, Off::CHAR_STATS, nullptr);
    if (!IsValidPtr(stats) || !rva.xpRunning) return;
    using FnXpRun = void (*)(void*, float, float);
    auto fn = reinterpret_cast<FnXpRun>(GetGameBase() + rva.xpRunning);
    fn(stats, dt, speed);
}

std::vector<void*> KenshiAPI::GetAllAttackTechniques() const {
    std::vector<void*> out;
    uintptr_t base = GetGameBase();
    auto* list = reinterpret_cast<const Lektor<void*>*>(base + rva.techAttackList);
    if (!IsValidPtr(list) || !IsValidPtr(list->stuff) || list->count == 0 || list->count > 512) {
        return out;
    }
    out.reserve(list->count);
    for (uint32_t i = 0; i < list->count; ++i) {
        if (IsValidPtr(list->stuff[i])) out.push_back(list->stuff[i]);
    }
    return out;
}

std::vector<void*> KenshiAPI::GetAllDefenseTechniques() const {
    std::vector<void*> out;
    uintptr_t base = GetGameBase();
    auto* list = reinterpret_cast<const Lektor<void*>*>(base + rva.techDefenseList);
    if (!IsValidPtr(list) || !IsValidPtr(list->stuff) || list->count == 0 || list->count > 512) {
        return out;
    }
    out.reserve(list->count);
    for (uint32_t i = 0; i < list->count; ++i) {
        if (IsValidPtr(list->stuff[i])) out.push_back(list->stuff[i]);
    }
    return out;
}

bool KenshiAPI::PlayCombatTechnique(void* ch, void* techData, float speed) const {
    if (!IsValidPtr(ch) || !IsValidPtr(techData) || !rva.animPlayTechnique) return false;
    void* anim = GetAnimationClass(ch);
    if (!IsValidPtr(anim)) return false;

    using FnPlayTech = void (*)(void*, void*, float, MsvcString*);
    auto fn = reinterpret_cast<FnPlayTech>(GetGameBase() + rva.animPlayTechnique);
    MsvcString suffix("");
    fn(anim, techData, speed, &suffix);
    return true;
}

void KenshiAPI::TriggerStumble(void* victimChar, CutDirection dir, const KenshiDamages& dmg, void* bodyPartGameData, void* attackerChar) const {
    // Character::_startStumble (0x4391F0) dereferences bodyPartGameData unconditionally; never allow nullptr!
    if (!IsValidPtr(victimChar) || !IsValidPtr(bodyPartGameData) || !rva.startStumble) return;
    using FnStumble = void (*)(void*, CutDirection, const KenshiDamages*, void*, void*);
    auto fn = reinterpret_cast<FnStumble>(GetGameBase() + rva.startStumble);
    fn(victimChar, dir, &dmg, bodyPartGameData, attackerChar);
}

namespace {
const char* WeaponSwitchNameFor(const WeaponInfo& wi, bool isKick) {
    if (wi.style == WSTYLE_UNARMED) {
        bool robotic = wi.rightArmRobotic || wi.leftArmRobotic;
        if (isKick) return robotic ? "HtH_Kick_Robot" : "HtH_Kick";
        return robotic ? "HtH_Punch_Robot" : "HtH_Punch";
    }
    // Verified directly against SFX_General_Bank.bnk SwitchContainer 0x05BB651B (Attack):
    //   Katanas (0x08f3500a), Sabres (0xbbad24ed), Hackers (0x0806db76), Heavy_Weapons (0x38087174)!
    //   NOTE: "Heavy" and "Blunt" do NOT exist in Attack_SW; mapping them to "Heavy_Weapons" produces crisp heavy whooshes!
    switch (wi.style) {
        case WSTYLE_KATANA:  return "Katanas";
        case WSTYLE_SABRE:   return "Sabres";
        case WSTYLE_BLUNT:   return "Heavy_Weapons";
        case WSTYLE_HEAVY:   return "Heavy_Weapons";
        case WSTYLE_HACKER:   return "Hackers";
        case WSTYLE_POLEARM:  return "Heavy_Weapons";
        case WSTYLE_CROSSBOW: return "Crossbow";
        default:              return "Katanas";
    }
}
} // namespace

void KenshiAPI::SetSoundSwitch(void* ch, const char* switchGroup, const char* switchState) const {
    if (!IsValidPtr(ch) || !switchGroup || !switchState) return;
    uint64_t objId = ReadField<uint64_t>(ch, 0x668, 0);
    if (objId == 0) return;
    // Character::setSoundSwitch @ RVA 0x5C9980 -> AK::SoundEngine::SetSwitch(group, state, ch->soundObjID)
    using FnSetSwitch = void (*)(void*, const char*, const char*);
    auto fn = reinterpret_cast<FnSetSwitch>(GetGameBase() + 0x5C9980);
    fn(ch, switchGroup, switchState);
}

bool KenshiAPI::PlayCharacterSound(void* ch, const char* eventName, uint32_t maxDistSq) const {
    if (!IsValidPtr(ch) || !eventName) return false;
    uint64_t objId = ReadField<uint64_t>(ch, 0x668, 0);
    if (objId == 0) return false;
    // Character::playSound @ RVA 0x5C9A70 -> AK::SoundEngine::PostEvent(eventName, ch->soundObjID, ...)
    // Passing maxDistSq == 0 cleanly bypasses the camera distance cull (verified @ 0x5C9A8A: test r8d,r8d; je PostEvent)!
    using FnPlaySound = bool (*)(void*, const char*, uint32_t);
    auto fn = reinterpret_cast<FnPlaySound>(GetGameBase() + 0x5C9A70);
    return fn(ch, eventName, maxDistSq);
}

void KenshiAPI::PlayWeaponSwingSound(void* ch, const WeaponInfo& wi, bool isKick) const {
    if (!IsValidPtr(ch)) return;
    const char* sw = WeaponSwitchNameFor(wi, isKick);
    SetSoundSwitch(ch, "Weapons", sw);
    // maxDistSq=0: never distance-cull player-local weapon swing whoosh!
    PlayCharacterSound(ch, "Attack", 0u);
}

void KenshiAPI::PlayCombatImpactSound(
    void* victim,
    void* attacker,
    const WeaponInfo& wi,
    bool heavyHit,
    bool isBlock,
    bool isParry,
    bool isClash) const
{
    void* emitter = (IsValidPtr(victim) && ReadField<uint64_t>(victim, 0x668, 0) != 0)
        ? victim
        : attacker;
    if (!IsValidPtr(emitter)) return;

    const char* weapSwitch = WeaponSwitchNameFor(wi, false);
    if (isParry) {
        // Resonant steel-on-steel Perfect Parry: layered Parry Impact + Plate Deflection ring!
        SetSoundSwitch(emitter, "Weapons", wi.style == WSTYLE_UNARMED ? "Heavy_Weapons" : weapSwitch);
        SetSoundSwitch(emitter, "Impacts", "Parry");
        PlayCharacterSound(emitter, "Impact", 0u);
        SetSoundSwitch(emitter, "Armor_Worn", "Plate");
        PlayCharacterSound(emitter, "Deflection", 0u);
        return;
    }

    if (isBlock || isClash) {
        // Crisp metallic sword clash / guard block!
        SetSoundSwitch(emitter, "Weapons", wi.style == WSTYLE_UNARMED ? "Heavy_Weapons" : weapSwitch);
        SetSoundSwitch(emitter, "Impacts", "Parry");
        PlayCharacterSound(emitter, "Impact", 0u);
        SetSoundSwitch(emitter, "Armor_Worn", "Plate");
        PlayCharacterSound(emitter, "Deflection", 0u);
        return;
    }

    // Direct limb hit: set exact attacker weapon switch & impact weight, play native Impact + victim vocal!
    SetSoundSwitch(emitter, "Weapons", weapSwitch);
    if (wi.style == WSTYLE_UNARMED) {
        bool robotic = wi.rightArmRobotic || wi.leftArmRobotic;
        SetSoundSwitch(emitter, "Impacts", robotic ? "HtH_Impacts_Robot" : "HtH_Impacts");
    } else {
        SetSoundSwitch(emitter, "Impacts", heavyHit ? "Heavy_Hit" : "Light_Hit");
    }
    PlayCharacterSound(emitter, "Impact", 0u);

    // Trigger native humanoid/creature pain grunt (VO_Get_Hit / VO_Creature_Take_Damage)!
    if (IsValidPtr(victim)) {
        bool isHuman = IsCharacterHuman(victim);
        PlayCharacterSound(victim, isHuman ? "VO_Get_Hit" : "VO_Creature_Take_Damage", 0u);
    }
}

void KenshiAPI::PlayWeaponDrawSheatheSound(void* ch, const WeaponInfo& wi, bool drawing) const {
    if (!IsValidPtr(ch) || IsWorldTransitioning() || GetGameBase() == 0) return;
    // Play native Wwise inventory weapon equip/sheathe clink ("Item_Lift" on UI gameObj 0x6E, verified @ 0x70EEF1)
    using FnAkSetSwitch = uint32_t (*)(const char*, const char*, uint64_t);
    using FnAkPostEvent = uint32_t (*)(const char*, uint64_t, uint32_t, void*, void*, uint32_t, void*, uint32_t);
    auto akSetSwitch = reinterpret_cast<FnAkSetSwitch>(GetGameBase() + 0xA82EE0);
    auto akPostEvent = reinterpret_cast<FnAkPostEvent>(GetGameBase() + 0xA86F90);
    const char* invMat = (wi.style == WSTYLE_BLUNT) ? "Weapon_Wood" : "Weapon_Metal";
    akSetSwitch("Inventory_Items", invMat, 0x6Eu);
    akPostEvent("Item_Lift", 0x6Eu, 0, nullptr, nullptr, 0, nullptr, 0);

    // On unsheathe of a bladed weapon, also layer a subtle metallic shimmer via Character::playSound!
    if (drawing && wi.style != WSTYLE_UNARMED && wi.style != WSTYLE_BLUNT) {
        SetSoundSwitch(ch, "Armor_Worn", "Chain");
        PlayCharacterSound(ch, "Deflection", 0u);
    }
}

// ============================================================================
// Live RPG Quest & World-State Mutation Primitives (100% Verified 1.0.68!)
// ============================================================================
namespace {

uintptr_t SkillStatOffset(SkillStatId stat) {
    switch (stat) {
        case SKILL_STRENGTH:      return Off::STATS_STRENGTH;
        case SKILL_DEXTERITY:     return Off::STATS_DEXTERITY;
        case SKILL_PERCEPTION:    return Off::STATS_PERCEPTION;
        case SKILL_TOUGHNESS:     return Off::STATS_TOUGHNESS;
        case SKILL_ATHLETICS:     return Off::STATS_ATHLETICS;
        case SKILL_MEDIC:         return Off::STATS_MEDIC;
        case SKILL_STEALTH:       return Off::STATS_STEALTH;
        case SKILL_THIEVING:      return Off::STATS_THIEVING;
        case SKILL_LOCKPICKING:   return Off::STATS_LOCKPICKING;
        case SKILL_ASSASSINATION: return Off::STATS_ASSASSIN;
        case SKILL_SCIENCE:       return Off::STATS_SCIENCE;
        case SKILL_WEAPON_SMITH:  return Off::STATS_WEAPON_SMITH;
        case SKILL_ARMOUR_SMITH:  return Off::STATS_ARMOUR_SMITH;
        case SKILL_ROBOTICS:      return Off::STATS_ROBOTICS;
        case SKILL_DODGE:         return Off::STATS_DODGE;
        case SKILL_KATANAS:       return Off::STATS_KATANAS;
        case SKILL_SABRES:        return Off::STATS_SABRES;
        case SKILL_HACKERS:       return Off::STATS_HACKERS;
        case SKILL_BLUNT:         return Off::STATS_BLUNT;
        case SKILL_HEAVY:         return Off::STATS_HEAVY_WEAPONS;
        case SKILL_MARTIAL_ARTS:  return Off::STATS_UNARMED;
        case SKILL_CROSSBOWS:     return Off::STATS_BOWS;
        case SKILL_POLEARMS:          return Off::STATS_POLEARMS;
        case SKILL_MELEE_ATTACK:      return Off::STATS_MELEE_ATTACK;
        case SKILL_MELEE_DEFENCE:     return Off::STATS_MELEE_DEFENCE;
        case SKILL_PRECISION_SHOOTING:return Off::STATS_FRIENDLY_FIRE;
        default:                      return Off::STATS_MELEE_ATTACK;
    }
}

bool ContainsCaseInsensitive(const char* hay, const char* needle) {
    if (!hay || !needle || !*needle) return false;
    size_t nLen = std::strlen(needle);
    for (const char* p = hay; *p; ++p) {
        size_t i = 0;
        while (i < nLen && p[i]) {
            char a = p[i];
            char b = needle[i];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
            if (a != b) break;
            ++i;
        }
        if (i == nLen) return true;
    }
    return false;
}

} // namespace

const char* KenshiAPI::GetSkillStatName(SkillStatId stat) {
    switch (stat) {
        case SKILL_STRENGTH:      return "Strength";
        case SKILL_DEXTERITY:     return "Dexterity";
        case SKILL_PERCEPTION:    return "Perception";
        case SKILL_TOUGHNESS:     return "Toughness";
        case SKILL_ATHLETICS:     return "Athletics";
        case SKILL_MEDIC:         return "Field Medic";
        case SKILL_STEALTH:       return "Stealth";
        case SKILL_THIEVING:      return "Thievery";
        case SKILL_LOCKPICKING:   return "Lockpicking";
        case SKILL_ASSASSINATION: return "Assassination";
        case SKILL_SCIENCE:       return "Science";
        case SKILL_WEAPON_SMITH:  return "Weapon Smithing";
        case SKILL_ARMOUR_SMITH:  return "Armour Smithing";
        case SKILL_ROBOTICS:      return "Robotics";
        case SKILL_DODGE:         return "Dodge";
        case SKILL_KATANAS:       return "Katanas";
        case SKILL_SABRES:        return "Sabres";
        case SKILL_HACKERS:       return "Hackers";
        case SKILL_BLUNT:         return "Blunt";
        case SKILL_HEAVY:         return "Heavy Weapons";
        case SKILL_MARTIAL_ARTS:  return "Martial Arts";
        case SKILL_CROSSBOWS:     return "Crossbows";
        case SKILL_POLEARMS:          return "Polearms";
        case SKILL_MELEE_ATTACK:      return "Melee Attack";
        case SKILL_MELEE_DEFENCE:     return "Melee Defence";
        case SKILL_PRECISION_SHOOTING:return "Precision Shooting";
        default:                      return "Skill";
    }
}

int KenshiAPI::GetPlayerMoney() const {
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi)) return 0;
    void* fac = ReadField<void*>(pi, Off::PI_FACTION, nullptr);
    if (!IsValidPtr(fac)) return 0;
    void* own = ReadField<void*>(fac, Off::FAC_OWNERSHIPS, nullptr);
    if (!IsValidPtr(own)) return 0;
    return ReadField<int32_t>(own, Off::OWN_MONEY, 0);
}

bool KenshiAPI::AddPlayerMoney(int delta) const {
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi)) return false;
    void* fac = ReadField<void*>(pi, Off::PI_FACTION, nullptr);
    if (!IsValidPtr(fac)) return false;
    void* own = ReadField<void*>(fac, Off::FAC_OWNERSHIPS, nullptr);
    if (!IsValidPtr(own)) return false;
    int32_t cur = ReadField<int32_t>(own, Off::OWN_MONEY, 0);
    int64_t next = static_cast<int64_t>(cur) + static_cast<int64_t>(delta);
    if (next < 0) return false;
    if (next > 2000000000LL) next = 2000000000LL;
    WriteField<int32_t>(own, Off::OWN_MONEY, static_cast<int32_t>(next));
    LogInfo("[QUEST-API] Cats updated: %d -> %d (delta=%+d)", cur, static_cast<int>(next), delta);
    return true;
}

float KenshiAPI::GetCharacterSkill(void* ch, SkillStatId stat) const {
    if (!IsValidPtr(ch)) return 0.0f;
    if (static_cast<int>(stat) < 0 || stat >= SKILL_STAT_COUNT) return 0.0f;
    void* stats = ReadField<void*>(ch, Off::CHAR_STATS, nullptr);
    if (!IsValidPtr(stats)) return 0.0f;
    float v = ReadField<float>(stats, SkillStatOffset(stat), 0.0f);
    if (!std::isfinite(v)) return 0.0f;
    if (stat == SKILL_PERCEPTION) {
        int percBonus = std::clamp(ReadField<int>(stats, Off::STATS_BONUS_PERCEPTION, 0), -40, 40);
        v += static_cast<float>(percBonus);
    }
    return std::clamp(v, 0.0f, 150.0f);
}

bool KenshiAPI::AddCharacterSkill(void* ch, SkillStatId stat, float delta) const {
    if (!IsValidPtr(ch) || !std::isfinite(delta)) return false;
    if (static_cast<int>(stat) < 0 || stat >= SKILL_STAT_COUNT) return false;
    void* stats = ReadField<void*>(ch, Off::CHAR_STATS, nullptr);
    if (!IsValidPtr(stats)) return false;
    uintptr_t off = SkillStatOffset(stat);
    float cur = ReadField<float>(stats, off, 0.0f);
    if (!std::isfinite(cur)) cur = 0.0f;
    float next = std::clamp(cur + delta, 0.0f, std::max(100.0f, cur));
    WriteField<float>(stats, off, next);
    LogInfo("[QUEST-API] Skill \"%s\" on \"%s\": %.1f -> %.1f (%+.1f)",
            GetSkillStatName(stat), GetCharacterName(ch), cur, next, delta);
    return true;
}

int KenshiAPI::CountSquadItemsByName(const char* nameSubstr) const {
    if (!nameSubstr || !*nameSubstr) return 0;
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi)) return 0;
    const auto* squad = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(pi) + Off::PI_PLAYER_CHARS);
    if (!IsValidPtr(squad) || !IsValidPtr(squad->stuff) || squad->count == 0 || squad->count > 512) return 0;

    int total = 0;
    for (uint32_t i = 0; i < squad->count; ++i) {
        void* member = squad->stuff[i];
        if (!IsValidPtr(member)) continue;
        void* inv = ReadField<void*>(member, Off::CHAR_INVENTORY, nullptr);
        if (!IsValidPtr(inv)) continue;
        const auto* items = reinterpret_cast<const Lektor<void*>*>(
            reinterpret_cast<const uint8_t*>(inv) + Off::INV_ALL_ITEMS);
        if (!IsValidPtr(items) || !IsValidPtr(items->stuff) || items->count > 2048) continue;
        for (uint32_t j = 0; j < items->count; ++j) {
            void* it = items->stuff[j];
            if (!IsValidPtr(it)) continue;
            const char* nm = nullptr;
            void* gd = ReadField<void*>(it, Off::ITEM_GAMEDATA, nullptr);
            if (IsValidPtr(gd)) {
                const auto* ms = reinterpret_cast<const MsvcString*>(
                    reinterpret_cast<const uint8_t*>(gd) + Off::GD_NAME);
                nm = ms->c_str();
            }
            if (!nm || !*nm) {
                const auto* ms = reinterpret_cast<const MsvcString*>(
                    reinterpret_cast<const uint8_t*>(it) + Off::CHAR_NAME);
                nm = ms->c_str();
            }
            if (nm && ContainsCaseInsensitive(nm, nameSubstr)) {
                int qty = ReadField<int>(it, Off::ITEM_QUANTITY, 1);
                total += std::clamp(qty, 1, 999);
            }
        }
    }
    return total;
}

bool KenshiAPI::ConsumeSquadItemsByName(const char* nameSubstr, int count) const {
    if (!nameSubstr || !*nameSubstr || count <= 0) return false;
    if (CountSquadItemsByName(nameSubstr) < count) return false;

    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi)) return false;
    const auto* squad = reinterpret_cast<const Lektor<void*>*>(
        reinterpret_cast<const uint8_t*>(pi) + Off::PI_PLAYER_CHARS);
    if (!IsValidPtr(squad) || !IsValidPtr(squad->stuff) || squad->count == 0 || squad->count > 512) return false;

    int remaining = count;
    using FnRemoveDestroy = bool (*)(void*, void*, int);

    for (uint32_t i = 0; i < squad->count && remaining > 0; ++i) {
        void* member = squad->stuff[i];
        if (!IsValidPtr(member)) continue;
        void* inv = ReadField<void*>(member, Off::CHAR_INVENTORY, nullptr);
        if (!IsValidPtr(inv)) continue;
        void** vtbl = ReadField<void**>(inv, 0, nullptr);
        if (!IsValidPtr(vtbl)) continue;
        auto removeFn = reinterpret_cast<FnRemoveDestroy>(vtbl[Off::INV_VT_REMOVE_DESTROY]);
        if (!IsValidPtr(reinterpret_cast<void*>(removeFn))) continue;

        // Collect matching items first so mutating _allItems never invalidates iteration
        std::vector<std::pair<void*, int>> matches;
        const auto* items = reinterpret_cast<const Lektor<void*>*>(
            reinterpret_cast<const uint8_t*>(inv) + Off::INV_ALL_ITEMS);
        if (!IsValidPtr(items) || !IsValidPtr(items->stuff) || items->count > 2048) continue;
        for (uint32_t j = 0; j < items->count; ++j) {
            void* it = items->stuff[j];
            if (!IsValidPtr(it)) continue;
            // Never strip equipped gear/weapons/armor from squadmates!
            if (ReadField<uint8_t>(it, 0x129, 0) != 0) continue;
            const char* nm = nullptr;
            void* gd = ReadField<void*>(it, Off::ITEM_GAMEDATA, nullptr);
            if (IsValidPtr(gd)) {
                nm = reinterpret_cast<const MsvcString*>(
                    reinterpret_cast<const uint8_t*>(gd) + Off::GD_NAME)->c_str();
            }
            if (!nm || !*nm) {
                nm = reinterpret_cast<const MsvcString*>(
                    reinterpret_cast<const uint8_t*>(it) + Off::CHAR_NAME)->c_str();
            }
            if (nm && ContainsCaseInsensitive(nm, nameSubstr)) {
                int qty = std::clamp(ReadField<int>(it, Off::ITEM_QUANTITY, 1), 1, 999);
                matches.push_back({it, qty});
            }
        }
        for (auto& [it, qty] : matches) {
            if (remaining <= 0) break;
            int take = std::min(remaining, qty);
            if (removeFn(inv, it, take)) {
                remaining -= take;
            }
        }
    }
    LogInfo("[QUEST-API] Consumed %d/%d of \"%s\"", count - remaining, count, nameSubstr);
    return (remaining == 0);
}

bool KenshiAPI::RecruitCharacterToSquad(void* npc) const {
    if (!IsValidPtr(npc) || IsCharacterDead(npc) || IsPlayerCharacter(npc)) return false;
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi) || !rva.piRecruitLektor) return false;

    // Free from shackles/slavery & heal before recruiting!
    FreeNpcFromSlavery(npc);
    HealCharacterFull(npc);

    void* arr[1] = { npc };
    Lektor<void*> lek{0, 1, 1, arr};
    using FnRecruit = bool (*)(void*, const Lektor<void*>*, bool);
    auto fn = reinterpret_cast<FnRecruit>(GetGameBase() + rva.piRecruitLektor);
    bool ok = fn(pi, &lek, false);
    LogInfo("[QUEST-API] RecruitCharacterToSquad(\"%s\") -> %s", GetCharacterName(npc), ok ? "JOINED" : "FAILED");
    return ok;
}

bool KenshiAPI::TransferNearestBuildingToPlayer(const Vec3& center, float radius, std::string& outBuildingName) const {
    outBuildingName.clear();
    void* pi = GetPlayerInterface();
    if (!IsValidPtr(pi)) return false;
    void* playerFac = ReadField<void*>(pi, Off::PI_FACTION, nullptr);
    if (!IsValidPtr(playerFac)) return false;

    auto buildings = GetObjectsWithinSphere(center, std::clamp(radius, 80.0f, 1500.0f), 0 /* BUILDING */, nullptr);
    void* bestBld = nullptr;
    float bestDistSq = 1e18f;
    using FnGetPos = Vec3* (*)(void*, Vec3*);

    for (void* b : buildings) {
        if (!IsValidPtr(b)) continue;
        void* ownerFac = ReadField<void*>(b, Off::CHAR_FACTION, nullptr);
        if (ownerFac == playerFac) continue; // Already owned by player!
        const auto* ms = reinterpret_cast<const MsvcString*>(
            reinterpret_cast<const uint8_t*>(b) + Off::CHAR_NAME);
        const char* bName = ms->c_str();
        if (!bName || !*bName) continue;
        // Skip tiny furniture/lights/walls; prefer real habitable houses/shacks/outposts!
        if (ContainsCaseInsensitive(bName, "wall") || ContainsCaseInsensitive(bName, "gate") ||
            ContainsCaseInsensitive(bName, "light") || ContainsCaseInsensitive(bName, "lamp") ||
            ContainsCaseInsensitive(bName, "sign") || ContainsCaseInsensitive(bName, "stool")) {
            continue;
        }
        void** vtbl = ReadField<void**>(b, 0, nullptr);
        if (!IsValidPtr(vtbl)) continue;
        auto getPos = reinterpret_cast<FnGetPos>(vtbl[Off::CHAR_VT_GET_POSITION]);
        if (!IsValidPtr(reinterpret_cast<void*>(getPos))) continue;
        Vec3 pos{};
        getPos(b, &pos);
        if (!pos.IsFinite()) continue;
        float d2 = (pos - center).LengthSq();
        if (d2 < bestDistSq) {
            bestDistSq = d2;
            bestBld = b;
            outBuildingName = bName;
        }
    }

    if (!IsValidPtr(bestBld)) return false;
    void** vtbl = ReadField<void**>(bestBld, 0, nullptr);
    if (!IsValidPtr(vtbl)) return false;
    using FnSetFaction = void (*)(void*, void*, void*);
    auto setFac = reinterpret_cast<FnSetFaction>(vtbl[Off::RO_VT_SET_FACTION]);
    if (!IsValidPtr(reinterpret_cast<void*>(setFac))) return false;
    setFac(bestBld, playerFac, nullptr);
    LogInfo("[QUEST-API] Transferred building ownership \"%s\" (%p) to Player Faction!",
            outBuildingName.c_str(), bestBld);
    return true;
}

std::string KenshiAPI::GetCharacterTownName(void* ch) const {
    if (!IsValidPtr(ch)) return {};
    void** vtbl = ReadField<void**>(ch, 0, nullptr);
    if (!IsValidPtr(vtbl)) return {};
    using FnGetTown = void* (*)(void*);
    auto fn = reinterpret_cast<FnGetTown>(vtbl[Off::RO_VT_GET_TOWN]);
    if (!IsValidPtr(reinterpret_cast<void*>(fn))) return {};
    void* town = fn(ch);
    if (!IsValidPtr(town)) return {};
    const char* nm = reinterpret_cast<const MsvcString*>(
        reinterpret_cast<const uint8_t*>(town) + Off::CHAR_NAME)->c_str();
    return (nm && *nm) ? std::string(nm) : std::string();
}

bool KenshiAPI::FreeNpcFromSlavery(void* npc) const {
    if (!IsValidPtr(npc) || IsCharacterDead(npc)) return false;
    WriteField<uint8_t>(npc, Off::CHAR_IS_CHAINED, 0);
    WriteField<int>(npc, Off::CHAR_IN_SOMETHING, 0);
    ClearHandPreserveVtable(npc, Off::CHAR_IN_WHAT);
    ClearHandPreserveVtable(npc, Off::CHAR_SLAVE_OWNER);
    void* sb = ReadField<void*>(npc, Off::CHAR_STATE_BROADCAST, nullptr);
    if (IsValidPtr(sb)) {
        WriteField<int>(sb, 0, 0 /* NOT_SLAVE */);
    }
    ClearCombatMovementLock(npc);
    LogInfo("[QUEST-API] Freed \"%s\" from slavery/shackles!", GetCharacterName(npc));
    return true;
}

void KenshiAPI::SetNpcDuelMode(void* npc, bool fighting) const {
    if (!IsValidPtr(npc) || IsCharacterDead(npc)) return;
    // StandingOrder 12 = HOLD, 13 = PASSIVE
    SetStandingOrder(npc, 12, !fighting);
    SetStandingOrder(npc, 13, !fighting);
    ClearCombatMovementLock(npc);
    if (!fighting) {
        SetDirectMovement(npc, {0.0f, 0.0f, 0.0f}, 0.0f);
    }
}

bool KenshiAPI::UpgradeEquippedWeaponStats(void* ch, float cutBonus, float bluntBonus, std::string& outWeapName) const {
    outWeapName.clear();
    if (!IsValidPtr(ch)) return false;
    WeaponInfo wi = GetWeaponInfo(ch);
    if (wi.isCrossbow) return false;
    void* weapPtr = wi.weaponPtr;
    int rawCat = wi.rawCategory;
    std::string weapName = wi.weaponName;
    if (!IsValidPtr(weapPtr) && IsCharacterHuman(ch)) {
        // Fallback for sheathed melee weapons if getCurrentWeapon() returned null
        for (const char* slot : {"back", "hip"}) {
            void* w = FindWeaponInInventorySlot(ch, slot);
            if (!IsValidPtr(w)) continue;
            int cat = ReadField<int>(w, 0x234, 5);
            if ((cat >= 0 && cat <= 4) || (cat == 8)) {
                weapPtr = w;
                rawCat = cat;
                const auto* ns = reinterpret_cast<const MsvcString*>(
                    reinterpret_cast<const uint8_t*>(w) + 0x18);
                if (ns && ns->c_str() && ns->c_str()[0] != '\0') {
                    weapName = ns->c_str();
                }
                break;
            }
        }
    }
    if (!IsValidPtr(weapPtr)) return false;
    bool isSword = (rawCat >= 0 && rawCat <= 4) || (rawCat == 8);
    if (!isSword) return false;
    float curCut = ReadField<float>(weapPtr, Off::SWORD_CUT_DAMAGE, 0.0f);
    float curBlt = ReadField<float>(weapPtr, Off::SWORD_BLUNT_DAMAGE, 0.0f);
    if (!std::isfinite(curCut)) curCut = 0.0f;
    if (!std::isfinite(curBlt)) curBlt = 0.0f;
    float newCut = std::clamp(curCut + cutBonus,   0.0f, 6.0f);
    float newBlt = std::clamp(curBlt + bluntBonus, 0.0f, 6.0f);
    WriteField<float>(weapPtr, Off::SWORD_CUT_DAMAGE,   newCut);
    WriteField<float>(weapPtr, Off::SWORD_BLUNT_DAMAGE, newBlt);
    outWeapName = weapName.empty() ? "Equipped Weapon" : weapName;
    LogInfo("[QUEST-API] Master-Forged \"%s\": cut %.2f->%.2f blunt %.2f->%.2f",
            outWeapName.c_str(), curCut, newCut, curBlt, newBlt);
    return true;
}

void KenshiAPI::HealCharacterFull(void* ch) const {
    if (!IsValidPtr(ch) || IsCharacterDead(ch)) return;
    void* med = GetMedicalSystem(ch);
    if (!IsValidPtr(med)) return;
    auto parts = GetHealthParts(ch);
    for (const auto& hp : parts) {
        if (!IsValidPtr(hp.partPtr)) continue;
        float mx = ReadField<float>(hp.partPtr, Off::HPS_MAX_HEALTH, 100.0f);
        if (!std::isfinite(mx) || mx < 10.0f || mx > 5000.0f) mx = 100.0f;
        WriteField<float>(hp.partPtr, Off::HPS_FLESH, mx);
        WriteField<float>(hp.partPtr, Off::HPS_FLESH_STUN, 0.0f);
        WriteField<float>(hp.partPtr, Off::HPS_WEAR_DAMAGE, 0.0f);
    }
    float curBlood = ReadField<float>(med, Off::MED_BLOOD, 100.0f);
    if (!std::isfinite(curBlood)) curBlood = 100.0f;
    WriteField<float>(med, Off::MED_BLOOD, std::max(curBlood, 100.0f));
    WriteField<float>(med, 0xA0, 0.0f); // MedicalSystem::knockoutTimer
    WriteField<uint8_t>(med, Off::MED_UNCONSCIOUS, 0);
    WriteField<uint8_t>(med, Off::MED_CRIPPLED, 0);
    WriteField<uint8_t>(ch, Off::CHAR_WANTS_GETUP, 1);
    ClearCombatMovementLock(ch);
}

void KenshiAPI::PlayQuestChime(bool major) const {
    if (IsWorldTransitioning() || GetGameBase() == 0) return;
    using FnAkPostEvent = uint32_t (*)(const char*, uint64_t, uint32_t, void*, void*, uint32_t, void*, uint32_t);
    auto akPostEvent = reinterpret_cast<FnAkPostEvent>(GetGameBase() + 0xA86F90);
    akPostEvent(major ? "Notify_Research" : "Item_Lift", 0x6Eu, 0, nullptr, nullptr, 0, nullptr, 0);
}

void KenshiAPI::NotifyPlayerFirstAid(void* healer, void* patient, int medicStat) {
    if (!IsValidPtr(healer) || !IsValidPtr(patient)) return;
    void* player = GetControlledCharacter();
    if (!IsValidPtr(player) || healer != player) return;

    const bool isSelf     = (patient == healer);
    const bool isRobotics = (medicStat == 6 /* STAT_ROBOTICS */);
    HealAnimMode mode = HealAnimMode::None;
    if (isRobotics) {
        mode = isSelf ? HealAnimMode::RepairSelf : HealAnimMode::RepairOther;
    } else {
        mode = isSelf ? HealAnimMode::MedicSelf : HealAnimMode::MedicOther;
    }
    playerHealChar_ = player;
    playerHealHoldTimer_ = 0.32f;
    playerHealMode_.store(mode, std::memory_order_release);
}

void KenshiAPI::TickPlayerHealState(float dt) {
    if (!std::isfinite(dt) || dt < 0.0f) return;
    void* player = GetControlledCharacter();
    if (!IsValidPtr(player) || player != playerHealChar_) {
        ResetPlayerHealState();
        return;
    }
    if (playerHealHoldTimer_ > 0.0f) {
        playerHealHoldTimer_ = std::max(0.0f, playerHealHoldTimer_ - std::min(dt, 0.1f));
        if (playerHealHoldTimer_ <= 0.0f) {
            playerHealMode_.store(HealAnimMode::None, std::memory_order_release);
        }
    }
}

void KenshiAPI::ResetPlayerHealState() {
    playerHealHoldTimer_ = 0.0f;
    playerHealChar_ = nullptr;
    playerHealMode_.store(HealAnimMode::None, std::memory_order_release);
}

} // namespace bfp
