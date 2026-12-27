#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>

namespace bfp {

class InputManager {
public:
    bool Init(HWND hwnd);
    void Shutdown();

    // Called once per game frame on main thread
    void PollFrame();

    // Raw mouse delta accumulated at ~1kHz since last ConsumeMouseDelta
    void ConsumeMouseDelta(float& outDx, float& outDy);
    // Scroll wheel notches (+ = scroll up / zoom in, - = scroll down / zoom out)
    float ConsumeMouseWheelNotches();
    void  OnWin32MouseWheel(int wheelDelta);

    // Key & mouse queries
    bool IsKeyDown(int vk) const;
    bool WasKeyPressed(int vk) const;
    bool IsMouseLeftDown() const;
    bool WasMouseLeftPressed() const;
    bool IsMouseRightDown() const;
    bool WasMouseRightPressed() const;

    // Cursor capture for First-Person mode
    void SetCursorCaptured(bool captured);
    bool IsCursorCaptured() const { return captured_.load(std::memory_order_acquire); }
    bool IsWindowFocused() const { return focused_.load(std::memory_order_acquire); }

    // Thread-safe ImGui overlay input state published by D3D11 Present thread
    void SetOverlayInputState(bool anyModal, bool wantMouse, bool wantKeyboard, bool wantTextInput);
    bool IsAnyOverlayModalOpen() const { return overlayModalOpen_.load(std::memory_order_acquire); }
    bool DoesOverlayWantMouse() const { return overlayWantMouse_.load(std::memory_order_acquire); }
    bool DoesOverlayWantKeyboard() const { return overlayWantKeyboard_.load(std::memory_order_acquire); }
    bool DoesOverlayWantTextInput() const { return overlayWantTextInput_.load(std::memory_order_acquire); }

    HWND GetWindow() const { return hwnd_.load(std::memory_order_acquire); }
    void SetWindow(HWND hwnd);

private:
    void ApplyCursorState(bool wantCapture);

    std::atomic<HWND> hwnd_{nullptr};
    std::atomic<bool> captured_{false};
    std::atomic<bool> focused_{true};
    std::atomic<bool> overlayModalOpen_{false};
    std::atomic<bool> overlayWantMouse_{false};
    std::atomic<bool> overlayWantKeyboard_{false};
    std::atomic<bool> overlayWantTextInput_{false};
    bool cursorHidden_ = false;
    bool prevFocused_ = true;
    RECT lastClipRect_{0, 0, 0, 0};
    bool hasClipRect_ = false;
    bool prevKeys_[256] = {};
    bool currKeys_[256] = {};

    // DirectInput8 polling thread for smooth, framerate-independent mouse look
    HANDLE thread_ = nullptr;
    std::atomic<bool> running_{false};
    std::atomic<bool> diActive_{false};
    volatile long accumDx_ = 0;
    volatile long accumDy_ = 0;
    volatile long accumWheel_ = 0;

    static DWORD WINAPI MouseThreadProc(LPVOID param);
};

InputManager& GetInput();

} // namespace bfp
