#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "core/log.h"
#include "core/config.h"
#include "core/sigscan.h"
#include "engine/ogre_bridge.h"
#include "engine/mygui_bridge.h"
#include "engine/kenshi_api.h"
#include "input/input_manager.h"
#include "camera/fp_camera.h"
#include "camera/fp_viewmodel.h"
#include "movement/wasd_move.h"
#include "combat/manual_combat.h"
#include "rpg/fp_interact.h"
#include "rpg/fp_inventory.h"
#include "rpg/fp_notifications.h"
#include "rpg/fp_hud.h"
#include "rpg/weapon_mods.h"
#include "rpg/dev_range.h"
#include "rpg/quest_engine.h"
#include "overlay/d3d11_overlay.h"

namespace bfp {

namespace {

using FnMainLoop      = void (*)(void*, float);
using FnCamUpdate     = void (*)(void*, bool);
using FnMedUpdate     = void (*)(void*, float);
using FnMedApplyDmg   = void (*)(void*, void*, const KenshiDamages*, bool, bool, const Vec3*);
using FnHitByMelee    = int  (*)(void*, CutDirection, KenshiDamages*, void*, void*, int);
using FnCombatGo      = bool (*)(void*);
using FnIsMoveLocked  = bool (*)(void*);
using FnSkelBoneMats  = void (*)(void*, void*);
using FnKeyPressed    = bool (*)(void*, const void*);
using FnMouseBtn      = bool (*)(void*, const void*, int);
using FnCharMoveUpd   = void (*)(void*, float);
using FnShowMsg       = void (*)(void*, const MsvcString*, bool);
using FnSheatheWeapon = void (*)(void*);
using FnSplashAddLogo = void (*)(void*, const MsvcString*, float);
using FnSaveLoadGame  = void (*)(void*, const MsvcString*);
using FnSaveMgrUpdate = void (*)(void*);
using FnGameWorldReset = void (*)(void*);
using FnOgreLogMsg    = void (*)(void*, const MsvcString*, int, bool);
using FnOgreLogDtor   = void (*)(void*);
using FnDrawWeapon    = bool (*)(void*, void*, MsvcString*);
using FnGunFire       = void (*)(void*, void*, void*, int, const Vec3*);
using FnHitByHarpoon  = bool (*)(void*, void*, void*, bool);
using FnXpFirstAid    = void (*)(void*, void*, float, int);

FnMainLoop      g_origMainLoop      = nullptr;
FnCamUpdate     g_origCamUpdate     = nullptr;
FnMedUpdate     g_origMedUpdate     = nullptr;
FnMedApplyDmg   g_origMedApplyDmg   = nullptr;
FnHitByMelee    g_origHitByMelee    = nullptr;
FnCombatGo      g_origCombatGo      = nullptr;
FnIsMoveLocked  g_origIsMoveLocked  = nullptr;
FnSkelBoneMats  g_origSkelBoneMats  = nullptr;
FnKeyPressed    g_origKeyPressed    = nullptr;
FnMouseBtn      g_origMousePressed  = nullptr;
FnMouseBtn      g_origMouseReleased = nullptr;
FnCharMoveUpd   g_origCharMoveUpd   = nullptr;
FnShowMsg       g_origShowMsg       = nullptr;
FnSheatheWeapon g_origSheatheWeapon = nullptr;
FnDrawWeapon    g_origDrawWeapon    = nullptr;
FnGunFire       g_origGunFire       = nullptr;
FnHitByHarpoon  g_origHitByHarpoon  = nullptr;
FnXpFirstAid    g_origXpFirstAid    = nullptr;
FnSplashAddLogo g_origSplashAddLogo = nullptr;
FnSaveLoadGame  g_origSaveLoadGame  = nullptr;
FnSaveMgrUpdate g_origSaveMgrUpdate = nullptr;
FnGameWorldReset g_origGameWorldReset = nullptr;
FnOgreLogMsg    g_origOgreLogMsg    = nullptr;
FnOgreLogDtor   g_origOgreLogDtor   = nullptr;

bool g_swallowedMouseDown[3] = {false, false, false};
std::atomic<bool> g_processShuttingDown{false};
std::atomic<int> g_inFlightHooks{0};
std::atomic<HANDLE> g_initThread{nullptr};
std::atomic<bool> g_exceptionFilterInstalled{false};
std::recursive_mutex g_ogreLogMutex;
uintptr_t g_ogreModBase = 0;
uintptr_t g_ogreModEnd  = 0;
uintptr_t g_msvcpBase   = 0;
uintptr_t g_msvcpEnd    = 0;
std::atomic<int> g_blockedCorruptLogCount{0};

struct ScopedHookFlight {
    ScopedHookFlight() { g_inFlightHooks.fetch_add(1, std::memory_order_acq_rel); }
    ~ScopedHookFlight() { g_inFlightHooks.fetch_sub(1, std::memory_order_acq_rel); }
    ScopedHookFlight(const ScopedHookFlight&) = delete;
    ScopedHookFlight& operator=(const ScopedHookFlight&) = delete;
};

void ProcessDevAutoloadMainMenu();

bool GetModuleRange(HMODULE mod, uintptr_t& outBase, uintptr_t& outEnd) {
    outBase = outEnd = 0;
    if (!mod) return false;
    auto base = reinterpret_cast<uintptr_t>(mod);
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    outBase = base;
    outEnd  = base + nt->OptionalHeader.SizeOfImage;
    return outEnd > outBase;
}

bool IsValidOgreLogObject(void* logObj) {
    if (!IsValidPtr(logObj)) return false;
    uintptr_t vbptr = ReadField<uintptr_t>(logObj, 0, 0);
    bool inOgre  = (g_ogreModBase != 0 && vbptr >= g_ogreModBase && vbptr < g_ogreModEnd);
    bool inMsvcp = (g_msvcpBase   != 0 && vbptr >= g_msvcpBase   && vbptr < g_msvcpEnd);
    if (!inOgre && !inMsvcp) return false;
    int32_t vbOff = ReadField<int32_t>(reinterpret_cast<const void*>(vbptr), 4, -1);
    return (vbOff > 0 && vbOff < 0x400);
}

// Reload / New Game / Import transition state machine (prevents BOTH mod UAFs AND vanilla Kenshi
// background-thread / stale-UI / Ogre-Log reload crashes!)
bool g_transitionArmed = false;
bool g_countdownBumpedForTransition = false;
bool g_hadActiveWorldBeforeTransition = false;
int  g_postLoadSettleFrames = 0;

void WipeAllCachedPointersOnly() {
    GetFPCamera().ResetOnWorldUnload();
    GetFPViewmodel().ResetOnWorldUnload();
    GetMyGui().ResetOnWorldUnload();
    GetWasdMovement().ResetOnWorldUnload();
    GetManualCombat().ResetOnWorldUnload();
    GetFPInteract().ResetOnWorldUnload();
    GetFPInventory().ResetOnWorldUnload();
    GetFPHud().ResetOnWorldUnload();
    GetFPNotifications().ResetOnWorldUnload();
    GetWeaponMods().SetWorkbenchOpen(false);
    GetDevRange().ResetOnWorldUnload();
    GetQuestEngine().ResetOnWorldUnload();
    GetKenshi().ClearActiveCharacters();
    GetKenshi().ResetCustomHitContext();
    GetKenshi().ResetPlayerHealState();
    g_swallowedMouseDown[0] = g_swallowedMouseDown[1] = g_swallowedMouseDown[2] = false;
}

void BeginWorldTransition(const char* reason, bool objectsStillLive) {
    auto& kenshi = GetKenshi();
    uint64_t gen = kenshi.BumpWorldGeneration();
    LogInfo("[RELOAD] BeginWorldTransition(gen=%llu, reason=%s, live=%d)",
            (unsigned long long)gen, reason ? reason : "?", objectsStillLive ? 1 : 0);

    // Block D3D11 Present thread & background callbacks IMMEDIATELY before touching anything!
    kenshi.SetWorldTransitioning(true);
    g_transitionArmed = true;
    g_countdownBumpedForTransition = false;
    g_hadActiveWorldBeforeTransition = objectsStillLive;

    if (objectsStillLive) {
        // Restore head bones/headgear, cursor, FOV, and movement mode while objects are still 100% valid!
        if (GetFPCamera().IsEnabled()) {
            GetFPCamera().SetEnabled(false);
        }
        kenshi.SanitizeNativeStateBeforeWorldReset();
    }

    // Always restore vanilla dialogue alpha & minimal FP HUD whenever MyGUI is still live
    // (independent of GetControlledCharacter() != nullptr!)
    if (GetMyGui().IsReady() && GetModuleHandleA("MyGUIEngine_x64.dll") != nullptr) {
        GetFPInteract().RestoreVanillaAlpha();
        GetMyGui().ApplyMinimalFpHud(false, false);
    }

    // Hard-wipe every cached pointer across all subsystems (zero stale handles survive!)
    WipeAllCachedPointersOnly();
}

void TickPostLoadSettle() {
    if (g_postLoadSettleFrames > 0 && !g_transitionArmed) {
        auto& kenshi = GetKenshi();
        bool resetBitClear = !IsValidPtr(kenshi.gameWorld) ||
                             ReadField<uint8_t>(kenshi.gameWorld, 0x8BA, 0) == 0;
        if (resetBitClear) {
            --g_postLoadSettleFrames;
            if (g_postLoadSettleFrames == 0) {
                kenshi.SetWorldTransitioning(false);
                LogInfo("[RELOAD] World settled — BeepFP hooks re-armed cleanly (gen=%llu)",
                        (unsigned long long)kenshi.GetWorldGeneration());
            }
        }
    }
}

void HookedOgreLogDtor(void* logObj) {
    ScopedHookFlight flight;
    std::lock_guard<std::recursive_mutex> lock(g_ogreLogMutex);
    if (g_origOgreLogDtor && IsValidPtr(logObj)) {
        g_origOgreLogDtor(logObj);
        // Zero mLog vbptr after destruction so any late/dangling caller is caught cleanly!
        WriteField<uintptr_t>(logObj, 0, 0);
    }
}

void HookedOgreLogMessage(void* logObj, const MsvcString* msg, int lml, bool maskDebug) {
    ScopedHookFlight flight;
    // Fixes vanilla Kenshi's Ogre::Log::logMessage crash (OgreMain_x64.dll+0x14DA46) caused by
    // corrupted/freed Ogre::Log::mLog vbptr (e.g. RCX=0xB435900000000) or concurrent thread writes!
    if (g_processShuttingDown.load(std::memory_order_acquire) || !IsValidPtr(msg)) {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(g_ogreLogMutex);
    if (!IsValidOgreLogObject(logObj)) {
        int n = g_blockedCorruptLogCount.fetch_add(1, std::memory_order_relaxed) + 1;
        if (n <= 5) {
            uintptr_t badVb = IsValidPtr(logObj) ? ReadField<uintptr_t>(logObj, 0, 0) : 0;
            LogWarn("[GUARD] Blocked corrupted Ogre::Log::logMessage #%d (logObj=%p vbptr=0x%llX)",
                    n, logObj, (unsigned long long)badVb);
        }
        return;
    }
    if (g_origOgreLogMsg) {
        g_origOgreLogMsg(logObj, msg, lml, maskDebug);
    }
}

void HookedSaveLoadGame(void* mgr, const MsvcString* saveName) {
    ScopedHookFlight flight;
    LogInfo("[RELOAD] SaveManager::loadGame queued (save=\"%s\") — pre-quiescing FP cleanly",
            (saveName && saveName->c_str()) ? saveName->c_str() : "?");
    if (!g_transitionArmed) {
        BeginWorldTransition("SaveManager::loadGame", IsValidPtr(GetKenshi().GetControlledCharacter()));
    }
    g_origSaveLoadGame(mgr, saveName);
}

void HookedSaveMgrUpdate(void* mgr) {
    ScopedHookFlight flight;
    // Verified Steam Kenshi 1.0.68 SaveManager::update (0x47C310):
    //   [mgr+0xA0] = pendingAction (0=None, 1=Save, 2=Load, 3=Import, 4=NewGame)
    //   [mgr+0xA8] = countdownFrames before destructive GameWorld::reset executes
    int actionBefore = IsValidPtr(mgr) ? ReadField<int>(mgr, 0xA0, 0) : 0;
    bool isDestructive = (actionBefore == 2 || actionBefore == 3 || actionBefore == 4);

    if (isDestructive) {
        const char* actName = (actionBefore == 2) ? "LOAD_GAME"
                            : (actionBefore == 3) ? "IMPORT_GAME" : "NEW_GAME";
        if (!g_transitionArmed) {
            BeginWorldTransition(actName, IsValidPtr(GetKenshi().GetControlledCharacter()));
        }

        // Vanilla Kenshi reload stability fix: when tearing down an ALREADY-LOADED world
        // (Load / Import / New Game from in-game), give Ogre WorkQueue / ZoneManager / Havok
        // background worker threads a brief 8-frame (~130ms) drain window with all mod hooks
        // quiesced before GameWorld::reset destroys the scene!
        if (!g_countdownBumpedForTransition && g_hadActiveWorldBeforeTransition) {
            g_countdownBumpedForTransition = true;
            int curCountdown = ReadField<int>(mgr, 0xA8, 0);
            if (curCountdown < 8) {
                WriteField<int>(mgr, 0xA8, 8);
                LogInfo("[RELOAD] %s from active world — bumped SaveManager countdown %d -> 8 for clean worker drain",
                        actName, curCountdown);
            }
        }
    }

    g_origSaveMgrUpdate(mgr);

    if (g_transitionArmed && IsValidPtr(mgr)) {
        int actionAfter = ReadField<int>(mgr, 0xA0, 0);
        if (actionAfter == 0) {
            // Load / Import / New Game finished (or cancelled)! Re-wipe & settle 4 frames.
            WipeAllCachedPointersOnly();
            g_transitionArmed = false;
            g_countdownBumpedForTransition = false;
            g_hadActiveWorldBeforeTransition = false;
            g_postLoadSettleFrames = 4;
            LogInfo("[RELOAD] SaveManager transition complete (prevAction=%d) — settling 4 frames before re-arming hooks",
                    actionBefore);
        }
    } else {
        TickPostLoadSettle();
        if (!g_transitionArmed) {
            ProcessDevAutoloadMainMenu();
        }
    }
}

void HookedGameWorldReset(void* gw) {
    ScopedHookFlight flight;
    // Verified Steam Kenshi 1.0.68 GameWorld::reset (0x36CB80) — called by ALL Load, Import, AND New Game paths!
    const bool armedBySaveMgr = g_transitionArmed;
    if (!armedBySaveMgr) {
        BeginWorldTransition("GameWorld::reset", IsValidPtr(GetKenshi().GetControlledCharacter()));
    } else {
        WipeAllCachedPointersOnly();
    }

    g_origGameWorldReset(gw);

    // Wipe again right after GameWorld::reset in case teardown triggered any MedicalSystem/Ogre callbacks
    WipeAllCachedPointersOnly();
    if (!armedBySaveMgr) {
        g_transitionArmed = false;
        g_postLoadSettleFrames = std::max(g_postLoadSettleFrames, 6);
    }
    LogInfo("[RELOAD] GameWorld::reset finished cleanly (armedBySaveMgr=%d)", armedBySaveMgr ? 1 : 0);
}

std::atomic<bool> g_started{false};
bool g_autoloadChecked = false;
bool g_autoEnableFpOnSpawn = false;
int  g_autoloadDelayFrames = 0;
std::string g_pendingAutoloadSave;

void TriggerNativeSave(const char* saveName) {
    if (!saveName || !*saveName) return;
    using FnGetSaveMgr = void* (*)();
    using FnSaveGame   = void  (*)(void*, const MsvcString*, bool);
    auto getMgr = reinterpret_cast<FnGetSaveMgr>(GetGameBase() + 0x37DD00);
    auto saveFn = reinterpret_cast<FnSaveGame>(GetGameBase() + 0x47B920);
    void* mgr = getMgr();
    if (IsValidPtr(mgr)) {
        MsvcString s(saveName);
        LogInfo("[DEV] Saving game via SaveManager::saveGame(\"%s\") mgr=%p", saveName, mgr);
        saveFn(mgr, &s, false);
    }
}

void TriggerNativeLoad(const char* saveName) {
    if (!saveName || !*saveName) return;
    if (GetFPCamera().IsEnabled()) GetFPCamera().SetEnabled(false);
    using FnGetSaveMgr = void* (*)();
    using FnLoadGame   = void  (*)(void*, const MsvcString*);
    auto getMgr = reinterpret_cast<FnGetSaveMgr>(GetGameBase() + 0x37DD00);
    auto loadFn = reinterpret_cast<FnLoadGame>(GetGameBase() + 0x47B480);
    void* mgr = getMgr();
    if (IsValidPtr(mgr)) {
        MsvcString s(saveName);
        LogInfo("[DEV] Auto-loading save via SaveManager::loadGame(\"%s\") mgr=%p", saveName, mgr);
        loadFn(mgr, &s);
    }
}

void ProcessDevAutoloadMainMenu() {
    if (!g_autoloadChecked) {
        g_autoloadChecked = true;
        FILE* f = std::fopen("BeepFP_autoload.txt", "r");
        if (f) {
            char name[64] = {};
            int wantFp = 1;
            int n = std::fscanf(f, " %63s %d", name, &wantFp);
            std::fclose(f);
            std::remove("BeepFP_autoload.txt");
            if (n >= 1 && name[0]) {
                g_pendingAutoloadSave = name;
                g_autoEnableFpOnSpawn = (wantFp != 0);
                g_autoloadDelayFrames = 8; // Wait 8 frames once Main Menu buttons are visible
                LogInfo("[DEV] Armed one-shot autoload save=\"%s\" autoFP=%d", name, wantFp);
            }
        }
    }

    if (!g_pendingAutoloadSave.empty()) {
        // Wait until Main Menu has finished loading (LoadGameButton / ContinueButton is visible in MyGUI!)
        if (GetMyGui().IsWidgetSubstringVisible("LoadGameButton") ||
            GetMyGui().IsWidgetSubstringVisible("ContinueButton")) {
            if (g_autoloadDelayFrames > 0) {
                --g_autoloadDelayFrames;
            } else {
                std::string target = g_pendingAutoloadSave;
                g_pendingAutoloadSave.clear();
                TriggerNativeLoad(target.c_str());
            }
        }
    }
}

void ProcessDevAutoFpInWorld() {
    auto& kenshi = GetKenshi();
    if (g_autoEnableFpOnSpawn && !kenshi.IsWorldTransitioning() && !kenshi.IsInCharacterEditor()) {
        void* ch = kenshi.GetControlledCharacter();
        if (IsValidPtr(ch) && IsValidPtr(kenshi.GetAnimationClass(ch))) {
            g_autoEnableFpOnSpawn = false;
            LogInfo("[DEV] Save loaded & player spawned (%s) — auto-enabling First-Person Mode!",
                    kenshi.GetCharacterName(ch));
            GetFPCamera().SetEnabled(true);
        }
    }
}

void ProcessAutomationCommands() {
    static ULONGLONG s_lastCheck = 0;
    ULONGLONG now = GetTickCount64();
    if (now - s_lastCheck < 250) return;
    s_lastCheck = now;

    FILE* f = std::fopen("BeepFP_cmd.txt", "r");
    if (!f) return;
    char line[128] = {};
    while (std::fgets(line, sizeof(line), f)) {
        char cmd[64] = {}, arg[64] = {};
        int n = std::sscanf(line, " %63s %63s", cmd, arg);
        if (n < 1) continue;
        LogInfo("[CMD] Executing automation command: %s %s", cmd, n > 1 ? arg : "");
        if (std::strcmp(cmd, "fp_on") == 0) GetFPCamera().SetEnabled(true);
        else if (std::strcmp(cmd, "fp_off") == 0) GetFPCamera().SetEnabled(false);
        else if (std::strcmp(cmd, "jump") == 0) GetWasdMovement().QueueJump();
        else if (std::strcmp(cmd, "swing") == 0) GetManualCombat().TriggerTestSwing(CUT_RIGHT, false);
        else if (std::strcmp(cmd, "overhead") == 0) GetManualCombat().TriggerTestSwing(CUT_DOWNWARD, false);
        else if (std::strcmp(cmd, "jumpkick") == 0) {
            GetManualCombat().SetDebugStyleOverride(WSTYLE_UNARMED);
            GetWasdMovement().QueueJump();
            GetManualCombat().TriggerTestSwing(CUT_DEFAULT, true);
        }
        else if (std::strcmp(cmd, "block_on") == 0) GetManualCombat().SetDebugBlockHold(true);
        else if (std::strcmp(cmd, "block_off") == 0) GetManualCombat().SetDebugBlockHold(false);
        else if (std::strcmp(cmd, "style_katana") == 0) GetManualCombat().SetDebugStyleOverride(WSTYLE_KATANA);
        else if (std::strcmp(cmd, "style_heavy") == 0) GetManualCombat().SetDebugStyleOverride(WSTYLE_HEAVY);
        else if (std::strcmp(cmd, "style_unarmed") == 0) GetManualCombat().SetDebugStyleOverride(WSTYLE_UNARMED);
        else if (std::strcmp(cmd, "style_live") == 0) GetManualCombat().SetDebugStyleOverride(-1);
        else if (std::strcmp(cmd, "cyber_on") == 0) GetManualCombat().SetDebugCyberArms(true);
        else if (std::strcmp(cmd, "cyber_off") == 0) GetManualCombat().SetDebugCyberArms(false);
        else if (std::strcmp(cmd, "inv_on") == 0) GetFPInventory().SetOpen(true);
        else if (std::strcmp(cmd, "inv_off") == 0) GetFPInventory().SetOpen(false);
        else if (std::strcmp(cmd, "draw_weapon") == 0) {
            if (void* p = GetKenshi().GetControlledCharacter()) GetManualCombat().SetWeaponDrawn(p, true);
        }
        else if (std::strcmp(cmd, "sheathe_weapon") == 0) {
            if (void* p = GetKenshi().GetControlledCharacter()) GetManualCombat().SetWeaponDrawn(p, false);
        }
        else if (std::strcmp(cmd, "yaw") == 0 && n > 1) {
            float y = static_cast<float>(std::atof(arg));
            GetFPCamera().SetYawPitch(y, GetFPCamera().GetPitch());
        }
        else if (std::strcmp(cmd, "pitch") == 0 && n > 1) {
            float p = static_cast<float>(std::atof(arg));
            GetFPCamera().SetYawPitch(GetFPCamera().GetYaw(), p);
        }
        else if (std::strcmp(cmd, "toast") == 0) {
            GetFPNotifications().PushToast(NotificationCategory::Discovery, "Entered The Hub — First-Person RPG Mode Active");
            GetFPNotifications().PushSubtitle("I might have what you want. Interested?", "Barman", 6.2f, 6.0f);
        }
        else if (std::strcmp(cmd, "menu_on") == 0) GetConfig().showOverlayMenu = true;
        else if (std::strcmp(cmd, "menu_off") == 0) GetConfig().showOverlayMenu = false;
        else if (std::strcmp(cmd, "shot") == 0) RequestScreenshot(n > 1 ? arg : "BeepFP_shot.bmp");
        else if (std::strcmp(cmd, "save") == 0) TriggerNativeSave(n > 1 ? arg : "BeepFP_dev");
        else if (std::strcmp(cmd, "load") == 0) TriggerNativeLoad(n > 1 ? arg : "BeepFP_dev");
        else if (std::strcmp(cmd, "face_npc") == 0 || std::strcmp(cmd, "face_armed") == 0 || std::strcmp(cmd, "face_talker") == 0) {
            // Dev/test helper: position 7.5 units in front of the nearest outdoor living humanoid NPC with clear LOS!
            //   face_armed  -> prefers armed non-Pacifier warriors/guards/mercenaries for combat retaliation testing
            //   face_talker -> prefers NPCs with active Dialogue (HasDialogue) for [E] RPG Dialogue Box testing
            bool wantArmed  = (std::strcmp(cmd, "face_armed") == 0);
            bool wantTalker = (std::strcmp(cmd, "face_talker") == 0);
            void* p = GetKenshi().GetControlledCharacter();
            if (IsValidPtr(p)) {
                Vec3 pPos = GetKenshi().GetCharacterPosition(p);
                auto nearby = GetKenshi().GetNearbyCharacters(pPos, 1100.0f, p);
                void* bestNpc = nullptr;
                Vec3  bestStand{};
                float bestDistSq = 1e12f;
                using FnHasDlg = bool (*)(void*);
                auto fnHasDlg = reinterpret_cast<FnHasDlg>(GetGameBase() + 0x67AC00);
                for (void* npc : nearby) {
                    if (!IsValidPtr(npc) || GetKenshi().IsCharacterUnconsciousOrDead(npc)) continue;
                    if (GetKenshi().AreSameFaction(npc, p)) continue;
                    const char* nm = GetKenshi().GetCharacterName(npc);
                    if (wantArmed) {
                        if (nm && std::strstr(nm, "Pacifier")) continue;
                        if (!GetKenshi().HasWeaponInSlot(npc, "back") &&
                            !GetKenshi().HasWeaponInSlot(npc, "hip") &&
                            !GetKenshi().IsWeaponInHands(npc)) continue;
                    }
                    if (wantTalker) {
                        if (!fnHasDlg(npc)) continue;
                    }
                    // Prefer humanoid NPCs (have Bip01 Head) for clean dialogue & limb combat tests
                    Vec3 headPos{};
                    if (!GetKenshi().GetBoneWorldPosition(npc, "Bip01 Head", headPos)) continue;
                    Vec3 np = GetKenshi().GetCharacterPosition(npc);
                    // Reject indoor NPCs (ceiling directly above their head within 45 units)
                    if (!wantTalker) {
                        Vec3 ceilHit{};
                        if (GetKenshi().RaycastWorld(np + Vec3{0, 18.0f, 0}, {0, 1, 0}, ceilHit, 0x88204u)) {
                            if ((ceilHit.y - np.y) < 55.0f) continue;
                        }
                    }
                    // Try 4 compass offsets around NPC to find an unobstructed standing spot at same elevation
                    static const Vec3 kDirs[4] = {{0,0,-1}, {0,0,1}, {1,0,0}, {-1,0,0}};
                    Vec3 chosenStand{};
                    bool foundSpot = false;
                    for (const Vec3& d : kDirs) {
                        Vec3 cand = np + d * 7.5f;
                        // Raycast from just above waist (np.y + 5.0) down to stay on SAME floor/ground!
                        Vec3 gHit{};
                        if (GetKenshi().RaycastWorld(cand + Vec3{0, 5.0f, 0}, {0, -1, 0}, gHit, 0x88204u)) {
                            if (std::fabs(gHit.y - np.y) < 4.0f) cand.y = gHit.y;
                            else continue;
                        } else {
                            cand.y = np.y;
                        }
                        // Ensure clear line-of-sight between candidate chest and NPC chest
                        Vec3 losHit{};
                        Vec3 rayDir = (np - cand);
                        rayDir.y = 0.0f;
                        float rayLen = rayDir.Length();
                        if (rayLen > 0.5f &&
                            GetKenshi().RaycastWorld(cand + Vec3{0, 11.0f, 0}, rayDir / rayLen, losHit, 0x88204u)) {
                            if ((losHit - (cand + Vec3{0, 11.0f, 0})).Length() < rayLen - 0.5f) continue;
                        }
                        chosenStand = cand;
                        foundSpot = true;
                        break;
                    }
                    if (!foundSpot) continue;
                    float dsq = (np - pPos).LengthSq();
                    if (dsq < bestDistSq) { bestDistSq = dsq; bestNpc = npc; bestStand = chosenStand; }
                }
                if (IsValidPtr(bestNpc)) {
                    Vec3 np = GetKenshi().GetCharacterPosition(bestNpc);
                    Vec3 lookDir = (np - bestStand);
                    lookDir.y = 0.0f;
                    lookDir = lookDir.Normalized();
                    float yaw = std::atan2(lookDir.x, lookDir.z);
                    GetKenshi().TeleportCharacter(p, bestStand, Quat::FromAxisAngle({0, 1, 0}, yaw));
                    GetFPCamera().SetYawPitch(yaw, 0.05f);
                    LogInfo("[DEV] %s -> \"%s\" @ dist=7.5 yaw=%.2f npc=(%.1f,%.1f,%.1f)",
                            cmd, GetKenshi().GetCharacterName(bestNpc), yaw, np.x, np.y, np.z);
                } else {
                    LogWarn("[DEV] %s: no matching NPC found within 1100 units", cmd);
                }
            }
        }
    }
    std::fclose(f);
    std::remove("BeepFP_cmd.txt");
}

void HookedMainLoop(void* gameWorld, float dt) {
    ScopedHookFlight flight;
    auto& kenshi = GetKenshi();
    kenshi.gameWorld = gameWorld;

    TickPostLoadSettle();

    if (kenshi.IsWorldTransitioning()) {
        g_origMainLoop(gameWorld, dt);
        return;
    }

    auto& input = GetInput();
    auto& cfg = GetConfig();
    input.PollFrame();

    const bool overlayTyping = input.DoesOverlayWantTextInput();

    // Hotkeys
    if (!overlayTyping && input.WasKeyPressed(cfg.vkToggleFP)) {
        GetFPCamera().Toggle();
    }
    if (input.WasKeyPressed(cfg.vkToggleMenu)) {
        cfg.showOverlayMenu = !cfg.showOverlayMenu;
    }
    if (input.WasKeyPressed(cfg.vkToggleHitboxes)) {
        cfg.drawLimbHitboxes = !cfg.drawLimbHitboxes;
        GetManualCombat().PushFeed(cfg.drawLimbHitboxes ? "Limb Hitboxes: ON (F8)" : "Limb Hitboxes: OFF (F8)", 0xFF66E0FF);
        LogInfo("[UI] Limb Hitboxes -> %s", cfg.drawLimbHitboxes ? "ON" : "OFF");
    }
    if (!overlayTyping) {
        bool canOpenWorkbench = !GetFPInteract().IsInDialogue() &&
                                !GetQuestEngine().IsDialogueOpen() &&
                                !GetQuestEngine().IsJournalOpen();
        bool f7Toggle = input.WasKeyPressed(VK_F7) &&
                        (GetWeaponMods().IsWorkbenchOpen() || canOpenWorkbench);
        bool bToggle  = GetFPCamera().IsEnabled() && !cfg.showOverlayMenu &&
                        canOpenWorkbench &&
                        !GetFPInventory().IsOpen() && !GetFPInventory().IsNativeInventoryOpen() &&
                        !kenshi.IsAnyNativeUiModalOpen() && input.WasKeyPressed('B');
        if (f7Toggle || bToggle) {
            GetWeaponMods().ToggleWorkbench();
        }
    }
    if (!overlayTyping && !cfg.showOverlayMenu && !GetFPInteract().IsInDialogue() && !GetQuestEngine().IsDialogueOpen() &&
        !GetFPInventory().IsOpen() && !GetFPInventory().IsNativeInventoryOpen() &&
        !GetWeaponMods().IsWorkbenchOpen() && !kenshi.IsAnyNativeUiModalOpen() &&
        input.WasKeyPressed('L')) {
        GetQuestEngine().ToggleJournal();
    }
    if (input.WasKeyPressed(VK_F11)) {
        RequestScreenshot("BeepFP_shot.bmp");
        GetManualCombat().PushFeed("Screenshot -> BeepFP_shot.bmp", 0xFF66E0FF);
    }

    ProcessDevAutoFpInWorld();
    ProcessAutomationCommands();

    // Core First-Person input, RPG interaction/inventory/notifications, QuestEngine (before FPCamera
    // to eliminate 1-frame Holo-Comm cursor snap!), WASD movement, combat, dev range, & HUD
    GetFPInteract().Update(dt);
    GetFPInventory().Update(dt);
    GetFPNotifications().Update(dt);
    GetQuestEngine().Update(dt);
    GetFPCamera().UpdateInput(dt);
    GetWasdMovement().Update(dt);
    GetManualCombat().Update(dt);
    GetDevRange().Update(dt);
    GetFPHud().CaptureSnapshot();

    g_origMainLoop(gameWorld, dt);

    // Age out despawned characters & active first-aid holdoff ONLY while simulation is unpaused
    if (!kenshi.IsGamePaused()) {
        kenshi.TickPlayerHealState(dt);
        kenshi.PruneActiveCharacters();
    }
}

void HookedCamUpdate(void* camClass, bool controlEnabled) {
    ScopedHookFlight flight;
    if (!GetKenshi().IsWorldTransitioning() && GetFPCamera().IsEnabled()) {
        // Skip vanilla RTS camera pan/zoom while in First Person, then apply welded head camera!
        GetFPCamera().ApplyToCamera(camClass);
        return;
    }
    g_origCamUpdate(camClass, controlEnabled);
}

void HookedMedUpdate(void* medSys, float dt) {
    ScopedHookFlight flight;
    if (!GetKenshi().IsWorldTransitioning() && IsValidPtr(medSys)) {
        void* ch = ReadField<void*>(medSys, 0xE0, nullptr); // MedicalSystem::me
        if (IsValidPtr(ch)) {
            GetKenshi().RegisterActiveCharacter(ch);
        }
    }
    g_origMedUpdate(medSys, dt);
}

void HookedXpFirstAid(void* charStats, void* patient, float time, int medicStat) {
    ScopedHookFlight flight;
    if (!GetKenshi().IsWorldTransitioning() && IsValidPtr(charStats) && IsValidPtr(patient)) {
        void* healer = ReadField<void*>(charStats, 0x10, nullptr); // CharStats::me
        if (IsValidPtr(healer)) {
            GetKenshi().NotifyPlayerFirstAid(healer, patient, medicStat);
        }
    }
    g_origXpFirstAid(charStats, patient, time, medicStat);
}

thread_local float g_tlLastAppliedCustomDamage = 0.0f;

void HookedMedApplyDmg(void* medSys, void* part, const KenshiDamages* dmg, bool loadingSavestate, bool canSever, const Vec3* force) {
    ScopedHookFlight flight;
    if (GetKenshi().IsWorldTransitioning()) {
        g_origMedApplyDmg(medSys, part, dmg, loadingSavestate, canSever, force);
        return;
    }
    auto& ctx = GetKenshi().GetCustomHitContext();
    const uint32_t curTid = static_cast<uint32_t>(GetCurrentThreadId());
    if (ctx.active &&
        (ctx.armedTid == 0 || ctx.armedTid == curTid) &&
        medSys == ctx.forcedMedical &&
        IsValidPtr(ctx.forcedPart)) {
        // Disarm immediately so secondary overflow calls inside addWound are not hijacked!
        // Only force canSever when cut damage is actually present (never sever on pure blunt/fists!).
        void* forcedPart = ctx.forcedPart;
        Vec3 forcedForce = ctx.forcedForce;
        float cutMult    = ctx.damageMult;
        float bluntMult  = GetManualCombat().ConsumePendingBluntDamageMult();
        float bleedMult  = ctx.bleedMult;
        float apBonus    = ctx.apBonus;
        ctx.active = false;
        ctx.armedTid = 0;
        ctx.forcedMedical = nullptr;
        ctx.forcedPart = nullptr;
        ctx.damageMult = 1.0f;
        ctx.bleedMult  = 1.0f;
        ctx.apBonus    = 0.0f;
        KenshiDamages modDmg{};
        const KenshiDamages* useDmg = dmg;
        if (IsValidPtr(dmg) &&
            (std::fabs(cutMult - 1.0f) > 0.005f ||
             std::fabs(bluntMult - 1.0f) > 0.005f ||
             std::fabs(bleedMult - 1.0f) > 0.005f ||
             std::fabs(apBonus) > 0.005f)) {
            modDmg = *dmg;
            modDmg.cut    *= cutMult;
            modDmg.pierce *= cutMult;
            modDmg.blunt  *= bluntMult;
            modDmg.bleedMult *= bleedMult;
            modDmg.armourPenetration = std::clamp(modDmg.armourPenetration + apBonus, 0.0f, 0.90f);
            useDmg = &modDmg;
        }
        if (IsValidPtr(useDmg)) {
            float rawTotal = std::max(0.0f, useDmg->cut) + std::max(0.0f, useDmg->blunt) + std::max(0.0f, useDmg->pierce);
            if (std::isfinite(rawTotal)) {
                g_tlLastAppliedCustomDamage = rawTotal;
            }
        }
        bool allowSever = canSever || (IsValidPtr(useDmg) && useDmg->cut > 0.01f);
        g_origMedApplyDmg(medSys, forcedPart, useDmg, loadingSavestate, allowSever, &forcedForce);
        return;
    }
    g_origMedApplyDmg(medSys, part, dmg, loadingSavestate, canSever, force);
}

int HookedHitByMelee(void* victim, CutDirection dir, KenshiDamages* dmg, void* attacker, void* tech, int comboID) {
    ScopedHookFlight flight;
    if (GetKenshi().IsWorldTransitioning()) {
        return g_origHitByMelee(victim, dir, dmg, attacker, tech, comboID);
    }
    int customMat = 0;
    if (GetManualCombat().OnVanillaMeleeHit(victim, dir, dmg, attacker, customMat)) {
        return customMat;
    }
    return g_origHitByMelee(victim, dir, dmg, attacker, tech, comboID);
}

bool HookedCombatGo(void* combatClass) {
    ScopedHookFlight flight;
    if (GetKenshi().IsWorldTransitioning()) {
        return g_origCombatGo(combatClass);
    }
    // CombatClass::go helper (0x60CF60) returns bool in al (checked at 0x60D0C9).
    void* player = GetKenshi().GetControlledCharacter();
    if (IsValidPtr(player) && GetManualCombat().ShouldSuppressPlayerAutoCombat(player)) {
        void* playerCC = GetKenshi().GetCombatClass(player);
        if (playerCC == combatClass) {
            // Suppress vanilla auto-combat sub-tick while player is in manual first-person control!
            return false;
        }
    }
    return g_origCombatGo(combatClass);
}

bool HookedIsMovementLocked(void* anim) {
    ScopedHookFlight flight;
    if (GetKenshi().IsWorldTransitioning()) {
        return g_origIsMoveLocked(anim);
    }
    // Verified @ 0x51C870 (AnimationClass::isMovementLocked):
    // Checks stumble (anim+0x228), syncAnim (anim+0x2F0->+0x61), and activeTechnique (anim+0x210->+0x89).
    // For the FP player, respect genuine stumbles, ragdoll, and KO/death, but NEVER allow stale
    // attack/block/sync animation flags to freeze ground WASD movement!
    if (GetFPCamera().IsEnabled() && GetConfig().wasdEnabled && IsValidPtr(anim)) {
        void* ch = GetKenshi().GetControlledCharacter();
        if (IsValidPtr(ch) && GetKenshi().GetAnimationClass(ch) == anim) {
            if (!GetKenshi().IsCharacterStumbling(ch) &&
                !GetKenshi().IsCharacterRagdolled(ch) &&
                !GetKenshi().IsCharacterUnconsciousOrDead(ch)) {
                return false;
            }
        }
    }
    return g_origIsMoveLocked(anim);
}

void HookedSkelGetBoneMatrices(void* skel, void* outMatrices) {
    ScopedHookFlight flight;
    if (!GetKenshi().IsWorldTransitioning()) {
        // Run our Real-Model 2-Bone IK & Neck-Up Collapse RIGHT BEFORE Ogre bakes GPU skinning matrices!
        GetFPViewmodel().OnPreGetBoneMatrices(skel);
    }
    g_origSkelBoneMats(skel, outMatrices);
    if (!GetKenshi().IsWorldTransitioning()) {
        // Rigidly flush crossbow child SceneNodes (chambered bolt & bowstrings) onto newly welded Bip01 Prop2!
        GetFPViewmodel().OnPostGetBoneMatrices(skel);
    }
}

void HookedCharMoveUpd(void* charMove, float dt) {
    ScopedHookFlight flight;
    if (GetKenshi().IsWorldTransitioning()) {
        g_origCharMoveUpd(charMove, dt);
        return;
    }
    GetWasdMovement().OnPreCharMoveUpdate(charMove);
    g_origCharMoveUpd(charMove, dt);
    GetWasdMovement().OnPostCharMoveUpdate(charMove);
}

void HookedShowMessage(void* roller, const MsvcString* msg, bool queued) {
    ScopedHookFlight flight;
    if (!GetKenshi().IsWorldTransitioning()) {
        GetFPNotifications().OnShowPlayerMessage(msg, queued);
    }
    g_origShowMsg(roller, msg, queued);
}

void HookedSheatheWeapon(void* ch) {
    ScopedHookFlight flight;
    if (!GetKenshi().IsWorldTransitioning() && GetManualCombat().ShouldKeepWeaponDrawn(ch)) {
        return; // Keep player's real 3D weapon drawn in First Person until they press R!
    }
    g_origSheatheWeapon(ch);
}

bool HookedDrawWeapon(void* ch, void* weapon, MsvcString* slotName) {
    ScopedHookFlight flight;
    if (!GetKenshi().IsWorldTransitioning() && GetManualCombat().ShouldBlockAutoDrawWeapon(ch, weapon)) {
        // MSVC x64 ABI: drawWeapon takes slotName BY VALUE and is responsible for destroying it!
        // When already holding a weapon `cur`, calling g_origDrawWeapon(ch, cur, slotName) hits 0x5DBFDD
        // (no-op early return) which leaves our current crossbow/weapon 100% untouched AND cleanly destroys
        // slotName via Kenshi's own CRT allocator (0xED64F8)!
        void* cur = ReadField<void*>(ch, Off::CHAR_WEAPON_IN_HANDS, nullptr);
        if (IsValidPtr(cur)) {
            return g_origDrawWeapon(ch, cur, slotName);
        }
        if (IsValidPtr(slotName)) {
            if (slotName->capacity >= 16 && IsValidPtr(slotName->ptr)) {
                using FnKenshiDelete = void (*)(void*);
                auto fnDel = reinterpret_cast<FnKenshiDelete>(GetGameBase() + 0xED64F8);
                fnDel(slotName->ptr);
            }
            slotName->capacity = 15;
            slotName->size = 0;
            slotName->buf[0] = '\0';
        }
        return false;
    }
    return g_origDrawWeapon(ch, weapon, slotName);
}

void HookedGunFire(void* gun, void* shooter, void* target, int statType, const Vec3* aimPos) {
    ScopedHookFlight flight;
    if (!GetKenshi().IsWorldTransitioning() && GetManualCombat().ShouldBlockAutoCrossbowFire(shooter)) {
        return; // Never let Kenshi's ranged AI auto-shoot the player's crossbow in 1P or 3P Action Cam!
    }
    g_origGunFire(gun, shooter, target, statType, aimPos);
}

bool HookedHitByHarpoon(void* victim, void* shooter, void* harpoon, bool friendlyFire) {
    ScopedHookFlight flight;
    if (GetKenshi().IsWorldTransitioning()) {
        return g_origHitByHarpoon(victim, shooter, harpoon, friendlyFire);
    }
    g_tlLastAppliedCustomDamage = 0.0f;
    bool armedLimb = GetManualCombat().BeginPhysicsHarpoonHit(victim, shooter, harpoon);
    if (armedLimb) {
        GetKenshi().GetCustomHitContext().armedTid = static_cast<uint32_t>(GetCurrentThreadId());
    }
    bool res = g_origHitByHarpoon(victim, shooter, harpoon, friendlyFire);
    if (armedLimb) {
        GetManualCombat().EndPhysicsHarpoonHit(victim, shooter, res, g_tlLastAppliedCustomDamage);
        GetKenshi().ResetCustomHitContext();
    }
    return res;
}

void HookedSplashAddLogo(void* splash, const MsvcString* imageName, float durationSec) {
    ScopedHookFlight flight;
    if (GetConfig().skipIntroSplash) {
        LogInfo("[DEV] Skipping intro splash logo \"%s\" (orig=%.2fs -> 0.001s)",
                (imageName && imageName->c_str()) ? imageName->c_str() : "?", durationSec);
        g_origSplashAddLogo(splash, imageName, 0.001f);
        return;
    }
    g_origSplashAddLogo(splash, imageName, durationSec);
}

bool HookedKeyPressed(void* listener, const void* keyEvt) {
    ScopedHookFlight flight;
    if (GetKenshi().IsWorldTransitioning()) {
        return g_origKeyPressed(listener, keyEvt);
    }
    if (IsValidPtr(keyEvt)) {
        auto& input = GetInput();
        // Swallow ALL OIS keys when ImGui overlay wants text input (works in both FP & World Cam!)
        if (input.DoesOverlayWantTextInput()) {
            return true;
        }
        int oisCode = ReadField<int>(keyEvt, 0x10, 0);
        // Swallow navigation/UI keys whenever any custom modal overlay is open (works in both FP & World Cam!)
        if (GetQuestEngine().IsDialogueOpen() ||
            GetQuestEngine().IsJournalOpen() ||
            GetWeaponMods().IsWorkbenchOpen() ||
            GetConfig().showOverlayMenu) {
            if (oisCode == 0x01 || // ESC
                (oisCode >= 0x02 && oisCode <= 0x0A) || // 1..9
                oisCode == 0x39 || // Space
                oisCode == 0x1C || // Enter
                oisCode == 0x0F || // Tab
                oisCode == 0x12 || // E
                oisCode == 0x11 || oisCode == 0x1E || oisCode == 0x1F || oisCode == 0x20 || // W A S D
                oisCode == 0x17 || // I
                oisCode == 0x32 || // M
                oisCode == 0x2E || // C
                oisCode == 0x14) { // T
                return true;
            }
        }
    }
    if (GetFPCamera().IsEnabled() && !GetConfig().showOverlayMenu && IsValidPtr(keyEvt)) {
        int oisCode = ReadField<int>(keyEvt, 0x10, 0);
        // During Dialogue, swallow 1..9, Space, E, Enter, Tab, and WASD so dialogue keys never leak!
        if (GetFPInteract().IsInDialogue()) {
            if ((oisCode >= 0x02 && oisCode <= 0x0A) || // 1..9
                oisCode == 0x39 || // Space
                oisCode == 0x12 || // E
                oisCode == 0x1C || // Enter
                oisCode == 0x0F || // Tab
                oisCode == 0x11 || oisCode == 0x1E || oisCode == 0x1F || oisCode == 0x20) { // W A S D
                return true;
            }
            return g_origKeyPressed(listener, keyEvt);
        }
        auto& kenshi = GetKenshi();
        bool activeFpInput = GetInput().IsCursorCaptured() &&
                             !kenshi.IsGamePaused() &&
                             !GetFPInventory().IsOpen() &&
                             !GetFPInventory().IsNativeInventoryOpen() &&
                             !kenshi.IsAnyNativeUiModalOpen();
        if (activeFpInput) {
            // Swallow 'C' (OIS 0x2E) so FP Sneak toggle doesn't pop open Kenshi's native Stats window!
            // Swallow 'J' (OIS 0x24) for Jobs AI toggle, and '[' / ']' (0x1A / 0x1B) for squad cycling!
            if (oisCode == 0x2E || oisCode == 0x24 || oisCode == 0x1A || oisCode == 0x1B) {
                return true;
            }
            // Swallow Spacebar (OIS KC_SPACE = 0x39) ONLY when player can genuinely jump
            // (NEVER while caged, in bed, carried, eaten, manning turret, KO, or ragdolled!)
            if (oisCode == 0x39) {
                void* ch = kenshi.GetControlledCharacter();
                if (IsValidPtr(ch) &&
                    !kenshi.IsCharacterUnconsciousOrDead(ch) &&
                    !kenshi.IsCharacterRagdolled(ch) &&
                    !kenshi.GetCharRpgState(ch).IsMovementBlockedByState()) {
                    GetWasdMovement().QueueJump();
                    return true; // consumed! No vanilla pause sound or pause toggle!
                }
            }
        }
    }
    return g_origKeyPressed(listener, keyEvt);
}

bool ShouldSwallowFpMouseButton(int buttonId) {
    // Swallow LMB (0), RMB (1), and MMB (2) in active First-Person gameplay so RMB ONLY blocks/parries
    // (NEVER spawning the green RTS right-click move arrow or queuing vanilla move orders!)
    if (buttonId != 0 && buttonId != 1 && buttonId != 2) return false;
    if (GetKenshi().IsWorldTransitioning()) return false;
    return GetFPCamera().IsEnabled() &&
           GetInput().IsCursorCaptured() &&
           !GetConfig().showOverlayMenu &&
           !GetKenshi().IsGamePaused() &&
           !GetFPInteract().IsInDialogue() &&
           !GetFPInventory().IsOpen() &&
           !GetFPInventory().IsNativeInventoryOpen() &&
           !GetKenshi().IsAnyNativeUiModalOpen();
}

bool ShouldSwallowOisMouseButton(int buttonId) {
    if (buttonId < 0 || buttonId >= 3) return false;
    if (GetKenshi().IsWorldTransitioning()) return false;
    if (ShouldSwallowFpMouseButton(buttonId)) return true;
    auto& input = GetInput();
    if (input.IsAnyOverlayModalOpen() && input.DoesOverlayWantMouse()) return true;
    if (GetFPCamera().IsEnabled() && GetFPInteract().IsInDialogue() && GetFPInteract().GetHideVanillaDialogue()) return true;
    if (GetQuestEngine().IsDialogueOpen()) return true;
    return false;
}

bool HookedMousePressed(void* listener, const void* mouseEvt, int buttonId) {
    ScopedHookFlight flight;
    if (buttonId >= 0 && buttonId < 3 && ShouldSwallowOisMouseButton(buttonId)) {
        g_swallowedMouseDown[buttonId] = true;
        return true; // Consumed by FP Combat / Overlay Modal / Dialogue — no RTS click-through!
    }
    if (buttonId >= 0 && buttonId < 3) g_swallowedMouseDown[buttonId] = false;
    return g_origMousePressed(listener, mouseEvt, buttonId);
}

bool HookedMouseReleased(void* listener, const void* mouseEvt, int buttonId) {
    ScopedHookFlight flight;
    if (buttonId >= 0 && buttonId < 3 && g_swallowedMouseDown[buttonId]) {
        g_swallowedMouseDown[buttonId] = false;
        return true; // Always match the swallowed press symmetrically so RTS never gets stuck mouse-down!
    }
    return g_origMouseReleased(listener, mouseEvt, buttonId);
}

template <typename Fn>
bool InstallHook(const char* name, uintptr_t rva, void* detour, Fn* origOut) {
    if (!rva) {
        LogWarn("Skipping hook %s (RVA=0)", name);
        return false;
    }
    void* target = reinterpret_cast<void*>(GetGameBase() + rva);
    MH_STATUS st = MH_CreateHook(target, detour, reinterpret_cast<void**>(origOut));
    if (st != MH_OK) {
        LogError("MH_CreateHook failed for %s @ 0x%p (status=%d)", name, target, (int)st);
        return false;
    }
    st = MH_EnableHook(target);
    if (st != MH_OK) {
        LogError("MH_EnableHook failed for %s @ 0x%p (status=%d)", name, target, (int)st);
        return false;
    }
    LogInfo("Hooked %-20s @ 0x%p (RVA 0x%llx)", name, target, (unsigned long long)rva);
    return true;
}

LPTOP_LEVEL_EXCEPTION_FILTER g_prevExceptionFilter = nullptr;

LONG WINAPI BeepFpCrashLogger(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord && ep->ContextRecord) {
        uintptr_t rip = static_cast<uintptr_t>(ep->ContextRecord->Rip);
        uintptr_t base = GetGameBase();
        HMODULE mod = nullptr;
        char modName[MAX_PATH] = "UNKNOWN";
        uintptr_t modOff = rip;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCSTR>(rip), &mod) && mod) {
            GetModuleFileNameA(mod, modName, MAX_PATH);
            modOff = rip - reinterpret_cast<uintptr_t>(mod);
        }
        LogError("[CRASH] Exception=0x%08X RIP=0x%llX (%s+0x%llX) gameBase=0x%llX RCX=0x%llX RDX=0x%llX R8=0x%llX R9=0x%llX",
                 (unsigned)ep->ExceptionRecord->ExceptionCode,
                 (unsigned long long)rip, modName, (unsigned long long)modOff,
                 (unsigned long long)base,
                 (unsigned long long)ep->ContextRecord->Rcx,
                 (unsigned long long)ep->ContextRecord->Rdx,
                 (unsigned long long)ep->ContextRecord->R8,
                 (unsigned long long)ep->ContextRecord->R9);
    }
    return g_prevExceptionFilter ? g_prevExceptionFilter(ep) : EXCEPTION_CONTINUE_SEARCH;
}

