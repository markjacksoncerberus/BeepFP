#include "rpg/fp_hud.h"
#include "rpg/weapon_mods.h"
#include "camera/fp_camera.h"
#include "core/config.h"
#include "input/input_manager.h"
#include "movement/wasd_move.h"
#include "viewmodel/melee_profiles.h"
#include "viewmodel/melee_choreography.h"
#include "rpg/quest_ui.h"

#include <windows.h>
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace bfp {

namespace {

constexpr uintptr_t kMedHungerOffset = 0x60; // MedicalSystem::hunger (float)

// Palette — Kenshi Desert-Bronze × Elden Ring Obsidian × Chivalry 2 Steel
constexpr ImU32 kColObsidianBg     = IM_COL32(14, 13, 12, 212);
constexpr ImU32 kColObsidianTop    = IM_COL32(22, 19, 16, 216);
constexpr ImU32 kColObsidianBot    = IM_COL32(10, 9, 9, 224);
constexpr ImU32 kColBronzeBorder   = IM_COL32(152, 121, 74, 200);
constexpr ImU32 kColBronzeSubtle   = IM_COL32(118, 94, 58, 135);
constexpr ImU32 kColGoldAccent     = IM_COL32(224, 186, 112, 240);
constexpr ImU32 kColParchment      = IM_COL32(244, 236, 218, 248);
constexpr ImU32 kColWarmSand       = IM_COL32(194, 178, 150, 220);
constexpr ImU32 kColMutedAsh       = IM_COL32(138, 128, 114, 195);
constexpr ImU32 kColShadow         = IM_COL32(0, 0, 0, 150);
constexpr ImU32 kColBarTrack       = IM_COL32(28, 25, 22, 230);
constexpr ImU32 kColRoboticCyan    = IM_COL32(72, 232, 255, 255);
constexpr ImU32 kColRoboticGlow    = IM_COL32(50, 210, 255, 95);

// Seamlessly honors Config::useCustomFpHud once present in core/config.h,
// while compiling cleanly against the current Config definition too.
template <typename Cfg>
inline bool ShouldShowCustomFpPanels(const Cfg& cfg, int overrideMode) {
    if (overrideMode == 0) return false;
    if (overrideMode == 1) return true;
    if (cfg.hideAllVanillaHud) return true;
    if constexpr (requires(const Cfg& c) { c.useCustomFpHud; }) {
        return cfg.useCustomFpHud;
    } else {
        return false;
    }
}

template <typename MoveT>
inline int QuerySpeedModeIfAvailable(const MoveT& wasd) {
    if constexpr (requires(const MoveT& m) { m.GetSpeedMode(); }) {
        return wasd.GetSpeedMode();
    } else {
        return -1;
    }
}

inline ImU32 LerpColor(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    int ar = (a >> IM_COL32_R_SHIFT) & 0xFF;
    int ag = (a >> IM_COL32_G_SHIFT) & 0xFF;
    int ab = (a >> IM_COL32_B_SHIFT) & 0xFF;
    int aa = (a >> IM_COL32_A_SHIFT) & 0xFF;

    int br = (b >> IM_COL32_R_SHIFT) & 0xFF;
    int bg = (b >> IM_COL32_G_SHIFT) & 0xFF;
    int bb = (b >> IM_COL32_B_SHIFT) & 0xFF;
    int ba = (b >> IM_COL32_A_SHIFT) & 0xFF;

    int r = static_cast<int>(ar + (br - ar) * t);
    int g = static_cast<int>(ag + (bg - ag) * t);
    int bl = static_cast<int>(ab + (bb - ab) * t);
    int al = static_cast<int>(aa + (ba - aa) * t);
    return IM_COL32(r, g, bl, al);
}

inline ImU32 WithAlpha(ImU32 col, int alpha) {
    alpha = std::clamp(alpha, 0, 255);
    return (col & ~(0xFFu << IM_COL32_A_SHIFT)) | (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
}

// Smooth Green -> Amber -> Red -> Dark Rust -> Dark Gray (severed)
ImU32 ComputeLimbFillColor(const HudLimbSnapshot& limb) {
    if (!limb.present) return IM_COL32(44, 42, 40, 140);
    if (limb.severed)  return IM_COL32(46, 44, 44, 185);

    float maxH = std::max(1.0f, limb.maxHealth);
    float effHp = limb.flesh - std::max(0.0f, limb.stun);
    float frac = effHp / maxH;

    if (frac <= 0.0f) {
        return IM_COL32(118, 28, 28, 225);
    }

    constexpr ImU32 colGreen = IM_COL32(74, 204, 108, 235);
    constexpr ImU32 colAmber = IM_COL32(236, 178, 52, 235);
    constexpr ImU32 colRed   = IM_COL32(226, 56, 48, 240);

    if (frac >= 0.55f) {
        float t = (frac - 0.55f) / 0.45f;
        return LerpColor(colAmber, colGreen, t);
    }
    float t = frac / 0.55f;
    return LerpColor(colRed, colAmber, t);
}

ImU32 ComputeHealthBarColor(float frac, bool dead = false) {
    if (dead) return IM_COL32(70, 64, 64, 200);
    frac = std::clamp(frac, 0.0f, 1.0f);
    constexpr ImU32 colGreen = IM_COL32(82, 206, 112, 240);
    constexpr ImU32 colAmber = IM_COL32(236, 178, 56, 240);
    constexpr ImU32 colRed   = IM_COL32(226, 58, 50, 245);
    if (frac >= 0.55f) return LerpColor(colAmber, colGreen, (frac - 0.55f) / 0.45f);
    return LerpColor(colRed, colAmber, frac / 0.55f);
}

// Draws crisp Elden Ring-style dark bronze panel with subtle gradient & corner filigree ticks
void DrawOrnatePanel(ImDrawList* dl, const ImVec2& pMin, const ImVec2& pMax, float rounding = 3.0f, bool highlight = false) {
    // Soft outer drop shadow
    dl->AddRectFilled(
        ImVec2(pMin.x - 2.0f, pMin.y - 1.0f),
        ImVec2(pMax.x + 2.0f, pMax.y + 3.0f),
        IM_COL32(0, 0, 0, 115),
        rounding + 2.0f);

    // Subtle vertical gradient fill
    ImU32 topCol = highlight ? IM_COL32(42, 33, 21, 224) : kColObsidianTop;
    ImU32 botCol = highlight ? IM_COL32(20, 16, 12, 232) : kColObsidianBot;
    dl->AddRectFilledMultiColor(pMin, pMax, topCol, topCol, botCol, botCol);

    // Border + inner hairline bevel
    ImU32 borderCol = highlight ? kColGoldAccent : kColBronzeBorder;
    dl->AddRect(pMin, pMax, borderCol, rounding, highlight ? 1.6f : 1.0f);
    dl->AddRect(
        ImVec2(pMin.x + 1.5f, pMin.y + 1.5f),
        ImVec2(pMax.x - 1.5f, pMax.y - 1.5f),
        IM_COL32(225, 192, 130, highlight ? 75 : 32),
        std::max(0.0f, rounding - 1.0f), 1.0f);

    // Corner filigree L-brackets
    const float fLen = 7.0f;
    ImU32 fCol = highlight ? IM_COL32(250, 218, 146, 245) : IM_COL32(198, 162, 100, 185);
    // Top-left
    dl->AddLine(ImVec2(pMin.x, pMin.y + fLen), pMin, fCol, 1.5f);
    dl->AddLine(pMin, ImVec2(pMin.x + fLen, pMin.y), fCol, 1.5f);
    // Top-right
    dl->AddLine(ImVec2(pMax.x - fLen, pMin.y), ImVec2(pMax.x, pMin.y), fCol, 1.5f);
    dl->AddLine(ImVec2(pMax.x, pMin.y), ImVec2(pMax.x, pMin.y + fLen), fCol, 1.5f);
    // Bottom-left
    dl->AddLine(ImVec2(pMin.x, pMax.y - fLen), ImVec2(pMin.x, pMax.y), fCol, 1.5f);
    dl->AddLine(ImVec2(pMin.x, pMax.y), ImVec2(pMin.x + fLen, pMax.y), fCol, 1.5f);
    // Bottom-right
    dl->AddLine(ImVec2(pMax.x - fLen, pMax.y), pMax, fCol, 1.5f);
    dl->AddLine(pMax, ImVec2(pMax.x, pMax.y - fLen), fCol, 1.5f);
}

void DrawShadowText(ImDrawList* dl, ImFont* font, float size, const ImVec2& pos, ImU32 col, const char* text) {
    if (!text || !*text) return;
    dl->AddText(font, size, ImVec2(pos.x + 1.0f, pos.y + 1.0f), kColShadow, text);
    dl->AddText(font, size, pos, col, text);
}

ImVec2 MeasureText(ImFont* font, float size, const char* text) {
    if (!text || !*text) return ImVec2(0.0f, size);
    return font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
}

void DrawStyledBar(
    ImDrawList* dl,
    const ImVec2& pMin,
    const ImVec2& pMax,
    float frac,
    ImU32 fillTop,
    ImU32 fillBot,
    ImU32 borderCol = kColBronzeSubtle)
{
    frac = std::clamp(frac, 0.0f, 1.0f);
    dl->AddRectFilled(pMin, pMax, kColBarTrack, 1.5f);
    float w = pMax.x - pMin.x;
    if (frac > 0.002f && w > 1.0f) {
        ImVec2 fMax(pMin.x + w * frac, pMax.y);
        dl->AddRectFilledMultiColor(pMin, fMax, fillTop, fillTop, fillBot, fillBot);
        // Subtle glossy top highlight line
        dl->AddLine(
            ImVec2(pMin.x + 1.0f, pMin.y + 0.5f),
            ImVec2(std::max(pMin.x + 1.0f, fMax.x - 1.0f), pMin.y + 0.5f),
            IM_COL32(255, 250, 235, 70),
            1.0f);
    }
    dl->AddRect(pMin, pMax, borderCol, 1.5f, 1.0f);
}

void DrawLimbPoly(
    ImDrawList* dl,
    const ImVec2* pts,
    int count,
    const HudLimbSnapshot& limb)
{
    ImU32 fill = ComputeLimbFillColor(limb);
    // Subtle dark backing
    dl->AddConvexPolyFilled(pts, count, fill);

    // Subtle stun tint overlay if heavy stun damage exists
    if (limb.present && !limb.severed && limb.stun > 4.0f) {
        float stunFrac = std::clamp(limb.stun / std::max(1.0f, limb.maxHealth), 0.0f, 1.0f);
        int a = static_cast<int>(stunFrac * 95.0f);
        dl->AddConvexPolyFilled(pts, count, IM_COL32(180, 120, 255, a));
    }

    if (limb.robotic) {
        // Crisp cybernetic cyan double-outline!
        dl->AddPolyline(pts, count, kColRoboticGlow, 3.4f, ImDrawFlags_Closed);
        dl->AddPolyline(pts, count, kColRoboticCyan, 1.5f, ImDrawFlags_Closed);
    } else if (limb.severed) {
        dl->AddPolyline(pts, count, IM_COL32(130, 56, 52, 190), 1.2f, ImDrawFlags_Closed);
    } else {
        dl->AddPolyline(pts, count, IM_COL32(18, 16, 14, 230), 1.3f, ImDrawFlags_Closed);
    }
}

void DrawPaperdoll(ImDrawList* dl, const ImVec2& origin, float boxW, float boxH, const HudSnapshot& snap) {
    const float cx = origin.x + boxW * 0.5f;
    const float top = origin.y + 6.0f;

    // Subtle dark recessed silhouette niche
    dl->AddRectFilled(
        origin,
        ImVec2(origin.x + boxW, origin.y + boxH),
        IM_COL32(9, 8, 8, 165),
        3.0f);
    dl->AddRect(
        origin,
        ImVec2(origin.x + boxW, origin.y + boxH),
        IM_COL32(115, 92, 58, 95),
        3.0f, 1.0f);

    // 1. HEAD (circle)
    {
        const auto& head = snap.limbs[LIMB_HEAD];
        ImVec2 hCenter(cx, top + 12.0f);
        float hRad = 9.5f;
        dl->AddCircleFilled(hCenter, hRad, ComputeLimbFillColor(head), 20);
        if (head.robotic) {
            dl->AddCircle(hCenter, hRad + 1.0f, kColRoboticGlow, 20, 3.0f);
            dl->AddCircle(hCenter, hRad, kColRoboticCyan, 20, 1.5f);
        } else {
            dl->AddCircle(hCenter, hRad, IM_COL32(18, 16, 14, 230), 20, 1.3f);
        }
    }

    // 2. CHEST (broad stylized upper torso)
    {
        ImVec2 pts[4] = {
            {cx - 14.5f, top + 25.0f},
            {cx + 14.5f, top + 25.0f},
            {cx + 11.5f, top + 48.0f},
            {cx - 11.5f, top + 48.0f}
        };
        DrawLimbPoly(dl, pts, 4, snap.limbs[LIMB_CHEST]);
    }

    // 3. STOMACH (tapered mid-torso)
    {
        ImVec2 pts[4] = {
            {cx - 11.0f, top + 50.5f},
            {cx + 11.0f, top + 50.5f},
            {cx + 12.5f, top + 68.0f},
            {cx - 12.5f, top + 68.0f}
        };
        DrawLimbPoly(dl, pts, 4, snap.limbs[LIMB_STOMACH]);
    }

    // 4. LEFT ARM (viewer-left, labeled 'L', clockwise winding)
    {
        const auto& la = snap.limbs[LIMB_LEFT_ARM];
        ImVec2 pts[4] = {
            {cx - 25.0f, top + 28.5f},
            {cx - 17.5f, top + 26.0f},
            {cx - 23.0f, top + 67.5f},
            {cx - 31.5f, top + 66.0f}
        };
        DrawLimbPoly(dl, pts, 4, la);
        if (la.severed) {
            dl->AddLine(ImVec2(cx - 28.0f, top + 42.0f), ImVec2(cx - 20.0f, top + 50.0f), IM_COL32(215, 70, 62, 220), 1.5f);
            dl->AddLine(ImVec2(cx - 20.0f, top + 42.0f), ImVec2(cx - 28.0f, top + 50.0f), IM_COL32(215, 70, 62, 220), 1.5f);
        }
    }

    // 5. RIGHT ARM (viewer-right, labeled 'R')
    {
        const auto& ra = snap.limbs[LIMB_RIGHT_ARM];
        ImVec2 pts[4] = {
            {cx + 17.5f, top + 26.0f},
            {cx + 25.0f, top + 28.5f},
            {cx + 31.5f, top + 66.0f},
            {cx + 23.0f, top + 67.5f}
        };
        DrawLimbPoly(dl, pts, 4, ra);
        if (ra.severed) {
            dl->AddLine(ImVec2(cx + 20.0f, top + 42.0f), ImVec2(cx + 28.0f, top + 50.0f), IM_COL32(215, 70, 62, 220), 1.5f);
            dl->AddLine(ImVec2(cx + 28.0f, top + 42.0f), ImVec2(cx + 20.0f, top + 50.0f), IM_COL32(215, 70, 62, 220), 1.5f);
        }
    }

    // 6. LEFT LEG (viewer-left)
    {
        const auto& ll = snap.limbs[LIMB_LEFT_LEG];
        ImVec2 pts[4] = {
            {cx - 12.0f, top + 71.0f},
            {cx - 2.0f,  top + 71.0f},
            {cx - 4.5f,  top + 111.0f},
            {cx - 14.5f, top + 111.0f}
        };
        DrawLimbPoly(dl, pts, 4, ll);
        if (ll.severed) {
            dl->AddLine(ImVec2(cx - 12.0f, top + 87.0f), ImVec2(cx - 4.0f, top + 95.0f), IM_COL32(215, 70, 62, 220), 1.5f);
            dl->AddLine(ImVec2(cx - 4.0f,  top + 87.0f), ImVec2(cx - 12.0f, top + 95.0f), IM_COL32(215, 70, 62, 220), 1.5f);
        }
    }

    // 7. RIGHT LEG (viewer-right)
    {
        const auto& rl = snap.limbs[LIMB_RIGHT_LEG];
        ImVec2 pts[4] = {
            {cx + 2.0f,  top + 71.0f},
            {cx + 12.0f, top + 71.0f},
            {cx + 14.5f, top + 111.0f},
            {cx + 4.5f,  top + 111.0f}
        };
        DrawLimbPoly(dl, pts, 4, rl);
        if (rl.severed) {
            dl->AddLine(ImVec2(cx + 4.0f,  top + 87.0f), ImVec2(cx + 12.0f, top + 95.0f), IM_COL32(215, 70, 62, 220), 1.5f);
            dl->AddLine(ImVec2(cx + 12.0f, top + 87.0f), ImVec2(cx + 4.0f,  top + 95.0f), IM_COL32(215, 70, 62, 220), 1.5f);
        }
    }

    // Subtle L / R orientation ticks in bottom corners of paperdoll niche
    ImFont* font = ImGui::GetFont();
    DrawShadowText(dl, font, 10.5f, ImVec2(origin.x + 5.0f, origin.y + boxH - 14.0f), kColMutedAsh, "L");
    DrawShadowText(dl, font, 10.5f, ImVec2(origin.x + boxW - 12.0f, origin.y + boxH - 14.0f), kColMutedAsh, "R");
}

void DrawWeaponMiniIcon(ImDrawList* dl, const ImVec2& center, WeaponStyle style, ImU32 col) {
    if (style == WSTYLE_UNARMED) {
        // Stylized martial arts fist emblem
        dl->AddRectFilled(
            ImVec2(center.x - 5.0f, center.y - 3.5f),
            ImVec2(center.x + 5.0f, center.y + 4.0f),
            col, 2.0f);
        dl->AddLine(ImVec2(center.x - 2.0f, center.y - 3.5f), ImVec2(center.x - 2.0f, center.y + 0.5f), kColObsidianBg, 1.0f);
        dl->AddLine(ImVec2(center.x + 1.5f, center.y - 3.5f), ImVec2(center.x + 1.5f, center.y + 0.5f), kColObsidianBg, 1.0f);
    } else if (style == WSTYLE_BLUNT) {
        // Heavy mace/jitte silhouette
        dl->AddLine(ImVec2(center.x - 5.0f, center.y + 5.0f), ImVec2(center.x + 4.0f, center.y - 4.0f), col, 2.4f);
        dl->AddCircleFilled(ImVec2(center.x + 4.0f, center.y - 4.0f), 2.8f, col, 10);
    } else if (style == WSTYLE_POLEARM) {
        // Long diagonal naginata/polearm
        dl->AddLine(ImVec2(center.x - 6.0f, center.y + 6.0f), ImVec2(center.x + 3.0f, center.y - 3.0f), kColWarmSand, 1.6f);
        dl->AddLine(ImVec2(center.x + 2.0f, center.y - 2.0f), ImVec2(center.x + 6.5f, center.y - 6.5f), col, 2.6f);
    } else if (style == WSTYLE_CROSSBOW) {
        // Stylized crossbow stock + curved bow arms + loaded bolt
        dl->AddLine(ImVec2(center.x - 5.5f, center.y + 5.5f), ImVec2(center.x + 5.5f, center.y - 5.5f), kColWarmSand, 2.0f);
        dl->AddLine(ImVec2(center.x - 4.0f, center.y - 4.5f), ImVec2(center.x + 4.5f, center.y + 4.0f), col, 2.0f);
        dl->AddCircleFilled(ImVec2(center.x + 5.5f, center.y - 5.5f), 1.6f, kColGoldAccent, 8);
    } else {
        // Sleek angled blade + crossguard (Katana / Heavy / Sabre / Hacker)
        float bladeW = (style == WSTYLE_HEAVY || style == WSTYLE_HACKER) ? 2.8f : 1.9f;
        dl->AddLine(ImVec2(center.x - 5.5f, center.y + 5.5f), ImVec2(center.x - 2.0f, center.y + 2.0f), kColWarmSand, 1.8f);
        dl->AddLine(ImVec2(center.x - 4.0f, center.y + 0.5f), ImVec2(center.x - 0.5f, center.y + 4.0f), kColGoldAccent, 1.8f);
        dl->AddLine(ImVec2(center.x - 2.0f, center.y + 2.0f), ImVec2(center.x + 6.0f, center.y - 6.0f), col, bladeW);
    }
}

void FormatDamageValue(char* buf, size_t bufSz, float val) {
    if (val < 0.005f) {
        std::snprintf(buf, bufSz, "0");
    } else if (val < 10.0f) {
        std::snprintf(buf, bufSz, "%.1f", val);
    } else {
        std::snprintf(buf, bufSz, "%.0f", val);
    }
}

void TruncateTextToWidth(ImFont* font, float fontSize, const std::string& src, float maxW, char* out, size_t outSz) {
    if (outSz == 0) return;
    if (src.empty()) {
        out[0] = '\0';
        return;
    }
    if (MeasureText(font, fontSize, src.c_str()).x <= maxW) {
        std::snprintf(out, outSz, "%s", src.c_str());
        return;
    }
    size_t len = src.size();
    while (len > 1) {
        --len;
        std::string cand = src.substr(0, len) + "..";
        if (MeasureText(font, fontSize, cand.c_str()).x <= maxW) {
            std::snprintf(out, outSz, "%s", cand.c_str());
            return;
        }
    }
    std::snprintf(out, outSz, "%c.", src[0]);
}

} // namespace

static FPHud g_fpHud;
FPHud& GetFPHud() { return g_fpHud; }

const char* FPHud::WeaponStyleToName(WeaponStyle style) {
    switch (style) {
        case WSTYLE_KATANA:  return "Katana";
        case WSTYLE_HEAVY:   return "Heavy Greatsword";
        case WSTYLE_SABRE:   return "Sabre";
        case WSTYLE_HACKER:  return "Hacker";
        case WSTYLE_POLEARM:  return "Polearm";
        case WSTYLE_BLUNT:    return "Blunt";
        case WSTYLE_CROSSBOW: return "Crossbow";
        case WSTYLE_UNARMED:
        default:             return "Unarmed Martial Arts";
    }
}

const char* FPHud::StanceToName(MovementStance stance) {
    switch (stance) {
        case MovementStance::Walk:     return "WALK";
        case MovementStance::Jog:      return "JOG";
        case MovementStance::Run:      return "RUN";
        case MovementStance::AutoRun:  return "AUTO-RUN";
        case MovementStance::Sprint:   return "SPRINT";
        case MovementStance::Sneak:    return "SNEAK";
        case MovementStance::Airborne: return "AIRBORNE";
        default:                       return "RUN";
    }
}

void FPHud::CaptureSnapshot() {
    auto& kenshi = GetKenshi();
    auto& wasd   = GetWasdMovement();

    // Drain any render-thread click on our custom FP Squad Bar safely on the main game thread!
    int reqSquadIdx = pendingSquadSelectIdx_.exchange(-1, std::memory_order_acq_rel);
    if (reqSquadIdx >= 0) {
        kenshi.SelectPlayerCharacterIndex(reqSquadIdx);
    }

    HudSnapshot next{};
    void* ch = kenshi.GetControlledCharacter();
    if (IsValidPtr(ch)) {
        next.valid = true;
        next.rpgState = kenshi.GetCharRpgState(ch);
        next.activeHealMode = kenshi.GetPlayerHealMode();

        const char* nm = kenshi.GetCharacterName(ch);
        next.charName = (nm && *nm) ? nm : "Wanderer";

        if (ch != lastCharPtr_) {
            lastCharPtr_ = ch;
            peakBlood_ = 50.0f;
            hasLastPos_ = false;
        }

        // 1. Blood (+0x70) & Hunger (+0x60) & medical status flags
        void* med = kenshi.GetMedicalSystem(ch);
        if (IsValidPtr(med)) {
            float b = ReadField<float>(med, Off::MED_BLOOD, 50.0f);
            if (!std::isfinite(b)) b = 50.0f;
            next.blood = b;
            if (b > peakBlood_ && b <= 500.0f) {
                peakBlood_ = (b > 75.0f) ? std::max(100.0f, b) : ((b > 50.0f) ? 75.0f : 50.0f);
            }
            next.maxBlood = std::max(50.0f, peakBlood_);

            float h = ReadField<float>(med, kMedHungerOffset, 300.0f);
            if (!std::isfinite(h) || h < 0.0f || h > 5000.0f) h = 300.0f;
            next.hunger = h;
            next.maxHunger = std::max(300.0f, h);

            next.crippled    = ReadField<uint8_t>(med, Off::MED_CRIPPLED, 0) != 0;
            next.unconscious = ReadField<uint8_t>(med, Off::MED_UNCONSCIOUS, 0) != 0;
            next.dead        = ReadField<uint8_t>(med, Off::MED_DEAD, 0) != 0;
        }

        // 2. All 7 Limbs (flesh + stun + maxHealth + robotic + severed)
        static const char* const kLimbLabels[LIMB_COUNT] = {
            "Head", "Chest", "Stomach", "Left Arm", "Right Arm", "Left Leg", "Right Leg"
        };
        for (int i = 0; i < LIMB_COUNT; ++i) {
            next.limbs[i].label = kLimbLabels[i];
        }

        auto parts = kenshi.GetHealthParts(ch);
        int torsoSeen = 0;
        for (const auto& hp : parts) {
            int slot = -1;
            switch (hp.partType) {
                case PART_HEAD:
                    slot = LIMB_HEAD;
                    break;
                case PART_TORSO:
                    slot = (torsoSeen++ == 0) ? LIMB_CHEST : LIMB_STOMACH;
                    break;
                case PART_ARM:
                    slot = (hp.side == SIDE_LEFT) ? LIMB_LEFT_ARM : LIMB_RIGHT_ARM;
                    break;
                case PART_LEG:
                    slot = (hp.side == SIDE_LEFT) ? LIMB_LEFT_LEG : LIMB_RIGHT_LEG;
                    break;
                default:
                    break;
            }
            if (slot < 0 || slot >= LIMB_COUNT) continue;

            HudLimbSnapshot& dst = next.limbs[slot];
            dst.present   = true;
            dst.flesh     = std::isfinite(hp.flesh) ? hp.flesh : 100.0f;
            dst.stun      = std::isfinite(hp.stun) ? std::max(0.0f, hp.stun) : 0.0f;
            dst.maxHealth = (std::isfinite(hp.maxHealth) && hp.maxHealth > 1.0f) ? hp.maxHealth : 100.0f;

            if (IsValidPtr(hp.partPtr)) {
                dst.robotic = IsValidPtr(ReadField<void*>(hp.partPtr, Off::HPS_ROBOT_LIMB, nullptr));
                float wear = ReadField<float>(hp.partPtr, Off::HPS_WEAR_DAMAGE, 0.0f);
                dst.wear = std::isfinite(wear) ? std::max(0.0f, wear) : 0.0f;
            }
            bool isExtremity = (hp.partType == PART_ARM || hp.partType == PART_LEG);
            dst.severed = isExtremity && !dst.robotic && (dst.flesh <= -dst.maxHealth + 0.5f);
        }

        // 3. Equipped weapon style, damage & live RPG skill tier
        WeaponInfo wi = kenshi.GetWeaponInfo(ch);
        next.weaponStyle       = wi.style;
        next.weaponStyleName   = WeaponStyleToName(wi.style);
        next.weaponCutDamage   = wi.cutDamage;
        next.weaponBluntDamage = wi.bluntDamage;
        next.weaponDrawn       = wi.isDrawn;
        float effSkill = (GetConfig().debugSkillLevelOverride >= 0)
            ? static_cast<float>(GetConfig().debugSkillLevelOverride)
            : wi.skillLevel;
        next.weaponSkillLevel  = effSkill;
        if (wi.style == WSTYLE_CROSSBOW) {
            next.skillUnlockTag = "Crossbow";
        } else {
            MeleeArchetype arch = DetectMeleeArchetype(wi.style, wi.weaponName.c_str());
            next.skillUnlockTag = GetSkillUnlockTag(static_cast<int>(arch), effSkill);
        }

        // 4. Current movement stance + sprint factor
        next.sprintFactor = std::clamp(wasd.GetSprintFactor(), 0.0f, 1.0f);
        next.isMoving     = wasd.IsMoving();
        bool stealth = ReadField<uint8_t>(ch, Off::CHAR_STEALTH_MODE, 0) != 0;

        // Track horizontal speed to distinguish WALK / JOG / RUN when GetSpeedMode() isn't exposed
        uint64_t nowMs = GetTickCount64();
        Vec3 pos = kenshi.GetCharacterPosition(ch);
        if (pos.IsFinite()) {
            if (hasLastPos_ && nowMs > lastSampleTickMs_) {
                float dt = static_cast<float>(nowMs - lastSampleTickMs_) * 0.001f;
                if (dt >= 0.01f && dt <= 0.5f && next.isMoving && !wasd.IsAirborne() && !wasd.IsSprinting() && !stealth) {
                    float dx = pos.x - lastCharPos_.x;
                    float dz = pos.z - lastCharPos_.z;
                    float horizSpeed = std::sqrt(dx * dx + dz * dz) / dt;
                    if (horizSpeed > 3.0f) {
                        if (horizSpeed < 26.0f)      lastGroundStance_ = MovementStance::Walk;
                        else if (horizSpeed < 48.0f) lastGroundStance_ = MovementStance::Jog;
                        else                         lastGroundStance_ = MovementStance::Run;
                    }
                }
            }
            lastCharPos_ = pos;
            hasLastPos_ = true;
            lastSampleTickMs_ = nowMs;
        }

        int explicitSpeedMode = QuerySpeedModeIfAvailable(wasd);
        if (explicitSpeedMode == 0)      lastGroundStance_ = MovementStance::Walk;
        else if (explicitSpeedMode == 1) lastGroundStance_ = MovementStance::Jog;
        else if (explicitSpeedMode == 2) lastGroundStance_ = MovementStance::Run;

        if (wasd.IsAirborne()) {
            next.stance = MovementStance::Airborne;
        } else if (stealth) {
            next.stance = MovementStance::Sneak;
        } else if (wasd.IsSprinting()) {
            next.stance = MovementStance::Sprint;
        } else if (wasd.IsAutoRunning()) {
            next.stance = MovementStance::AutoRun;
        } else {
            next.stance = lastGroundStance_;
        }
        next.stanceName = StanceToName(next.stance);
    }

    // 5. Full Player Squad List (PlayerInterface::playerCharacters Lektor at +0x2B0)
    void* pi = kenshi.GetPlayerInterface();
    if (IsValidPtr(pi)) {
        const auto* listPtr = reinterpret_cast<const Lektor<void*>*>(
            reinterpret_cast<const uint8_t*>(pi) + Off::PI_PLAYER_CHARS);
        if (IsValidPtr(listPtr) && IsValidPtr(listPtr->stuff) && listPtr->count > 0 && listPtr->count <= 512) {
            uint32_t take = std::min<uint32_t>(listPtr->count, static_cast<uint32_t>(kMaxSquadMembers));
            next.squad.reserve(take);
            for (uint32_t i = 0; i < take; ++i) {
                void* member = listPtr->stuff[i];
                if (!IsValidPtr(member)) continue;

                HudSquadMember sm{};
                sm.slotNumber = static_cast<int>(next.squad.size()) + 1;
                const char* mName = kenshi.GetCharacterName(member);
                if (mName && *mName) {
                    sm.name = mName;
                } else {
                    char fallback[32];
                    std::snprintf(fallback, sizeof(fallback), "Squad %d", sm.slotNumber);
                    sm.name = fallback;
                }
                sm.isControlled = (member == ch);

                void* mMed = kenshi.GetMedicalSystem(member);
                if (IsValidPtr(mMed)) {
                    sm.unconscious = ReadField<uint8_t>(mMed, Off::MED_UNCONSCIOUS, 0) != 0;
                    sm.dead        = ReadField<uint8_t>(mMed, Off::MED_DEAD, 0) != 0;
                }

                auto mParts = kenshi.GetHealthParts(member);
                float sumFlesh = 0.0f;
                float sumMax   = 0.0f;
                for (const auto& p : mParts) {
                    float mx = (std::isfinite(p.maxHealth) && p.maxHealth > 1.0f) ? p.maxHealth : 100.0f;
                    float fl = std::isfinite(p.flesh) ? std::clamp(p.flesh, 0.0f, mx) : mx;
                    sumFlesh += fl;
                    sumMax   += mx;
                }
                sm.hpPercent = (sumMax > 1.0f) ? std::clamp(sumFlesh / sumMax, 0.0f, 1.0f) : 1.0f;
                if (sm.dead) sm.hpPercent = 0.0f;

                next.squad.push_back(std::move(sm));
            }
        }
    }

    std::lock_guard<std::mutex> lock(snapMutex_);
    snapshot_ = std::move(next);
}

HudSnapshot FPHud::GetSnapshot() const {
    std::lock_guard<std::mutex> lock(snapMutex_);
    return snapshot_;
}

void FPHud::DrawOverlay(
    ImDrawList* dl,
    float sw,
    float sh,
    const CombatRenderSnapshot& combatSnap,
    const char* interactPrompt,
    const char* secondaryHint)
{
    if (!dl || sw <= 1.0f || sh <= 1.0f || !combatSnap.fpEnabled) return;

    const auto& cfg = GetConfig();
    HudSnapshot snap = GetSnapshot();

    // 0. Visceral Stagger / Stumble & Unconscious / Playing Dead Screen-Edge Feedback!
    if (combatSnap.playerStumbling || combatSnap.stumbleAlpha > 0.03f) {
        float a = combatSnap.playerStumbling ? std::max(0.75f, combatSnap.stumbleAlpha) : combatSnap.stumbleAlpha;
        int edgeA = static_cast<int>(std::clamp(a, 0.0f, 1.0f) * 145.0f);
        ImU32 vigOuter = IM_COL32(190, 38, 22, edgeA);
        ImU32 vigInner = IM_COL32(190, 38, 22, 0);
        float bandH = sh * 0.16f;
        float bandW = sw * 0.11f;
        // Top, bottom, left, right crimson-amber stagger vignette
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw, bandH), vigOuter, vigOuter, vigInner, vigInner);
        dl->AddRectFilledMultiColor(ImVec2(0, sh - bandH), ImVec2(sw, sh), vigInner, vigInner, vigOuter, vigOuter);
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(bandW, sh), vigOuter, vigInner, vigInner, vigOuter);
        dl->AddRectFilledMultiColor(ImVec2(sw - bandW, 0), ImVec2(sw, sh), vigInner, vigOuter, vigOuter, vigInner);

        if (combatSnap.playerStumbling) {
            ImFont* font = ImGui::GetFont();
            const char* label = "STAGGERED!";
            ImVec2 sz = MeasureText(font, 18.0f, label);
            float bx = (sw - sz.x) * 0.5f;
            float by = sh * 0.5f + 46.0f;
            dl->AddRectFilled(ImVec2(bx - 12.0f, by - 4.0f), ImVec2(bx + sz.x + 12.0f, by + sz.y + 6.0f),
                              IM_COL32(36, 10, 8, 205), 4.0f);
            dl->AddRect(ImVec2(bx - 12.0f, by - 4.0f), ImVec2(bx + sz.x + 12.0f, by + sz.y + 6.0f),
                        IM_COL32(255, 115, 64, 235), 4.0f, 1.4f);
            DrawShadowText(dl, font, 18.0f, ImVec2(bx, by), IM_COL32(255, 165, 96, 255), label);
        }
    }

    const bool isDead = (snap.valid && snap.dead);
    const bool isUnconscious = !isDead && (combatSnap.playerUnconscious || (snap.valid && snap.unconscious));
    const bool isPlayingDead = !isDead && combatSnap.playerPlayingDead;

    if (isDead || isUnconscious) {
        // Atmospheric darkened blackout vignette
        ImU32 darkEdge = IM_COL32(6, 4, 4, 215);
        ImU32 darkMid  = IM_COL32(6, 4, 4, 45);
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sw, sh * 0.28f), darkEdge, darkEdge, darkMid, darkMid);
        dl->AddRectFilledMultiColor(ImVec2(0, sh * 0.72f), ImVec2(sw, sh), darkMid, darkMid, darkEdge, darkEdge);
    }

    if (isDead) {
        ImFont* font = ImGui::GetFont();
        const char* statusTxt = "DEAD";
        ImU32 statusCol = IM_COL32(235, 65, 58, 245);
        ImVec2 sz = MeasureText(font, 22.0f, statusTxt);
        float bx = (sw - sz.x) * 0.5f;
        float by = sh * 0.16f;
        dl->AddRectFilled(ImVec2(bx - 18.0f, by - 6.0f), ImVec2(bx + sz.x + 18.0f, by + sz.y + 8.0f),
                          IM_COL32(12, 10, 10, 210), 4.0f);
        dl->AddRect(ImVec2(bx - 18.0f, by - 6.0f), ImVec2(bx + sz.x + 18.0f, by + sz.y + 8.0f),
                    statusCol, 4.0f, 1.4f);
        DrawShadowText(dl, font, 22.0f, ImVec2(bx, by), statusCol, statusTxt);
    } else if (isPlayingDead || isUnconscious) {
        ImFont* font = ImGui::GetFont();
        char stateBuf[96];
        ImU32 colTxt;
        ImU32 colBorder;
        if (isPlayingDead) {
            std::snprintf(stateBuf, sizeof(stateBuf), "PLAYING DEAD - Press [SPACE] or [W/A/S/D] to Stand Up");
            colTxt    = IM_COL32(255, 218, 102, 248);
            colBorder = IM_COL32(235, 190, 95, 215);
        } else if (combatSnap.playerKoTimerSec > 0.5f) {
            std::snprintf(stateBuf, sizeof(stateBuf), "UNCONSCIOUS (%.0fs)", combatSnap.playerKoTimerSec);
            colTxt    = IM_COL32(255, 118, 96, 245);
            colBorder = IM_COL32(205, 78, 65, 210);
        } else {
            std::snprintf(stateBuf, sizeof(stateBuf), "UNCONSCIOUS - Recovering...");
            colTxt    = IM_COL32(255, 165, 110, 240);
            colBorder = IM_COL32(215, 128, 75, 205);
        }
        ImVec2 ssz = MeasureText(font, 16.0f, stateBuf);
        float px = (sw - ssz.x) * 0.5f - 16.0f;
        float py = sh * 0.72f;
        dl->AddRectFilled(ImVec2(px, py), ImVec2(px + ssz.x + 32.0f, py + ssz.y + 16.0f), IM_COL32(12, 11, 10, 218), 5.0f);
        dl->AddRect(ImVec2(px, py), ImVec2(px + ssz.x + 32.0f, py + ssz.y + 16.0f), colBorder, 5.0f, 1.5f);
        DrawShadowText(dl, font, 16.0f, ImVec2(px + 16.0f, py + 8.0f), colTxt, stateBuf);
    }

    // 1. Clean Top-Center Compass Strip + Tracked Quest Waypoint Diamond Pip!
    float camYaw = GetFPCamera().GetYaw();
    DrawCompassStrip(dl, sw, camYaw);
    GetQuestUI().DrawCompassWaypointPip(dl, sw, camYaw);

    // 2. Sleek Chivalry 2 / Mount & Blade Directional Melee Crosshair (or Crossbow Reticle) + Contextual Prompt
    DrawDirectionalCrosshair(dl, sw, sh, combatSnap, interactPrompt, secondaryHint);

    // 3. Custom Bottom-Left Character Vitals + 7-Limb Paperdoll & Bottom-Center Squad Bar
    if (ShouldShowCustomFpPanels(cfg, customHudOverride_)) {
        if (snap.valid) {
            DrawVitalsAndPaperdoll(dl, sw, sh, snap, combatSnap);
        }
        if (!snap.squad.empty()) {
            DrawSquadBar(dl, sw, sh, snap);
        }
    }
}

