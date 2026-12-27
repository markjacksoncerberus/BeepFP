#include "rpg/fp_interact.h"

#include "camera/fp_camera.h"
#include "combat/manual_combat.h"
#include "core/config.h"
#include "core/log.h"
#include "core/sigscan.h"
#include "engine/kenshi_api.h"
#include "engine/mygui_bridge.h"
#include "engine/offsets.h"
#include "input/input_manager.h"
#include "rpg/fp_inventory.h"
#include "rpg/quest_engine.h"
#include "rpg/weapon_mods.h"

#include <imgui.h>
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace bfp {

namespace {

// ============================================================================
// Verified Steam Kenshi 1.0.68 ("Newland" x64) Dialogue & Interaction RVAs
// Every RVA & struct offset below was verified directly against kenshi_x64.exe
// (1.0.68) and MyGUIEngine_x64.dll.
// ============================================================================
namespace InteractRVA {
    // GuiManager static singleton instance (initPanels @ 0x6E4F50 stores ConversationPanel* at +0x20)
    constexpr uintptr_t GUI_MANAGER_INSTANCE   = 0x21337B0;
    constexpr uintptr_t GM_CONVERSATION_PANEL  = 0x20;      // ConversationPanel*

    // ConversationPanel struct offsets (verified from ctor 0x725740 & update 0x727820..0x727DE0)
    constexpr uintptr_t CP_MAIN_WIDGET         = 0x38;      // MyGUI::Widget* (Root)
    constexpr uintptr_t CP_ACTIVE_CONV         = 0xD0;      // Dialogue* / ActiveConversation*
    constexpr uintptr_t CP_NPC_NAME_WGT        = 0x108;     // MyGUI::TextBox* ("NpcName")
    constexpr uintptr_t CP_PLAYER_NAME_WGT     = 0x110;     // MyGUI::TextBox* ("PlayerName")
    constexpr uintptr_t CP_MONEY_AMOUNT_WGT    = 0x118;     // MyGUI::TextBox* ("MoneyAmountText")
    constexpr uintptr_t CP_NPC_DIALOG_WGT      = 0x120;     // MyGUI::EditBox* ("NpcDialog")
    constexpr uintptr_t CP_PLAYER_DIALOG_WGT   = 0x128;     // MyGUI::ScrollView* ("PlayerDialog")
    constexpr uintptr_t CP_REPLY_WIDGETS_PTR   = 0x160;     // MyGUI::Widget**
    constexpr uintptr_t CP_REPLY_WIDGETS_CNT   = 0x168;     // size_t

    // Native Dialogue reply selection (called inside ConversationPanel::update @ 0x727BF2 / 0x727B76)
    constexpr uintptr_t DIALOGUE_SELECT_REPLY  = 0x683DF0;  // void (void* activeConv, int index)
    constexpr uintptr_t DIALOGUE_END_CONTINUE  = 0x674830;  // void (void* activeConv, bool)

    // Native Character / PlayerInterface interaction & checks (verified in characterSelected @ 0x7FB510)
    constexpr uintptr_t CHAR_ADD_ORDER         = 0x5D20D0;  // void (Character*, Building*, TaskType, RootObject*, bool shift, bool clear, const Vec3&)
    constexpr uintptr_t PI_ADD_TASK_NEAREST    = 0x7FAE70;  // void (PlayerInterface*, Building*, TaskType, RootObject*, bool shift, const Vec3&, bool noAnimals)
    constexpr uintptr_t PI_NEW_PLAYER_TASK     = 0x7FA650;  // void (PlayerInterface*, TaskType, const hand&, Building*, const Vec3&, bool addDontClear)
    constexpr uintptr_t PI_IS_ENEMY            = 0x79CBE0;  // bool (PlayerInterface*, Character*)
    constexpr uintptr_t CHAR_HAS_DIALOGUE      = 0x67AC00;  // bool (Character*)
    constexpr uintptr_t CHAR_TALK_TO_ENEMIES   = 0x67AC20;  // bool (Character*)
}

// ============================================================================
// MyGUIEngine_x64.dll exports & verified multiple-inheritance offsets
//   Widget + 0x00 : IObject (vtable[0] = getTypeName, vtable[18] = getCaption on TextBox/EditBox/Button)
//   Widget + 0x08 : ICroppedRectangle (getAbsoluteLeft/Top/Width/Height)
//   Widget + 0x80 : WidgetInput (_riseMouseButtonClick)
// ============================================================================
constexpr uintptr_t MYGUI_ICROPPEDRECT_OFF = 0x08;
constexpr uintptr_t MYGUI_WIDGETINPUT_OFF  = 0x80;

using FnGetGuiPtr          = void* (*)();
using FnGetInputMgrPtr     = void* (*)();
using FnInjectMouseMove    = bool  (*)(void* im, int absX, int absY, int absZ);
using FnInjectMousePress   = bool  (*)(void* im, int absX, int absY, int mouseButton);
using FnInjectMouseRelease = bool  (*)(void* im, int absX, int absY, int mouseButton);
using FnWgtGetChildCnt     = size_t (*)(void* w);
using FnWgtGetChildAt      = void*  (*)(void* w, size_t idx);
using FnWgtGetName         = const MsvcString* (*)(void* w);
using FnWgtGetVisible      = bool   (*)(void* w);
using FnWgtGetInhVisible   = bool   (*)(void* w);
using FnWgtSetAlpha        = void   (*)(void* w, float alpha);
using FnWgtGetAlpha        = float  (*)(void* w);
using FnWgtGetClient       = void*  (*)(void* w);
using FnRectGetInt         = int    (*)(void* croppedRect);
using FnTextGetCaption     = const void* (*)(void* textBoxOrEditBox);
using FnUStringAsUtf8      = const char* (*)(const void* ustring);
using FnRiseClick          = void   (*)(void* widgetInput);

struct InteractMyGuiFns {
    FnGetGuiPtr          getGui         = nullptr;
    FnGetInputMgrPtr     getInputMgr    = nullptr;
    FnInjectMouseMove    injectMove     = nullptr;
    FnInjectMousePress   injectPress    = nullptr;
    FnInjectMouseRelease injectRelease  = nullptr;
    FnWgtGetChildCnt     wgtGetChildCnt = nullptr;
    FnWgtGetChildAt      wgtGetChildAt  = nullptr;
    FnWgtGetName         wgtGetName     = nullptr;
    FnWgtGetVisible      wgtGetVisible  = nullptr;
    FnWgtGetInhVisible   wgtGetInhVis   = nullptr;
    FnWgtSetAlpha        wgtSetAlpha    = nullptr;
    FnWgtGetAlpha        wgtGetAlpha    = nullptr;
    FnWgtGetClient       wgtGetClient   = nullptr;
    FnRectGetInt         rectGetLeft    = nullptr;
    FnRectGetInt         rectGetTop     = nullptr;
    FnRectGetInt         rectGetWidth   = nullptr;
    FnRectGetInt         rectGetHeight  = nullptr;
    FnTextGetCaption     textGetCaption = nullptr;
    FnTextGetCaption     editGetCaption = nullptr;
    FnUStringAsUtf8      ustrAsUtf8     = nullptr;
    FnRiseClick          riseClick      = nullptr;
};

struct InteractEngineFns {
    uintptr_t selectReplyRva   = InteractRVA::DIALOGUE_SELECT_REPLY;
    uintptr_t endContinueRva   = InteractRVA::DIALOGUE_END_CONTINUE;
    uintptr_t charAddOrderRva  = InteractRVA::CHAR_ADD_ORDER;
    uintptr_t piAddTaskNearRva = InteractRVA::PI_ADD_TASK_NEAREST;
    uintptr_t piNewTaskRva     = InteractRVA::PI_NEW_PLAYER_TASK;
    uintptr_t piIsEnemyRva     = InteractRVA::PI_IS_ENEMY;
    uintptr_t charHasDlgRva    = InteractRVA::CHAR_HAS_DIALOGUE;
    uintptr_t charTalkEnemyRva = InteractRVA::CHAR_TALK_TO_ENEMIES;
};

InteractMyGuiFns  g_mg;
InteractEngineFns g_eng;
FPInteract        g_fpInteract;

template <typename T>
void ResolveProc(HMODULE mod, T& out, const char* sym) {
    out = reinterpret_cast<T>(GetProcAddress(mod, sym));
    if (!out) {
        LogWarn("[INTERACT] Missing MyGUI symbol: %s", sym);
    }
}

bool IsHexChar(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

// Strip MyGUI inline colour tags (#RRGGBB) and trim outer whitespace
std::string CleanMyGuiText(const char* raw) {
    if (!raw || !*raw) return {};
    std::string out;
    out.reserve(std::strlen(raw));

    for (size_t i = 0; raw[i] != '\0'; ) {
        if (raw[i] == '#') {
            if (raw[i + 1] == '#') {
                out.push_back('#');
                i += 2;
                continue;
            }
            bool hex6 = true;
            for (size_t k = 1; k <= 6; ++k) {
                if (raw[i + k] == '\0' || !IsHexChar(raw[i + k])) {
                    hex6 = false;
                    break;
                }
            }
            if (hex6) {
                i += 7;
                continue;
            }
        }
        if (raw[i] != '\r') {
            out.push_back(raw[i]);
        }
        ++i;
    }

    // Trim leading/trailing whitespace
    size_t start = 0;
    while (start < out.size() && std::isspace(static_cast<unsigned char>(out[start]))) ++start;
    size_t end = out.size();
    while (end > start && std::isspace(static_cast<unsigned char>(out[end - 1]))) --end;
    return out.substr(start, end - start);
}

const char* GetWidgetTypeName(void* w) {
    if (!IsValidPtr(w)) return "";
    void** vtbl = ReadField<void**>(w, 0, nullptr);
    if (!IsValidPtr(vtbl)) return "";
    using FnGetTypeName = const MsvcString* (*)(void*);
    auto fn = reinterpret_cast<FnGetTypeName>(vtbl[0]); // IObject::getTypeName (slot 0)
    if (!IsValidPtr(reinterpret_cast<void*>(fn))) return "";
    const MsvcString* s = fn(w);
    return IsValidPtr(s) ? s->c_str() : "";
}

const char* GetWidgetNameSafe(void* w) {
    if (!IsValidPtr(w) || !g_mg.wgtGetName) return "";
    const MsvcString* s = g_mg.wgtGetName(w);
    return IsValidPtr(s) ? s->c_str() : "";
}

std::string ReadWidgetCaptionUtf8(void* w) {
    if (!IsValidPtr(w) || !g_mg.ustrAsUtf8) return {};
    const char* typeName = GetWidgetTypeName(w);
    if (!typeName || !*typeName) return {};

    const void* ustr = nullptr;
    if (std::strcmp(typeName, "EditBox") == 0) {
        if (g_mg.editGetCaption) ustr = g_mg.editGetCaption(w);
    } else if (std::strcmp(typeName, "TextBox") == 0 ||
               std::strcmp(typeName, "Button") == 0 ||
               std::strcmp(typeName, "ComboBox") == 0) {
        if (g_mg.textGetCaption) ustr = g_mg.textGetCaption(w);
    } else {
        return {};
    }

    if (!IsValidPtr(ustr)) return {};
    const char* utf8 = g_mg.ustrAsUtf8(ustr);
    return CleanMyGuiText(utf8);
}

void ReadWidgetAbsRect(void* w, int& left, int& top, int& width, int& height) {
    left = top = width = height = 0;
    if (!IsValidPtr(w)) return;
    void* rect = reinterpret_cast<uint8_t*>(w) + MYGUI_ICROPPEDRECT_OFF;
    if (g_mg.rectGetLeft)   left   = g_mg.rectGetLeft(rect);
    if (g_mg.rectGetTop)    top    = g_mg.rectGetTop(rect);
    if (g_mg.rectGetWidth)  width  = g_mg.rectGetWidth(rect);
    if (g_mg.rectGetHeight) height = g_mg.rectGetHeight(rect);
}

bool IsWidgetVisibleSafe(void* w) {
    if (!IsValidPtr(w) || !g_mg.wgtGetVisible) return false;
    return g_mg.wgtGetVisible(w);
}

bool IsWidgetInheritedVisibleSafe(void* w) {
    if (!IsValidPtr(w)) return false;
    if (g_mg.wgtGetInhVis) return g_mg.wgtGetInhVis(w);
    return IsWidgetVisibleSafe(w);
}

// Find ConversationPanel* from Kenshi 1.0.68 GuiManager singleton
void* GetNativeConversationPanel() {
    uintptr_t base = GetGameBase();
    if (!base) return nullptr;
    void* guiMgr = reinterpret_cast<void*>(base + InteractRVA::GUI_MANAGER_INSTANCE);
    void* cp = ReadField<void*>(guiMgr, InteractRVA::GM_CONVERSATION_PANEL, nullptr);
    if (!IsValidPtr(cp)) return nullptr;

    // Sanity check: mainWidget (+0x38) and npcDialog (+0x120) must be valid pointers
    void* mainWgt = ReadField<void*>(cp, InteractRVA::CP_MAIN_WIDGET, nullptr);
    void* npcDlg  = ReadField<void*>(cp, InteractRVA::CP_NPC_DIALOG_WGT, nullptr);
    if (!IsValidPtr(mainWgt) || !IsValidPtr(npcDlg)) return nullptr;
    return cp;
}

// Fallback widget finder in case GuiManager layout ever shifts: walks MyGUI root list
// looking for Kenshi_ConversationPanel.layout's distinctive NpcDialog + PlayerDialog widgets.
struct FallbackConvWidgets {
    void* rootWidget   = nullptr;
    void* npcName      = nullptr;
    void* playerName   = nullptr;
    void* moneyAmount  = nullptr;
    void* npcDialog    = nullptr;
    void* playerDialog = nullptr;
};

void CollectWidgetsByName(void* w, int depth, FallbackConvWidgets& out) {
    if (!IsValidPtr(w) || depth > 6) return;
    const char* nm = GetWidgetNameSafe(w);
    if (nm && *nm) {
        if (!out.npcName      && std::strstr(nm, "NpcName"))         out.npcName      = w;
        if (!out.playerName   && std::strstr(nm, "PlayerName"))      out.playerName   = w;
        if (!out.moneyAmount  && std::strstr(nm, "MoneyAmountText")) out.moneyAmount  = w;
        if (!out.npcDialog    && std::strstr(nm, "NpcDialog"))       out.npcDialog    = w;
        if (!out.playerDialog && std::strstr(nm, "PlayerDialog"))    out.playerDialog = w;
    }

    if (g_mg.wgtGetChildCnt && g_mg.wgtGetChildAt) {
        size_t n = g_mg.wgtGetChildCnt(w);
        if (n <= 256) {
            for (size_t i = 0; i < n; ++i) {
                CollectWidgetsByName(g_mg.wgtGetChildAt(w, i), depth + 1, out);
            }
        }
    }
}

bool FindConversationViaMyGuiTree(FallbackConvWidgets& out) {
    out = {};
    if (!g_mg.getGui) return false;
    void* gui = g_mg.getGui();
    if (!IsValidPtr(gui)) return false;

    void** beg = ReadField<void**>(gui, 0x28, nullptr);
    void** end = ReadField<void**>(gui, 0x30, nullptr);
    if (!IsValidPtr(beg) || !IsValidPtr(end) || end < beg || (end - beg) > 4096) return false;

    size_t rootCount = static_cast<size_t>(end - beg);
    for (size_t i = 0; i < rootCount; ++i) {
        void* root = beg[i];
        if (!IsValidPtr(root) || !IsWidgetVisibleSafe(root)) continue;

        FallbackConvWidgets cand{};
        cand.rootWidget = root;
        CollectWidgetsByName(root, 0, cand);
        if (cand.npcDialog && cand.playerDialog) {
            out = cand;
            return true;
        }
    }
    return false;
}

void CollectReplyChoicesFromScrollView(void* scrollView, std::vector<DialogueChoice>& out) {
    if (!IsValidPtr(scrollView) || !g_mg.wgtGetChildCnt || !g_mg.wgtGetChildAt) return;

    // MyGUI::ScrollView puts dynamically added children under its client widget (getClientWidget)
    void* container = scrollView;
    if (g_mg.wgtGetClient) {
        void* client = g_mg.wgtGetClient(scrollView);
        if (IsValidPtr(client)) container = client;
    }

    auto visit = [&](auto&& self, void* w, int depth) -> void {
        if (!IsValidPtr(w) || depth > 3) return;
        size_t n = g_mg.wgtGetChildCnt(w);
        if (n > 128) return;
        for (size_t i = 0; i < n; ++i) {
            void* child = g_mg.wgtGetChildAt(w, i);
            if (!IsValidPtr(child) || !IsWidgetInheritedVisibleSafe(child)) continue;

            std::string txt = ReadWidgetCaptionUtf8(child);
            if (!txt.empty()) {
                DialogueChoice ch{};
                ch.index = static_cast<int>(out.size());
                ch.text = std::move(txt);
                ch.widget = child;
                ReadWidgetAbsRect(child, ch.absLeft, ch.absTop, ch.width, ch.height);
                out.push_back(std::move(ch));
            } else {
                self(self, child, depth + 1);
            }
        }
    };

    visit(visit, container, 0);
}

// Helper: safe check whether target is an enemy of the player via PlayerInterface::isEnemy (0x79CBE0)
bool CheckIsEnemy(void* pi, void* targetChar) {
    if (!IsValidPtr(pi) || !IsValidPtr(targetChar) || !g_eng.piIsEnemyRva) return false;
    using FnIsEnemy = bool (*)(void*, void*);
    auto fn = reinterpret_cast<FnIsEnemy>(GetGameBase() + g_eng.piIsEnemyRva);
    return fn(pi, targetChar);
}

// Helper: safe check whether target has dialogue via Character::hasDialogue (0x67AC00)
bool CheckHasDialogue(void* targetChar) {
    if (!IsValidPtr(targetChar) || !g_eng.charHasDlgRva) return false;
    // Character::dialogue is at +0x280; verify non-null before calling
    void* dlgPtr = ReadField<void*>(targetChar, 0x280, nullptr);
    if (!IsValidPtr(dlgPtr)) return false;
    using FnHasDlg = bool (*)(void*);
    auto fn = reinterpret_cast<FnHasDlg>(GetGameBase() + g_eng.charHasDlgRva);
    return fn(targetChar);
}

// Helper: safe check whether hostile NPC will talk to enemies via Character::willTalkToEnemies (0x67AC20)
bool CheckWillTalkToEnemies(void* targetChar) {
    if (!IsValidPtr(targetChar) || !g_eng.charTalkEnemyRva) return false;
    void* dlgPtr = ReadField<void*>(targetChar, 0x280, nullptr);
    if (!IsValidPtr(dlgPtr)) return false;
    using FnWillTalk = bool (*)(void*);
    auto fn = reinterpret_cast<FnWillTalk>(GetGameBase() + g_eng.charTalkEnemyRva);
    return fn(targetChar);
}

// Compute shortest distance from ray (origin, dir) to capsule segment (a, b),
// returning true if ray intersects within (radius) and distance along ray is in [0.5, maxDist].
bool RayIntersectsNpcBody(
    const Vec3& rayOrigin,
    const Vec3& rayDir,
    float maxDist,
    const Vec3& segA,
    const Vec3& segB,
    float radius,
    float& outRayDist,
    float& outPerpDist)
{
    Vec3 rayEnd = rayOrigin + rayDir * maxDist;
    SegmentHit sh = ClosestPointsSegmentSegment(rayOrigin, rayEnd, segA, segB);
    float perpDist = std::sqrt(std::max(0.0f, sh.distSq));
    if (perpDist > radius) return false;

    float rayDist = sh.s * maxDist;
    if (rayDist < 0.5f || rayDist > maxDist) return false;

    outRayDist = rayDist;
    outPerpDist = perpDist;
    return true;
}

} // namespace

FPInteract& GetFPInteract() { return g_fpInteract; }

bool FPInteract::InitBindings() {
    if (initialized_) return true;

    HMODULE mod = GetModuleHandleA("MyGUIEngine_x64.dll");
    if (!mod) {
        if (!bindingsAttempted_) {
            LogWarn("[INTERACT] MyGUIEngine_x64.dll not loaded yet — will retry");
            bindingsAttempted_ = true;
        }
        return false;
    }

    ResolveProc(mod, g_mg.getGui,         "?getInstancePtr@?$Singleton@VGui@MyGUI@@@MyGUI@@SAPEAVGui@2@XZ");
    ResolveProc(mod, g_mg.getInputMgr,    "?getInstancePtr@?$Singleton@VInputManager@MyGUI@@@MyGUI@@SAPEAVInputManager@2@XZ");
    ResolveProc(mod, g_mg.injectMove,     "?injectMouseMove@InputManager@MyGUI@@QEAA_NHHH@Z");
    ResolveProc(mod, g_mg.injectPress,    "?injectMousePress@InputManager@MyGUI@@QEAA_NHHUMouseButton@2@@Z");
    ResolveProc(mod, g_mg.injectRelease,  "?injectMouseRelease@InputManager@MyGUI@@QEAA_NHHUMouseButton@2@@Z");
    ResolveProc(mod, g_mg.wgtGetChildCnt, "?getChildCount@Widget@MyGUI@@QEAA_KXZ");
    ResolveProc(mod, g_mg.wgtGetChildAt,  "?getChildAt@Widget@MyGUI@@QEAAPEAV12@_K@Z");
    ResolveProc(mod, g_mg.wgtGetName,     "?getName@Widget@MyGUI@@QEBAAEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@XZ");
    ResolveProc(mod, g_mg.wgtGetVisible,  "?getVisible@Widget@MyGUI@@QEBA_NXZ");
    ResolveProc(mod, g_mg.wgtGetInhVis,   "?getInheritedVisible@Widget@MyGUI@@QEBA_NXZ");
    ResolveProc(mod, g_mg.wgtSetAlpha,    "?setAlpha@Widget@MyGUI@@QEAAXM@Z");
    ResolveProc(mod, g_mg.wgtGetAlpha,    "?getAlpha@Widget@MyGUI@@QEBAMXZ");
    ResolveProc(mod, g_mg.wgtGetClient,   "?getClientWidget@Widget@MyGUI@@QEAAPEAV12@XZ");
    ResolveProc(mod, g_mg.rectGetLeft,    "?getAbsoluteLeft@ICroppedRectangle@MyGUI@@QEBAHXZ");
    ResolveProc(mod, g_mg.rectGetTop,     "?getAbsoluteTop@ICroppedRectangle@MyGUI@@QEBAHXZ");
    ResolveProc(mod, g_mg.rectGetWidth,   "?getWidth@ICroppedRectangle@MyGUI@@QEBAHXZ");
    ResolveProc(mod, g_mg.rectGetHeight,  "?getHeight@ICroppedRectangle@MyGUI@@QEBAHXZ");
    ResolveProc(mod, g_mg.textGetCaption, "?getCaption@TextBox@MyGUI@@UEAAAEBVUString@2@XZ");
    ResolveProc(mod, g_mg.editGetCaption, "?getCaption@EditBox@MyGUI@@UEAAAEBVUString@2@XZ");
    ResolveProc(mod, g_mg.ustrAsUtf8,     "?asUTF8_c_str@UString@MyGUI@@QEBAPEBDXZ");
    ResolveProc(mod, g_mg.riseClick,      "?_riseMouseButtonClick@WidgetInput@MyGUI@@QEAAXXZ");

    // Verify 1.0.68 RVAs AT THEIR EXACT OFFSET FIRST so common MSVC prologues can NEVER false-match
    // an unrelated function earlier in .text (which caused an access violation at 0x2a4a1b)!
    auto verifyRva = [](const char* label, uintptr_t& slot, const char* pat) {
        if (VerifyTextPatternAt(slot, pat)) {
            LogInfo("[INTERACT] RVA %s verified: 0x%llx", label, static_cast<unsigned long long>(slot));
            return;
        }
        uintptr_t found = ScanTextPattern(pat);
        if (found) {
            LogWarn("[INTERACT] RVA %s shifted: 0x%llx (default 0x%llx)",
                    label, static_cast<unsigned long long>(found), static_cast<unsigned long long>(slot));
            slot = found;
        } else {
            LogWarn("[INTERACT] RVA %s pattern miss, keeping 1.0.68 RVA 0x%llx",
                    label, static_cast<unsigned long long>(slot));
        }
    };

    verifyRva("Dialogue::selectReply", g_eng.selectReplyRva,
              "48 8B C4 56 57 41 54 48 83 EC 60 48 C7 44 24 20 FE FF FF FF 48 89 58 18 48 89 68 20 "
              "48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 50 48 8B F1 85 D2 0F 88 ?? ?? ?? ?? 48 63 EA 48 8B 89 60 02 00 00");
    verifyRva("Character::addOrder", g_eng.charAddOrderRva,
              "48 89 5C 24 10 48 89 74 24 18 57 41 54 41 56 48 83 EC 50 44 0F B6 A4 24 90 00 00 00");
    verifyRva("PlayerInterface::addTaskNearestSelectedCharacter", g_eng.piAddTaskNearRva,
              "40 53 41 54 41 56 41 57 48 81 EC C8 00 00 00 4C 8B FA B2 01 4D 8B E1 45 8B F0 48 8B D9");
    verifyRva("PlayerInterface::newPlayerTaskSelectedCharacters", g_eng.piNewTaskRva,
              "48 89 5C 24 08 48 89 6C 24 18 56 57 41 54 48 83 EC 40 49 8B E8 48 8B F1 8B FA");
    verifyRva("PlayerInterface::isEnemy", g_eng.piIsEnemyRva,
              "48 8B C4 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 60 48 C7 45 C0 FE FF FF FF "
              "48 89 58 10 48 89 70 18 48 89 78 20 48 8B F2 4C 8B F9 48 8B 99 A0 02 00 00");

    initialized_ = (g_mg.getGui && g_mg.wgtGetVisible && g_mg.ustrAsUtf8);
    LogInfo("[INTERACT] FPInteract initialized: %s (addOrder=0x%llx selectReply=0x%llx)",
            initialized_ ? "OK" : "PARTIAL",
            static_cast<unsigned long long>(g_eng.charAddOrderRva),
            static_cast<unsigned long long>(g_eng.selectReplyRva));
    return initialized_;
}

void FPInteract::RestoreVanillaAlpha() {
    if (vanillaAlphaHidden_ && IsValidPtr(fadedVanillaRoot_) && g_mg.wgtSetAlpha) {
        g_mg.wgtSetAlpha(fadedVanillaRoot_, 1.0f);
    }
    fadedVanillaRoot_ = nullptr;
    vanillaAlphaHidden_ = false;
}

void FPInteract::UpdateDialogueState(float dt, bool fpEnabled) {
    if (replyCooldown_ > 0.0f) {
        replyCooldown_ = std::max(0.0f, replyCooldown_ - dt);
    }

    DialogueSnapshot snap{};
    snap.hideVanillaPanel = hideVanillaDialogue_.load(std::memory_order_acquire);

    void* activeConv = nullptr;
    void* vanillaRoot = nullptr;

    // 1) Primary path: Kenshi 1.0.68 native ConversationPanel* via GuiManager (+0x20)
    void* cp = GetNativeConversationPanel();
    if (IsValidPtr(cp)) {
        void* mainWgt = ReadField<void*>(cp, InteractRVA::CP_MAIN_WIDGET, nullptr);
        void* convPtr = ReadField<void*>(cp, InteractRVA::CP_ACTIVE_CONV, nullptr);

        if (IsValidPtr(mainWgt) && IsWidgetVisibleSafe(mainWgt) && IsValidPtr(convPtr)) {
            snap.active = true;
            activeConv = convPtr;
            vanillaRoot = mainWgt;

            void* npcNameWgt    = ReadField<void*>(cp, InteractRVA::CP_NPC_NAME_WGT, nullptr);
            void* playerNameWgt = ReadField<void*>(cp, InteractRVA::CP_PLAYER_NAME_WGT, nullptr);
            void* moneyWgt      = ReadField<void*>(cp, InteractRVA::CP_MONEY_AMOUNT_WGT, nullptr);
            void* npcDlgWgt     = ReadField<void*>(cp, InteractRVA::CP_NPC_DIALOG_WGT, nullptr);
            void* playerDlgWgt  = ReadField<void*>(cp, InteractRVA::CP_PLAYER_DIALOG_WGT, nullptr);

            snap.npcName    = ReadWidgetCaptionUtf8(npcNameWgt);
            snap.playerName = ReadWidgetCaptionUtf8(playerNameWgt);
            snap.moneyText  = ReadWidgetCaptionUtf8(moneyWgt);
            snap.npcText    = ReadWidgetCaptionUtf8(npcDlgWgt);

            // Read live reply option widgets directly from ConversationPanel's reply array (+0x160 / +0x168)
            void** replyArr = ReadField<void**>(cp, InteractRVA::CP_REPLY_WIDGETS_PTR, nullptr);
            size_t replyCnt = ReadField<size_t>(cp, InteractRVA::CP_REPLY_WIDGETS_CNT, 0);
            if (IsValidPtr(replyArr) && replyCnt > 0 && replyCnt <= 32) {
                snap.choices.reserve(replyCnt);
                for (size_t i = 0; i < replyCnt; ++i) {
                    void* rw = replyArr[i];
                    if (!IsValidPtr(rw)) continue;
                    std::string txt = ReadWidgetCaptionUtf8(rw);
                    if (txt.empty()) continue;

                    DialogueChoice ch{};
                    ch.index = static_cast<int>(i);
                    ch.text = std::move(txt);
                    ch.widget = rw;
                    ReadWidgetAbsRect(rw, ch.absLeft, ch.absTop, ch.width, ch.height);
                    snap.choices.push_back(std::move(ch));
                }
            } else if (IsValidPtr(playerDlgWgt)) {
                CollectReplyChoicesFromScrollView(playerDlgWgt, snap.choices);
            }
        }
    }

    // 2) Fallback path: MyGUI root widget tree walk (if GuiManager pointer wasn't populated)
    if (!snap.active) {
        FallbackConvWidgets fb{};
        if (FindConversationViaMyGuiTree(fb)) {
            snap.active = true;
            vanillaRoot = fb.rootWidget;
            snap.npcName    = ReadWidgetCaptionUtf8(fb.npcName);
            snap.playerName = ReadWidgetCaptionUtf8(fb.playerName);
            snap.moneyText  = ReadWidgetCaptionUtf8(fb.moneyAmount);
            snap.npcText    = ReadWidgetCaptionUtf8(fb.npcDialog);
            CollectReplyChoicesFromScrollView(fb.playerDialog, snap.choices);
        }
    }

    // Publish dialogue snapshot atomically for ImGui render thread
    {
        std::lock_guard<std::mutex> lk(dialogueMutex_);
        dialogue_ = snap;
    }
    inDialogue_.store(snap.active, std::memory_order_release);

    // Handle entering / leaving dialogue transitions
    if (snap.active && !prevInDialogue_) {
        LogInfo("[INTERACT] Dialogue started with '%s' (%zu choices)",
                snap.npcName.c_str(), snap.choices.size());
        pendingReplyIdx_.store(-2, std::memory_order_release);
        replyCooldown_ = 0.18f; // prevent stray 'E' or key bounce on frame 0
    } else if (!snap.active && prevInDialogue_) {
        LogInfo("[INTERACT] Dialogue ended");
        pendingReplyIdx_.store(-2, std::memory_order_release);
        RestoreVanillaAlpha();
        // Let FirstPersonCamera::UpdateInput be the single authority for cursor recapture so
        // transitioning directly from Dialogue -> Native Shop never snaps/locks the cursor!
        cursorReleasedForDialogue_ = false;
    }
    prevInDialogue_ = snap.active;

    if (!snap.active) {
        if (vanillaAlphaHidden_) RestoreVanillaAlpha();
        return;
    }

    const bool allowFpDlgKeys = fpEnabled &&
                                !GetConfig().showOverlayMenu &&
                                !GetWeaponMods().IsWorkbenchOpen() &&
                                !GetQuestEngine().IsJournalOpen() &&
                                !GetQuestEngine().IsDialogueOpen();

    // While dialogue is active in First-Person mode:
    //  - Release mouse cursor cleanly so the player can click choices (or use 1..9 keys!)
    //  - Optionally hide Kenshi's vanilla ConversationPanel chrome via alpha=0 while keeping it live
    if (fpEnabled) {
        if (GetInput().IsCursorCaptured()) {
            GetInput().SetCursorCaptured(false);
            cursorReleasedForDialogue_ = true;
        }
        GetMyGui().SetCursorVisible(true);

        // Allow Tab to toggle vanilla dialogue box visibility when no other modal is open
        if (allowFpDlgKeys && GetInput().WasKeyPressed(VK_TAB)) {
            bool cur = hideVanillaDialogue_.load(std::memory_order_relaxed);
            hideVanillaDialogue_.store(!cur, std::memory_order_release);
            LogInfo("[INTERACT] Hide vanilla dialogue panel = %d", !cur ? 1 : 0);
        }

        bool wantHide = hideVanillaDialogue_.load(std::memory_order_acquire);
        if (wantHide && IsValidPtr(vanillaRoot) && g_mg.wgtSetAlpha) {
            if (fadedVanillaRoot_ && fadedVanillaRoot_ != vanillaRoot) {
                RestoreVanillaAlpha();
            }
            if (!vanillaAlphaHidden_ || (g_mg.wgtGetAlpha && g_mg.wgtGetAlpha(vanillaRoot) > 0.01f)) {
                g_mg.wgtSetAlpha(vanillaRoot, 0.0f);
                fadedVanillaRoot_ = vanillaRoot;
                vanillaAlphaHidden_ = true;
            }
        } else if (!wantHide && vanillaAlphaHidden_) {
            RestoreVanillaAlpha();
        }
    } else if (vanillaAlphaHidden_) {
        RestoreVanillaAlpha();
    }

    // Keyboard shortcuts 1..9 (top row & numpad) select reply choices directly!
    auto& input = GetInput();
    if (allowFpDlgKeys && replyCooldown_ <= 0.0f) {
        for (int k = 0; k < 9; ++k) {
            if (input.WasKeyPressed('1' + k) || input.WasKeyPressed(VK_NUMPAD1 + k)) {
                if (k < static_cast<int>(snap.choices.size())) {
                    QueueSelectReply(snap.choices[k].index);
                    break;
                } else if (snap.choices.empty() && k == 0) {
                    QueueSelectReply(-1);
                    break;
                }
            }
        }

        // If NPC has a single monologue line with 0 choices, allow E / Enter / Space to advance
        if (snap.choices.empty() &&
            (input.WasKeyPressed('E') || input.WasKeyPressed(VK_RETURN) || input.WasKeyPressed(VK_SPACE))) {
            QueueSelectReply(-1);
        }
    }

    // Execute any queued choice selection ONLY when cooldown has elapsed (never drop clicks during cooldown!)
    if (replyCooldown_ <= 0.0f) {
        int queued = pendingReplyIdx_.exchange(-2, std::memory_order_acq_rel);
        if (queued != -2) {
            // Validate choiceIndex against the current live snap.choices before calling Dialogue::selectReply!
            bool validChoice = (queued < 0);
            if (!validChoice) {
                for (const auto& c : snap.choices) {
                    if (c.index == queued) { validChoice = true; break; }
                }
            }
            if (validChoice) {
                ExecuteQueuedReply(activeConv, snap, queued);
                replyCooldown_ = 0.22f;
            }
        }
    }
}

void FPInteract::ResetOnWorldUnload() {
    fadedVanillaRoot_ = nullptr;
    vanillaAlphaHidden_ = false;
    inDialogue_.store(false, std::memory_order_release);
    prevInDialogue_ = false;
    cursorReleasedForDialogue_ = false;
    pendingReplyIdx_.store(-2, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(targetMutex_);
        target_ = {};
    }
    {
        std::lock_guard<std::mutex> lock(dialogueMutex_);
        dialogue_ = {};
    }
}

void FPInteract::ExecuteQueuedReply(void* activeConv, const DialogueSnapshot& snap, int choiceIndex) {
    // 1) Handle 0-choice continue/close
    if (choiceIndex < 0) {
        if (IsValidPtr(activeConv) && g_eng.endContinueRva) {
            using FnEndContinue = void (*)(void*, bool);
            auto fn = reinterpret_cast<FnEndContinue>(GetGameBase() + g_eng.endContinueRva);
            LogInfo("[INTERACT] Advancing 0-choice dialogue via Dialogue::endOrContinue");
            fn(activeConv, true);
        }
        return;
    }

    // 2) Primary path: Call Kenshi 1.0.68 Dialogue::selectReply(activeConv, choiceIndex) directly!
    // Verified at 0x683DF0 (includes internal bounds check on reply vector).
    if (IsValidPtr(activeConv) && g_eng.selectReplyRva) {
        using FnSelectReply = void (*)(void*, int);
        auto fn = reinterpret_cast<FnSelectReply>(GetGameBase() + g_eng.selectReplyRva);
        LogInfo("[INTERACT] Selecting dialogue reply [%d] via native Dialogue::selectReply", choiceIndex);
        fn(activeConv, choiceIndex);
        return;
    }

    // 3) Fallback path: Inject MyGUI mouse move/press/release at the reply widget's screen center
    //    and rise WidgetInput click delegate.
    for (const auto& ch : snap.choices) {
        if (ch.index != choiceIndex) continue;
        if (g_mg.getInputMgr && g_mg.injectMove && g_mg.injectPress && g_mg.injectRelease &&
            ch.width > 0 && ch.height > 0) {
            void* im = g_mg.getInputMgr();
            if (IsValidPtr(im)) {
                int cx = ch.absLeft + ch.width / 2;
                int cy = ch.absTop + ch.height / 2;
                LogInfo("[INTERACT] Selecting dialogue reply [%d] via MyGUI injectMouse (%d, %d)",
                        choiceIndex, cx, cy);
                g_mg.injectMove(im, cx, cy, 0);
                g_mg.injectPress(im, cx, cy, 0);   // MyGUI::MouseButton::Left == 0
                g_mg.injectRelease(im, cx, cy, 0);
            }
        }
        if (IsValidPtr(ch.widget) && g_mg.riseClick) {
            void* wgtInput = reinterpret_cast<uint8_t*>(ch.widget) + MYGUI_WIDGETINPUT_OFF;
            g_mg.riseClick(wgtInput);
        }
        break;
    }
}

namespace {

bool ContainsCI(const std::string& hay, const char* needle) {
    if (!needle || !*needle) return false;
    size_t nlen = std::strlen(needle);
    if (hay.size() < nlen) return false;
    for (size_t i = 0; i + nlen <= hay.size(); ++i) {
        size_t j = 0;
        for (; j < nlen; ++j) {
            if (std::tolower(static_cast<unsigned char>(hay[i + j])) !=
                std::tolower(static_cast<unsigned char>(needle[j]))) break;
        }
        if (j == nlen) return true;
    }
    return false;
}

bool RayIntersectsSphere(
    const Vec3& rayOrigin,
    const Vec3& rayDir,
    float maxDist,
    const Vec3& center,
    float radius,
    float& outRayDist,
    float& outPerpDist)
{
    Vec3 toC = center - rayOrigin;
    float t = toC.Dot(rayDir);
    if (t < 0.0f || t > maxDist) return false;
    Vec3 closest = rayOrigin + rayDir * t;
    float d2 = (center - closest).LengthSq();
    if (d2 > radius * radius) return false;
    outRayDist = t;
    outPerpDist = std::sqrt(d2);
    return true;
}

// Classify a Kenshi Building by name & player carry state into clean FP interact task + optional job task
bool ClassifyBuildingInteract(
    const std::string& name,
    bool playerCarrying,
    int& outTask,
    int& outJobTask,
    std::string& outVerb)
{
    outTask = INTERACT_TASK_NONE;
    outJobTask = INTERACT_TASK_NONE;
    if (name.empty()) return false;

    // 1. Beds & Repair Beds
    if (ContainsCI(name, "bed") || ContainsCI(name, "sleeping") || ContainsCI(name, "cot") ||
        ContainsCI(name, "skeleton repair")) {
        if (playerCarrying) {
            outTask = INTERACT_TASK_PUT_SOMEONE_IN_BED;
            outVerb = "Put in";
        } else {
            outTask = INTERACT_TASK_USE_BED_ORDER;
            outVerb = "Rest in";
        }
        return true;
    }
    // 2. Cages & Prisoner Poles
    if (ContainsCI(name, "cage") || ContainsCI(name, "prisoner") || ContainsCI(name, "peeler")) {
        if (playerCarrying) {
            outTask = INTERACT_TASK_PUT_IN_CAGE;
            outVerb = "Put in";
        } else {
            outTask = INTERACT_TASK_PICK_LOCK;
            outVerb = "Use / Unlock";
        }
        return true;
    }
    // 3. Doors & Gates
    if (ContainsCI(name, "gate")) {
        outTask = INTERACT_TASK_OPEN_GATE;
        outVerb = "Open / Use";
        return true;
    }
    if (ContainsCI(name, "door")) {
        outTask = INTERACT_TASK_OPEN_DOOR;
        outVerb = "Open / Use";
        return true;
    }
    // 4. Turrets
    if (ContainsCI(name, "turret") || ContainsCI(name, "harpoon") || ContainsCI(name, "mounted crossbow")) {
        outTask = INTERACT_TASK_USE_TURRET;
        outJobTask = INTERACT_TASK_USE_TURRET;
        outVerb = "Man";
        return true;
    }
    // 5. Training Dummies
    if (ContainsCI(name, "training") || ContainsCI(name, "dummy")) {
        outTask = INTERACT_TASK_USE_TRAINING_DUMMY;
        outJobTask = INTERACT_TASK_USE_TRAINING_DUMMY;
        outVerb = "Train on";
        return true;
    }
    // 6. Containers, Chests, Storage & Shop Counters
    if (ContainsCI(name, "chest") || ContainsCI(name, "storage") || ContainsCI(name, "barrel") ||
        ContainsCI(name, "box") || ContainsCI(name, "safe") || ContainsCI(name, "crate") ||
        ContainsCI(name, "locker") || ContainsCI(name, "shop counter") || ContainsCI(name, "food store") ||
        ContainsCI(name, "weapons cabinet") || ContainsCI(name, "armour") || ContainsCI(name, "shelf") ||
        ContainsCI(name, "strongbox")) {
        outTask = INTERACT_TASK_LOOT_CONTAINER;
        outVerb = "Open";
        return true;
    }
    // 7. Workstations, Mines, Refineries, Farms, Research & Furnaces
    if (ContainsCI(name, "copper") || ContainsCI(name, "iron") || ContainsCI(name, "stone") ||
        ContainsCI(name, "mine") || ContainsCI(name, "drill") || ContainsCI(name, "refinery") ||
        ContainsCI(name, "bench") || ContainsCI(name, "research") || ContainsCI(name, "forge") ||
        ContainsCI(name, "smithy") || ContainsCI(name, "anvil") || ContainsCI(name, "furnace") ||
        ContainsCI(name, "well") || ContainsCI(name, "farm") || ContainsCI(name, "loom") ||
        ContainsCI(name, "stove") || ContainsCI(name, "cooking") || ContainsCI(name, "distillery") ||
        ContainsCI(name, "silo") || ContainsCI(name, "processor") || ContainsCI(name, "mill") ||
        ContainsCI(name, "workbench") || ContainsCI(name, "table")) {
        outTask = INTERACT_TASK_OPERATE_MACHINERY;
        outJobTask = INTERACT_TASK_OPERATE_MACHINERY;
        outVerb = "Operate";
        return true;
    }
    // 8. Chairs & Seating
    if (ContainsCI(name, "chair") || ContainsCI(name, "stool") || ContainsCI(name, "throne") ||
        ContainsCI(name, "cushion") || ContainsCI(name, "sitting")) {
        outTask = INTERACT_TASK_SIT_AROUND;
        outVerb = "Sit on";
        return true;
    }
    return false;
}

} // namespace

void FPInteract::UpdateTargetScan(void* playerChar) {
    InteractTarget best{};

    auto& cam = GetFPCamera();
    auto& kenshi = GetKenshi();

    // 0. Check Restrained Self-States FIRST (In Cage / In Bed / Being Carried)!
    CharRpgState rpg = kenshi.GetCharRpgState(playerChar);
    if (rpg.inCage) {
        best.valid = true;
        best.kind = InteractTargetKind::SelfRestraint;
        best.charPtr = kenshi.ResolveHandleObject(rpg.inWhat);
        best.name = "Cage";
        best.taskType = INTERACT_TASK_ESCAPE_CAGE;
        best.promptLabel = "[E] Pick Lock / Escape Cage";
        if (rpg.isChained) best.secondaryHint = "Shackled — pick cage lock first";
        std::lock_guard<std::mutex> lk(targetMutex_);
        target_ = std::move(best);
        return;
    }
    if (rpg.inBed) {
        best.valid = true;
        best.kind = InteractTargetKind::SelfRestraint;
        best.charPtr = playerChar;
        best.name = "Bed";
        best.taskType = INTERACT_TASK_GET_OUT_OF_BED;
        best.promptLabel = "[E] Get Out of Bed";
        std::lock_guard<std::mutex> lk(targetMutex_);
        target_ = std::move(best);
        return;
    }
    if (rpg.isBeingCarried) {
        best.valid = true;
        best.kind = InteractTargetKind::SelfRestraint;
        best.charPtr = playerChar;
        best.name = "Captor";
        best.taskType = INTERACT_TASK_ESCAPE_KIDNAP;
        best.promptLabel = "[E] Attempt Escape";
        std::lock_guard<std::mutex> lk(targetMutex_);
        target_ = std::move(best);
        return;
    }

    Vec3 eye = cam.GetEyePosition();
    Vec3 pivot = cam.GetPivotPosition();
    if (!pivot.IsFinite()) pivot = eye;
    float zoomDist = cam.GetActualZoomDist();
    float minRayT  = std::max(0.0f, zoomDist - 6.0f);
    float effRayMax = maxInteractDist_ + zoomDist;
    Vec3 fwd = cam.GetForward().Normalized();
    if (!eye.IsFinite() || fwd.LengthSq() < 0.5f) {
        std::lock_guard<std::mutex> lk(targetMutex_);
        target_ = best;
        return;
    }

    void* pi = kenshi.GetPlayerInterface();
    bool playerSneaking = (ReadField<uint8_t>(playerChar, Off::CHAR_STEALTH_MODE, 0) != 0);
    float bestScore = 1e30f;

    // 1. CHARACTERS (centered around playerPivot so 3rd-person camera zoom never misses targets in front of you!)
    std::vector<void*> chars = kenshi.GetObjectsWithinSphere(pivot, maxInteractDist_ + 15.0f, 1 /* CHARACTER */, playerChar);
    auto activeFallback = kenshi.GetNearbyCharacters(pivot, maxInteractDist_ + 15.0f, playerChar);
    for (void* c : activeFallback) {
        if (std::find(chars.begin(), chars.end(), c) == chars.end()) chars.push_back(c);
    }

    for (void* ch : chars) {
        if (!IsValidPtr(ch) || ch == playerChar) continue;

        Vec3 feetPos = kenshi.GetCharacterPosition(ch);
        if (!feetPos.IsFinite()) continue;

        bool koOrDead = kenshi.IsCharacterUnconsciousOrDead(ch);
        bool isSquad  = kenshi.IsPlayerCharacter(ch);
        bool sameFaction = isSquad || kenshi.AreSameFaction(playerChar, ch);
        bool isEnemy = !sameFaction && CheckIsEnemy(pi, ch);
        bool hasDlg = !koOrDead && !isSquad && CheckHasDialogue(ch);

        InteractTargetKind kind = InteractTargetKind::Npc;
        int taskType = INTERACT_TASK_NONE;
        int jobTask = INTERACT_TASK_NONE;
        bool isSteal = false;
        std::string verb;
        std::string secHint;

        std::string questPrompt;
        std::string questSubHint;
        bool isQuestNpc = !koOrDead && !isSquad && GetQuestEngine().GetNpcQuestPrompt(ch, questPrompt, questSubHint);

        if (isSquad && !koOrDead) {
            kind = InteractTargetKind::Squadmate;
            taskType = INTERACT_TASK_LOOT_TARGET; // Dispatched via OpenShareInventory (TW_LOOTING)!
            jobTask = INTERACT_TASK_FOLLOW_PLAYER_ORDER;
            verb = "Share Inventory with";
            secHint = "[H] First Aid  |  [Shift+E] Follow Job  |  [Hold E] Menu";
        } else if (isQuestNpc) {
            taskType = INTERACT_TASK_PLAYER_TALK_TO;
            verb = "QUEST_OVERRIDE";
            secHint = questSubHint.empty() ? "[Hold E] Context Menu" : questSubHint;
        } else if (koOrDead) {
            taskType = INTERACT_TASK_LOOT_TARGET;
            verb = "Loot";
            secHint = isSquad ? "[G] Pick Up  |  [H] First Aid" : "[G] Pick Up  |  [H] First Aid  |  [Hold E] Menu";
        } else if (hasDlg && (!isEnemy || CheckWillTalkToEnemies(ch))) {
            taskType = INTERACT_TASK_PLAYER_TALK_TO;
            verb = "Talk to";
            secHint = playerSneaking ? "[G] Stealth KO  |  [Hold E] Menu" : "[Hold E] Context Menu";
        } else if (playerSneaking && !sameFaction) {
            taskType = INTERACT_TASK_LOOT_TARGET;
            isSteal = true;
            verb = "Pickpocket";
            secHint = "[G] Stealth KO  |  [Hold E] Menu";
        } else {
            continue;
        }

        Vec3 segA = feetPos;
        Vec3 segB = feetPos;
        float capsuleRadius = 4.6f;

        if (koOrDead) {
            Vec3 chestPos{};
            if (kenshi.GetBoneWorldPosition(ch, "Bip01 Spine1", chestPos)) {
                segA = chestPos - Vec3{0.0f, 1.5f, 0.0f};
                segB = chestPos + Vec3{0.0f, 3.0f, 0.0f};
            } else {
                segA = feetPos + Vec3{0.0f, 0.5f, 0.0f};
                segB = feetPos + Vec3{0.0f, 4.5f, 0.0f};
            }
            capsuleRadius = 6.2f;
        } else {
            Vec3 headPos{};
            if (kenshi.GetBoneWorldPosition(ch, "Bip01 Head", headPos)) {
                segA = feetPos + Vec3{0.0f, 2.5f, 0.0f};
                segB = headPos + Vec3{0.0f, 2.0f, 0.0f};
            } else {
                segA = feetPos + Vec3{0.0f, 2.5f, 0.0f};
                segB = feetPos + Vec3{0.0f, 17.5f, 0.0f};
            }
        }

        float rayDist = 0.0f;
        float perpDist = 0.0f;
        if (!RayIntersectsNpcBody(eye, fwd, effRayMax, segA, segB, capsuleRadius, rayDist, perpDist)) {
            continue;
        }
        if (rayDist < minRayT) continue;
        float charDist = (feetPos - pivot).Length();
        if (charDist > maxInteractDist_ + 6.0f) continue;

        float score = perpDist * 3.5f + charDist * 0.25f;
        if (score < bestScore) {
            bestScore = score;
            best = {};
            best.valid = true;
            best.kind = kind;
            best.charPtr = ch;
            const char* rawName = kenshi.GetCharacterName(ch);
            best.name = (rawName && *rawName) ? rawName : "Stranger";
            best.distance = charDist;
            best.isUnconsciousOrDead = koOrDead;
            best.isFriendly = sameFaction || !isEnemy;
            best.isEnemy = isEnemy;
            best.isStealing = isSteal;
            best.hasDialogue = hasDlg;
            best.canAssignJob = (jobTask != INTERACT_TASK_NONE);
            best.taskType = taskType;
            best.jobTaskType = jobTask;
            best.promptLabel = isQuestNpc ? questPrompt : ("[E] " + verb + " " + best.name);
            best.secondaryHint = secHint;
        }
    }

    // 2. GROUND ITEMS & SHOP SHELF ITEMS (GameWorld::getObjectsWithinSphere(4 /* ITEM */))
    auto items = kenshi.GetObjectsWithinSphere(pivot, maxInteractDist_ + 5.0f, 4 /* ITEM */, nullptr);
    Hand playerHand = ReadField<Hand>(playerChar, Off::CHAR_HANDLE);
    for (void* it : items) {
        if (!IsValidPtr(it)) continue;
        // InventoryItemBase::isInInventory (+0xD8): skip items already inside an inventory!
        if (ReadField<uint8_t>(it, 0xD8, 1) != 0) continue;

        Vec3 pos = kenshi.GetCharacterPosition(it); // RootObject::getPosition vtable +0x40
        if (!pos.IsFinite()) continue;

        float rayDist = 0.0f, perpDist = 0.0f;
        if (!RayIntersectsSphere(eye, fwd, effRayMax, pos + Vec3{0.0f, 1.0f, 0.0f}, 3.6f, rayDist, perpDist)) {
            continue;
        }
        if (rayDist < minRayT) continue;
        float itemDist = (pos - pivot).Length();
        if (itemDist > maxInteractDist_ + 4.0f) continue;

        float score = perpDist * 3.2f + itemDist * 0.25f + 0.5f;
        if (score < bestScore) {
            const char* rawName = kenshi.GetCharacterName(it);
            std::string itemName = (rawName && *rawName) ? rawName : "Item";
            Hand owner = ReadField<Hand>(it, 0x140); // InventoryItemBase::properOwner
            bool stealing = owner.IsValid() && !owner.Equals(playerHand) && !kenshi.AreSameFaction(playerChar, it);

            bestScore = score;
            best = {};
            best.valid = true;
            best.kind = InteractTargetKind::GroundItem;
            best.charPtr = it;
            best.name = itemName;
            best.distance = itemDist;
            best.isStealing = stealing;
            best.taskType = INTERACT_TASK_PICKUP;
            best.promptLabel = std::string(stealing ? "[E] Steal " : "[E] Pick Up ") + itemName;
            best.secondaryHint = "[Hold E] Context Menu";
        }
    }

    // 3. WORLD BUILDINGS, DOORS, CONTAINERS, WORKSTATIONS, BEDS, CAGES, TURRETS (type 0)
    auto bldgs = kenshi.GetObjectsWithinSphere(pivot, maxInteractDist_ + 20.0f, 0 /* BUILDING */, nullptr);
    for (void* b : bldgs) {
        if (!IsValidPtr(b)) continue;
        const char* rawName = kenshi.GetCharacterName(b);
        if (!rawName || !*rawName) continue;
        std::string bName(rawName);

        int bTask = INTERACT_TASK_NONE;
        int bJob  = INTERACT_TASK_NONE;
        std::string bVerb;
        if (!ClassifyBuildingInteract(bName, rpg.isCarrying, bTask, bJob, bVerb)) continue;

        Vec3 bPos = kenshi.GetCharacterPosition(b);
        if (!bPos.IsFinite()) continue;

        float hitRadius = (bTask == INTERACT_TASK_OPEN_GATE) ? 14.0f
                        : (bTask == INTERACT_TASK_OPEN_DOOR) ? 9.0f
                        : (bTask == INTERACT_TASK_OPERATE_MACHINERY) ? 10.0f : 7.0f;
        float rayDist = 0.0f, perpDist = 0.0f;
        if (!RayIntersectsSphere(eye, fwd, effRayMax + 10.0f, bPos + Vec3{0.0f, 5.0f, 0.0f}, hitRadius, rayDist, perpDist)) {
            continue;
        }
        if (rayDist < minRayT) continue;
        float bldgDist = (bPos - pivot).Length();
        if (bldgDist > maxInteractDist_ + 16.0f) continue;

        // Slight bias toward NPCs/Items when overlapping a large building shell
        float score = perpDist * 3.8f + bldgDist * 0.30f + 2.5f;
        if (score < bestScore) {
            bestScore = score;
            best = {};
            best.valid = true;
            best.kind = InteractTargetKind::Building;
            best.charPtr = b;
            best.name = bName;
            best.distance = bldgDist;
            best.canAssignJob = (bJob != INTERACT_TASK_NONE);
            best.taskType = bTask;
            best.jobTaskType = bJob;
            best.promptLabel = "[E] " + bVerb + " " + bName;
            best.secondaryHint = best.canAssignJob
                ? "[Shift+E] Assign Job  |  [Hold E] Menu"
                : "[Hold E] Context Menu";
        }
    }

    // 4. Fallback self-action if shackled and looking at empty ground
    if (!best.valid && rpg.isChained) {
        best.valid = true;
        best.kind = InteractTargetKind::SelfRestraint;
        best.charPtr = playerChar;
        best.name = "Shackles";
        best.taskType = INTERACT_TASK_PICK_SHACKLES;
        best.promptLabel = "[E] Pick Lock on Shackles";
    }

    std::lock_guard<std::mutex> lk(targetMutex_);
    target_ = std::move(best);
}

void FPInteract::DispatchInteract(void* playerChar, const InteractTarget& target) {
    if (!target.valid || !IsValidPtr(playerChar)) return;

    auto& kenshi = GetKenshi();

    // Squadmate Inventory Sharing: open Kenshi's native side-by-side trade/loot inventory directly!
    if (target.kind == InteractTargetKind::Squadmate && IsValidPtr(target.charPtr)) {
        kenshi.SetMovementMode(playerChar, 0 /* MOVE_NORMAL */);
        if (kenshi.OpenShareInventory(playerChar, target.charPtr)) {
            LogInfo("[INTERACT] Opened squad inventory sharing with '%s'", target.name.c_str());
            return;
        }
    }

    // BeepFP Chronicles Quest Persona interception: opens Mass Effect x Fallout New Vegas branching dialogue!
    if (target.kind == InteractTargetKind::Npc && !target.isUnconsciousOrDead && IsValidPtr(target.charPtr)) {
        if (GetQuestEngine().TryOpenQuestDialogueForNpc(target.charPtr)) {
            return;
        }
    }

    // Restore MOVE_NORMAL (0) before dispatching ANY order so Kenshi's pathfinder can approach cleanly!
    kenshi.SetMovementMode(playerChar, 0 /* MOVE_NORMAL */);

    void* subject = IsValidPtr(target.charPtr) ? target.charPtr : playerChar;
    Vec3 targetPos = kenshi.GetCharacterPosition(subject);
    if (!targetPos.IsFinite()) targetPos = kenshi.GetCharacterPosition(playerChar);
    if (!targetPos.IsFinite()) targetPos = Vec3{0.0f, 0.0f, 0.0f};

    if (target.kind != InteractTargetKind::SelfRestraint && subject != playerChar) {
        Vec3 playerPos = kenshi.GetCharacterPosition(playerChar);
        Vec3 toTarget = targetPos - playerPos;
        toTarget.y = 0.0f;
        if (toTarget.LengthSq() > 0.01f) {
            kenshi.FaceDirection(playerChar, toTarget.Normalized());
        }
    }

    // Resolve indoor building context so interacting with NPCs/items/furniture inside shops & bars works!
    void* destBuilding = nullptr;
    if (IsValidPtr(subject)) {
        Hand inBldg = ReadField<Hand>(subject, Off::CHAR_INSIDE_BUILDING);
        if (inBldg.IsValid()) {
            destBuilding = kenshi.ResolveHandleObject(inBldg);
        }
    }

    // Primary path: Character::addOrder (1.0.68 RVA 0x5D20D0)
    if (g_eng.charAddOrderRva) {
        using FnCharAddOrder = void (*)(void* self, void* destBuilding, int taskType,
                                        void* subject, bool shift, bool clear, const Vec3* loc);
        auto fn = reinterpret_cast<FnCharAddOrder>(GetGameBase() + g_eng.charAddOrderRva);
        LogInfo("[INTERACT] Dispatching Character::addOrder(task=%d, target='%s', inBldg=%p, dist=%.1f)",
                target.taskType, target.name.c_str(), destBuilding, target.distance);
        fn(playerChar, destBuilding, target.taskType, subject, false, true, &targetPos);
        return;
    }

    // Fallback path 1: PlayerInterface::addTaskNearestSelectedCharacter (1.0.68 RVA 0x7FAE70)
    void* pi = kenshi.GetPlayerInterface();
    if (IsValidPtr(pi) && g_eng.piAddTaskNearRva) {
        using FnAddTaskNear = void (*)(void* pi, void* destBuilding, int taskType,
                                       void* subject, bool shift, const Vec3* loc, bool noAnimals);
        auto fn = reinterpret_cast<FnAddTaskNear>(GetGameBase() + g_eng.piAddTaskNearRva);
        LogInfo("[INTERACT] Dispatching PlayerInterface::addTaskNearestSelectedCharacter(task=%d, target='%s')",
                target.taskType, target.name.c_str());
        fn(pi, nullptr, target.taskType, target.charPtr, false, &targetPos, true);
        return;
    }

    // Fallback path 2: PlayerInterface::newPlayerTaskSelectedCharacters (1.0.68 RVA 0x7FA650)
    if (IsValidPtr(pi) && g_eng.piNewTaskRva) {
        using FnNewPlayerTask = void (*)(void* pi, int taskType, const void* targetHand,
                                         void* destIndoors, const Vec3* clickPos, bool addDontClear);
        auto fn = reinterpret_cast<FnNewPlayerTask>(GetGameBase() + g_eng.piNewTaskRva);
        // Verified: RootObject::handle lives at targetChar + 0x58 (32 bytes incl. vtable)
        const void* targetHand = reinterpret_cast<const uint8_t*>(target.charPtr) + Off::CHAR_HANDLE;
        LogInfo("[INTERACT] Dispatching PlayerInterface::newPlayerTaskSelectedCharacters(task=%d, target='%s')",
                target.taskType, target.name.c_str());
        fn(pi, target.taskType, targetHand, nullptr, &targetPos, false);
    }
}

void FPInteract::Update(float dt) {
    if (dt < 0.0f || dt > 0.25f) dt = 0.016f;

    if (!initialized_) {
        InitBindings();
    }

    if (interactCooldown_ > 0.0f) {
        interactCooldown_ = std::max(0.0f, interactCooldown_ - dt);
    }

    bool fpEnabled = GetFPCamera().IsEnabled();

    // Always track live ConversationPanel visibility & handle dialogue input/overlay state
    UpdateDialogueState(dt, fpEnabled);

    // Clear target when not in FP mode, paused, menu/inventory/workbench open, or currently in dialogue
    if (!fpEnabled || IsInDialogue() || GetQuestEngine().IsDialogueOpen() || GetQuestEngine().IsJournalOpen() ||
        GetWeaponMods().IsWorkbenchOpen() ||
        GetConfig().showOverlayMenu || GetKenshi().IsGamePaused() ||
        GetFPInventory().IsOpen() || GetFPInventory().IsNativeInventoryOpen() ||
        GetKenshi().IsAnyNativeUiModalOpen()) {
        eHoldTimer_ = 0.0f;
        eHoldTriggered_ = false;
        prevEKeyDown_ = false;
        std::lock_guard<std::mutex> lk(targetMutex_);
        target_ = {};
        return;
    }

    auto& kenshi = GetKenshi();
    auto& input  = GetInput();
    void* playerChar = kenshi.GetControlledCharacter();
    if (!IsValidPtr(playerChar) || kenshi.IsCharacterUnconsciousOrDead(playerChar)) {
        std::lock_guard<std::mutex> lk(targetMutex_);
        target_ = {};
        return;
    }

    UpdateTargetScan(playerChar);

    // Hold E (>= 0.45s): open Kenshi's native ContextMenu on ANY targeted object!
    // Tap E: primary interact (or Shift+E: Assign Permajob on job-capable buildings/allies!).
    bool eDown = input.IsKeyDown('E');
    if (eDown) {
        eHoldTimer_ += dt;
        if (!eHoldTriggered_ && eHoldTimer_ >= 0.45f) {
            InteractTarget snap = GetTarget();
            if (snap.valid && snap.kind != InteractTargetKind::SelfRestraint && IsValidPtr(snap.charPtr)) {
                eHoldTriggered_ = true;
                kenshi.ShowContextMenu(snap.charPtr);
                interactCooldown_ = 0.45f;
                LogInfo("[INTERACT] Opened native ContextMenu for '%s'", snap.name.c_str());
            }
        }
    } else if (prevEKeyDown_) {
        // Released E before hold threshold -> fire Tap E / Shift+E!
        if (!eHoldTriggered_ && interactCooldown_ <= 0.0f) {
            InteractTarget snap = GetTarget();
            if (snap.valid) {
                bool shiftHeld = input.IsKeyDown(VK_LSHIFT) || input.IsKeyDown(VK_RSHIFT);
                if (shiftHeld && snap.canAssignJob && IsValidPtr(snap.charPtr)) {
                    Vec3 pos = kenshi.GetCharacterPosition(snap.charPtr);
                    if (!pos.IsFinite()) pos = kenshi.GetCharacterPosition(playerChar);
                    kenshi.SetMovementMode(playerChar, 0 /* MOVE_NORMAL */);
                    kenshi.AddJob(playerChar, snap.jobTaskType, snap.charPtr, true, true, pos);
                    kenshi.SetStandingOrder(playerChar, 15 /* JOBS */, true);
                    char buf[96];
                    std::snprintf(buf, sizeof(buf), "JOB ASSIGNED: %s", snap.name.c_str());
                    GetManualCombat().PushFeed(buf, 0xFF88EE99);
                    LogInfo("[JOBS] Assigned permajob (task=%d) on '%s'", snap.jobTaskType, snap.name.c_str());
                } else {
                    DispatchInteract(playerChar, snap);
                }
                interactCooldown_ = 0.35f;
            }
        }
        eHoldTimer_ = 0.0f;
        eHoldTriggered_ = false;
    }
    prevEKeyDown_ = eDown;

    // Secondary RPG Hotkeys:
    //  [G]: Put Down carried person, OR Pick Up downed NPC, OR Stealth KO when sneaking behind NPC!
    //  [H]: First Aid aimed NPC / Squadmate!
    if (interactCooldown_ <= 0.0f && input.WasKeyPressed('G')) {
        CharRpgState rpg = kenshi.GetCharRpgState(playerChar);
        if (rpg.isCarrying) {
            InteractTarget putDown{};
            putDown.valid = true;
            putDown.kind = InteractTargetKind::SelfRestraint;
            putDown.charPtr = playerChar;
            putDown.name = "Body";
            putDown.taskType = INTERACT_TASK_PUT_DOWN_OBJECT;
            DispatchInteract(playerChar, putDown);
            GetManualCombat().PushFeed("PUTTING DOWN", 0xFFE8D090);
            interactCooldown_ = 0.40f;
        } else {
            InteractTarget snap = GetTarget();
            if (snap.valid && (snap.kind == InteractTargetKind::Npc || snap.kind == InteractTargetKind::Squadmate) &&
                IsValidPtr(snap.charPtr)) {
                bool sneaking = (ReadField<uint8_t>(playerChar, Off::CHAR_STEALTH_MODE, 0) != 0);
                if (snap.isUnconsciousOrDead) {
                    snap.taskType = INTERACT_TASK_LIFT_PERSON;
                    DispatchInteract(playerChar, snap);
                    GetManualCombat().PushFeed("PICKING UP", 0xFFE8D090);
                    interactCooldown_ = 0.40f;
                } else if (sneaking && !snap.isFriendly) {
                    snap.taskType = INTERACT_TASK_STEALTH_KO;
                    DispatchInteract(playerChar, snap);
                    GetManualCombat().PushFeed("STEALTH KO", 0xFFFFAA66);
                    interactCooldown_ = 0.40f;
                }
            }
        }
    }

    if (interactCooldown_ <= 0.0f && input.WasKeyPressed('H')) {
        InteractTarget snap = GetTarget();
        if (snap.valid && (snap.kind == InteractTargetKind::Npc || snap.kind == InteractTargetKind::Squadmate) &&
            IsValidPtr(snap.charPtr)) {
            snap.taskType = INTERACT_TASK_FIRST_AID_ORDER;
            DispatchInteract(playerChar, snap);
            GetManualCombat().PushFeed("FIRST AID", 0xFF88F0B8);
            interactCooldown_ = 0.40f;
        }
    }
}

InteractTarget FPInteract::GetTarget() const {
    std::lock_guard<std::mutex> lk(targetMutex_);
    return target_;
}

DialogueSnapshot FPInteract::GetDialogueSnapshot() const {
    std::lock_guard<std::mutex> lk(dialogueMutex_);
    return dialogue_;
}

void FPInteract::QueueSelectReply(int choiceIndex) {
    pendingReplyIdx_.store(choiceIndex, std::memory_order_release);
}

void FPInteract::DrawInteractPrompt() {
    if (!GetFPCamera().IsEnabled() || IsInDialogue() || GetConfig().showOverlayMenu) return;

    InteractTarget t = GetTarget();
    if (!t.valid || t.promptLabel.empty()) return;

    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (!dl) return;

    float cx = io.DisplaySize.x * 0.5f;
    float cy = io.DisplaySize.y * 0.5f;

    char sub[48] = {};
    if (t.kind != InteractTargetKind::SelfRestraint) {
        std::snprintf(sub, sizeof(sub), "%.1fm", t.distance * 0.1f);
    }

    ImVec2 mainSz = ImGui::CalcTextSize(t.promptLabel.c_str());
    ImVec2 subSz  = sub[0] ? ImGui::CalcTextSize(sub) : ImVec2(0.0f, 0.0f);
    ImVec2 secSz  = !t.secondaryHint.empty() ? ImGui::CalcTextSize(t.secondaryHint.c_str()) : ImVec2(0.0f, 0.0f);

    float padX = 14.0f;
    float padY = 7.0f;
    float topRowW = mainSz.x + (sub[0] ? (subSz.x + 12.0f) : 0.0f);
    float boxW = std::max(topRowW, secSz.x) + padX * 2.0f;
    float boxH = mainSz.y + padY * 2.0f + (!t.secondaryHint.empty() ? (secSz.y + 4.0f) : 0.0f);
    float bx   = cx - boxW * 0.5f;
    float by   = cy + 28.0f;

    ImU32 accentCol = t.isStealing          ? IM_COL32(245, 75, 65, 245)
                    : t.isUnconsciousOrDead ? IM_COL32(235, 165, 75, 240)
                    : t.isEnemy             ? IM_COL32(230, 95, 80, 240)
                                            : IM_COL32(225, 195, 130, 240);

    dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + boxW, by + boxH), IM_COL32(12, 11, 10, 208), 4.0f);
    dl->AddRect(ImVec2(bx, by), ImVec2(bx + boxW, by + boxH), accentCol, 4.0f, 1.3f);
    ImU32 titleCol = t.isStealing ? IM_COL32(255, 120, 110, 255) : IM_COL32(248, 242, 228, 255);
    dl->AddText(ImVec2(bx + padX, by + padY), titleCol, t.promptLabel.c_str());
    if (sub[0]) {
        dl->AddText(ImVec2(bx + boxW - padX - subSz.x, by + padY), IM_COL32(175, 165, 145, 215), sub);
    }
    if (!t.secondaryHint.empty()) {
        dl->AddText(ImVec2(bx + (boxW - secSz.x) * 0.5f, by + padY + mainSz.y + 4.0f),
                    IM_COL32(185, 175, 152, 210), t.secondaryHint.c_str());
    }
}

