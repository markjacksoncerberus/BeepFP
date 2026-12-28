#include "overlay/d3d11_overlay.h"
#include "core/config.h"
#include "core/log.h"
#include "combat/manual_combat.h"
#include "camera/fp_camera.h"
#include "rpg/fp_interact.h"
#include "rpg/fp_inventory.h"
#include "rpg/fp_notifications.h"
#include "rpg/fp_hud.h"
#include "rpg/weapon_mods.h"
#include "rpg/dev_range.h"
#include "rpg/quest_engine.h"
#include "rpg/quest_ui.h"
#include "input/input_manager.h"
#include "engine/kenshi_api.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <MinHook.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <atomic>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <string>
#include <mutex>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace bfp {

namespace {

using FnPresent = HRESULT (WINAPI*)(IDXGISwapChain*, UINT, UINT);
using FnResizeBuffers = HRESULT (WINAPI*)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);

FnPresent       g_origPresent = nullptr;
FnResizeBuffers g_origResize = nullptr;
void*           g_presentTarget = nullptr;
void*           g_resizeTarget = nullptr;

ID3D11Device*           g_device = nullptr;
ID3D11DeviceContext*    g_context = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
HWND                    g_hwnd = nullptr;
std::atomic<WNDPROC>    g_origWndProc{nullptr};
std::atomic<bool>       g_imguiReady{false};
std::mutex              g_shotMutex;
std::string             g_pendingShotPath;

void CaptureBackbufferToBMP(IDXGISwapChain* sc, const char* filename) {
    if (!sc || !g_device || !g_context) return;
    ID3D11Texture2D* backBuf = nullptr;
    if (FAILED(sc->GetBuffer(0, IID_PPV_ARGS(&backBuf))) || !backBuf) {
        LogError("[SHOT] Failed to get swapchain backbuffer");
        return;
    }

    D3D11_TEXTURE2D_DESC desc{};
    backBuf->GetDesc(&desc);

    D3D11_TEXTURE2D_DESC stDesc = desc;
    stDesc.Usage = D3D11_USAGE_STAGING;
    stDesc.BindFlags = 0;
    stDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stDesc.MiscFlags = 0;
    stDesc.SampleDesc.Count = 1;
    stDesc.SampleDesc.Quality = 0;

    ID3D11Texture2D* staging = nullptr;
    if (FAILED(g_device->CreateTexture2D(&stDesc, nullptr, &staging)) || !staging) {
        backBuf->Release();
        LogError("[SHOT] Failed to create staging texture (%ux%u fmt=%u)", desc.Width, desc.Height, (unsigned)desc.Format);
        return;
    }

    g_context->CopyResource(staging, backBuf);
    backBuf->Release();

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(g_context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
        const uint32_t w = desc.Width;
        const uint32_t h = desc.Height;
        const bool isBGRA = (desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM ||
                             desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
        const uint32_t rowStride = ((w * 3 + 3) & ~3u);
        const uint32_t imgSize = rowStride * h;

#pragma pack(push, 1)
        struct BmpHeader {
            uint16_t bfType = 0x4D42;
            uint32_t bfSize;
            uint16_t bfRes1 = 0;
            uint16_t bfRes2 = 0;
            uint32_t bfOffBits = 54;
            uint32_t biSize = 40;
            int32_t  biWidth;
            int32_t  biHeight;
            uint16_t biPlanes = 1;
            uint16_t biBitCount = 24;
            uint32_t biCompression = 0;
            uint32_t biSizeImage;
            int32_t  biXPels = 2835;
            int32_t  biYPels = 2835;
            uint32_t biClrUsed = 0;
            uint32_t biClrImp = 0;
        };
#pragma pack(pop)

        BmpHeader hdr{};
        hdr.bfSize = 54 + imgSize;
        hdr.biWidth = static_cast<int32_t>(w);
        hdr.biHeight = -static_cast<int32_t>(h); // top-down BMP
        hdr.biSizeImage = imgSize;

        std::vector<uint8_t> rowBuf(rowStride, 0);
        FILE* f = std::fopen(filename, "wb");
        if (f) {
            std::fwrite(&hdr, sizeof(hdr), 1, f);
            const auto* srcBase = reinterpret_cast<const uint8_t*>(mapped.pData);
            for (uint32_t y = 0; y < h; ++y) {
                const uint8_t* src = srcBase + y * mapped.RowPitch;
                for (uint32_t x = 0; x < w; ++x) {
                    uint8_t c0 = src[x * 4 + 0];
                    uint8_t c1 = src[x * 4 + 1];
                    uint8_t c2 = src[x * 4 + 2];
                    if (isBGRA) {
                        rowBuf[x * 3 + 0] = c0;
                        rowBuf[x * 3 + 1] = c1;
                        rowBuf[x * 3 + 2] = c2;
                    } else {
                        rowBuf[x * 3 + 0] = c2;
                        rowBuf[x * 3 + 1] = c1;
                        rowBuf[x * 3 + 2] = c0;
                    }
                }
                std::fwrite(rowBuf.data(), 1, rowStride, f);
            }
            std::fclose(f);
            LogInfo("[SHOT] Captured D3D11 screenshot %ux%u (fmt=%u) -> %s", w, h, (unsigned)desc.Format, filename);
        } else {
            LogError("[SHOT] Failed to open %s for writing", filename);
        }
        g_context->Unmap(staging, 0);
    }
    staging->Release();
}

void ReleaseRTV() {
    if (g_context) {
        g_context->OMSetRenderTargets(0, nullptr, nullptr);
    }
    if (g_rtv) {
        g_rtv->Release();
        g_rtv = nullptr;
    }
}

void CreateRTV(IDXGISwapChain* sc) {
    ReleaseRTV();
    if (!sc || !g_device) return;
    ID3D11Texture2D* backBuf = nullptr;
    if (SUCCEEDED(sc->GetBuffer(0, IID_PPV_ARGS(&backBuf))) && backBuf) {
        g_device->CreateRenderTargetView(backBuf, nullptr, &g_rtv);
        backBuf->Release();
    }
}

static IDXGISwapChain* g_mainSwapChain = nullptr;
static std::mutex      g_overlayMutex;
static std::atomic<bool> g_overlayShuttingDown{false};

LRESULT CALLBACK HookedWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    WNDPROC orig = g_origWndProc.load(std::memory_order_acquire);

    if (msg == WM_KILLFOCUS) {
        ClipCursor(nullptr);
    }

    bool inDlg       = GetFPCamera().IsEnabled() && GetFPInteract().IsInDialogue();
    bool inQuestDlg  = GetQuestEngine().IsDialogueOpen();
    bool inJournal   = GetQuestEngine().IsJournalOpen();
    bool inWorkbench = GetWeaponMods().IsWorkbenchOpen();
    bool overlayInteractive = GetConfig().showOverlayMenu || GetFPInventory().IsOpen() ||
                              inDlg || inQuestDlg || inJournal || inWorkbench;

    // Capture mouse wheel for seamless 1st <-> 3rd person zoom while in Action Cam (swallow so RTS zoom doesn't fight!)
    if (msg == WM_MOUSEWHEEL && !overlayInteractive && GetFPCamera().IsEnabled() && GetInput().IsCursorCaptured()) {
        GetInput().OnWin32MouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
        return TRUE;
    }

    if (g_imguiReady.load(std::memory_order_acquire) && !g_overlayShuttingDown.load(std::memory_order_acquire)) {
        // Always forward release / focus-loss messages so ImGui never gets keys/buttons stuck down!
        // Also forward LMB press/release when cursor is unlocked so paused clickable Squad Bar works!
        bool cursorUnlocked = !GetInput().IsCursorCaptured();
        bool alwaysForward = (msg == WM_KILLFOCUS || msg == WM_LBUTTONUP || msg == WM_RBUTTONUP ||
                              msg == WM_MBUTTONUP || msg == WM_KEYUP || msg == WM_SYSKEYUP) ||
                             (cursorUnlocked && (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP));
        if (overlayInteractive || alwaysForward) {
            ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam);
            if (overlayInteractive && ImGui::GetCurrentContext()) {
                ImGuiIO& io = ImGui::GetIO();
                bool isMouseMsg = (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST);
                bool isKeyMsg   = (msg >= WM_KEYFIRST && msg <= WM_KEYLAST);
                if ((isMouseMsg && io.WantCaptureMouse) || (isKeyMsg && io.WantCaptureKeyboard)) {
                    return TRUE; // Prevent clicking through ImGui onto invisible alpha=0 vanilla dialogue/world!
                }
                // While our FP Dialogue or Quest Dialogue modal is open, prevent stray clicks from
                // hitting invisible alpha=0 vanilla MyGUI widgets or issuing RTS move orders!
                if (((inDlg && GetFPInteract().GetHideVanillaDialogue()) || inQuestDlg) &&
                    (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP ||
                     msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP)) {
                    return TRUE;
                }
            }
        }
    }
    return orig ? CallWindowProcA(orig, hWnd, msg, wParam, lParam)
                : DefWindowProcA(hWnd, msg, wParam, lParam);
}