void FPHud::DrawCompassStrip(ImDrawList* dl, float sw, float yawRad) const {
    const float cx = sw * 0.5f;
    const float barW = std::clamp(sw * 0.28f, 280.0f, 420.0f);
    const float barH = 26.0f;
    const float topY = 16.0f;
    const float leftX = cx - barW * 0.5f;
    const float rightX = cx + barW * 0.5f;

    // Feathered obsidian gradient backdrop (fades out cleanly at both ends)
    const float fadeW = barW * 0.22f;
    const ImU32 colEdge = IM_COL32(12, 11, 10, 0);
    const ImU32 colMid  = IM_COL32(14, 13, 12, 185);
    dl->AddRectFilledMultiColor(ImVec2(leftX, topY), ImVec2(leftX + fadeW, topY + barH), colEdge, colMid, colMid, colEdge);
    dl->AddRectFilled(ImVec2(leftX + fadeW, topY), ImVec2(rightX - fadeW, topY + barH), colMid);
    dl->AddRectFilledMultiColor(ImVec2(rightX - fadeW, topY), ImVec2(rightX, topY + barH), colMid, colEdge, colEdge, colMid);

    // Subtle bronze top & bottom rails fading toward edges
    auto drawFadedRail = [&](float y, int peakAlpha) {
        const int segs = 12;
        for (int i = 0; i < segs; ++i) {
            float t0 = static_cast<float>(i) / static_cast<float>(segs);
            float t1 = static_cast<float>(i + 1) / static_cast<float>(segs);
            float tm = 0.5f * (t0 + t1);
            float edgeDist = 1.0f - std::fabs(tm * 2.0f - 1.0f);
            float aFactor = std::clamp(edgeDist * 2.8f, 0.0f, 1.0f);
            ImU32 c = IM_COL32(175, 142, 86, static_cast<int>(peakAlpha * aFactor));
            dl->AddLine(ImVec2(leftX + barW * t0, y), ImVec2(leftX + barW * t1, y), c, 1.0f);
        }
    };
    drawFadedRail(topY, 175);
    drawFadedRail(topY + barH, 135);

    // Center golden pointer chevron
    ImVec2 ptr[3] = {
        {cx - 4.5f, topY - 4.0f},
        {cx + 4.5f, topY - 4.0f},
        {cx,        topY + 2.5f}
    };
    dl->AddTriangleFilled(ptr[0], ptr[1], ptr[2], kColGoldAccent);

    // Convert camera yaw to compass heading [0, 360) where turning mouse RIGHT increases heading N->E->S->W
    if (!std::isfinite(yawRad)) yawRad = 0.0f;
    float headingDeg = std::fmod(-yawRad * RAD2DEG, 360.0f);
    if (headingDeg < 0.0f) headingDeg += 360.0f;

    const float visibleSpanDeg = 170.0f;
    const float pxPerDeg = barW / visibleSpanDeg;
    ImFont* font = ImGui::GetFont();

    dl->PushClipRect(ImVec2(leftX, topY - 2.0f), ImVec2(rightX, topY + barH + 2.0f), true);

    // Draw 15-degree tick marks and 45-degree cardinal/intercardinal labels
    static const char* const kCardinals[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    for (int deg = 0; deg < 360; deg += 15) {
        float delta = static_cast<float>(deg) - headingDeg;
        while (delta > 180.0f)  delta -= 360.0f;
        while (delta < -180.0f) delta += 360.0f;

        if (std::fabs(delta) > visibleSpanDeg * 0.52f) continue;

        float x = cx + delta * pxPerDeg;
        float normDist = std::fabs(delta) / (visibleSpanDeg * 0.5f);
        float alphaF = std::clamp(1.0f - std::pow(normDist, 2.4f), 0.0f, 1.0f);
        int alpha = static_cast<int>(alphaF * 245.0f);
        if (alpha <= 4) continue;

        bool isCardinal      = (deg % 90 == 0);
        bool isIntercardinal = (deg % 45 == 0) && !isCardinal;

        if (isCardinal || isIntercardinal) {
            const char* lbl = kCardinals[deg / 45];
            float fSize = isCardinal ? 15.0f : 12.5f;
            ImU32 txtCol = (deg == 0)
                ? IM_COL32(248, 200, 96, alpha)
                : (isCardinal ? IM_COL32(244, 236, 218, alpha) : IM_COL32(188, 172, 144, static_cast<int>(alpha * 0.85f)));

            ImVec2 tsz = MeasureText(font, fSize, lbl);
            float tx = x - tsz.x * 0.5f;
            float ty = topY + (barH - tsz.y) * 0.5f + 1.0f;

            // Small vertical notch on top rail
            dl->AddLine(
                ImVec2(x, topY + 1.0f),
                ImVec2(x, topY + (isCardinal ? 5.0f : 3.5f)),
                WithAlpha(kColGoldAccent, static_cast<int>(alpha * 0.75f)),
                isCardinal ? 1.5f : 1.0f);

            dl->AddText(font, fSize, ImVec2(tx + 1.0f, ty + 1.0f), IM_COL32(0, 0, 0, static_cast<int>(alpha * 0.65f)), lbl);
            dl->AddText(font, fSize, ImVec2(tx, ty), txtCol, lbl);
        } else {
            // Subtle minor 15-degree tick
            dl->AddLine(
                ImVec2(x, topY + barH - 6.0f),
                ImVec2(x, topY + barH - 1.5f),
                IM_COL32(158, 134, 96, static_cast<int>(alpha * 0.55f)),
                1.0f);
        }
    }

    dl->PopClipRect();
}

void FPHud::DrawDirectionalCrosshair(
    ImDrawList* dl,
    float sw,
    float sh,
    const CombatRenderSnapshot& combatSnap,
    const char* interactPrompt,
    const char* secondaryHint) const
{
    const auto& cfg = GetConfig();
    const float cx = sw * 0.5f;
    const float cy = sh * 0.5f;
    const float now = static_cast<float>(ImGui::GetTime());
    const float pulse = 0.5f + 0.5f * std::sin(now * 7.5f);
    ImFont* font = ImGui::GetFont();

    if (cfg.drawCrosshair) {
        if (combatSnap.crossbowEquipped) {
            const float ads = std::clamp(combatSnap.crossbowAdsBlend, 0.0f, 1.0f);
            const WeaponModStats xbowMods = GetWeaponMods().GetActiveWeaponStats();
            const float camFovRad = std::clamp(combatSnap.camFovDeg, 10.0f, 125.0f) * DEG2RAD;
            const float tanHalfFov = std::max(0.05f, std::tan(camFovRad * 0.5f));
            const float focalPx = (sh * 0.5f) / tanHalfFov;
            const float swayX = std::clamp(std::tan(combatSnap.aimSwayYawRad) * focalPx, -sw * 0.15f, sw * 0.15f);
            const float swayY = std::clamp(-std::tan(combatSnap.aimSwayPitchRad) * focalPx, -sh * 0.15f, sh * 0.15f);
            const float rx = cx + swayX;
            const float ry = cy + swayY;

            // Subtle cinematic ADS peripheral focus vignette when zoomed in on Iron Sights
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

            // Dynamic bloom 4-tick reticle projected directly from angular bloom & live camera FOV
            float tickAlpha = std::clamp(1.0f - ads * 1.15f, 0.0f, 1.0f);
            int ta = static_cast<int>(tickAlpha * 225.0f);
            ImU32 tickCol = combatSnap.aimedLimb.valid ? IM_COL32(255, 72, 72, ta)
                          : combatSnap.crossbowLoaded  ? IM_COL32(245, 240, 225, ta)
                                                       : IM_COL32(255, 195, 85, ta);
            if (ta > 10) {
                float gap = (combatSnap.crossbowBloomRad > 1e-4f)
                    ? std::clamp((std::tan(combatSnap.crossbowBloomRad) / tanHalfFov) * (sh * 0.5f), 3.0f, 85.0f)
                    : (combatSnap.crossbowLoaded ? (7.0f - 3.0f * ads) : 12.0f);
                float len = 9.0f;
                auto drawXbowTick = [&](float x0, float y0, float x1, float y1) {
                    dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(0, 0, 0, ta / 2), 3.2f);
                    dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), tickCol, 1.8f);
                };
                drawXbowTick(rx - gap - len, ry, rx - gap, ry);
                drawXbowTick(rx + gap, ry, rx + gap + len, ry);
                drawXbowTick(rx, ry - gap - len, rx, ry - gap);
                drawXbowTick(rx, ry + gap, rx, ry + gap + len);
            }

            // Clean center pinpoint sight dot (suppressed when an optical scope/reflex sight is active in ADS!)
            bool suppressPinpointDot = (xbowMods.optic != OPTIC_IRON && ads > 0.35f);
            if (!suppressPinpointDot) {
                ImU32 dotCol = combatSnap.aimedLimb.valid ? IM_COL32(255, 70, 70, 245)
                             : (ads > 0.4f)               ? IM_COL32(120, 245, 255, 215)
                                                          : IM_COL32(250, 245, 230, 210);
                dl->AddCircleFilled(ImVec2(rx, ry), (ads > 0.5f) ? 1.6f : 1.9f, dotCol);
            }

            // Circular reload progress ring when cranking bowstring
            if (combatSnap.crossbowReloading) {
                float frac = std::clamp(combatSnap.crossbowReloadFrac, 0.0f, 1.0f);
                constexpr float kRingR = 16.0f;
                dl->AddCircle(ImVec2(cx, cy), kRingR, IM_COL32(15, 16, 20, 175), 32, 3.0f);
                if (frac > 0.01f) {
                    dl->PathClear();
                    dl->PathArcTo(ImVec2(cx, cy), kRingR, -PI * 0.5f, -PI * 0.5f + 2.0f * PI * frac, 32);
                    dl->PathStroke(IM_COL32(255, 208, 78, 240), 2.8f, 0);
                }
            }
        } else {
            // Choose live combat state color
            ImU32 mainCol;
            if (combatSnap.blocking) {
                mainCol = combatSnap.parryReady
                    ? LerpColor(IM_COL32(60, 232, 255, 255), IM_COL32(190, 252, 255, 255), pulse)
                    : IM_COL32(115, 215, 245, 235);
            } else if (combatSnap.aimedLimb.valid) {
                mainCol = LerpColor(IM_COL32(255, 198, 68, 255), IM_COL32(246, 68, 56, 255), pulse);
            } else if (combatSnap.swingActive) {
                mainCol = IM_COL32(255, 218, 118, 250);
            } else {
                mainCol = IM_COL32(240, 234, 218, 205);
            }

            // Center precision diamond reticle
            const float dRad = combatSnap.aimedLimb.valid ? 3.2f : 2.4f;
            ImVec2 diamond[4] = {
                {cx,        cy - dRad},
                {cx + dRad, cy},
                {cx,        cy + dRad},
                {cx - dRad, cy}
            };
            ImVec2 diamondShadow[4] = {
                {cx,             cy - dRad - 1.2f},
                {cx + dRad + 1.2f, cy},
                {cx,             cy + dRad + 1.2f},
                {cx - dRad - 1.2f, cy}
            };
            dl->AddConvexPolyFilled(diamondShadow, 4, IM_COL32(0, 0, 0, 165));
            dl->AddConvexPolyFilled(diamond, 4, mainCol);

            // Minimal 4-spoke hairline ticks
            const float gap = combatSnap.swingActive ? 11.0f : (combatSnap.aimedLimb.valid ? 6.5f : 8.0f);
            const float len = combatSnap.aimedLimb.valid ? 6.5f : 5.0f;
            auto drawTick = [&](float x0, float y0, float x1, float y1) {
                dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(0, 0, 0, 145), 3.0f);
                dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), mainCol, 1.5f);
            };
            drawTick(cx - gap - len, cy, cx - gap, cy);
            drawTick(cx + gap, cy, cx + gap + len, cy);
            drawTick(cx, cy - gap - len, cx, cy - gap);
            drawTick(cx, cy + gap, cx, cy + gap + len);

            // Directional Swing Chevron (Mount & Blade / Chivalry 2 style)
            float dirAngle = 0.0f; // radians: 0=Right, PI=Left, -PI/2=Top(Overhead), +PI/2=Bottom(Thrust)
            bool isThrust = false;
            switch (combatSnap.swingDir) {
                case CUT_RIGHT:    dirAngle = 0.0f; break;
                case CUT_LEFT:     dirAngle = PI; break;
                case CUT_DOWNWARD: dirAngle = -PI * 0.5f; break;
                case CUT_THRUST:   dirAngle = PI * 0.5f; isThrust = true; break;
                case CUT_UPWARD:
                case CUT_LOW:      dirAngle = PI * 0.5f; break;
                default:           dirAngle = 0.0f; break;
            }

            const float chevDist = (combatSnap.swingActive ? 22.0f : 18.5f) + (combatSnap.aimedLimb.valid ? pulse * 1.5f : 0.0f);
            const float ca = std::cos(dirAngle);
            const float sa = std::sin(dirAngle);
            // Perpendicular tangent vector
            const float tx = -sa;
            const float ty =  ca;

            ImU32 chevCol = combatSnap.blocking
                ? WithAlpha(mainCol, 240)
                : (combatSnap.swingActive
                    ? IM_COL32(255, 224, 126, 255)
                    : (combatSnap.aimedLimb.valid ? mainCol : IM_COL32(226, 198, 138, 195)));

            if (isThrust) {
                // Sleek twin forward-thrust dart chevron below center
                ImVec2 tip(cx + ca * (chevDist + 5.0f), cy + sa * (chevDist + 5.0f));
                ImVec2 wL (cx + ca * (chevDist - 2.0f) + tx * 7.0f, cy + sa * (chevDist - 2.0f) + ty * 7.0f);
                ImVec2 wR (cx + ca * (chevDist - 2.0f) - tx * 7.0f, cy + sa * (chevDist - 2.0f) - ty * 7.0f);
                ImVec2 notch(cx + ca * (chevDist + 1.0f), cy + sa * (chevDist + 1.0f));

                dl->AddLine(wL, tip, IM_COL32(0, 0, 0, 150), 4.0f);
                dl->AddLine(wR, tip, IM_COL32(0, 0, 0, 150), 4.0f);
                dl->AddLine(wL, tip, chevCol, 2.2f);
                dl->AddLine(wR, tip, chevCol, 2.2f);
                dl->AddCircleFilled(notch, 1.8f, chevCol);
            } else {
                // Crisp curved slash chevron pointing along swing angle
                ImVec2 tip(cx + ca * (chevDist + 4.5f), cy + sa * (chevDist + 4.5f));
                ImVec2 wL (cx + ca * (chevDist - 2.5f) + tx * 8.5f, cy + sa * (chevDist - 2.5f) + ty * 8.5f);
                ImVec2 wR (cx + ca * (chevDist - 2.5f) - tx * 8.5f, cy + sa * (chevDist - 2.5f) - ty * 8.5f);

                dl->AddLine(wL, tip, IM_COL32(0, 0, 0, 155), 4.2f);
                dl->AddLine(wR, tip, IM_COL32(0, 0, 0, 155), 4.2f);
                dl->AddLine(wL, tip, chevCol, 2.2f);
                dl->AddLine(wR, tip, chevCol, 2.2f);
            }

            // Parry / Guard glowing arc ring around reticle when blocking
            if (combatSnap.blocking) {
                float ringR = combatSnap.parryReady ? (15.5f + pulse * 2.5f) : 15.0f;
                dl->AddCircle(ImVec2(cx, cy), ringR, WithAlpha(mainCol, combatSnap.parryReady ? 225 : 140), 28, combatSnap.parryReady ? 2.2f : 1.4f);
            } else if (combatSnap.heavyChargeFrac > 0.02f) {
                // Sleek golden radial Heavy Attack charge arc around the melee reticle!
                float ch = std::clamp(combatSnap.heavyChargeFrac, 0.0f, 1.0f);
                bool maxCharge = (ch >= 0.95f);
                float ringR = maxCharge ? (16.5f + pulse * 1.8f) : 16.0f;
                ImU32 arcCol = maxCharge ? IM_COL32(255, 130, 52, 248)
                             : (combatSnap.heavyChargeReady ? IM_COL32(255, 208, 78, 242) : IM_COL32(232, 212, 154, 190));
                dl->AddCircle(ImVec2(cx, cy), ringR, IM_COL32(14, 12, 10, 150), 32, 3.0f);
                dl->PathClear();
                dl->PathArcTo(ImVec2(cx, cy), ringR, -PI * 0.5f, -PI * 0.5f + 2.0f * PI * ch, 32);
                dl->PathStroke(arcCol, maxCharge ? 3.2f : 2.5f, 0);
            }
        }

        // Crisp 4-tick X Hit Marker at screen center (gold/white body hit, crimson double-X headshot + -XX [LIMB])
        if (combatSnap.hitMarkerTimer > 0.0f) {
            const bool isHs = combatSnap.hitMarkerHeadshot;
            const float maxDur = isHs ? 0.34f : 0.24f;
            const float frac = std::clamp(combatSnap.hitMarkerTimer / maxDur, 0.0f, 1.0f);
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
            const char* lName = !combatSnap.hitMarkerLimb.empty() ? combatSnap.hitMarkerLimb.c_str() : "BODY";
            if (combatSnap.hitMarkerDamage >= 0.5f) {
                std::snprintf(hmBuf, sizeof(hmBuf), "-%.0f [%s]", combatSnap.hitMarkerDamage, lName);
            } else {
                std::snprintf(hmBuf, sizeof(hmBuf), "[%s]", lName);
            }
            ImU32 txtCol = isHs ? IM_COL32(255, 86, 74, alpha) : IM_COL32(255, 236, 172, alpha);
            float rise = (1.0f - frac) * 10.0f;
            DrawShadowText(dl, font, isHs ? 13.0f : 12.0f, ImVec2(cx + 18.0f, cy - 16.0f - rise), txtCol, hmBuf);
        }
    }

    // Track vertical offset below crosshair so Crossbow / Guard / Heavy Pill, Interact Prompt, and Target Limb Bar never collide!
    float cursorY = cy + 32.0f;

    // Crossbow status tag OR Melee Guard / Parry / Heavy / Combo pill
    if (cfg.drawCrosshair && combatSnap.crossbowEquipped) {
        if (combatSnap.crossbowReloading) {
            float frac = std::clamp(combatSnap.crossbowReloadFrac, 0.0f, 1.0f);
            char rbuf[32];
            std::snprintf(rbuf, sizeof(rbuf), "RELOADING %d%%", static_cast<int>(frac * 100.0f));
            ImVec2 tsz = MeasureText(font, 12.0f, rbuf);
            float pw = tsz.x + 16.0f;
            float ph = tsz.y + 6.0f;
            ImVec2 pMin(cx - pw * 0.5f, cursorY);
            ImVec2 pMax(cx + pw * 0.5f, cursorY + ph);
            dl->AddRectFilled(pMin, pMax, IM_COL32(20, 16, 10, 195), 3.0f);
            dl->AddRect(pMin, pMax, IM_COL32(255, 208, 78, 225), 3.0f, 1.1f);
            DrawShadowText(dl, font, 12.0f, ImVec2(pMin.x + 8.0f, pMin.y + 3.0f), IM_COL32(255, 222, 115, 245), rbuf);
            cursorY += ph + 6.0f;
        } else if (!combatSnap.crossbowLoaded && !combatSnap.crossbowHasAmmo) {
            const char* noBolt = "[OUT OF BOLTS]";
            ImVec2 tsz = MeasureText(font, 12.0f, noBolt);
            float pw = tsz.x + 16.0f;
            float ph = tsz.y + 6.0f;
            ImVec2 pMin(cx - pw * 0.5f, cursorY);
            ImVec2 pMax(cx + pw * 0.5f, cursorY + ph);
            dl->AddRectFilled(pMin, pMax, IM_COL32(28, 10, 10, 205), 3.0f);
            dl->AddRect(pMin, pMax, IM_COL32(255, 85, 85, 235), 3.0f, 1.2f);
            DrawShadowText(dl, font, 12.0f, ImVec2(pMin.x + 8.0f, pMin.y + 3.0f), IM_COL32(255, 95, 95, 250), noBolt);
            cursorY += ph + 6.0f;
        } else if (combatSnap.crossbowAdsBlend > 0.55f) {
            const WeaponModStats xbowMods = GetWeaponMods().GetActiveWeaponStats();
            const char* opticLbl = (xbowMods.opticName && *xbowMods.opticName) ? xbowMods.opticName : "Iron Sights";
            char aimBuf[72];
            if (combatSnap.aimedLimb.valid) {
                std::snprintf(aimBuf, sizeof(aimBuf), "%s  %.0fm", opticLbl, combatSnap.aimedLimb.distance * 0.1f);
            } else {
                std::snprintf(aimBuf, sizeof(aimBuf), "%s", opticLbl);
            }
            ImVec2 tsz = MeasureText(font, 12.0f, aimBuf);
            float pw = tsz.x + 16.0f;
            float ph = tsz.y + 6.0f;
            ImVec2 pMin(cx - pw * 0.5f, cursorY);
            ImVec2 pMax(cx + pw * 0.5f, cursorY + ph);
            dl->AddRectFilled(pMin, pMax, IM_COL32(10, 18, 24, 195), 3.0f);
            dl->AddRect(pMin, pMax, IM_COL32(110, 224, 245, 210), 3.0f, 1.0f);
            DrawShadowText(dl, font, 12.0f, ImVec2(pMin.x + 8.0f, pMin.y + 3.0f), IM_COL32(130, 238, 255, 230), aimBuf);
            cursorY += ph + 6.0f;
        }
    } else if (cfg.drawCrosshair && combatSnap.blocking) {
        const char* lbl = combatSnap.parryReady ? "PARRY READY" : "GUARDING";
        ImVec2 tsz = MeasureText(font, 12.5f, lbl);
        float pw = tsz.x + 18.0f;
        float ph = tsz.y + 8.0f;
        ImVec2 pMin(cx - pw * 0.5f, cursorY);
        ImVec2 pMax(cx + pw * 0.5f, cursorY + ph);
        ImU32 col = combatSnap.parryReady ? kColRoboticCyan : IM_COL32(150, 212, 240, 230);

        dl->AddRectFilled(pMin, pMax, IM_COL32(10, 18, 24, 200), 3.0f);
        dl->AddRect(pMin, pMax, col, 3.0f, combatSnap.parryReady ? 1.5f : 1.0f);
        DrawShadowText(dl, font, 12.5f, ImVec2(pMin.x + 9.0f, pMin.y + 4.0f), col, lbl);
        cursorY += ph + 6.0f;
    } else if (cfg.drawCrosshair && !combatSnap.crossbowEquipped && combatSnap.heavyChargeReady) {
        bool maxCharge = (combatSnap.heavyChargeFrac >= 0.95f);
        const char* lbl = maxCharge ? "MAX HEAVY!" : "HEAVY ATTACK";
        ImVec2 tsz = MeasureText(font, 12.5f, lbl);
        float pw = tsz.x + 18.0f;
        float ph = tsz.y + 8.0f;
        ImVec2 pMin(cx - pw * 0.5f, cursorY);
        ImVec2 pMax(cx + pw * 0.5f, cursorY + ph);
        ImU32 col = maxCharge ? IM_COL32(255, 138, 62, 250) : IM_COL32(255, 214, 88, 240);

        dl->AddRectFilled(pMin, pMax, IM_COL32(24, 16, 10, 205), 3.0f);
        dl->AddRect(pMin, pMax, col, 3.0f, maxCharge ? 1.6f : 1.1f);
        DrawShadowText(dl, font, 12.5f, ImVec2(pMin.x + 9.0f, pMin.y + 4.0f), col, lbl);
        cursorY += ph + 6.0f;
    } else if (cfg.drawCrosshair && !combatSnap.crossbowEquipped && !combatSnap.activeComboMoveName.empty()) {
        char cLbl[96];
        if (combatSnap.activeComboStep > 0 && combatSnap.activeComboMax > 1) {
            std::snprintf(cLbl, sizeof(cLbl), "COMBO %d/%d  -  %s",
                          combatSnap.activeComboStep, combatSnap.activeComboMax,
                          combatSnap.activeComboMoveName.c_str());
        } else {
            std::snprintf(cLbl, sizeof(cLbl), "%s", combatSnap.activeComboMoveName.c_str());
        }
        ImVec2 tsz = MeasureText(font, 11.5f, cLbl);
        float pw = tsz.x + 16.0f;
        float ph = tsz.y + 6.0f;
        ImVec2 pMin(cx - pw * 0.5f, cursorY);
        ImVec2 pMax(cx + pw * 0.5f, cursorY + ph);
        ImU32 col = combatSnap.swingActive ? kColGoldAccent : kColWarmSand;
        dl->AddRectFilled(pMin, pMax, IM_COL32(14, 12, 10, 185), 3.0f);
        dl->AddRect(pMin, pMax, WithAlpha(col, 190), 3.0f, 1.0f);
        DrawShadowText(dl, font, 11.5f, ImVec2(pMin.x + 8.0f, pMin.y + 3.0f), col, cLbl);
        cursorY += ph + 5.0f;
    } else if (HealAnimMode healMode = GetKenshi().GetPlayerHealMode(); healMode != HealAnimMode::None) {
        const char* hLbl = "APPLYING FIRST AID";
        ImU32 hCol = IM_COL32(138, 224, 152, 245);
        switch (healMode) {
            case HealAnimMode::MedicSelf:   hLbl = "BANDAGING SELF";        hCol = IM_COL32(138, 224, 152, 245); break;
            case HealAnimMode::MedicOther:  hLbl = "TREATING ALLY";         hCol = IM_COL32(138, 224, 152, 245); break;
            case HealAnimMode::RepairSelf:  hLbl = "REPAIRING SELF";        hCol = kColRoboticCyan; break;
            case HealAnimMode::RepairOther: hLbl = "REPAIRING SKELETON";    hCol = kColRoboticCyan; break;
            case HealAnimMode::None:
            default: break;
        }
        ImVec2 tsz = MeasureText(font, 12.0f, hLbl);
        float pw = tsz.x + 18.0f;
        float ph = tsz.y + 7.0f;
        ImVec2 pMin(cx - pw * 0.5f, cursorY);
        ImVec2 pMax(cx + pw * 0.5f, cursorY + ph);
        dl->AddRectFilled(pMin, pMax, IM_COL32(12, 18, 16, 200), 3.0f);
        dl->AddRect(pMin, pMax, WithAlpha(hCol, 210), 3.0f, 1.2f);
        DrawShadowText(dl, font, 12.0f, ImVec2(pMin.x + 9.0f, pMin.y + 3.5f), hCol, hLbl);
        cursorY += ph + 6.0f;
    }

    // Contextual Interaction Prompt Pill (e.g., "[E] Talk to Barman")
    if (interactPrompt && interactPrompt[0] != '\0') {
        const float fontSize = 14.0f;
        // Parse optional leading "[KEY] Rest of text"
        std::string keyCap;
        const char* bodyText = interactPrompt;
        if (interactPrompt[0] == '[') {
            const char* closeBr = std::strchr(interactPrompt + 1, ']');
            if (closeBr && (closeBr - interactPrompt) <= 8) {
                keyCap.assign(interactPrompt + 1, static_cast<size_t>(closeBr - (interactPrompt + 1)));
                bodyText = closeBr + 1;
                while (*bodyText == ' ') ++bodyText;
            }
        }

        ImVec2 bodySz = MeasureText(font, fontSize, bodyText);
        float keyBoxW = 0.0f;
        if (!keyCap.empty()) {
            ImVec2 kSz = MeasureText(font, 13.0f, keyCap.c_str());
            keyBoxW = std::max(20.0f, kSz.x + 10.0f);
        }

        const float padX = 12.0f;
        const float gapKey = (!keyCap.empty() && *bodyText) ? 8.0f : 0.0f;
        const float pillW = padX * 2.0f + keyBoxW + gapKey + bodySz.x;
        const float pillH = 28.0f;
        ImVec2 pMin(cx - pillW * 0.5f, cursorY);
        ImVec2 pMax(cx + pillW * 0.5f, cursorY + pillH);

        DrawOrnatePanel(dl, pMin, pMax, 4.0f, false);

        float drawX = pMin.x + padX;
        if (!keyCap.empty()) {
            ImVec2 kMin(drawX, pMin.y + 4.0f);
            ImVec2 kMax(drawX + keyBoxW, pMax.y - 4.0f);
            dl->AddRectFilled(kMin, kMax, IM_COL32(46, 36, 22, 235), 2.5f);
            dl->AddRect(kMin, kMax, kColGoldAccent, 2.5f, 1.2f);
            ImVec2 kSz = MeasureText(font, 13.0f, keyCap.c_str());
            DrawShadowText(dl, font, 13.0f,
                           ImVec2(kMin.x + (keyBoxW - kSz.x) * 0.5f, kMin.y + (kMax.y - kMin.y - kSz.y) * 0.5f),
                           kColGoldAccent, keyCap.c_str());
            drawX += keyBoxW + gapKey;
        }
        if (*bodyText) {
            DrawShadowText(dl, font, fontSize,
                           ImVec2(drawX, pMin.y + (pillH - bodySz.y) * 0.5f),
                           kColParchment, bodyText);
        }
        cursorY += pillH + 6.0f;

        if (secondaryHint && secondaryHint[0] != '\0') {
            const float hintSize = 11.5f;
            ImVec2 hSz = MeasureText(font, hintSize, secondaryHint);
            const float hPadX = 10.0f;
            const float hPillW = hSz.x + hPadX * 2.0f;
            const float hPillH = hSz.y + 6.0f;
            ImVec2 hMin(cx - hPillW * 0.5f, cursorY);
            ImVec2 hMax(cx + hPillW * 0.5f, hMin.y + hPillH);
            dl->AddRectFilled(hMin, hMax, IM_COL32(12, 11, 10, 188), 3.0f);
            dl->AddRect(hMin, hMax, kColBronzeSubtle, 3.0f, 1.0f);
            DrawShadowText(dl, font, hintSize,
                           ImVec2(hMin.x + hPadX, hMin.y + (hPillH - hSz.y) * 0.5f),
                           kColWarmSand, secondaryHint);
            cursorY = hMax.y + 6.0f;
        }
    }

    // Unified Non-Flashing On-Target All-Limbs Card (shows all 7 limbs cleanly on the target!)
    if (cfg.drawLimbHud && combatSnap.targetCard.valid) {
        const auto& tc = combatSnap.targetCard;
        const float cardW = 214.0f;
        const float cardH = 88.0f;

        // Rock-steady upper-hemisphere anchor: tracks above the target's head when comfortably in view,
        // and smoothly holds below the top compass (or Honor Duel Banner) when close or off-top so it
        // NEVER flips across the crosshair or overlaps the Honor Duel Banner!
        const bool duelActive = GetQuestEngine().CaptureHudSnapshot().duel.active;
        const float minTopY   = duelActive ? 158.0f : 62.0f;
        const float maxAboveY = std::max(minTopY, cy - cardH - 36.0f);
        float targetX = cx - cardW * 0.5f;
        float targetY = minTopY;
        if (combatSnap.viewProjValid && tc.anchorWorldPos.IsFinite() && tc.distance > 6.0f) {
            float sx = 0.0f, sy = 0.0f;
            if (combatSnap.viewProj.ProjectPoint(tc.anchorWorldPos, sw, sh, sx, sy) &&
                sx > -cardW && sx < sw + cardW && sy > -240.0f && sy < sh + 80.0f) {
                targetX = sx - cardW * 0.5f;
                targetY = sy - cardH - 10.0f;
            }
        }
        targetX = std::clamp(targetX, 16.0f, std::max(16.0f, sw - cardW - 16.0f));
        targetY = std::clamp(targetY, minTopY, maxAboveY);

        static void* s_lastCardChar = nullptr;
        static float s_smoothCardX  = 0.0f;
        static float s_smoothCardY  = 0.0f;
        if (s_lastCardChar != tc.character) {
            s_lastCardChar = tc.character;
            s_smoothCardX  = targetX;
            s_smoothCardY  = targetY;
        } else {
            // Deadzone + gentle exponential filter eliminates sub-pixel & micro-movement jitter completely!
            if (std::fabs(targetX - s_smoothCardX) > 2.0f) s_smoothCardX += (targetX - s_smoothCardX) * 0.18f;
            if (std::fabs(targetY - s_smoothCardY) > 2.0f) s_smoothCardY += (targetY - s_smoothCardY) * 0.18f;
        }

        ImVec2 pMin(std::floor(s_smoothCardX), std::floor(s_smoothCardY));
        ImVec2 pMax(pMin.x + cardW, pMin.y + cardH);
        DrawOrnatePanel(dl, pMin, pMax, 4.0f, false);

        // Header: Target Name + Distance / KO badge
        char rightTag[32];
        if (tc.isDead)             std::snprintf(rightTag, sizeof(rightTag), "DEAD");
        else if (tc.isUnconscious) std::snprintf(rightTag, sizeof(rightTag), "KO %.0fm", tc.distance * 0.1f);
        else                       std::snprintf(rightTag, sizeof(rightTag), "%.0fm", tc.distance * 0.1f);
        ImVec2 rSz = MeasureText(font, 11.5f, rightTag);
        ImU32 rCol = tc.isDead ? IM_COL32(235, 72, 66, 245)
                   : tc.isUnconscious ? IM_COL32(250, 196, 78, 245) : kColWarmSand;
        DrawShadowText(dl, font, 11.5f, ImVec2(pMax.x - rSz.x - 8.0f, pMin.y + 5.0f), rCol, rightTag);

        char nameBuf[64];
        TruncateTextToWidth(font, 12.5f, tc.charName, std::max(40.0f, cardW - rSz.x - 22.0f), nameBuf, sizeof(nameBuf));
        DrawShadowText(dl, font, 12.5f, ImVec2(pMin.x + 8.0f, pMin.y + 4.5f), kColParchment, nameBuf);
        dl->AddLine(ImVec2(pMin.x + 7.0f, pMin.y + 21.5f), ImVec2(pMax.x - 7.0f, pMin.y + 21.5f),
                    IM_COL32(150, 120, 74, 105), 1.0f);

        // 2-Column All-7-Limbs Health Bars (Left: HD/CH/ST vitals | Right: LA/RA/LL/RL limbs)
        auto drawLimbRow = [&](int slot, float rx, float ry, float colW) {
            const auto& lb = tc.limbs[slot];
            bool aimed = (tc.aimedLimbIdx == slot);
            ImU32 lblCol = aimed ? kColGoldAccent : kColWarmSand;
            DrawShadowText(dl, font, 10.5f, ImVec2(rx, ry), lblCol, lb.shortLabel);

            float hpFrac = lb.present ? std::clamp(lb.health / std::max(1.0f, lb.maxHealth), 0.0f, 1.0f) : 0.0f;
            ImU32 barCol = lb.severed ? IM_COL32(175, 42, 38, 235) : ComputeHealthBarColor(hpFrac, !lb.present);
            ImU32 border = aimed ? kColGoldAccent : IM_COL32(95, 80, 56, 150);

            float barX0 = rx + 20.0f;
            float barX1 = rx + colW - 24.0f;
            DrawStyledBar(dl, ImVec2(barX0, ry + 2.5f), ImVec2(barX1, ry + 9.5f),
                          lb.severed ? 0.0f : hpFrac, barCol,
                          LerpColor(barCol, IM_COL32(18, 12, 10, 240), 0.38f), border);

            char hpTxt[16];
            if (!lb.present)     std::snprintf(hpTxt, sizeof(hpTxt), "--");
            else if (lb.severed) std::snprintf(hpTxt, sizeof(hpTxt), "X");
            else                 std::snprintf(hpTxt, sizeof(hpTxt), "%.0f", lb.health);
            ImVec2 hSz = MeasureText(font, 10.0f, hpTxt);
            DrawShadowText(dl, font, 10.0f, ImVec2(rx + colW - hSz.x, ry + 0.5f),
                           lb.severed ? IM_COL32(245, 78, 72, 245) : (aimed ? kColGoldAccent : kColParchment), hpTxt);
        };

        const float leftX  = pMin.x + 8.0f;
        const float colW   = 95.0f;
        const float rightX = leftX + colW + 8.0f;
        const float rowY0  = pMin.y + 26.0f;
        const float rowStep = 14.5f;

        drawLimbRow(0, leftX,  rowY0 + rowStep * 0.0f, colW); // HD
        drawLimbRow(1, leftX,  rowY0 + rowStep * 1.0f, colW); // CH
        drawLimbRow(2, leftX,  rowY0 + rowStep * 2.0f, colW); // ST

        drawLimbRow(3, rightX, rowY0 + rowStep * 0.0f, colW); // LA
        drawLimbRow(4, rightX, rowY0 + rowStep * 1.0f, colW); // RA
        drawLimbRow(5, rightX, rowY0 + rowStep * 2.0f, colW); // LL
        drawLimbRow(6, rightX, rowY0 + rowStep * 3.0f, colW); // RL
    }
}