void FPInteract::DrawDialogueOverlay() {
    // Only render the custom FP dialogue overlay while in First-Person mode & dialogue is active
    if (!GetFPCamera().IsEnabled() || !IsInDialogue()) {
        prevRenderLmb_ = false;
        return;
    }

    DialogueSnapshot snap = GetDialogueSnapshot();
    if (!snap.active) {
        prevRenderLmb_ = false;
        return;
    }

    const bool allowClick = GetInput().IsWindowFocused() && !GetConfig().showOverlayMenu;
    prevRenderLmb_ = false;

    ImGuiIO& io = ImGui::GetIO();
    const float sw = io.DisplaySize.x;
    const float sh = io.DisplaySize.y;
    if (sw < 100.0f || sh < 100.0f) return;

    // Exact native Kenshi scrap-iron palette (sampled from data/gui/colours/ & Kenshi_UI.png)
    const ImU32 kIronPlateBg    = IM_COL32(34, 30, 27, 244);   // #221E1B rusted scrap-iron plate
    const ImU32 kIronPlateBot   = IM_COL32(23, 20, 18, 248);   // #171412 lower iron gradient
    const ImU32 kIronWellBg     = IM_COL32(18, 16, 15, 246);   // #12100F recessed text well
    const ImU32 kIronBorderOut  = IM_COL32(12, 10, 9, 255);    // #0C0A09 hard outer seam
    const ImU32 kIronBorderIn   = IM_COL32(84, 75, 65, 210);   // #544B41 worn steel inner bevel
    const ImU32 kRustTint       = IM_COL32(73, 38, 32, 125);   // #492620 Kenshi Title rust smudge
    const ImU32 kStrapFill      = IM_COL32(42, 37, 33, 255);   // Kenshi_ConnectBarSkin iron strap
    const ImU32 kRivetCol       = IM_COL32(98, 88, 76, 215);   // Corner industrial bolt rivets
    const ImU32 kSandMain       = IM_COL32(175, 166, 139, 255);// #AFA68B Kenshi Main
    const ImU32 kParchmentTxt   = IM_COL32(226, 220, 208, 255);// #E2DCD0 Dialogue speech
    const ImU32 kOptionTxt      = IM_COL32(182, 178, 168, 250);// #B3B3B3 DialogueTextOption
    const ImU32 kHoverOlive     = IM_COL32(168, 183, 116, 255);// #A8B774 Kenshi Good olive-sage
    const ImU32 kHoverTxt       = IM_COL32(232, 242, 198, 255);// Bright olive-parchment hover text

    auto drawKenshiScrapPlate = [&](ImDrawList* dl, const ImVec2& pMin, const ImVec2& pMax) {
        // Subtle drop shadow
        dl->AddRectFilled(ImVec2(pMin.x + 3.0f, pMin.y + 3.0f), ImVec2(pMax.x + 3.0f, pMax.y + 3.0f),
                          IM_COL32(0, 0, 0, 110), 0.0f);
        // Dark weathered iron plate gradient
        dl->AddRectFilledMultiColor(pMin, pMax, kIronPlateBg, kIronPlateBg, kIronPlateBot, kIronPlateBot);
        // Subtle rusted corner patina (signature Kenshi_FloatingPanelSkin detail)
        float rustW = std::min(90.0f, (pMax.x - pMin.x) * 0.16f);
        float rustH = std::min(38.0f, (pMax.y - pMin.y) * 0.35f);
        dl->AddRectFilledMultiColor(pMin, ImVec2(pMin.x + rustW, pMin.y + rustH),
                                    kRustTint, IM_COL32(73, 38, 32, 0), IM_COL32(73, 38, 32, 0), IM_COL32(73, 38, 32, 0));
        dl->AddRectFilledMultiColor(ImVec2(pMax.x - rustW, pMax.y - rustH), pMax,
                                    IM_COL32(73, 38, 32, 0), IM_COL32(73, 38, 32, 0), kRustTint, IM_COL32(73, 38, 32, 0));
        // Double sharp industrial iron frame (0px rounding!)
        dl->AddRect(pMin, pMax, kIronBorderOut, 0.0f, 2.0f);
        dl->AddRect(ImVec2(pMin.x + 2.0f, pMin.y + 2.0f), ImVec2(pMax.x - 2.0f, pMax.y - 2.0f),
                    kIronBorderIn, 0.0f, 1.0f);
        // Corner iron rivets
        auto rivet = [&](float rx, float ry) {
            dl->AddRectFilled(ImVec2(rx - 1.5f, ry - 1.5f), ImVec2(rx + 1.5f, ry + 1.5f), kRivetCol);
            dl->AddRect(ImVec2(rx - 2.0f, ry - 2.0f), ImVec2(rx + 2.0f, ry + 2.0f), kIronBorderOut, 0.0f, 1.0f);
        };
        rivet(pMin.x + 6.0f, pMin.y + 6.0f);
        rivet(pMax.x - 6.0f, pMin.y + 6.0f);
        rivet(pMin.x + 6.0f, pMax.y - 6.0f);
        rivet(pMax.x - 6.0f, pMax.y - 6.0f);
    };

    const float panelW = std::clamp(sw * 0.50f, 520.0f, 820.0f);
    const float panelX = std::floor((sw - panelW) * 0.5f);
    const float panelBottomY = std::floor(sh - std::max(24.0f, sh * 0.042f));

    // Transparent outer wrapper window so we can draw Kenshi's iconic two connected scrap-iron boxes
    // (Upper NPC Panel + Twin Iron Connector Straps + Lower Player Response Panel!)
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, 4.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_Border,   ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_Text,     ImVec4(0.88f, 0.86f, 0.81f, 1.0f));

    ImGui::SetNextWindowPos(ImVec2(panelX, panelBottomY), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(panelW, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(panelW, 120.0f), ImVec2(panelW, sh * 0.56f));

    constexpr ImGuiWindowFlags kFlags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_AlwaysAutoResize;

    if (ImGui::Begin("##BeepFP_DialogueOverlay", nullptr, kFlags)) {
        ImDrawList* wdl = ImGui::GetWindowDrawList();
        const float outerW = ImGui::GetContentRegionAvail().x;
        const float padIn  = 12.0f;

        // ====================================================================
        // 1. UPPER PANEL: NPC SPEECH PLATE (Native Kenshi NpcPanel style)
        // ====================================================================
        const std::string& speaker = snap.npcName.empty() ? std::string("Stranger") : snap.npcName;
        const float npcWrapW = std::max(160.0f, outerW - padIn * 2.0f - 16.0f);
        ImVec2 speechSz = !snap.npcText.empty()
            ? ImGui::CalcTextSize(snap.npcText.c_str(), nullptr, false, npcWrapW)
            : ImVec2(0.0f, ImGui::GetFontSize());
        const float npcHeaderH = 26.0f;
        const float npcWellH   = std::max(44.0f, speechSz.y + 18.0f);
        const float npcPlateH  = npcHeaderH + npcWellH + 14.0f;

        ImVec2 npcMin = ImGui::GetCursorScreenPos();
        ImVec2 npcMax(npcMin.x + outerW, npcMin.y + npcPlateH);
        drawKenshiScrapPlate(wdl, npcMin, npcMax);

        // Speaker name bar strip
        wdl->AddRectFilled(ImVec2(npcMin.x + 3.0f, npcMin.y + 3.0f),
                           ImVec2(npcMax.x - 3.0f, npcMin.y + npcHeaderH),
                           IM_COL32(44, 38, 33, 235));
        wdl->AddLine(ImVec2(npcMin.x + 3.0f, npcMin.y + npcHeaderH),
                     ImVec2(npcMax.x - 3.0f, npcMin.y + npcHeaderH),
                     IM_COL32(94, 82, 68, 210), 1.0f);
        wdl->AddText(ImVec2(npcMin.x + padIn + 2.0f, npcMin.y + 6.0f), kSandMain, speaker.c_str());

        // Recessed dark speech well (Kenshi_GenericTextBox)
        ImVec2 wellMin(npcMin.x + padIn, npcMin.y + npcHeaderH + 6.0f);
        ImVec2 wellMax(npcMax.x - padIn, npcMax.y - 8.0f);
        wdl->AddRectFilled(wellMin, wellMax, kIronWellBg);
        wdl->AddRect(wellMin, wellMax, IM_COL32(66, 59, 51, 200), 0.0f, 1.0f);
        if (!snap.npcText.empty()) {
            wdl->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                         ImVec2(wellMin.x + 9.0f, wellMin.y + 8.0f),
                         kParchmentTxt, snap.npcText.c_str(), nullptr, npcWrapW);
        }
        ImGui::Dummy(ImVec2(outerW, npcPlateH));

        // ====================================================================
        // 2. TWIN IRON CONNECTOR STRAPS (Kenshi_ConnectBarSkin)
        // ====================================================================
        const float gapH = 8.0f;
        ImVec2 strapTop = ImGui::GetCursorScreenPos();
        auto drawStrap = [&](float sx) {
            ImVec2 sMin(sx, strapTop.y - 5.0f);
            ImVec2 sMax(sx + 8.0f, strapTop.y + gapH + 5.0f);
            wdl->AddRectFilled(sMin, sMax, kStrapFill);
            wdl->AddRect(sMin, sMax, kIronBorderOut, 0.0f, 1.2f);
            wdl->AddLine(ImVec2(sMin.x + 2.0f, sMin.y + 2.0f), ImVec2(sMin.x + 2.0f, sMax.y - 2.0f),
                         IM_COL32(98, 88, 76, 150), 1.0f);
        };
        drawStrap(npcMin.x + outerW * 0.16f);
        drawStrap(npcMax.x - outerW * 0.16f - 8.0f);
        ImGui::Dummy(ImVec2(outerW, gapH));

        // ====================================================================
        // 3. LOWER PANEL: PLAYER REPLIES PLATE (Native Kenshi PlayerPanel style)
        // ====================================================================
        const float replyHeaderH = 26.0f;
        const float replyFooterH = 22.0f;
        const float listInnerW   = std::max(160.0f, outerW - padIn * 2.0f - 8.0f);
        const float numColW      = 24.0f;
        const float choiceWrapW  = std::max(100.0f, listInnerW - numColW - 18.0f);

        // Precompute exact choice row heights so the scrap-iron plate fits tightly with zero slack
        std::vector<float> rowHeights;
        std::vector<std::string> cleanLabels;
        float totalRowsH = 0.0f;
        if (!snap.choices.empty()) {
            rowHeights.reserve(snap.choices.size());
            cleanLabels.reserve(snap.choices.size());
            for (size_t i = 0; i < snap.choices.size(); ++i) {
                const char* displayChoice = snap.choices[i].text.c_str();
                if (std::isdigit(static_cast<unsigned char>(displayChoice[0]))) {
                    const char* p = displayChoice;
                    while (std::isdigit(static_cast<unsigned char>(*p))) ++p;
                    if (*p == '.' || *p == ')') {
                        ++p;
                        while (*p == ' ' || *p == '\t') ++p;
                        if (*p != '\0') displayChoice = p;
                    }
                }
                cleanLabels.emplace_back(displayChoice);
                ImVec2 tsz = ImGui::CalcTextSize(displayChoice, nullptr, false, choiceWrapW);
                float rh = std::max(26.0f, tsz.y + 10.0f);
                rowHeights.push_back(rh);
                totalRowsH += rh + 3.0f;
            }
        } else {
            totalRowsH = 30.0f;
        }

        const float playerPlateH = replyHeaderH + totalRowsH + replyFooterH + 18.0f;
        ImVec2 plMin = ImGui::GetCursorScreenPos();
        ImVec2 plMax(plMin.x + outerW, plMin.y + playerPlateH);
        drawKenshiScrapPlate(wdl, plMin, plMax);

        // Player header strip: PlayerName (left) + Money (right, native Kenshi "c." style)
        wdl->AddRectFilled(ImVec2(plMin.x + 3.0f, plMin.y + 3.0f),
                           ImVec2(plMax.x - 3.0f, plMin.y + replyHeaderH),
                           IM_COL32(44, 38, 33, 235));
        wdl->AddLine(ImVec2(plMin.x + 3.0f, plMin.y + replyHeaderH),
                     ImVec2(plMax.x - 3.0f, plMin.y + replyHeaderH),
                     IM_COL32(94, 82, 68, 210), 1.0f);

        const std::string playerLabel = snap.playerName.empty() ? std::string("You") : snap.playerName;
        wdl->AddText(ImVec2(plMin.x + padIn + 2.0f, plMin.y + 6.0f), kSandMain, playerLabel.c_str());

        if (!snap.moneyText.empty()) {
            ImVec2 mSz = ImGui::CalcTextSize(snap.moneyText.c_str());
            wdl->AddText(ImVec2(plMax.x - padIn - mSz.x - 2.0f, plMin.y + 6.0f),
                         IM_COL32(194, 182, 146, 240), snap.moneyText.c_str());
        }

        // Recessed reply list well
        ImVec2 listMin(plMin.x + padIn, plMin.y + replyHeaderH + 6.0f);
        ImVec2 listMax(plMax.x - padIn, plMax.y - replyFooterH - 6.0f);
        wdl->AddRectFilled(listMin, listMax, kIronWellBg);
        wdl->AddRect(listMin, listMax, IM_COL32(66, 59, 51, 200), 0.0f, 1.0f);

        // Render sharp-edged interactive Kenshi reply rows inside the well
        float curY = listMin.y + 4.0f;
        const float rowX = listMin.x + 4.0f;
        const float rowW = (listMax.x - listMin.x) - 8.0f;

        if (!snap.choices.empty()) {
            for (size_t i = 0; i < snap.choices.size(); ++i) {
                const auto& ch = snap.choices[i];
                const float rh = rowHeights[i];
                ImVec2 rMin(rowX, curY);
                ImVec2 rMax(rowX + rowW, curY + rh);

                ImGui::SetCursorScreenPos(rMin);
                char idBuf[32];
                std::snprintf(idBuf, sizeof(idBuf), "##dlg_choice_%zu", i);
                bool clicked = ImGui::InvisibleButton(idBuf, ImVec2(rowW, rh));
                bool hovered = allowClick && ImGui::IsItemHovered();

                ImU32 rowBg  = hovered ? IM_COL32(54, 48, 37, 238) : IM_COL32(25, 22, 20, 210);
                ImU32 barCol = hovered ? kHoverOlive               : IM_COL32(84, 74, 62, 185);
                ImU32 numCol = hovered ? kHoverOlive               : kSandMain;
                ImU32 txtCol = hovered ? kHoverTxt                 : kOptionTxt;

                wdl->AddRectFilled(rMin, rMax, rowBg, 0.0f);
                wdl->AddRectFilled(rMin, ImVec2(rMin.x + 3.0f, rMax.y), barCol, 0.0f);
                wdl->AddRect(rMin, rMax, hovered ? IM_COL32(138, 150, 96, 215) : IM_COL32(48, 42, 37, 190), 0.0f, 1.0f);

                char numTag[12];
                if (i < 9) std::snprintf(numTag, sizeof(numTag), "%zu.", i + 1);
                else       std::snprintf(numTag, sizeof(numTag), "-");

                ImVec2 tsz = ImGui::CalcTextSize(cleanLabels[i].c_str(), nullptr, false, choiceWrapW);
                wdl->AddText(ImVec2(rMin.x + 10.0f, rMin.y + (rh - ImGui::GetFontSize()) * 0.5f), numCol, numTag);
                wdl->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                             ImVec2(rMin.x + 10.0f + numColW, rMin.y + (rh - tsz.y) * 0.5f),
                             txtCol, cleanLabels[i].c_str(), nullptr, choiceWrapW);

                if (allowClick && clicked) {
                    QueueSelectReply(ch.index);
                }
                curY += rh + 3.0f;
            }
        } else {
            const float rh = 26.0f;
            ImVec2 rMin(rowX, curY);
            ImVec2 rMax(rowX + rowW, curY + rh);
            ImGui::SetCursorScreenPos(rMin);
            bool clicked = ImGui::InvisibleButton("##dlg_continue", ImVec2(rowW, rh));
            bool hovered = allowClick && ImGui::IsItemHovered();
            wdl->AddRectFilled(rMin, rMax, hovered ? IM_COL32(54, 48, 37, 238) : IM_COL32(25, 22, 20, 210), 0.0f);
            wdl->AddRect(rMin, rMax, hovered ? IM_COL32(138, 150, 96, 215) : IM_COL32(58, 52, 46, 200), 0.0f, 1.0f);
            const char* contLbl = "Continue  [Space / E / Click]";
            ImVec2 csz = ImGui::CalcTextSize(contLbl);
            wdl->AddText(ImVec2(rMin.x + (rowW - csz.x) * 0.5f, rMin.y + (rh - csz.y) * 0.5f),
                         hovered ? kHoverTxt : kSandMain, contLbl);
            if (allowClick && clicked) {
                QueueSelectReply(-1);
            }
        }

        // Compact bottom utility bar inside lower iron plate
        char footBuf[128];
        std::snprintf(footBuf, sizeof(footBuf), "[1-%d] Select   |   [Tab] %s Vanilla Box",
                      static_cast<int>(std::clamp<size_t>(snap.choices.size(), 1, 9)),
                      snap.hideVanillaPanel ? "Show" : "Hide");
        wdl->AddText(ImVec2(plMin.x + padIn + 2.0f, plMax.y - replyFooterH + 2.0f),
                     IM_COL32(128, 120, 106, 220), footBuf);

        // Advance layout cursor cleanly to bottom of player plate
        ImGui::SetCursorScreenPos(ImVec2(plMin.x, plMax.y));
        ImGui::Dummy(ImVec2(outerW, 1.0f));
    }
    ImGui::End();

    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(5);
}

} // namespace bfp
