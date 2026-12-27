#include "engine/mygui_bridge.h"
#include "engine/offsets.h"
#include "engine/kenshi_api.h"
#include "core/log.h"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <unordered_set>

namespace bfp {

namespace {

using FnGetGuiPtr      = void* (*)();
using FnGetPtrMgrPtr   = void* (*)();
using FnPtrSetVisible  = void (*)(void*, bool);
using FnPtrIsVisible   = bool (*)(void*);
using FnWgtGetChildCnt = size_t (*)(void*);
using FnWgtGetChildAt  = void* (*)(void*, size_t);
using FnWgtGetName     = const MsvcString* (*)(void*);
using FnWgtGetVisible  = bool (*)(void*);
using FnWgtSetVisible  = void (*)(void*, bool);

struct MyGuiFns {
    FnGetGuiPtr      getGui = nullptr;
    FnGetPtrMgrPtr   getPtrMgr = nullptr;
    FnPtrSetVisible  ptrSetVisible = nullptr;
    FnPtrIsVisible   ptrIsVisible = nullptr;
    FnWgtGetChildCnt wgtGetChildCnt = nullptr;
    FnWgtGetChildAt  wgtGetChildAt = nullptr;
    FnWgtGetName     wgtGetName = nullptr;
    FnWgtGetVisible  wgtGetVisible = nullptr;
    FnWgtSetVisible  wgtSetVisible = nullptr;
};

MyGuiFns g_mg;
MyGuiBridge g_mygui;

template <typename T>
void ResolveMG(HMODULE mod, T& out, const char* sym) {
    out = reinterpret_cast<T>(GetProcAddress(mod, sym));
    if (!out) LogWarn("[HUD] MyGuiBridge missing symbol: %s", sym);
}

bool ContainsAny(const char* name, const char* const* list, size_t n) {
    if (!name || !*name) return false;
    for (size_t i = 0; i < n; ++i) {
        if (std::strstr(name, list[i]) != nullptr) return true;
    }
    return false;
}

bool ShouldHidePanelInMinimalFP(const char* name, bool hideAll) {
    if (!name || !*name) return false;

    // Never hide system / pause / loading / message overlays
    static const char* const kNeverHide[] = {
        "PausedPanel", "LoadingPanel", "MessagePanel", "BiomeTextPanel",
        "MainMenu", "Options", "Save", "Load", "Inventory", "Conversation", "Dialogue"
    };
    if (ContainsAny(name, kNeverHide, sizeof(kNeverHide) / sizeof(kNeverHide[0]))) {
        return false;
    }

    // Core Stats + Health + Squad bar: KEEP in minimal FP mode; hide only if hideAll == true
    static const char* const kKeepMinimal[] = {
        "InformationPanel", "MedicalPanel", "SquadPanel"
    };
    if (ContainsAny(name, kKeepMinimal, sizeof(kKeepMinimal) / sizeof(kKeepMinimal[0]))) {
        return hideAll;
    }

    // RTS clutter panels: HIDE in First-Person Mode!
    static const char* const kHideClutter[] = {
        "ShortcutsPanel", "FloorPanel", "SpeedButtonsPanel", "TimeMoneyPanel",
        "OrdersPanel", "BuildPanel", "TownPanel", "TooltipPanel", "TutorialPanel"
    };
    return ContainsAny(name, kHideClutter, sizeof(kHideClutter) / sizeof(kHideClutter[0]));
}

void CollectLiveMyGuiWidgets(void* gui, std::unordered_set<void*>& outLive) {
    outLive.clear();
    if (!IsValidPtr(gui) || !g_mg.wgtGetChildCnt || !g_mg.wgtGetChildAt) return;
    void** beg = ReadField<void**>(gui, 0x28, nullptr);
    void** end = ReadField<void**>(gui, 0x30, nullptr);
    if (!IsValidPtr(beg) || !IsValidPtr(end) || end < beg) return;
    size_t rootCount = static_cast<size_t>(end - beg);
    if (rootCount == 0 || rootCount > 4096) return;

    auto walk = [&](auto&& self, void* w, int depth) -> void {
        if (!IsValidPtr(w) || depth > 2) return;
        if (!outLive.insert(w).second) return;
        size_t nKids = g_mg.wgtGetChildCnt(w);
        if (nKids > 256) return;
        for (size_t i = 0; i < nKids; ++i) {
            self(self, g_mg.wgtGetChildAt(w, i), depth + 1);
        }
    };

    for (size_t i = 0; i < rootCount; ++i) {
        walk(walk, beg[i], 0);
    }
}

} // namespace

MyGuiBridge& GetMyGui() { return g_mygui; }

bool MyGuiBridge::Init() {
    if (initialized_) return true;
    HMODULE mod = GetModuleHandleA("MyGUIEngine_x64.dll");
    if (!mod) {
        LogWarn("[HUD] MyGuiBridge: MyGUIEngine_x64.dll not loaded yet");
        return false;
    }

    ResolveMG(mod, g_mg.getGui,         "?getInstancePtr@?$Singleton@VGui@MyGUI@@@MyGUI@@SAPEAVGui@2@XZ");
    ResolveMG(mod, g_mg.getPtrMgr,      "?getInstancePtr@?$Singleton@VPointerManager@MyGUI@@@MyGUI@@SAPEAVPointerManager@2@XZ");
    ResolveMG(mod, g_mg.ptrSetVisible,  "?setVisible@PointerManager@MyGUI@@QEAAX_N@Z");
    ResolveMG(mod, g_mg.ptrIsVisible,   "?isVisible@PointerManager@MyGUI@@QEBA_NXZ");
    ResolveMG(mod, g_mg.wgtGetChildCnt, "?getChildCount@Widget@MyGUI@@QEAA_KXZ");
    ResolveMG(mod, g_mg.wgtGetChildAt,  "?getChildAt@Widget@MyGUI@@QEAAPEAV12@_K@Z");
    ResolveMG(mod, g_mg.wgtGetName,     "?getName@Widget@MyGUI@@QEBAAEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@XZ");
    ResolveMG(mod, g_mg.wgtGetVisible,  "?getVisible@Widget@MyGUI@@QEBA_NXZ");
    ResolveMG(mod, g_mg.wgtSetVisible,  "?setVisible@Widget@MyGUI@@UEAAX_N@Z");

    initialized_ = (g_mg.getPtrMgr && g_mg.ptrSetVisible && g_mg.getGui && g_mg.wgtGetChildCnt);
    LogInfo("[HUD] MyGuiBridge initialized: %s", initialized_ ? "OK" : "PARTIAL");
    return initialized_;
}

bool MyGuiBridge::IsCursorVisible() const {
    if (!initialized_ || !g_mg.getPtrMgr || !g_mg.ptrIsVisible) return true;
    void* pm = g_mg.getPtrMgr();
    return IsValidPtr(pm) ? g_mg.ptrIsVisible(pm) : true;
}

bool MyGuiBridge::IsWidgetSubstringVisible(const char* needle) const {
    if (!initialized_ || !needle || !*needle || !g_mg.getGui || !g_mg.wgtGetName || !g_mg.wgtGetVisible) return false;
    void* gui = g_mg.getGui();
    if (!IsValidPtr(gui)) return false;

    void** beg = ReadField<void**>(gui, 0x28, nullptr);
    void** end = ReadField<void**>(gui, 0x30, nullptr);
    if (!IsValidPtr(beg) || !IsValidPtr(end) || end < beg) return false;
    size_t count = static_cast<size_t>(end - beg);
    if (count == 0 || count > 4096) return false;

    auto checkRec = [&](auto& self, void* w, int depth) -> bool {
        if (!IsValidPtr(w)) return false;
        if (!g_mg.wgtGetVisible(w)) return false;
        const MsvcString* ns = g_mg.wgtGetName(w);
        if (IsValidPtr(ns) && ns->c_str() && std::strstr(ns->c_str(), needle) != nullptr) {
            return true;
        }
        if (depth < 2 && g_mg.wgtGetChildCnt && g_mg.wgtGetChildAt) {
            size_t nc = g_mg.wgtGetChildCnt(w);
            if (nc <= 128) {
                for (size_t i = 0; i < nc; ++i) {
                    if (self(self, g_mg.wgtGetChildAt(w, i), depth + 1)) return true;
                }
            }
        }
        return false;
    };

    for (size_t i = 0; i < count; ++i) {
        if (checkRec(checkRec, beg[i], 0)) return true;
    }
    return false;
}

void MyGuiBridge::SetCursorVisible(bool visible) {
    if (!initialized_ && !Init()) return;
    if (!g_mg.getPtrMgr || !g_mg.ptrSetVisible) return;
    void* pm = g_mg.getPtrMgr();
    if (!IsValidPtr(pm)) return;

    bool curVis = g_mg.ptrIsVisible ? g_mg.ptrIsVisible(pm) : !visible;
    if (curVis != visible || lastCursorReq_ != (visible ? 1 : 0)) {
        g_mg.ptrSetVisible(pm, visible);
        bool afterVis = g_mg.ptrIsVisible ? g_mg.ptrIsVisible(pm) : visible;
        if (lastCursorReq_ != (visible ? 1 : 0)) {
            LogInfo("[CURSOR] MyGUI PointerManager::setVisible(%d) pm=%p (before=%d after=%d)",
                    visible ? 1 : 0, pm, curVis ? 1 : 0, afterVis ? 1 : 0);
            lastCursorReq_ = visible ? 1 : 0;
        }
    }
}

void MyGuiBridge::ApplyMinimalFpHud(bool enableMinimal, bool hideAllHud) {
    if (!initialized_ && !Init()) return;
    if (!g_mg.getGui || !g_mg.wgtGetChildCnt || !g_mg.wgtGetChildAt ||
        !g_mg.wgtGetName || !g_mg.wgtGetVisible || !g_mg.wgtSetVisible) {
        return;
    }

    const bool wantHide = enableMinimal || hideAllHud;
    if (wantHide == minimalActive_ && (!wantHide || hideAllHud == minimalHideAll_)) {
        if (minimalActive_ && !hiddenWidgets_.empty()) {
            void* gui = g_mg.getGui();
            std::unordered_set<void*> liveWidgets;
            CollectLiveMyGuiWidgets(gui, liveWidgets);
            hiddenWidgets_.erase(
                std::remove_if(hiddenWidgets_.begin(), hiddenWidgets_.end(),
                    [&](const SavedWidgetState& sw) {
                        if (!IsValidPtr(sw.widget) || liveWidgets.find(sw.widget) == liveWidgets.end()) {
                            return true; // widget was destroyed — drop stale pointer safely
                        }
                        if (g_mg.wgtGetVisible(sw.widget)) {
                            g_mg.wgtSetVisible(sw.widget, false);
                        }
                        return false;
                    }),
                hiddenWidgets_.end());
        }
        return;
    }

    void* gui = g_mg.getGui();

    // Restore previously hidden widgets (validating every cached pointer against MyGUI's live widget tree!)
    if (!hiddenWidgets_.empty()) {
        std::unordered_set<void*> liveWidgets;
        CollectLiveMyGuiWidgets(gui, liveWidgets);
        size_t restoredCount = 0;
        for (const auto& sw : hiddenWidgets_) {
            if (IsValidPtr(sw.widget) && liveWidgets.find(sw.widget) != liveWidgets.end()) {
                g_mg.wgtSetVisible(sw.widget, sw.wasVisible);
                ++restoredCount;
            }
        }
        LogInfo("[HUD] Restored %zu/%zu previously hidden HUD widgets", restoredCount, hiddenWidgets_.size());
        hiddenWidgets_.clear();
    }
    minimalActive_ = false;
    minimalHideAll_ = hideAllHud;

    if (!enableMinimal && !hideAllHud) return;

    if (!IsValidPtr(gui)) return;

    // Verified from MyGUI::Gui::getEnumerator disassembly (0x1800d9400):
    //   gui + 0x28 = Widget** begin, gui + 0x30 = Widget** end
    void** beg = ReadField<void**>(gui, 0x28, nullptr);
    void** end = ReadField<void**>(gui, 0x30, nullptr);
    if (!IsValidPtr(beg) || !IsValidPtr(end) || end < beg || (end - beg) > 4096) {
        LogWarn("[HUD] Gui root vector invalid: beg=%p end=%p", beg, end);
        return;
    }

    size_t rootCount = static_cast<size_t>(end - beg);
    LogInfo("[HUD] Walking %zu MyGUI root widgets (gui=%p):", rootCount, gui);

    // Recursive walk up to depth 2 (Root -> Panel -> SubPanel) so prefixed/nested panels are always caught!
    auto walkWidget = [&](auto&& self, void* w, int depth) -> void {
        if (!IsValidPtr(w) || depth > 2) return;
        const MsvcString* nm = g_mg.wgtGetName(w);
        const char* name = IsValidPtr(nm) ? nm->c_str() : "";
        bool vis = g_mg.wgtGetVisible(w);

        if (ShouldHidePanelInMinimalFP(name, hideAllHud)) {
            LogInfo("[HUD]   HIDE (d=%d) %-28s ptr=%p (wasVis=%d)", depth, name, w, vis ? 1 : 0);
            hiddenWidgets_.push_back({w, vis});
            if (vis) g_mg.wgtSetVisible(w, false);
            return; // no need to descend into an already-hidden panel
        }

        if (depth <= 1 && name && *name && vis) {
            LogInfo("[HUD]   KEEP (d=%d) %-28s ptr=%p", depth, name, w);
        }

        size_t nKids = g_mg.wgtGetChildCnt(w);
        if (nKids > 256) return;
        for (size_t i = 0; i < nKids; ++i) {
            self(self, g_mg.wgtGetChildAt(w, i), depth + 1);
        }
    };

    for (size_t i = 0; i < rootCount; ++i) {
        walkWidget(walkWidget, beg[i], 0);
    }

    minimalActive_ = true; // prevent per-frame re-scan spam even if count == 0
    LogInfo("[HUD] Minimal FP HUD applied: hidden=%zu panels (hideAll=%d)",
            hiddenWidgets_.size(), hideAllHud ? 1 : 0);
}

void MyGuiBridge::ResetOnWorldUnload() {
    hiddenWidgets_.clear();
    minimalActive_ = false;
    minimalHideAll_ = false;
    lastCursorReq_ = -1;
}

} // namespace bfp