// Draws a crisp Kenshi-native weathered bone-white / charcoal-iron pointer arrow strictly on top
// of ImGui overlays so the mouse cursor NEVER disappears behind D3D11 overlay panels!
void DrawKenshiNativeCursor(ImDrawList* dl, const ImVec2& p) {
    if (!dl) return;
    // Matches Kenshi_UI.png top-left native arrow silhouette (point hotspot at p)
    const ImVec2 tip  = p;
    const ImVec2 left (p.x + 0.0f,  p.y + 18.0f);
    const ImVec2 notch(p.x + 5.0f,  p.y + 13.5f);
    const ImVec2 stem1(p.x + 8.5f,  p.y + 20.5f);
    const ImVec2 stem2(p.x + 11.2f, p.y + 19.2f);
    const ImVec2 inner(p.x + 7.8f,  p.y + 12.2f);
    const ImVec2 right(p.x + 13.5f, p.y + 12.0f);

    // Subtle dark drop shadow
    const ImVec2 sh(1.5f, 1.5f);
    ImVec2 shBody[3]  = {ImVec2(tip.x+sh.x, tip.y+sh.y), ImVec2(left.x+sh.x, left.y+sh.y), ImVec2(notch.x+sh.x, notch.y+sh.y)};
    ImVec2 shWing[3]  = {ImVec2(tip.x+sh.x, tip.y+sh.y), ImVec2(notch.x+sh.x, notch.y+sh.y), ImVec2(right.x+sh.x, right.y+sh.y)};
    dl->AddTriangleFilled(shBody[0], shBody[1], shBody[2], IM_COL32(0, 0, 0, 145));
    dl->AddTriangleFilled(shWing[0], shWing[1], shWing[2], IM_COL32(0, 0, 0, 145));

    // Main weathered parchment-white arrow body (split slightly shaded like Kenshi's native bevel!)
    dl->AddTriangleFilled(tip, left,  notch, IM_COL32(228, 222, 208, 255));
    dl->AddTriangleFilled(tip, notch, right, IM_COL32(198, 190, 174, 255));
    dl->AddQuadFilled(notch, stem1, stem2, inner, IM_COL32(204, 196, 180, 255));

    // Crisp charcoal-iron outer outline
    ImVec2 outline[7] = {tip, left, notch, stem1, stem2, inner, right};
    dl->AddPolyline(outline, 7, IM_COL32(18, 15, 13, 255), 1.65f, ImDrawFlags_Closed);
    dl->AddLine(tip, notch, IM_COL32(138, 128, 112, 180), 1.0f);
}

ImU32 HealthColor(float hp, float maxHp, bool highlighted) {
    if (highlighted) return IM_COL32(0, 235, 255, 255);
    float frac = (maxHp > 1.0f) ? (hp / maxHp) : 1.0f;
    if (frac <= 0.0f) return IM_COL32(140, 140, 140, 200);
    if (frac < 0.35f) return IM_COL32(255, 65, 65, 220);
    if (frac < 0.70f) return IM_COL32(255, 200, 50, 210);
    return IM_COL32(80, 240, 110, 190);
}

void DrawLimbHitboxes3D(ImDrawList* dl, const CombatRenderSnapshot& snap, float sw, float sh) {
    if (!snap.viewProjValid) return;

    for (const auto& set : snap.hitboxes) {
        for (const auto& limb : set.limbs) {
            float ax, ay, bx, by;
            if (!snap.viewProj.ProjectPoint(limb.capsule.a, sw, sh, ax, ay)) continue;
            if (!snap.viewProj.ProjectPoint(limb.capsule.b, sw, sh, bx, by)) continue;

            bool isAimed = snap.aimedLimb.valid &&
                           snap.aimedLimb.character == set.character &&
                           snap.aimedLimb.healthPart == limb.healthPartPtr;

            ImU32 col = set.isFriendly ? IM_COL32(80, 160, 255, 110)
                                       : HealthColor(limb.health, limb.maxHealth, isAimed);
            float thickness = isAimed ? 3.5f : 1.8f;

            dl->AddLine(ImVec2(ax, ay), ImVec2(bx, by), col, thickness);
            dl->AddCircle(ImVec2(ax, ay), isAimed ? 6.0f : 3.0f, col, 10, 1.4f);
            dl->AddCircle(ImVec2(bx, by), isAimed ? 6.0f : 3.0f, col, 10, 1.4f);
        }

        // Enemy weapon segment (yellow)
        if (set.hasWeaponCapsule && !set.isFriendly) {
            float hx, hy, tx, ty;
            if (snap.viewProj.ProjectPoint(set.weaponCapsule.a, sw, sh, hx, hy) &&
                snap.viewProj.ProjectPoint(set.weaponCapsule.b, sw, sh, tx, ty)) {
                dl->AddLine(ImVec2(hx, hy), ImVec2(tx, ty), IM_COL32(255, 230, 80, 200), 2.0f);
            }
        }
    }
}

void DrawBladeTrail3D(ImDrawList* dl, const CombatRenderSnapshot& snap, float sw, float sh) {
    if (!snap.viewProjValid || snap.bladeTrail.size() < 2) return;

    for (size_t i = 1; i < snap.bladeTrail.size(); ++i) {
        const auto& p0 = snap.bladeTrail[i - 1];
        const auto& p1 = snap.bladeTrail[i];

        float h0x, h0y, t0x, t0y, h1x, h1y, t1x, t1y;
        if (!snap.viewProj.ProjectPoint(p0.hilt, sw, sh, h0x, h0y)) continue;
        if (!snap.viewProj.ProjectPoint(p0.tip,  sw, sh, t0x, t0y)) continue;
        if (!snap.viewProj.ProjectPoint(p1.hilt, sw, sh, h1x, h1y)) continue;
        if (!snap.viewProj.ProjectPoint(p1.tip,  sw, sh, t1x, t1y)) continue;

        float fade = std::clamp(1.0f - (p1.ageSec / 0.35f), 0.0f, 1.0f);
        int alpha = static_cast<int>(fade * (p1.activeSwing ? 210.0f : 70.0f));
        ImU32 fillCol = p1.activeSwing ? IM_COL32(255, 90, 30, alpha / 2) : IM_COL32(60, 200, 255, alpha / 3);
        ImU32 edgeCol = p1.activeSwing ? IM_COL32(255, 190, 60, alpha) : IM_COL32(100, 230, 255, alpha);

        dl->AddQuadFilled(ImVec2(h0x, h0y), ImVec2(t0x, t0y), ImVec2(t1x, t1y), ImVec2(h1x, h1y), fillCol);
        dl->AddLine(ImVec2(t0x, t0y), ImVec2(t1x, t1y), edgeCol, p1.activeSwing ? 2.5f : 1.2f);
    }
}