DWORD WINAPI InitThread(LPVOID) {
    if (g_processShuttingDown.load(std::memory_order_acquire)) return 0;
    LogInit("BeepFP.log");
    g_prevExceptionFilter = SetUnhandledExceptionFilter(&BeepFpCrashLogger);
    g_exceptionFilterInstalled.store(true, std::memory_order_release);
    LoadConfig("BeepFP.ini");
    GetWeaponMods().LoadFromFile("BeepFP_weapon_mods.ini");
    LogInfo("BeepFP_x64 initializing...");

    if (MH_Initialize() != MH_OK) {
        LogError("MH_Initialize failed");
        return 1;
    }

    if (!GetOgre().Init()) {
        LogWarn("OgreBridge init incomplete — continuing with engine hooks");
    }
    GetMyGui().Init();

    if (!GetKenshi().Init()) {
        LogError("KenshiAPI init failed — aborting hook install");
        return 1;
    }

    GetInput().Init(nullptr);

    const auto& rva = GetKenshi().rva;
    InstallHook("GameWorld::mainLoop",      rva.mainLoop,       reinterpret_cast<void*>(&HookedMainLoop),    &g_origMainLoop);
    InstallHook("CameraClass::update",      rva.camUpdate,      reinterpret_cast<void*>(&HookedCamUpdate),   &g_origCamUpdate);
    InstallHook("MedicalSystem::update",    rva.medUpdate,      reinterpret_cast<void*>(&HookedMedUpdate),   &g_origMedUpdate);
    InstallHook("CharStats::xpFirstAid",    rva.xpFirstAid,     reinterpret_cast<void*>(&HookedXpFirstAid),  &g_origXpFirstAid);
    InstallHook("MedicalSystem::applyDmg",  rva.medApplyDamage, reinterpret_cast<void*>(&HookedMedApplyDmg), &g_origMedApplyDmg);
    InstallHook("Character::hitByMelee",    rva.hitByMeleeAttack, reinterpret_cast<void*>(&HookedHitByMelee), &g_origHitByMelee);
    InstallHook("CombatClass::go",          rva.combatGo,       reinterpret_cast<void*>(&HookedCombatGo),    &g_origCombatGo);
    InstallHook("Anim::isMovementLocked",   0x51C870,           reinterpret_cast<void*>(&HookedIsMovementLocked), &g_origIsMoveLocked);
    InstallHook("MainListener::keyPressed", rva.keyPressed,     reinterpret_cast<void*>(&HookedKeyPressed),  &g_origKeyPressed);
    InstallHook("MainListener::mouseDown",  0x82A090,           reinterpret_cast<void*>(&HookedMousePressed), &g_origMousePressed);
    InstallHook("MainListener::mouseUp",    0x82A1E0,           reinterpret_cast<void*>(&HookedMouseReleased), &g_origMouseReleased);
    InstallHook("CharMovement::update",     rva.charMoveUpdate, reinterpret_cast<void*>(&HookedCharMoveUpd), &g_origCharMoveUpd);
    InstallHook("MessageRoller::showMsg",   FPNotifications::GetShowMessageRVA(), reinterpret_cast<void*>(&HookedShowMessage), &g_origShowMsg);
    InstallHook("CharHuman::sheatheWeapon", 0x5CC820,           reinterpret_cast<void*>(&HookedSheatheWeapon), &g_origSheatheWeapon);
    InstallHook("CharHuman::drawWeapon",    0x5DBF80,           reinterpret_cast<void*>(&HookedDrawWeapon),    &g_origDrawWeapon);
    InstallHook("GunClass::fire",           0x43A730,           reinterpret_cast<void*>(&HookedGunFire),       &g_origGunFire);
    InstallHook("Character::hitByHarpoon",  0x439C90,           reinterpret_cast<void*>(&HookedHitByHarpoon),  &g_origHitByHarpoon);
    InstallHook("SplashScreen::addLogo",    0x914850,           reinterpret_cast<void*>(&HookedSplashAddLogo), &g_origSplashAddLogo);
    InstallHook("SaveManager::loadGame",    0x47B480,           reinterpret_cast<void*>(&HookedSaveLoadGame),  &g_origSaveLoadGame);
    InstallHook("SaveManager::update",      0x47C310,           reinterpret_cast<void*>(&HookedSaveMgrUpdate), &g_origSaveMgrUpdate);
    InstallHook("GameWorld::reset",         0x36CB80,           reinterpret_cast<void*>(&HookedGameWorldReset), &g_origGameWorldReset);

    // Fix vanilla Kenshi's Ogre::Log::logMessage crash (OgreMain_x64.dll+0x14DA46) caused by
    // corrupted/destroyed mLog vbptr or concurrent background-loader logMessage calls!
    if (HMODULE ogreMod = GetModuleHandleA("OgreMain_x64.dll")) {
        GetModuleRange(ogreMod, g_ogreModBase, g_ogreModEnd);
        if (HMODULE msvcp = GetModuleHandleA("msvcp100.dll")) {
            GetModuleRange(msvcp, g_msvcpBase, g_msvcpEnd);
        }
        void* logMsgAddr = reinterpret_cast<void*>(GetProcAddress(
            ogreMod,
            "?logMessage@Log@Ogre@@QEAAXAEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@W4LogMessageLevel@2@_N@Z"));
        if (logMsgAddr &&
            MH_CreateHook(logMsgAddr, reinterpret_cast<void*>(&HookedOgreLogMessage),
                          reinterpret_cast<void**>(&g_origOgreLogMsg)) == MH_OK &&
            MH_EnableHook(logMsgAddr) == MH_OK) {
            LogInfo("Hooked Ogre::Log::logMessage (vbptr+mutex guard, ogre=0x%llX..0x%llX) @ 0x%p",
                    (unsigned long long)g_ogreModBase, (unsigned long long)g_ogreModEnd, logMsgAddr);
        }
        void* logDtorAddr = reinterpret_cast<void*>(GetProcAddress(ogreMod, "??1Log@Ogre@@QEAA@XZ"));
        if (logDtorAddr &&
            MH_CreateHook(logDtorAddr, reinterpret_cast<void*>(&HookedOgreLogDtor),
                          reinterpret_cast<void**>(&g_origOgreLogDtor)) == MH_OK &&
            MH_EnableHook(logDtorAddr) == MH_OK) {
            LogInfo("Hooked Ogre::Log::~Log (dangling guard) @ 0x%p", logDtorAddr);
        }
    }

    GetFPNotifications().Init();

    // Hook Ogre::Skeleton::_getBoneMatrices so our Real-Model 2-Bone IK & Neck-Up Hider run
    // RIGHT BEFORE Ogre uploads the GPU skinning matrices for the REAL Kenshi character mesh!
    if (void* skelMats = GetOgre().GetSkeletonGetBoneMatricesAddress()) {
        if (MH_CreateHook(skelMats, reinterpret_cast<void*>(&HookedSkelGetBoneMatrices),
                          reinterpret_cast<void**>(&g_origSkelBoneMats)) == MH_OK &&
            MH_EnableHook(skelMats) == MH_OK) {
            LogInfo("Hooked Ogre::Skeleton::_getBoneMatrices @ 0x%p", skelMats);
        }
    }

    InitD3D11Overlay();

    LogInfo("BeepFP_x64 READY! Controls: Right Alt = First Person | LMB = Free-Swing | RMB = Block/Parry | R = Draw/Sheathe | F = Switch Weapon | Z = Auto-Run | Q = Dodge | F8 = Hitboxes | F10 = Menu");
    return 0;
}