void FPHud::DrawVitalsAndPaperdoll(
    ImDrawList* dl,
    float /*sw*/,
    float sh,
    const HudSnapshot& snap,
    const CombatRenderSnapshot& combatSnap) const
{
    ImFont* font = ImGui::GetFont();
    const float now = static_cast<float>(ImGui::GetTime());

    const float panelW = 304.0f;
    const float panelH = 148.0f;
    const float marginX = 22.0f;
    const float marginY = 22.0f;
    ImVec2 pMin(marginX, sh - marginY - panelH);
    ImVec2 pMax(pMin.x + panelW, pMin.y + panelH);

    DrawOrnatePanel(dl, pMin, pMax, 4.0f, false);

    // Left Column: 7-Limb Geometric Silhouette Paperdoll
    const float dollW = 86.0f;
    const float dollH = panelH - 18.0f;
    ImVec2 dollOrigin(pMin.x + 10.0f, pMin.y + 9.0f);
    DrawPaperdoll(dl, dollOrigin, dollW, dollH, snap);

    // Right Column layout
    const float colX = dollOrigin.x + dollW + 12.0f;
    const float colW = pMax.x - colX - 12.0f;
    float y = pMin.y + 10.0f;

    // 1. Header row: Character Name + Active Stance / Action Pill
    const char* pillText = snap.stanceName;
    ImU32 pillBg     = IM_COL32(36, 30, 22, 220);
    ImU32 pillBorder = kColBronzeSubtle;
    ImU32 pillTxtCol = kColWarmSand;

    if (combatSnap.crossbowEquipped && combatSnap.blocking) {
        pillText   = "ADS";
        pillBg     = IM_COL32(16, 42, 52, 235);
        pillBorder = kColRoboticCyan;
        pillTxtCol = kColRoboticCyan;
    } else if (combatSnap.blocking && combatSnap.parryReady) {
        pillText   = "PARRY READY";
        pillBg     = IM_COL32(16, 46, 56, 235);
        pillBorder = kColRoboticCyan;
        pillTxtCol = kColRoboticCyan;
    } else if (combatSnap.blocking) {
        pillText   = "GUARD";
        pillBg     = IM_COL32(20, 38, 48, 225);
        pillBorder = IM_COL32(120, 200, 235, 220);
        pillTxtCol = IM_COL32(170, 228, 250, 240);
    } else if (snap.stance == MovementStance::Airborne) {
        pillBg     = IM_COL32(42, 38, 18, 230);
        pillBorder = IM_COL32(246, 212, 102, 235);
        pillTxtCol = IM_COL32(252, 228, 134, 250);
    } else if (snap.stance == MovementStance::Sprint) {
        pillBg     = IM_COL32(52, 34, 14, 230);
        pillBorder = IM_COL32(244, 168, 56, 235);
        pillTxtCol = IM_COL32(255, 204, 102, 250);
    } else if (snap.stance == MovementStance::Sneak) {
        pillBg     = IM_COL32(18, 36, 34, 230);
        pillBorder = IM_COL32(94, 188, 166, 220);
        pillTxtCol = IM_COL32(144, 226, 204, 240);
    }

    ImVec2 pillTxtSz = MeasureText(font, 11.0f, pillText);
    const float pillW = pillTxtSz.x + 12.0f;
    const float pillH = 18.0f;
    ImVec2 pillMin(colX + colW - pillW, y);
    ImVec2 pillMax(colX + colW, y + pillH);
    dl->AddRectFilled(pillMin, pillMax, pillBg, 2.5f);
    dl->AddRect(pillMin, pillMax, pillBorder, 2.5f, 1.1f);
    DrawShadowText(dl, font, 11.0f, ImVec2(pillMin.x + 6.0f, pillMin.y + (pillH - pillTxtSz.y) * 0.5f), pillTxtCol, pillText);

    char nameBuf[64];
    TruncateTextToWidth(font, 15.0f, snap.charName, std::max(40.0f, colW - pillW - 8.0f), nameBuf, sizeof(nameBuf));
    DrawShadowText(dl, font, 15.0f, ImVec2(colX, y + 1.0f), kColParchment, nameBuf);

    // Subtle separator under header
    y += 23.0f;
    dl->AddLine(ImVec2(colX, y), ImVec2(colX + colW, y), IM_COL32(142, 114, 70, 90), 1.0f);
    y += 6.0f;

    // 2. Blood Bar
    {
        float bloodFrac = std::clamp(snap.blood / std::max(1.0f, snap.maxBlood), 0.0f, 1.0f);
        float warnPulse = (bloodFrac < 0.35f) ? (0.5f + 0.5f * std::sin(now * 6.5f)) : 0.0f;
        ImU32 lblCol = (bloodFrac < 0.35f) ? LerpColor(kColWarmSand, IM_COL32(255, 92, 82, 255), warnPulse) : kColWarmSand;

        char valBuf[32];
        std::snprintf(valBuf, sizeof(valBuf), "%.0f / %.0f", snap.blood, snap.maxBlood);
        ImVec2 valSz = MeasureText(font, 11.5f, valBuf);

        DrawShadowText(dl, font, 11.5f, ImVec2(colX, y), lblCol, "BLOOD");
        DrawShadowText(dl, font, 11.5f, ImVec2(colX + colW - valSz.x, y), kColParchment, valBuf);
        y += 14.0f;

        ImU32 topFill = LerpColor(IM_COL32(220, 48, 52, 245), IM_COL32(255, 86, 80, 255), warnPulse);
        ImU32 botFill = IM_COL32(138, 20, 26, 245);
        DrawStyledBar(dl, ImVec2(colX, y), ImVec2(colX + colW, y + 9.0f), bloodFrac, topFill, botFill);
        y += 15.0f;
    }

    // 3. Hunger Bar
    {
        float hungerFrac = std::clamp(snap.hunger / std::max(1.0f, snap.maxHunger), 0.0f, 1.0f);
        float warnPulse = (snap.hunger < 120.0f) ? (0.5f + 0.5f * std::sin(now * 5.0f)) : 0.0f;

        char valBuf[32];
        std::snprintf(valBuf, sizeof(valBuf), "%.0f", snap.hunger);
        ImVec2 valSz = MeasureText(font, 11.5f, valBuf);

        DrawShadowText(dl, font, 11.5f, ImVec2(colX, y), kColWarmSand, "HUNGER");
        DrawShadowText(dl, font, 11.5f, ImVec2(colX + colW - valSz.x, y), kColParchment, valBuf);
        y += 14.0f;

        ImU32 topFill = LerpColor(IM_COL32(236, 178, 64, 245), IM_COL32(255, 115, 58, 255), warnPulse);
        ImU32 botFill = IM_COL32(158, 102, 24, 245);
        DrawStyledBar(dl, ImVec2(colX, y), ImVec2(colX + colW, y + 8.0f), hungerFrac, topFill, botFill);
        y += 14.0f;
    }

    // 4. Optional sleek Sprint momentum micro-bar (when sprinting/accelerating)
    if (snap.sprintFactor > 0.02f) {
        DrawStyledBar(
            dl,
            ImVec2(colX, y),
            ImVec2(colX + colW, y + 3.0f),
            snap.sprintFactor,
            IM_COL32(252, 208, 102, 235),
            IM_COL32(198, 134, 42, 220),
            IM_COL32(120, 95, 52, 120));
    }

    // 5. Equipped Weapon Badge (pinned cleanly at bottom of right column)
    const float badgeH = 34.0f;
    ImVec2 wbMin(colX, pMax.y - 10.0f - badgeH);
    ImVec2 wbMax(colX + colW, pMax.y - 10.0f);
    dl->AddRectFilled(wbMin, wbMax, IM_COL32(22, 19, 16, 225), 3.0f);
    dl->AddRect(wbMin, wbMax, snap.weaponDrawn ? kColBronzeBorder : kColBronzeSubtle, 3.0f, 1.0f);

    DrawWeaponMiniIcon(
        dl,
        ImVec2(wbMin.x + 14.0f, wbMin.y + badgeH * 0.5f),
        snap.weaponStyle,
        snap.weaponDrawn ? kColGoldAccent : kColWarmSand);

    char lvTag[24];
    std::snprintf(lvTag, sizeof(lvTag), "Lv%d", static_cast<int>(std::round(snap.weaponSkillLevel)));
    ImVec2 lvSz = MeasureText(font, 10.5f, lvTag);
    DrawShadowText(dl, font, 10.5f, ImVec2(wbMax.x - lvSz.x - 6.0f, wbMin.y + 4.5f), kColGoldAccent, lvTag);

    char wNameBuf[64];
    TruncateTextToWidth(font, 12.5f, snap.weaponStyleName, std::max(40.0f, colW - 38.0f - lvSz.x), wNameBuf, sizeof(wNameBuf));
    DrawShadowText(dl, font, 12.5f, ImVec2(wbMin.x + 26.0f, wbMin.y + 4.0f), kColParchment, wNameBuf);

    char dmgLine[80];
    if (snap.weaponStyle == WSTYLE_UNARMED) {
        std::snprintf(dmgLine, sizeof(dmgLine), "MA %s",
                      (snap.skillUnlockTag && *snap.skillUnlockTag) ? snap.skillUnlockTag : "Novice");
    } else {
        char cutStr[16], bltStr[16];
        FormatDamageValue(cutStr, sizeof(cutStr), snap.weaponCutDamage);
        FormatDamageValue(bltStr, sizeof(bltStr), snap.weaponBluntDamage);
        if (snap.skillUnlockTag && *snap.skillUnlockTag && snap.weaponStyle != WSTYLE_CROSSBOW) {
            std::snprintf(dmgLine, sizeof(dmgLine), "C:%s B:%s | %s", cutStr, bltStr, snap.skillUnlockTag);
        } else {
            std::snprintf(dmgLine, sizeof(dmgLine), "CUT %s   |   BLT %s", cutStr, bltStr);
        }
    }
    char dmgTrunc[80];
    TruncateTextToWidth(font, 10.5f, dmgLine, colW - 32.0f, dmgTrunc, sizeof(dmgTrunc));
    DrawShadowText(dl, font, 10.5f, ImVec2(wbMin.x + 26.0f, wbMin.y + 19.0f), kColMutedAsh, dmgTrunc);

    // Critical state tag overlaid cleanly at top-right of paperdoll if KO / Dead / Crippled
    if (snap.dead || snap.unconscious || snap.crippled) {
        const char* alert = snap.dead ? "DEAD" : (snap.unconscious ? "KO" : "CRIPPLED");
        ImU32 alertCol = snap.dead ? IM_COL32(240, 68, 62, 255) : IM_COL32(246, 186, 68, 255);
        ImVec2 aSz = MeasureText(font, 10.0f, alert);
        ImVec2 aMin(dollOrigin.x + (dollW - aSz.x - 8.0f) * 0.5f, dollOrigin.y + dollH - 17.0f);
        ImVec2 aMax(aMin.x + aSz.x + 8.0f, aMin.y + 14.0f);
        dl->AddRectFilled(aMin, aMax, IM_COL32(20, 10, 10, 225), 2.0f);
        dl->AddRect(aMin, aMax, alertCol, 2.0f, 1.0f);
        DrawShadowText(dl, font, 10.0f, ImVec2(aMin.x + 4.0f, aMin.y + 2.0f), alertCol, alert);
    }

    // RPG Status Pills neatly arrayed right above the bottom-left vitals panel
    // (Caged, In Bed, Kidnapped/Carried, Shackled, Slave/Escaping Slave, Eaten, Turret, Carrying, Jobs AI!)
    struct BadgeDef { const char* label; ImU32 col; ImU32 bg; };
    std::vector<BadgeDef> badges;
    char jobsLabel[32] = {};
    if (snap.rpgState.isGettingEaten) badges.push_back({"BEING EATEN!", IM_COL32(255, 72, 62, 255), IM_COL32(55, 12, 10, 230)});
    if (snap.rpgState.inCage)         badges.push_back({"IN CAGE", IM_COL32(255, 165, 72, 255), IM_COL32(36, 20, 10, 225)});
    if (snap.rpgState.inBed)          badges.push_back({"IN BED", IM_COL32(130, 215, 255, 255), IM_COL32(14, 24, 34, 225)});
    if (snap.rpgState.isBeingCarried) badges.push_back({"BEING CARRIED", IM_COL32(255, 130, 82, 255), IM_COL32(42, 16, 12, 225)});
    if (snap.rpgState.isUsingTurret)  badges.push_back({"TURRET", IM_COL32(246, 212, 108, 255), IM_COL32(34, 26, 12, 225)});
    if (snap.rpgState.isCarrying)     badges.push_back({"CARRYING [G] DROP", IM_COL32(236, 206, 136, 255), IM_COL32(30, 24, 14, 225)});
    if (snap.rpgState.isChained)      badges.push_back({"SHACKLED", IM_COL32(232, 150, 92, 255), IM_COL32(34, 20, 14, 225)});
    if (snap.rpgState.slaveState == 1)      badges.push_back({"OBEDIENT SLAVE", IM_COL32(250, 194, 88, 255), IM_COL32(36, 24, 12, 225)});
    else if (snap.rpgState.slaveState == 2) badges.push_back({"ESCAPING SLAVE", IM_COL32(255, 102, 72, 255), IM_COL32(46, 16, 12, 225)});
    else if (snap.rpgState.slaveState == 3) badges.push_back({"EX-SLAVE", IM_COL32(226, 178, 108, 255), IM_COL32(32, 24, 14, 225)});
    if (snap.rpgState.jobsEnabled) {
        if (snap.rpgState.permajobCount > 0)
            std::snprintf(jobsLabel, sizeof(jobsLabel), "JOBS ON (%d) [J]", snap.rpgState.permajobCount);
        else
            std::snprintf(jobsLabel, sizeof(jobsLabel), "JOBS ON [J]");
        badges.push_back({jobsLabel, IM_COL32(138, 238, 152, 255), IM_COL32(14, 34, 18, 220)});
    }
    if (!badges.empty()) {
        float bx = pMin.x;
        float by = pMin.y - 24.0f;
        for (const auto& b : badges) {
            ImVec2 bSz = MeasureText(font, 11.0f, b.label);
            float bw = bSz.x + 12.0f;
            if (bx + bw > pMax.x + 40.0f && bx > pMin.x) {
                bx = pMin.x;
                by -= 22.0f;
            }
            ImVec2 bMin(bx, by);
            ImVec2 bMax(bx + bw, by + 18.0f);
            dl->AddRectFilled(bMin, bMax, b.bg, 3.0f);
            dl->AddRect(bMin, bMax, b.col, 3.0f, 1.0f);
            DrawShadowText(dl, font, 11.0f, ImVec2(bMin.x + 6.0f, bMin.y + 3.0f), b.col, b.label);
            bx += bw + 6.0f;
        }
    }
}