void DrawCrosshairAndHUD(ImDrawList* dl, const CombatRenderSnapshot& snap, float sw, float sh) {
    auto& cfg = GetConfig();
    float cx = sw * 0.5f;
    float cy = sh * 0.5f;

    if (cfg.drawCrosshair && snap.fpEnabled) {
        if (snap.crossbowEquipped) {
            float ads = std::clamp(snap.crossbowAdsBlend, 0.0f, 1.0f);
            WeaponModStats xbowMods = GetWeaponMods().GetActiveWeaponStats();
            float camFovRad = std::clamp(snap.camFovDeg, 8.5f, 125.0f) * DEG2RAD;
            float tanHalfFov = std::max(0.05f, std::tan(camFovRad * 0.5f));
            float focalPx = (sh * 0.5f) / tanHalfFov;
            float swayX = std::clamp(std::tan(snap.aimSwayYawRad) * focalPx, -sw * 0.15f, sw * 0.15f);
            float swayY = std::clamp(-std::tan(snap.aimSwayPitchRad) * focalPx, -sh * 0.15f, sh * 0.15f);
            float rx = cx + swayX;
            float ry = cy + swayY;

            // Subtle cinematic ADS peripheral focus vignette when zoomed in on Iron Sights!
            if (ads > 0.05f) {
                int va = static_cast<int>(ads * 78.0f);
                ImU32 vEdge = IM_COL32(6, 7, 10, va);
                ImU32 vZero = IM_COL32(6, 7, 10, 0);
                float edgeW = sw * 0.14f;
                float edgeH = sh * 0.14f;
                dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(edgeW, sh), vEdge, vZero, vZero, vEdge);
                dl->AddRectFilledMultiColor(ImVec2(sw - edgeW, 0), ImVec2(sw, sh), vZero, vEdge, vEdge, vZero);
                dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw, edgeH), vEdge, vEdge, vZero, vZero);
                dl->AddRectFilledMultiColor(ImVec2(0, sh - edgeH), ImVec2(sw, sh), vZero, vZero, vEdge, vEdge);
            }

            // Dynamic bloom 4-tick reticle projected directly from angular bloom & live camera FOV!
            float tickAlpha = std::clamp(1.0f - ads * 1.15f, 0.0f, 1.0f);
            int ta = static_cast<int>(tickAlpha * 225.0f);
            ImU32 tickCol = snap.aimedLimb.valid ? IM_COL32(255, 72, 72, ta)
                          : snap.crossbowLoaded  ? IM_COL32(245, 240, 225, ta)
                                                 : IM_COL32(255, 195, 85, ta);
            if (ta > 10) {
                float gap = (snap.crossbowBloomRad > 1e-4f)
                    ? std::clamp((std::tan(snap.crossbowBloomRad) / tanHalfFov) * (sh * 0.5f), 3.0f, 85.0f)
                    : (snap.crossbowLoaded ? (7.0f - 3.0f * ads) : 12.0f);
                float len = 9.0f;
                dl->AddLine(ImVec2(rx - gap - len, ry), ImVec2(rx - gap, ry), tickCol, 2.0f);
                dl->AddLine(ImVec2(rx + gap, ry), ImVec2(rx + gap + len, ry), tickCol, 2.0f);
                dl->AddLine(ImVec2(rx, ry - gap - len), ImVec2(rx, ry - gap), tickCol, 2.0f);
                dl->AddLine(ImVec2(rx, ry + gap), ImVec2(rx, ry + gap + len), tickCol, 2.0f);
            }

            // Whisper-clean center pinpoint sight dot (suppressed when an optical scope/reflex is active in ADS!)
            bool suppressPinpointDot = (xbowMods.optic != OPTIC_IRON && ads > 0.35f);
            if (!suppressPinpointDot) {
                ImU32 dotCol = snap.aimedLimb.valid ? IM_COL32(255, 70, 70, 245)
                             : (ads > 0.4f)         ? IM_COL32(120, 245, 255, 215)
                                                    : IM_COL32(250, 245, 230, 210);
                dl->AddCircleFilled(ImVec2(rx, ry), (ads > 0.5f) ? 1.6f : 1.9f, dotCol);
            }

            // Sleek radial circular reload progress ring around center when cranking bowstring!
            if (snap.crossbowReloading) {
                float frac = std::clamp(snap.crossbowReloadFrac, 0.0f, 1.0f);
                constexpr float kRingR = 16.0f;
                dl->AddCircle(ImVec2(cx, cy), kRingR, IM_COL32(15, 16, 20, 175), 32, 3.0f);
                if (frac > 0.01f) {
                    dl->PathClear();
                    dl->PathArcTo(ImVec2(cx, cy), kRingR, -PI * 0.5f, -PI * 0.5f + 2.0f * PI * frac, 32);
                    dl->PathStroke(IM_COL32(255, 208, 78, 240), 2.8f, 0);
                }
                char rbuf[32];
                std::snprintf(rbuf, sizeof(rbuf), "RELOADING %d%%", static_cast<int>(frac * 100.0f));
                ImVec2 rsz = ImGui::CalcTextSize(rbuf);
                dl->AddText(ImVec2(cx - rsz.x * 0.5f, cy + 24.0f), IM_COL32(255, 222, 115, 240), rbuf);
            } else if (!snap.crossbowLoaded && !snap.crossbowHasAmmo) {
                const char* noBolt = "[OUT OF BOLTS]";
                ImVec2 nsz = ImGui::CalcTextSize(noBolt);
                dl->AddText(ImVec2(cx - nsz.x * 0.5f, cy + 22.0f), IM_COL32(255, 85, 85, 245), noBolt);
            } else if (ads > 0.55f) {
                const char* opticLbl = (xbowMods.opticName && *xbowMods.opticName) ? xbowMods.opticName : "Iron Sights";
                char aimBuf[72];
                if (snap.aimedLimb.valid) {
                    std::snprintf(aimBuf, sizeof(aimBuf), "%s  %.0fm", opticLbl, snap.aimedLimb.distance * 0.1f);
                } else {
                    std::snprintf(aimBuf, sizeof(aimBuf), "%s", opticLbl);
                }
                ImVec2 asz = ImGui::CalcTextSize(aimBuf);
                dl->AddText(ImVec2(cx - asz.x * 0.5f, cy + 22.0f), IM_COL32(130, 238, 255, 215), aimBuf);
            }
        } else {
            ImU32 xcol = snap.aimedLimb.valid ? IM_COL32(255, 70, 70, 240)
                       : snap.blocking        ? IM_COL32(70, 220, 255, 240)
                                              : IM_COL32(240, 240, 240, 200);
            float gap = snap.swingActive ? 9.0f : 5.0f;
            float len = 7.0f;
            dl->AddLine(ImVec2(cx - gap - len, cy), ImVec2(cx - gap, cy), xcol, 2.0f);
            dl->AddLine(ImVec2(cx + gap, cy), ImVec2(cx + gap + len, cy), xcol, 2.0f);
            dl->AddLine(ImVec2(cx, cy - gap - len), ImVec2(cx, cy - gap), xcol, 2.0f);
            dl->AddLine(ImVec2(cx, cy + gap), ImVec2(cx, cy + gap + len), xcol, 2.0f);
            dl->AddCircleFilled(ImVec2(cx, cy), 1.8f, xcol);

            if (snap.blocking) {
                const char* lbl = snap.parryReady ? "[PARRY WINDOW]" : "[GUARDING]";
                ImU32 bcol = snap.parryReady ? IM_COL32(0, 245, 255, 255) : IM_COL32(255, 220, 90, 220);
                dl->AddText(ImVec2(cx - 45.0f, cy + 20.0f), bcol, lbl);
            } else if (snap.heavyChargeFrac > 0.02f) {
                float ch = std::clamp(snap.heavyChargeFrac, 0.0f, 1.0f);
                constexpr float kRingR = 16.0f;
                ImU32 acol = (ch >= 0.95f) ? IM_COL32(255, 130, 52, 250) : IM_COL32(255, 210, 78, 240);
                dl->AddCircle(ImVec2(cx, cy), kRingR, IM_COL32(14, 14, 16, 165), 32, 3.0f);
                dl->PathClear();
                dl->PathArcTo(ImVec2(cx, cy), kRingR, -PI * 0.5f, -PI * 0.5f + 2.0f * PI * ch, 32);
                dl->PathStroke(acol, 2.8f, 0);
                if (snap.heavyChargeReady) {
                    const char* lbl = (ch >= 0.95f) ? "[MAX HEAVY!]" : "[HEAVY]";
                    ImVec2 lsz = ImGui::CalcTextSize(lbl);
                    dl->AddText(ImVec2(cx - lsz.x * 0.5f, cy + 22.0f), acol, lbl);
                }
            }
        }

        // Crisp 4-tick X Hit Marker at screen center (gold/white body hit, crimson double-X headshot + -XX [LIMB])
        if (snap.hitMarkerTimer > 0.0f) {
            const bool isHs = snap.hitMarkerHeadshot;
            const float maxDur = isHs ? 0.34f : 0.24f;
            const float frac = std::clamp(snap.hitMarkerTimer / maxDur, 0.0f, 1.0f);
            const int alpha = static_cast<int>(std::clamp(frac * 2.4f, 0.0f, 1.0f) * 255.0f);
            const float pop = (1.0f - frac) * 4.0f;
            const float d = 0.70710678f;

            auto drawDiagX = [&](float rIn, float rOut, ImU32 col, float thick) {
                const float sgn[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
                for (int k = 0; k < 4; ++k) {
                    ImVec2 p0(cx + sgn[k][0] * d * rIn,  cy + sgn[k][1] * d * rIn);
                    ImVec2 p1(cx + sgn[k][0] * d * rOut, cy + sgn[k][1] * d * rOut);
                    dl->AddLine(p0, p1, IM_COL32(0, 0, 0, (alpha * 2) / 3), thick + 1.8f);
                    dl->AddLine(p0, p1, col, thick);
                }
            };

            if (isHs) {
                drawDiagX(6.0f + pop, 15.5f + pop, IM_COL32(255, 52, 48, alpha), 2.5f);
                drawDiagX(11.5f + pop * 1.35f, 20.5f + pop * 1.35f, IM_COL32(255, 132, 72, alpha), 1.6f);
            } else {
                drawDiagX(5.5f + pop, 13.5f + pop, IM_COL32(255, 240, 184, alpha), 2.1f);
            }

            char hmBuf[64];
            const char* lName = !snap.hitMarkerLimb.empty() ? snap.hitMarkerLimb.c_str() : "BODY";
            if (snap.hitMarkerDamage >= 0.5f) {
                std::snprintf(hmBuf, sizeof(hmBuf), "-%.0f [%s]", snap.hitMarkerDamage, lName);
            } else {
                std::snprintf(hmBuf, sizeof(hmBuf), "[%s]", lName);
            }
            ImU32 txtCol = isHs ? IM_COL32(255, 86, 74, alpha) : IM_COL32(255, 236, 172, alpha);
            float rise = (1.0f - frac) * 10.0f;
            dl->AddText(ImVec2(cx + 19.0f, cy - 15.0f - rise), IM_COL32(0, 0, 0, (alpha * 2) / 3), hmBuf);
            dl->AddText(ImVec2(cx + 18.0f, cy - 16.0f - rise), txtCol, hmBuf);
        }
    }

    if (cfg.drawLimbHud && snap.targetCard.valid) {
        const auto& tc = snap.targetCard;
        const float cardW = 214.0f;
        const float cardH = 88.0f;
        const bool duelActive = GetQuestEngine().CaptureHudSnapshot().duel.active;
        const float minTopY   = duelActive ? 158.0f : 62.0f;
        const float maxAboveY = std::max(minTopY, cy - cardH - 36.0f);
        float targetX = cx - cardW * 0.5f;
        float targetY = minTopY;
        if (snap.viewProjValid && tc.anchorWorldPos.IsFinite() && tc.distance > 6.0f) {
            float sx = 0.0f, sy = 0.0f;
            if (snap.viewProj.ProjectPoint(tc.anchorWorldPos, sw, sh, sx, sy) &&
                sx > -cardW && sx < sw + cardW && sy > -240.0f && sy < sh + 80.0f) {
                targetX = sx - cardW * 0.5f;
                targetY = sy - cardH - 10.0f;
            }
        }
        targetX = std::clamp(targetX, 16.0f, std::max(16.0f, sw - cardW - 16.0f));
        targetY = std::clamp(targetY, minTopY, maxAboveY);

        static void* s_fbLastChar = nullptr;
        static float s_fbSmoothX  = 0.0f;
        static float s_fbSmoothY  = 0.0f;
        if (s_fbLastChar != tc.character) {
            s_fbLastChar = tc.character;
            s_fbSmoothX  = targetX;
            s_fbSmoothY  = targetY;
        } else {
            if (std::fabs(targetX - s_fbSmoothX) > 2.0f) s_fbSmoothX += (targetX - s_fbSmoothX) * 0.18f;
            if (std::fabs(targetY - s_fbSmoothY) > 2.0f) s_fbSmoothY += (targetY - s_fbSmoothY) * 0.18f;
        }
        float bx = std::floor(s_fbSmoothX);
        float by = std::floor(s_fbSmoothY);
        dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + cardW, by + cardH), IM_COL32(12, 14, 18, 200), 4.0f);
        dl->AddRect(ImVec2(bx, by), ImVec2(bx + cardW, by + cardH), IM_COL32(170, 142, 92, 180), 4.0f, 1.0f);

        char hdr[96];
        std::snprintf(hdr, sizeof(hdr), "%s  (%.0fm)", tc.charName.c_str(), tc.distance * 0.1f);
        dl->AddText(ImVec2(bx + 8.0f, by + 4.0f), IM_COL32(255, 245, 230, 255), hdr);

        auto drawRow = [&](int slot, float rx, float ry, float colW) {
            const auto& lb = tc.limbs[slot];
            bool aimed = (tc.aimedLimbIdx == slot);
            dl->AddText(ImVec2(rx, ry), aimed ? IM_COL32(255, 215, 95, 255) : IM_COL32(215, 205, 190, 230), lb.shortLabel);
            float frac = lb.present ? std::clamp(lb.health / std::max(1.0f, lb.maxHealth), 0.0f, 1.0f) : 0.0f;
            float x0 = rx + 22.0f;
            float x1 = rx + colW - 24.0f;
            dl->AddRectFilled(ImVec2(x0, ry + 3.0f), ImVec2(x1, ry + 10.0f), IM_COL32(40, 42, 46, 220), 2.0f);
            dl->AddRectFilled(ImVec2(x0, ry + 3.0f), ImVec2(x0 + (x1 - x0) * (lb.severed ? 0.0f : frac), ry + 10.0f),
                              HealthColor(lb.health, lb.maxHealth, false), 2.0f);
            if (aimed) dl->AddRect(ImVec2(x0, ry + 3.0f), ImVec2(x1, ry + 10.0f), IM_COL32(255, 215, 95, 235), 2.0f, 1.0f);
            char val[12];
            std::snprintf(val, sizeof(val), lb.severed ? "X" : "%.0f", lb.health);
            dl->AddText(ImVec2(x1 + 3.0f, ry), IM_COL32(235, 235, 235, 230), val);
        };
        const float colW = 95.0f;
        const float lx = bx + 8.0f;
        const float rx = lx + colW + 8.0f;
        const float y0 = by + 24.0f;
        const float step = 14.5f;
        drawRow(0, lx, y0 + step * 0.0f, colW);
        drawRow(1, lx, y0 + step * 1.0f, colW);
        drawRow(2, lx, y0 + step * 2.0f, colW);
        drawRow(3, rx, y0 + step * 0.0f, colW);
        drawRow(4, rx, y0 + step * 1.0f, colW);
        drawRow(5, rx, y0 + step * 2.0f, colW);
        drawRow(6, rx, y0 + step * 3.0f, colW);
    }

    // Playing Dead / Unconscious recovery banner in Action Cam (so player always knows when they can stand up!)
    if (snap.fpEnabled && (snap.playerPlayingDead || snap.playerUnconscious)) {
        char stateBuf[96];
        ImU32 colTxt;
        if (snap.playerPlayingDead) {
            std::snprintf(stateBuf, sizeof(stateBuf), "PLAYING DEAD  —  Press [SPACE] or [W/A/S/D] to Stand Up");
            colTxt = IM_COL32(255, 218, 102, 248);
        } else if (snap.playerKoTimerSec > 0.5f) {
            std::snprintf(stateBuf, sizeof(stateBuf), "UNCONSCIOUS  (%.0fs)", snap.playerKoTimerSec);
            colTxt = IM_COL32(255, 118, 96, 245);
        } else {
            std::snprintf(stateBuf, sizeof(stateBuf), "UNCONSCIOUS — Recovering...");
            colTxt = IM_COL32(255, 165, 110, 240);
        }
        ImVec2 ssz = ImGui::CalcTextSize(stateBuf);
        float px = cx - ssz.x * 0.5f - 14.0f;
        float py = sh * 0.72f;
        dl->AddRectFilled(ImVec2(px, py), ImVec2(px + ssz.x + 28.0f, py + ssz.y + 16.0f), IM_COL32(12, 11, 10, 215), 5.0f);
        dl->AddRect(ImVec2(px, py), ImVec2(px + ssz.x + 28.0f, py + ssz.y + 16.0f),
                    snap.playerPlayingDead ? IM_COL32(235, 190, 95, 210) : IM_COL32(205, 78, 65, 200), 5.0f, 1.5f);
        dl->AddText(ImVec2(px + 14.0f, py + 8.0f), colTxt, stateBuf);
    }

    // Floating combat hit feed (top-right, cleanly anchored below Active Quest Tracker)
    float fy = (snap.fpEnabled && !snap.hideFpHudForUi)
                   ? std::max(24.0f, GetQuestUI().GetTrackerBottomY() + 12.0f)
                   : 24.0f;
    for (const auto& entry : snap.feed) {
        ImVec2 tsz = ImGui::CalcTextSize(entry.text.c_str());
        float fx = sw - tsz.x - 28.0f;
        dl->AddRectFilled(ImVec2(fx - 8.0f, fy - 2.0f), ImVec2(fx + tsz.x + 8.0f, fy + tsz.y + 4.0f), IM_COL32(10, 12, 16, 175), 3.0f);
        dl->AddText(ImVec2(fx, fy), entry.colorRGBA, entry.text.c_str());
        fy += tsz.y + 10.0f;
    }

    // Small status badge (top-left, dynamically sized to text width)
    char modeBuf[48];
    if (!snap.fpEnabled) {
        std::snprintf(modeBuf, sizeof(modeBuf), "WORLD CAM");
    } else if (GetFPCamera().IsThirdPersonAction()) {
        std::snprintf(modeBuf, sizeof(modeBuf), "3RD PERSON %.1fm", GetFPCamera().GetActualZoomDist() * 0.1f);
    } else {
        std::snprintf(modeBuf, sizeof(modeBuf), "FIRST PERSON");
    }
    char status[192];
    std::snprintf(status, sizeof(status), "BeepFP [%s] | Char: %s | Scroll=1P/3P  Alt=World  F10=Menu",
                  modeBuf,
                  snap.playerName.empty() ? "None" : snap.playerName.c_str());
    ImVec2 statusSz = ImGui::CalcTextSize(status);
    dl->AddRectFilled(ImVec2(10.0f, 10.0f), ImVec2(10.0f + statusSz.x + 16.0f, 10.0f + statusSz.y + 8.0f),
                      IM_COL32(10, 12, 16, 165), 4.0f);
    dl->AddText(ImVec2(18.0f, 14.0f), IM_COL32(220, 235, 255, 230), status);
}

