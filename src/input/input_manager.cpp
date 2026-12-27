#include "input/input_manager.h"
#include "core/log.h"
#include <dinput.h>
#include <objbase.h>
#include <cstring>

namespace bfp {

static InputManager g_input;
InputManager& GetInput() { return g_input; }

bool InputManager::Init(HWND hwnd) {
    hwnd_.store(hwnd, std::memory_order_release);
    bool expected = false;
    if (running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        thread_ = CreateThread(nullptr, 0, MouseThreadProc, this, 0, nullptr);
        if (!thread_) {
            running_.store(false, std::memory_order_release);
            LogWarn("InputManager: CreateThread failed; using cursor delta fallback");
        } else {
            LogInfo("InputManager initialized (1kHz DirectInput8 mouse thread started)");
        }
    }
    return true;
}

void InputManager::Shutdown() {
    SetCursorCaptured(false);
    SetOverlayInputState(false, false, false, false);
    running_.store(false, std::memory_order_release);
    if (thread_) {
        WaitForSingleObject(thread_, 1500);
        CloseHandle(thread_);
        thread_ = nullptr;
    }
}

void InputManager::SetWindow(HWND hwnd) {
    if (hwnd && hwnd != hwnd_.load(std::memory_order_acquire)) {
        hwnd_.store(hwnd, std::memory_order_release);
    }
}

DWORD WINAPI InputManager::MouseThreadProc(LPVOID param) {
    auto* self = reinterpret_cast<InputManager*>(param);
    HRESULT comHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    IDirectInput8A* di = nullptr;
    IDirectInputDevice8A* mouse = nullptr;

    if (FAILED(DirectInput8Create(GetModuleHandleA(nullptr), DIRECTINPUT_VERSION,
                                  IID_IDirectInput8A, reinterpret_cast<void**>(&di), nullptr)) || !di) {
        LogWarn("InputManager: DirectInput8Create failed; falling back to cursor delta");
        if (SUCCEEDED(comHr)) CoUninitialize();
        return 0;
    }
    if (FAILED(di->CreateDevice(GUID_SysMouse, &mouse, nullptr)) || !mouse) {
        di->Release();
        if (SUCCEEDED(comHr)) CoUninitialize();
        return 0;
    }
    if (FAILED(mouse->SetDataFormat(&c_dfDIMouse2)) ||
        FAILED(mouse->SetCooperativeLevel(nullptr, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE))) {
        LogWarn("InputManager: DirectInput8 mouse setup failed; falling back to cursor delta");
        mouse->Release();
        di->Release();
        if (SUCCEEDED(comHr)) CoUninitialize();
        return 0;
    }
    mouse->Acquire();
    self->diActive_.store(true, std::memory_order_release);

    DIMOUSESTATE2 st{};
    while (self->running_.load(std::memory_order_acquire)) {
        if (SUCCEEDED(mouse->GetDeviceState(sizeof(st), &st))) {
            // Only accumulate raw mouse motion while Kenshi window actually has foreground focus!
            if (self->focused_.load(std::memory_order_acquire)) {
                if (st.lX != 0) InterlockedAdd(&self->accumDx_, st.lX);
                if (st.lY != 0) InterlockedAdd(&self->accumDy_, st.lY);
                if (st.lZ != 0) InterlockedAdd(&self->accumWheel_, st.lZ);
            }
            Sleep(1);
        } else {
            if (FAILED(mouse->Acquire())) {
                Sleep(50); // Back off cleanly on device loss / unplug instead of 1kHz spin!
            }
        }
    }

    self->diActive_.store(false, std::memory_order_release);
    mouse->Unacquire();
    mouse->Release();
    di->Release();
    if (SUCCEEDED(comHr)) CoUninitialize();
    return 0;
}

void InputManager::SetOverlayInputState(bool anyModal, bool wantMouse, bool wantKeyboard, bool wantTextInput) {
    overlayModalOpen_.store(anyModal, std::memory_order_release);
    overlayWantMouse_.store(wantMouse, std::memory_order_release);
    overlayWantKeyboard_.store(wantKeyboard, std::memory_order_release);
    overlayWantTextInput_.store(wantTextInput, std::memory_order_release);
}

void InputManager::ApplyCursorState(bool wantCapture) {
    HWND h = hwnd_.load(std::memory_order_acquire);
    bool foc = focused_.load(std::memory_order_acquire);
    bool effectiveCapture = wantCapture && (h != nullptr) && foc;
    captured_.store(effectiveCapture, std::memory_order_release);

    if (effectiveCapture) {
        RECT rc{};
        if (GetClientRect(h, &rc)) {
            POINT tl{rc.left, rc.top}, br{rc.right, rc.bottom};
            ClientToScreen(h, &tl);
            ClientToScreen(h, &br);
            RECT clip{tl.x, tl.y, br.x, br.y};
            ClipCursor(&clip);
            lastClipRect_ = clip;
            hasClipRect_ = true;
        }
        if (!cursorHidden_) {
            ShowCursor(FALSE);
            cursorHidden_ = true;
        }
    } else {
        ClipCursor(nullptr);
        hasClipRect_ = false;
        lastClipRect_ = {0, 0, 0, 0};
        if (cursorHidden_) {
            ShowCursor(TRUE);
            cursorHidden_ = false;
        }
    }
}

void InputManager::PollFrame() {
    std::memcpy(prevKeys_, currKeys_, sizeof(currKeys_));
    HWND h = hwnd_.load(std::memory_order_acquire);
    HWND fg = GetForegroundWindow();
    bool focused = (!h || fg == h);
    focused_.store(focused, std::memory_order_release);

    // Handle Alt-Tab / focus-loss and focus-return cleanly so cursor is NEVER trapped in background!
    if (!focused && prevFocused_) {
        InterlockedExchange(&accumDx_, 0);
        InterlockedExchange(&accumDy_, 0);
        InterlockedExchange(&accumWheel_, 0);
        ApplyCursorState(false);
    } else if (focused && !prevFocused_) {
        InterlockedExchange(&accumDx_, 0);
        InterlockedExchange(&accumDy_, 0);
        InterlockedExchange(&accumWheel_, 0);
    }
    prevFocused_ = focused;

    for (int vk = 0; vk < 256; ++vk) {
        currKeys_[vk] = focused && ((GetAsyncKeyState(vk) & 0x8000) != 0);
    }

    // Keep cursor centered & ClipCursor rect synchronized when captured in First-Person mode
    // (also refreshes ClipCursor on window move/resize or after transient WM_KILLFOCUS release!)
    if (captured_.load(std::memory_order_acquire) && h && focused) {
        RECT rc{};
        if (GetClientRect(h, &rc)) {
            POINT tl{rc.left, rc.top}, br{rc.right, rc.bottom};
            ClientToScreen(h, &tl);
            ClientToScreen(h, &br);
            RECT clip{tl.x, tl.y, br.x, br.y};
            RECT curClip{};
            bool osClipDiffers = GetClipCursor(&curClip) && !EqualRect(&curClip, &clip);
            if (!hasClipRect_ || !EqualRect(&clip, &lastClipRect_) || osClipDiffers) {
                ClipCursor(&clip);
                lastClipRect_ = clip;
                hasClipRect_ = true;
            }
            POINT center{ (tl.x + br.x) / 2, (tl.y + br.y) / 2 };
            if (!diActive_.load(std::memory_order_acquire)) {
                POINT cur{};
                if (GetCursorPos(&cur)) {
                    InterlockedAdd(&accumDx_, cur.x - center.x);
                    InterlockedAdd(&accumDy_, cur.y - center.y);
                }
            }
            SetCursorPos(center.x, center.y);
        }
    }
}

void InputManager::ConsumeMouseDelta(float& outDx, float& outDy) {
    long dx = InterlockedExchange(&accumDx_, 0);
    long dy = InterlockedExchange(&accumDy_, 0);
    if (!focused_.load(std::memory_order_acquire)) {
        outDx = 0.0f;
        outDy = 0.0f;
        return;
    }
    outDx = static_cast<float>(dx);
    outDy = static_cast<float>(dy);
}

void InputManager::OnWin32MouseWheel(int wheelDelta) {
    // Only accumulate Win32 WM_MOUSEWHEEL when DirectInput8 thread isn't already capturing st.lZ
    if (wheelDelta != 0 && !diActive_.load(std::memory_order_acquire) &&
        focused_.load(std::memory_order_acquire)) {
        InterlockedAdd(&accumWheel_, static_cast<long>(wheelDelta));
    }
}

float InputManager::ConsumeMouseWheelNotches() {
    long dz = InterlockedExchange(&accumWheel_, 0);
    if (!focused_.load(std::memory_order_acquire) || dz == 0) return 0.0f;
    return static_cast<float>(dz) / 120.0f;
}

bool InputManager::IsKeyDown(int vk) const {
    return (vk >= 0 && vk < 256) ? currKeys_[vk] : false;
}

bool InputManager::WasKeyPressed(int vk) const {
    return (vk >= 0 && vk < 256) ? (currKeys_[vk] && !prevKeys_[vk]) : false;
}

bool InputManager::IsMouseLeftDown() const { return IsKeyDown(VK_LBUTTON); }
bool InputManager::WasMouseLeftPressed() const { return WasKeyPressed(VK_LBUTTON); }
bool InputManager::IsMouseRightDown() const { return IsKeyDown(VK_RBUTTON); }
bool InputManager::WasMouseRightPressed() const { return WasKeyPressed(VK_RBUTTON); }

void InputManager::SetCursorCaptured(bool captured) {
    bool foc = focused_.load(std::memory_order_acquire);
    HWND h = hwnd_.load(std::memory_order_acquire);
    bool wantEffective = captured && (h != nullptr) && foc;
    if (captured_.load(std::memory_order_acquire) == wantEffective &&
        cursorHidden_ == wantEffective) {
        return;
    }
    ApplyCursorState(captured);
}

} // namespace bfp