void StartOnce() {
    bool expected = false;
    if (g_started.compare_exchange_strong(expected, true)) {
        HANDLE th = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr);
        g_initThread.store(th, std::memory_order_release);
    }
}

void StopAll() {
    g_processShuttingDown.store(true, std::memory_order_release);
    GetKenshi().SetWorldTransitioning(true);
    if (!g_started.exchange(false)) return;

    HANDLE initTh = g_initThread.exchange(nullptr, std::memory_order_acq_rel);
    if (initTh) {
        if (GetThreadId(initTh) != GetCurrentThreadId()) {
            WaitForSingleObject(initTh, 2000);
        }
        CloseHandle(initTh);
    }

    if (GetMyGui().IsReady() && GetModuleHandleA("MyGUIEngine_x64.dll") != nullptr) {
        GetFPInteract().RestoreVanillaAlpha();
        GetMyGui().ApplyMinimalFpHud(false, false);
    }

    MH_DisableHook(MH_ALL_HOOKS);
    for (int i = 0; i < 50 && g_inFlightHooks.load(std::memory_order_acquire) > 0; ++i) {
        Sleep(2);
    }

    WipeAllCachedPointersOnly();
    GetInput().Shutdown();
    ShutdownD3D11Overlay();
    MH_Uninitialize();
    if (g_exceptionFilterInstalled.exchange(false, std::memory_order_acq_rel)) {
        SetUnhandledExceptionFilter(g_prevExceptionFilter);
        g_prevExceptionFilter = nullptr;
    }
    LogShutdown();
}

} // namespace

void TickDevAutoloadFromPresent() {
    // No-op stub: dev autoload now runs safely on the main thread inside HookedSaveMgrUpdate.
}

} // namespace bfp

// Native Ogre3D Plugin Entry Points (loaded via Plugins_x64.cfg)
extern "C" {
__declspec(dllexport) void dllStartPlugin() {
    bfp::StartOnce();
}

__declspec(dllexport) void dllStopPlugin() {
    bfp::StopAll();
}

// Optional RE_Kenshi Entry Point (aliased to ?startPlugin@@YAXXZ in BeepFP.def)
__declspec(dllexport) void reKenshiStartPlugin() {
    bfp::StartOnce();
}
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
    } else if (reason == DLL_PROCESS_DETACH) {
        // NEVER invoke MinHook / COM / Ogre teardown during OS process exit (lpReserved != nullptr)
        // under the Windows Loader Lock — prevents shutdown deadlocks & exit crashes!
        if (lpReserved == nullptr) {
            bfp::StopAll();
        }
    }
    return TRUE;
}