void DrawSettingsMenu(const CombatRenderSnapshot& snap) {
    auto& cfg = GetConfig();
    if (!cfg.showOverlayMenu) return;

    ImGui::SetNextWindowSize(ImVec2(410, 500), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("BeepFP - First-Person & Limb Combat (F10)", &cfg.showOverlayMenu)) {
        ImGui::Text("Controlled: %s  |  Nearby Tracked: %zu",
                    snap.playerName.c_str(), snap.hitboxes.size());
        ImGui::Separator();

        bool fp = GetFPCamera().IsEnabled();
        if (ImGui::Checkbox("First-Person Mode (Right Alt)", &fp)) {
            // Defer onto MainLoop thread so Ogre/MyGUI/ShowCursor are NEVER touched from Present thread!
            GetFPCamera().QueueSetEnabled(fp);
        }

        if (ImGui::CollapsingHeader("Camera (Scroll Wheel = 1st <-> 3rd Person)", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("FOV (deg)", &cfg.fovDeg, 55.0f, 115.0f);
            ImGui::SliderFloat("Near Clip", &cfg.nearClip, 0.08f, 2.5f);
            ImGui::SliderFloat("Sensitivity", &cfg.mouseSensitivity, 0.0005f, 0.008f, "%.5f");
            ImGui::Checkbox("Invert Mouse Y", &cfg.invertY);
            ImGui::SliderFloat("Eye Forward", &cfg.eyeForward, -1.5f, 3.0f);
            ImGui::SliderFloat("Eye Up Offset", &cfg.eyeUpOffset, -2.5f, 5.0f);
            ImGui::SliderFloat("Look Smooth", &cfg.lookSmooth, 0.0f, 0.8f);
            ImGui::Checkbox("Hide Own Head/Neck (1st Person)", &cfg.hideHead);
            ImGui::Separator();
            ImGui::SliderFloat("3P Max Zoom Dist", &cfg.thirdPersonMaxDist, 20.0f, 140.0f);
            ImGui::SliderFloat("3P Scroll Step", &cfg.thirdPersonScrollStep, 2.0f, 20.0f);
            ImGui::SliderFloat("3P Shoulder Offset", &cfg.thirdPersonShoulderOffset, -8.0f, 8.0f);
            ImGui::SliderFloat("3P Up Offset", &cfg.thirdPersonUpOffset, -2.0f, 10.0f);
            ImGui::Checkbox("Quick-Tap Left Alt Toggles World Cam", &cfg.leftAltTapTogglesWorldCam);
        }

        if (ImGui::CollapsingHeader("First-Person Viewmodel Rig (Dynamic Arms & Gear)", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Hide Body & Show Repositioned FP Arms", &cfg.fpViewmodelEnabled);
            ImGui::Checkbox("Hide Legs", &cfg.fpHideLegs);
            ImGui::SliderFloat("Arms Forward", &cfg.vmForwardOffset, -3.0f, 5.0f);
            ImGui::SliderFloat("Arms Height", &cfg.vmHeightOffset, -4.0f, 4.0f);
            ImGui::SliderFloat("Arms Spread", &cfg.vmSpread, -2.0f, 4.0f);
            ImGui::SliderFloat("Arms Pitch Follow", &cfg.vmPitchFollow, -1.5f, 1.5f);
        }

        if (ImGui::CollapsingHeader("HUD & RPG Panels", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Custom FP RPG HUD (Paperdoll, Compass, Squad Bar)", &cfg.useCustomFpHud);
            ImGui::Checkbox("Minimal Vanilla FP HUD (Hide RTS Clutter)", &cfg.minimalFpHud);
            ImGui::Checkbox("Hide ALL Vanilla Bottom Panels in FP", &cfg.hideAllVanillaHud);
            ImGui::Checkbox("Skip Intro Splash Logos", &cfg.skipIntroSplash);
            ImGui::TextDisabled("E=Talk/Loot | I=Native Inv | L=Quest Chronicles | R=Sheathe | F=Switch | F7/B=Mods | O=Optic");
            if (ImGui::Button("Open Chronicles Quest Journal (L)")) {
                GetQuestEngine().SetJournalOpen(true);
            }
            ImGui::SameLine();
            bool sbMode = GetQuestEngine().IsSandboxLocalMode();
            if (ImGui::Checkbox("Local Sandbox Quests (DevRoom)", &sbMode)) {
                GetQuestEngine().SetSandboxLocalMode(sbMode);
            }
        }

        if (ImGui::CollapsingHeader("Weapon & Optics Modding (F7 / B / O)", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Text("Active Weapon: %s", snap.activeWeaponName.empty() ? "None" : snap.activeWeaponName.c_str());
            if (ImGui::Button("Open Weapon & Optics Workbench (F7)")) {
                GetWeaponMods().SetWorkbenchOpen(true);
            }
            ImGui::SameLine();
            if (ImGui::Button("Cycle Optic (O)")) {
                std::string wk = snap.activeWeaponName.empty() ? "Ranger" : snap.activeWeaponName;
                std::string nm = GetWeaponMods().CycleRangedOptic(wk);
                GetManualCombat().PushFeed(std::string("OPTIC: ") + (nm.empty() ? "Iron Sights" : nm), 0xFF88F0FF);
            }
        }

        if (ImGui::CollapsingHeader("Dev Firing Range (BeepFP_DevRoom / F6)", ImGuiTreeNodeFlags_DefaultOpen)) {
            auto& dr = GetDevRange();
            ImGui::Text("Status: %s  |  In Dev Room: %s  |  Dummies: %d",
                        dr.IsActive() ? "ACTIVE" : "IDLE",
                        dr.IsInDevRoom() ? "YES" : "NO",
                        dr.GetTrackedDummyCount());
            bool drOn = dr.IsActive();
            if (ImGui::Checkbox("Force Enable Dev Range Controls", &drOn)) {
                dr.SetEnabled(drOn);
            }
            bool frz = dr.IsFreezeDummies();
            if (ImGui::Checkbox("Freeze Target Dummies Stationary", &frz)) {
                dr.SetFreezeDummies(frz);
            }
            bool immortal = dr.IsImmortalDummies();
            if (ImGui::Checkbox("Immortal Dummies (Auto-Heal)", &immortal)) {
                dr.SetImmortalDummies(immortal);
            }
            bool ballisticDbg = dr.IsBallisticDebugEnabled();
            if (ImGui::Checkbox("3D Ballistic Tracers (POA vs POI)", &ballisticDbg)) {
                dr.SetBallisticDebugEnabled(ballisticDbg);
            }
            bool fight = dr.IsDummiesFightBack();
            if (ImGui::Checkbox("Dummies Fight Back (Sparring Mode)", &fight)) {
                dr.SetDummiesFightBack(fight);
            }
            if (ImGui::Button("Full-Heal & Reset Dummies (F6)")) {
                dr.QueueHealAllDummies();
            }
            ImGui::SameLine();
            if (ImGui::Button("Full-Heal Player")) {
                dr.QueueHealPlayer();
            }
        }

        if (ImGui::CollapsingHeader("Custom Limb Hit Detection & Combat", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Enable Custom Limb Combat", &cfg.customCombatEnabled);
            ImGui::Checkbox("Suppress Vanilla Auto-Attack", &cfg.suppressVanillaAutoAttack);
            ImGui::Checkbox("Suppress Vanilla Auto-Hit (Custom Only)", &cfg.suppressVanillaAutoHit);
            ImGui::Checkbox("Mouse-Directional Swings", &cfg.enableDirectionalSwings);
            ImGui::SliderFloat("Blade Sweep Radius", &cfg.bladeRadius, 0.4f, 3.5f);
            ImGui::SliderFloat("Blade Length Scale", &cfg.bladeLengthScale, 0.6f, 2.0f);
            ImGui::SliderFloat("Damage Multiplier", &cfg.damageMultiplier, 0.25f, 3.0f);
            ImGui::SliderFloat("Limb Sever Force", &cfg.severForceScale, 5.0f, 120.0f);
            ImGui::SliderFloat("Parry Window (s)", &cfg.parryWindowSec, 0.08f, 0.60f);
            ImGui::SliderFloat("Block Mitigation", &cfg.blockDamageReduction, 0.3f, 0.95f);
            ImGui::SliderInt("Skill Level Override (-1=Live)", &cfg.debugSkillLevelOverride, -1, 100);
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("MA Unlocks: 5=LowKick 15=Shotei 25=2xStrike 30=JumpKick 35=Chudan 45=MegaKick 55=FlyingKnee\nWeapon Tiers: 0=Novice 15=Adept 30=Veteran 50=Master 2-Hit Specials");
            }
        }

        if (ImGui::CollapsingHeader("Movement, Sprint & Jump", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("WASD Direct Movement", &cfg.wasdEnabled);
            ImGui::Checkbox("Turn-in-Place Facing", &cfg.turnInPlace);
            ImGui::SliderFloat("Sprint Speed Mult (Shift)", &cfg.sprintSpeedMult, 1.0f, 2.5f);
            ImGui::SliderFloat("Sprint FOV Kick", &cfg.sprintFovBoost, 0.0f, 20.0f);
            ImGui::SliderFloat("Jump Velocity (Space)", &cfg.jumpVelocity, 20.0f, 90.0f);
            ImGui::SliderFloat("Jump Gravity", &cfg.jumpGravity, 60.0f, 240.0f);
            ImGui::Checkbox("Draw 3D Limb Hitboxes (F8)", &cfg.drawLimbHitboxes);
            ImGui::Checkbox("Draw Swept Blade Trail", &cfg.drawBladeTrail);
            ImGui::Checkbox("Draw Crosshair & Target Limb HUD", &cfg.drawLimbHud);
            ImGui::SliderFloat("Hitbox Draw Range", &cfg.hitboxDrawRange, 40.0f, 400.0f);
        }

        ImGui::Separator();
        if (ImGui::Button("Save BeepFP.ini")) {
            SaveConfig("BeepFP.ini");
            GetManualCombat().PushFeed("Saved BeepFP.ini", 0xFF88FF88);
        }
        ImGui::SameLine();
        if (ImGui::Button("Screenshot (F11)")) {
            RequestScreenshot("BeepFP_shot.bmp");
            GetManualCombat().PushFeed("Captured BeepFP_shot.bmp", 0xFF66E0FF);
        }
    }
    ImGui::End();
}

HRESULT WINAPI HookedPresent(IDXGISwapChain* sc, UINT syncInterval, UINT flags) {
    if (!g_overlayShuttingDown.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lock(g_overlayMutex);
        if (!g_imguiReady.load(std::memory_order_acquire)) {
            if (SUCCEEDED(sc->GetDevice(IID_PPV_ARGS(&g_device))) && g_device) {
                g_mainSwapChain = sc;
                g_device->GetImmediateContext(&g_context);
                DXGI_SWAP_CHAIN_DESC desc{};
                sc->GetDesc(&desc);
                g_hwnd = desc.OutputWindow;
                GetInput().SetWindow(g_hwnd);
                CreateRTV(sc);

                IMGUI_CHECKVERSION();
                ImGui::CreateContext();
                ImGui::StyleColorsDark();
                ImGui_ImplWin32_Init(g_hwnd);
                ImGui_ImplDX11_Init(g_device, g_context);

                // Store g_origWndProc BEFORE SetWindowLongPtrA to avoid null-call race on re-entrant messages!
                g_origWndProc.store(reinterpret_cast<WNDPROC>(GetWindowLongPtrA(g_hwnd, GWLP_WNDPROC)),
                                    std::memory_order_release);
                SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(HookedWndProc));
                g_imguiReady.store(true, std::memory_order_release);
                LogInfo("D3D11 ImGui overlay initialized on HWND=0x%p", g_hwnd);
            }
        } else if (sc == g_mainSwapChain && !g_rtv && g_device) {
            CreateRTV(sc);
        }

        if (g_imguiReady.load(std::memory_order_acquire) && g_rtv && sc == g_mainSwapChain && !GetKenshi().IsWorldTransitioning()) {
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            ImGuiIO& io = ImGui::GetIO();
            CombatRenderSnapshot snap = GetManualCombat().CaptureRenderSnapshot();

            // Build exact perspective ViewProj directly from live Ogre::Camera basis & actual backbuffer aspect!
            if (snap.camBasisValid && io.DisplaySize.x > 1.0f && io.DisplaySize.y > 1.0f) {
                float aspect = io.DisplaySize.x / io.DisplaySize.y;
                float tanHalfY = std::tan(snap.camFovYRad * 0.5f);
                float invTanY  = (tanHalfY > 1e-4f) ? (1.0f / tanHalfY) : 1.0f;
                float invTanX  = invTanY / aspect;
                Vec3 r = snap.camRight * invTanX;
                Vec3 u = snap.camUp    * invTanY;
                Vec3 f = snap.camFwd;
                Vec3 p = snap.camPos;
                Mat4 vp{};
                vp.m[0][0] = r.x; vp.m[0][1] = r.y; vp.m[0][2] = r.z; vp.m[0][3] = -r.Dot(p);
                vp.m[1][0] = u.x; vp.m[1][1] = u.y; vp.m[1][2] = u.z; vp.m[1][3] = -u.Dot(p);
                vp.m[2][0] = f.x; vp.m[2][1] = f.y; vp.m[2][2] = f.z; vp.m[2][3] = -f.Dot(p);
                vp.m[3][0] = f.x; vp.m[3][1] = f.y; vp.m[3][2] = f.z; vp.m[3][3] = -f.Dot(p);
                snap.viewProj = vp;
                snap.viewProjValid = true;
            }

            ImDrawList* bg = ImGui::GetBackgroundDrawList();

            bool thermalOn = snap.fpEnabled && snap.crossbowEquipped && snap.thermalHighlight && (snap.crossbowAdsBlend > 0.35f);
            if (GetConfig().drawLimbHitboxes || thermalOn) {
                DrawLimbHitboxes3D(bg, snap, io.DisplaySize.x, io.DisplaySize.y);
            }
            if (GetConfig().drawBladeTrail) {
                DrawBladeTrail3D(bg, snap, io.DisplaySize.x, io.DisplaySize.y);
            }
            if (snap.viewProjValid && GetDevRange().IsBallisticDebugEnabled()) {
                GetDevRange().DrawBallisticDebug3D(bg, &snap.viewProj.m[0][0], io.DisplaySize.x, io.DisplaySize.y);
            }
            if (snap.fpEnabled && !snap.hideFpHudForUi) {
                GetDevRange().DrawRangeMarkers(bg, io.DisplaySize.x, io.DisplaySize.y, snap);
                GetQuestUI().DrawHudAndMarkers(bg, io.DisplaySize.x, io.DisplaySize.y, snap);
            }

            // Compute live pixel aim-sway offsets for 1:1 optical scope sync!
            float scopeSwayX = 0.0f;
            float scopeSwayY = 0.0f;
            if (snap.fpEnabled && snap.crossbowEquipped && io.DisplaySize.y > 1.0f) {
                float fovRad = std::clamp(snap.camFovDeg, 8.5f, 125.0f) * DEG2RAD;
                float tanHalf = std::max(0.05f, std::tan(fovRad * 0.5f));
                float focalPx = (io.DisplaySize.y * 0.5f) / tanHalf;
                scopeSwayX = std::tan(snap.aimSwayYawRad) * focalPx;
                scopeSwayY = -std::tan(snap.aimSwayPitchRad) * focalPx;
            }

            // Custom First-Person RPG HUD (Compass, 7-Limb Paperdoll, Squad Bar, Directional Reticle, [E] Prompt)
            // Automatically yields whenever native Loot/Inventory, ESC Main Menu, Dialogue, Workbench, or Left-Alt HUD is active!
            if (snap.fpEnabled && !snap.hideFpHudForUi && GetConfig().useCustomFpHud) {
                auto target = GetFPInteract().GetTarget();
                const bool showPrompt = target.valid && !GetFPInteract().IsInDialogue() && !GetFPInventory().IsOpen();
                const char* prompt  = showPrompt ? target.promptLabel.c_str() : nullptr;
                const char* secHint = (showPrompt && !target.secondaryHint.empty()) ? target.secondaryHint.c_str() : nullptr;
                GetFPHud().DrawOverlay(bg, io.DisplaySize.x, io.DisplaySize.y, snap, prompt, secHint);
                if (snap.crossbowEquipped) {
                    GetWeaponMods().DrawScopeOverlay(
                        bg, io.DisplaySize.x, io.DisplaySize.y, snap,
                        scopeSwayX, scopeSwayY, snap.crossbowBloomRad, snap.camFovDeg);
                }
                float fy = std::max(24.0f, GetQuestUI().GetTrackerBottomY() + 12.0f);
                for (const auto& entry : snap.feed) {
                    ImVec2 tsz = ImGui::CalcTextSize(entry.text.c_str());
                    float fx = io.DisplaySize.x - tsz.x - 28.0f;
                    bg->AddRectFilled(ImVec2(fx - 8.0f, fy - 2.0f), ImVec2(fx + tsz.x + 8.0f, fy + tsz.y + 4.0f), IM_COL32(10, 12, 16, 175), 3.0f);
                    bg->AddText(ImVec2(fx, fy), entry.colorRGBA, entry.text.c_str());
                    fy += tsz.y + 10.0f;
                }
            } else if (!snap.fpEnabled || !snap.hideFpHudForUi) {
                DrawCrosshairAndHUD(bg, snap, io.DisplaySize.x, io.DisplaySize.y);
                if (snap.fpEnabled && snap.crossbowEquipped) {
                    GetWeaponMods().DrawScopeOverlay(
                        bg, io.DisplaySize.x, io.DisplaySize.y, snap,
                        scopeSwayX, scopeSwayY, snap.crossbowBloomRad, snap.camFovDeg);
                }
                if (snap.fpEnabled) {
                    GetFPInteract().DrawInteractPrompt();
                }
            }

            GetFPNotifications().DrawOverlay(io.DisplaySize.x, io.DisplaySize.y);
            GetFPInteract().DrawDialogueOverlay();
            GetFPInventory().DrawOverlay();
            GetWeaponMods().DrawWorkbenchOverlay(snap);
            GetQuestUI().DrawDialogueWindow();
            GetQuestUI().DrawJournalWindow();
            DrawSettingsMenu(snap);

            // Render Kenshi-native pointer cursor on top of ImGui overlays so it NEVER disappears
            // behind D3D11 panels (MyGUI's software cursor is hidden while anyBeepFpOverlay is active)!
            bool inDlg = GetFPCamera().IsEnabled() && GetFPInteract().IsInDialogue();
            bool anyBeepFpOverlay = GetConfig().showOverlayMenu || GetFPInventory().IsOpen() ||
                                    inDlg || GetQuestEngine().IsDialogueOpen() ||
                                    GetQuestEngine().IsJournalOpen() || GetWeaponMods().IsWorkbenchOpen();
            GetInput().SetOverlayInputState(anyBeepFpOverlay, io.WantCaptureMouse, io.WantCaptureKeyboard, io.WantTextInput);
            if (anyBeepFpOverlay && !GetInput().IsCursorCaptured() &&
                ImGui::IsMousePosValid(&io.MousePos)) {
                DrawKenshiNativeCursor(ImGui::GetForegroundDrawList(), io.MousePos);
            }

            ImGui::Render();
            ID3D11RenderTargetView* prevRtv = nullptr;
            ID3D11DepthStencilView* prevDsv = nullptr;
            g_context->OMGetRenderTargets(1, &prevRtv, &prevDsv);
            g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            // Restore previous OM targets so g_rtv is NEVER left bound across ResizeBuffers!
            g_context->OMSetRenderTargets(1, &prevRtv, prevDsv);
            if (prevRtv) prevRtv->Release();
            if (prevDsv) prevDsv->Release();

            std::string shotPath;
            {
                std::lock_guard<std::mutex> slock(g_shotMutex);
                if (!g_pendingShotPath.empty()) {
                    shotPath = std::move(g_pendingShotPath);
                    g_pendingShotPath.clear();
                }
            }
            if (!shotPath.empty()) {
                CaptureBackbufferToBMP(sc, shotPath.c_str());
            }
        }
    }

    return g_origPresent(sc, syncInterval, flags);
}

HRESULT WINAPI HookedResizeBuffers(IDXGISwapChain* sc, UINT bufCount, UINT w, UINT h, DXGI_FORMAT fmt, UINT flags) {
    std::lock_guard<std::mutex> lock(g_overlayMutex);
    bool isOurs = (sc == g_mainSwapChain);
    if (isOurs) {
        ReleaseRTV();
    }
    HRESULT hr = g_origResize(sc, bufCount, w, h, fmt, flags);
    if (isOurs && SUCCEEDED(hr) && g_device) {
        CreateRTV(sc);
    }
    return hr;
}

} // namespace

bool InitD3D11Overlay() {
    WNDCLASSEXA wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "BeepFPDummyD3D11";
    RegisterClassExA(&wc);

    HWND dummyHwnd = CreateWindowExA(0, wc.lpszClassName, "", WS_OVERLAPPEDWINDOW,
                                     0, 0, 100, 100, nullptr, nullptr, wc.hInstance, nullptr);
    if (!dummyHwnd) {
        LogWarn("D3D11Overlay: failed to create dummy window");
        return false;
    }

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = dummyHwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    IDXGISwapChain* dummySc = nullptr;
    ID3D11Device* dummyDev = nullptr;
    ID3D11DeviceContext* dummyCtx = nullptr;
    D3D_FEATURE_LEVEL fl{};

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        nullptr, 0, D3D11_SDK_VERSION,
        &sd, &dummySc, &dummyDev, &fl, &dummyCtx);

    if (FAILED(hr) || !dummySc) {
        LogWarn("D3D11Overlay: D3D11CreateDeviceAndSwapChain failed hr=0x%08lx", (unsigned long)hr);
        DestroyWindow(dummyHwnd);
        UnregisterClassA(wc.lpszClassName, wc.hInstance);
        return false;
    }

    void** vtbl = *reinterpret_cast<void***>(dummySc);
    g_presentTarget = vtbl[8];   // IDXGISwapChain::Present
    g_resizeTarget  = vtbl[13];  // IDXGISwapChain::ResizeBuffers

    dummySc->Release();
    dummyCtx->Release();
    dummyDev->Release();
    DestroyWindow(dummyHwnd);
    UnregisterClassA(wc.lpszClassName, wc.hInstance);

    if (MH_CreateHook(g_presentTarget, reinterpret_cast<void*>(&HookedPresent),
                      reinterpret_cast<void**>(&g_origPresent)) == MH_OK) {
        MH_EnableHook(g_presentTarget);
    }
    if (MH_CreateHook(g_resizeTarget, reinterpret_cast<void*>(&HookedResizeBuffers),
                      reinterpret_cast<void**>(&g_origResize)) == MH_OK) {
        MH_EnableHook(g_resizeTarget);
    }

    LogInfo("D3D11Overlay hooks armed (Present=0x%p, Resize=0x%p)", g_presentTarget, g_resizeTarget);
    return true;
}

void RequestScreenshot(const char* filename) {
    std::lock_guard<std::mutex> lock(g_shotMutex);
    g_pendingShotPath = filename ? filename : "BeepFP_shot.bmp";
}

void ShutdownD3D11Overlay() {
    g_overlayShuttingDown.store(true, std::memory_order_release);
    GetInput().SetOverlayInputState(false, false, false, false);
    std::lock_guard<std::mutex> lock(g_overlayMutex);
    WNDPROC orig = g_origWndProc.exchange(nullptr, std::memory_order_acq_rel);
    if (orig && g_hwnd) {
        SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(orig));
    }
    if (g_presentTarget) MH_DisableHook(g_presentTarget);
    if (g_resizeTarget) MH_DisableHook(g_resizeTarget);
    if (g_imguiReady.exchange(false, std::memory_order_acq_rel)) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }
    ReleaseRTV();
    if (g_context) { g_context->Release(); g_context = nullptr; }
    if (g_device) { g_device->Release(); g_device = nullptr; }
    g_mainSwapChain = nullptr;
}

} // namespace bfp