void FPHud::DrawSquadBar(
    ImDrawList* dl,
    float sw,
    float sh,
    const HudSnapshot& snap) const
{
    const int total = static_cast<int>(snap.squad.size());
    if (total <= 0) return;

    ImFont* font = ImGui::GetFont();
    const float gapX = 6.0f;
    const float gapY = 6.0f;
    const float cardH = 38.0f;
    const float marginBottom = 22.0f;

    // Keep clear of the bottom-left vitals card (22 + 304 = 326px, +10px gap = 336px)
    const float minLeftX = 336.0f;
    const float minCardW = 76.0f;
    const float maxCardW = 114.0f;
    const float safeHalfSpan = std::max(140.0f, sw * 0.5f - minLeftX);
    const float maxRowW = safeHalfSpan * 2.0f;
    const int maxFitPerRow = std::max(1, static_cast<int>(std::floor((maxRowW + gapX) / (minCardW + gapX))));

    int perRow = (total <= 8) ? total : ((total + 1) / 2);
    if (sw < 1360.0f && total > 7) {
        int cap = std::min(maxFitPerRow, 7);
        int rowsNeeded = (total + cap - 1) / cap;
        perRow = (total + rowsNeeded - 1) / rowsNeeded;
    } else if (perRow > maxFitPerRow) {
        int rowsNeeded = (total + maxFitPerRow - 1) / maxFitPerRow;
        perRow = (total + rowsNeeded - 1) / rowsNeeded;
    }

    float cardW = std::clamp((maxRowW - gapX * static_cast<float>(perRow - 1)) / static_cast<float>(perRow), minCardW, maxCardW);
    int numRows = (total + perRow - 1) / perRow;

    const float totalH = static_cast<float>(numRows) * cardH + static_cast<float>(numRows - 1) * gapY;
    const float baseY = sh - marginBottom - totalH;

    for (int row = 0; row < numRows; ++row) {
        int startIdx = row * perRow;
        int endIdx   = std::min(total, startIdx + perRow);
        int countInRow = endIdx - startIdx;
        float rowW = static_cast<float>(countInRow) * cardW + static_cast<float>(countInRow - 1) * gapX;
        float startX = std::max(minLeftX, (sw - rowW) * 0.5f);
        float y = baseY + static_cast<float>(row) * (cardH + gapY);

        for (int i = startIdx; i < endIdx; ++i) {
            const auto& m = snap.squad[i];
            float x = startX + static_cast<float>(i - startIdx) * (cardW + gapX);
            ImVec2 cMin(x, y);
            ImVec2 cMax(x + cardW, y + cardH);

            // Clickable Squad Bar: when cursor is unlocked (Left Alt / Pause / Inventory), clicking a card switches FP!
            bool hovered = false;
            if (!GetInput().IsCursorCaptured() && !ImGui::GetIO().WantCaptureMouse && GetInput().IsWindowFocused()) {
                ImVec2 mp = ImGui::GetIO().MousePos;
                hovered = (mp.x >= cMin.x && mp.x <= cMax.x && mp.y >= cMin.y && mp.y <= cMax.y);
                if (hovered && ImGui::IsMouseClicked(0)) {
                    pendingSquadSelectIdx_.store(i, std::memory_order_release);
                }
            }

            DrawOrnatePanel(dl, cMin, cMax, 3.0f, m.isControlled || hovered);

            // Slot tag [1]
            char slotTag[12];
            std::snprintf(slotTag, sizeof(slotTag), "[%d]", m.slotNumber);
            ImVec2 slotSz = MeasureText(font, 11.5f, slotTag);
            ImU32 slotCol = m.isControlled ? kColGoldAccent : kColWarmSand;
            DrawShadowText(dl, font, 11.5f, ImVec2(cMin.x + 6.0f, cMin.y + 6.0f), slotCol, slotTag);

            // Optional status badge on top-right for KO / DEAD
            float statusReserved = 0.0f;
            if (m.dead || m.unconscious) {
                const char* st = m.dead ? "X" : "KO";
                ImU32 stCol = m.dead ? IM_COL32(235, 68, 62, 245) : IM_COL32(246, 186, 66, 245);
                ImVec2 stSz = MeasureText(font, 10.5f, st);
                DrawShadowText(dl, font, 10.5f, ImVec2(cMax.x - stSz.x - 5.0f, cMin.y + 6.5f), stCol, st);
                statusReserved = stSz.x + 6.0f;
            }

            // Member Name (cleanly truncated to fit card)
            float nameX = cMin.x + 6.0f + slotSz.x + 4.0f;
            float nameAvailW = std::max(16.0f, cMax.x - nameX - 5.0f - statusReserved);
            char nameBuf[48];
            TruncateTextToWidth(font, 12.0f, m.name, nameAvailW, nameBuf, sizeof(nameBuf));
            ImU32 nameCol = m.dead
                ? IM_COL32(138, 124, 124, 195)
                : (m.unconscious ? IM_COL32(215, 182, 124, 220) : kColParchment);
            DrawShadowText(dl, font, 12.0f, ImVec2(nameX, cMin.y + 5.5f), nameCol, nameBuf);

            // Compact Mini HP Bar
            ImU32 hpCol = ComputeHealthBarColor(m.hpPercent, m.dead);
            DrawStyledBar(
                dl,
                ImVec2(cMin.x + 6.0f, cMax.y - 10.0f),
                ImVec2(cMax.x - 6.0f, cMax.y - 5.0f),
                m.hpPercent,
                hpCol,
                LerpColor(hpCol, IM_COL32(18, 14, 12, 240), 0.40f),
                m.isControlled ? kColBronzeBorder : kColBronzeSubtle);
        }
    }
}

void FPHud::ResetOnWorldUnload() {
    lastCharPtr_ = nullptr;
    peakBlood_ = 50.0f;
    lastCharPos_ = {};
    hasLastPos_ = false;
    lastSampleTickMs_ = 0;
    lastGroundStance_ = MovementStance::Run;
    pendingSquadSelectIdx_.store(-1, std::memory_order_release);
    std::lock_guard<std::mutex> lock(snapMutex_);
    snapshot_ = {};
}

} // namespace bfp
