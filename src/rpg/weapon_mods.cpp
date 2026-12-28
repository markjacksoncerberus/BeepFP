#include "rpg/weapon_mods.h"
#include "combat/manual_combat.h"

#ifndef BEEPFP_HEADLESS_TEST
#include "core/log.h"
#include <imgui.h>
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace bfp {

namespace {

inline float SanitizeMult(float v, float lo, float hi) {
    return std::isfinite(v) ? std::clamp(v, lo, hi) : 1.0f;
}

inline float SanitizeAdd(float v, float lo, float hi) {
    return std::isfinite(v) ? std::clamp(v, lo, hi) : 0.0f;
}

inline bool NearlyEqual(float a, float b, float eps = 1e-4f) {
    return std::fabs(a - b) <= eps;
}

std::string TrimWhitespace(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string ToLowerAscii(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

WeaponModDef MakeMod(
    const char* id,
    const char* name,
    const char* shortSummary,
    const char* description,
    WeaponModSlot slot,
    OpticType opticType = OPTIC_IRON)
{
    WeaponModDef d;
    d.id = id ? id : "";
    d.name = name ? name : "";
    d.shortSummary = shortSummary ? shortSummary : "";
    d.description = description ? description : "";
    d.slot = slot;
    d.isRanged = WeaponModSystem::IsRangedSlot(slot);
    d.opticType = opticType;
    return d;
}

#ifndef BEEPFP_HEADLESS_TEST

constexpr float kTwoPi = 6.2831853071795864769f;

// Curated Kenshi preset weapons for quick Workbench browsing/pre-configuration
struct PresetWeaponEntry {
    const char* name;
    bool isCrossbow;
};

constexpr PresetWeaponEntry kPresetWeapons[] = {
    // Ranged Crossbows
    { "Eagle's Cross",     true  },
    { "Oldworld Bow MkII", true  },
    { "Oldworld Bow MkI",  true  },
    { "Ranger",            true  },
    { "Spring Bat",        true  },
    { "Toothpick",         true  },
    { "Junkbow",           true  },
    // Melee Weapons
    { "Katana",            false },
    { "Nodachi",           false },
    { "Falling Sun",       false },
    { "Paladin's Cross",   false },
    { "Fragment Axe",      false },
    { "Plank",             false },
    { "Foreign Sabre",     false },
    { "Polearm",           false },
    { "Jitte",             false },
};

// Palette — Kenshi Desert-Bronze x Elden Ring Obsidian x Skeleton Cyber-Cyan
constexpr ImU32 kColBronzeBorder   = IM_COL32(158, 126, 78, 215);
constexpr ImU32 kColBronzeSubtle   = IM_COL32(118, 94, 58, 140);
constexpr ImU32 kColGoldAccent     = IM_COL32(228, 190, 116, 245);
constexpr ImU32 kColParchment      = IM_COL32(244, 236, 218, 248);
constexpr ImU32 kColWarmSand       = IM_COL32(196, 180, 152, 224);
constexpr ImU32 kColBarTrack       = IM_COL32(26, 23, 20, 235);
constexpr ImU32 kColCyan           = IM_COL32(72, 232, 255, 255);
constexpr ImU32 kColThermalAmber   = IM_COL32(255, 168, 52, 255);
constexpr ImU32 kColGainGreen      = IM_COL32(84, 214, 118, 240);
constexpr ImU32 kColLossRed        = IM_COL32(224, 72, 62, 240);
constexpr ImU32 kColShadow         = IM_COL32(0, 0, 0, 175);

inline float SmoothStep(float edge0, float edge1, float x) {
    if (edge1 <= edge0) return (x >= edge1) ? 1.0f : 0.0f;
    float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline ImU32 ScaleAlpha(ImU32 col, float alphaScale) {
    alphaScale = std::clamp(alphaScale, 0.0f, 1.0f);
    int a = static_cast<int>(((col >> IM_COL32_A_SHIFT) & 0xFFu) * alphaScale);
    return (col & ~(0xFFu << IM_COL32_A_SHIFT)) | (static_cast<ImU32>(std::clamp(a, 0, 255)) << IM_COL32_A_SHIFT);
}

inline ImU32 WithAlpha(ImU32 col, int alpha) {
    alpha = std::clamp(alpha, 0, 255);
    return (col & ~(0xFFu << IM_COL32_A_SHIFT)) | (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
}

void DrawShadowText(ImDrawList* dl, ImFont* font, float size, const ImVec2& pos, ImU32 col, const char* text, float alpha = 1.0f) {
    if (!dl || !font || !text || !*text || alpha <= 0.01f) return;
    dl->AddText(font, size, ImVec2(pos.x + 1.0f, pos.y + 1.0f), ScaleAlpha(kColShadow, alpha), text);
    dl->AddText(font, size, pos, ScaleAlpha(col, alpha), text);
}

ImVec2 MeasureText(ImFont* font, float size, const char* text) {
    if (!font || !text || !*text) return ImVec2(0.0f, size);
    return font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
}

// Draws a crisp circular peripheral blackout/vignette mask outside radius R.
// Uses strictly clockwise convex quads so ImDrawList renders zero holes or artifacts.
void DrawCircularScopeMask(ImDrawList* dl, float cx, float cy, float sw, float sh, float innerRadius, ImU32 maskCol) {
    constexpr int kSegs = 72;
    const float outerRadius = std::hypot(sw, sh) + 32.0f;
    for (int i = 0; i < kSegs; ++i) {
        float a0 = (static_cast<float>(i) / static_cast<float>(kSegs)) * kTwoPi;
        float a1 = (static_cast<float>(i + 1) / static_cast<float>(kSegs)) * kTwoPi;
        float c0 = std::cos(a0), s0 = std::sin(a0);
        float c1 = std::cos(a1), s1 = std::sin(a1);

        ImVec2 p0(cx + c0 * innerRadius, cy + s0 * innerRadius);
        ImVec2 q0(cx + c0 * outerRadius, cy + s0 * outerRadius);
        ImVec2 q1(cx + c1 * outerRadius, cy + s1 * outerRadius);
        ImVec2 p1(cx + c1 * innerRadius, cy + s1 * innerRadius);
        dl->AddQuadFilled(p0, q0, q1, p1, maskCol);
    }
}

// Draws soft radial lens edge darkening just inside the circular scope bezel.
void DrawCircularLensVignette(ImDrawList* dl, float cx, float cy, float R, float alpha, ImU32 tintCol) {
    constexpr int kRings = 5;
    for (int i = 0; i < kRings; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kRings - 1);
        float ringR = R * (0.82f + 0.165f * t);
        float thick = R * 0.048f;
        int ringAlpha = static_cast<int>((10.0f + 56.0f * t * t) * alpha);
        dl->AddCircle(ImVec2(cx, cy), ringR, WithAlpha(tintCol, ringAlpha), 72, thick);
    }
}

// Draws reload progress arc around center reticle when crossbow is reloading.
void DrawReloadRing(ImDrawList* dl, float cx, float cy, float radius, float frac, float alpha, ImU32 col) {
    frac = std::clamp(frac, 0.0f, 1.0f);
    if (frac <= 0.005f || alpha <= 0.02f) return;
    const float aStart = -kTwoPi * 0.25f;
    const float aEnd = aStart + kTwoPi * frac;
    dl->AddCircle(ImVec2(cx, cy), radius, ScaleAlpha(IM_COL32(18, 16, 14, 150), alpha), 36, 3.0f);
    dl->PathClear();
    dl->PathArcTo(ImVec2(cx, cy), radius, aStart, aEnd, 36);
    dl->PathStroke(ScaleAlpha(col, alpha), 2.2f);
}

struct ScopeTargetTelemetry {
    bool hasTarget = false;
    float distMeters = 0.0f;
    std::string targetName;
    std::string lockLimb;
    float lockHpFrac = 1.0f;
    std::string weakestLimb;
    float weakestHpFrac = 1.0f;
    bool hasWeakest = false;
};

struct ScopeRenderContext {
    float ads = 0.0f;
    bool reloading = false;
    float reloadFrac = 0.0f;
    float swayOffsetX = 0.0f;
    float swayOffsetY = 0.0f;
    float bloomRad = 0.0f;
    float camFovDeg = 60.0f;
    ScopeTargetTelemetry tel;
};

inline float ComputeBloomRadiusPx(float bloomRad, float camFovDeg, float sh, float maxPx) {
    if (!std::isfinite(bloomRad) || bloomRad <= 0.0005f) return 0.0f;
    const float safeFovDeg = (std::isfinite(camFovDeg) && camFovDeg >= 5.0f && camFovDeg <= 150.0f) ? camFovDeg : 60.0f;
    const float halfFovRad = safeFovDeg * 0.5f * DEG2RAD;
    const float denom = std::max(1e-4f, std::tan(halfFovRad));
    const float px = (std::tan(std::clamp(bloomRad, 0.0f, 0.45f)) / denom) * (sh * 0.5f);
    if (!std::isfinite(px) || px < 1.5f) return 0.0f;
    return std::min(px, maxPx);
}

inline float ComputePixelsPerMrad(float camFovDeg, float sh) {
    const float safeFovDeg = (std::isfinite(camFovDeg) && camFovDeg >= 5.0f && camFovDeg <= 150.0f) ? camFovDeg : 60.0f;
    const float halfFovRad = safeFovDeg * 0.5f * DEG2RAD;
    return ((sh * 0.5f) / std::max(1e-4f, std::tan(halfFovRad))) * 0.001f;
}

void DrawDynamicBloomRing(ImDrawList* dl, float rx, float ry, float bloomPx, float alpha, ImU32 col) {
    if (!dl || bloomPx <= 1.5f || alpha <= 0.02f) return;
    dl->AddCircle(ImVec2(rx, ry), bloomPx, ScaleAlpha(IM_COL32(8, 8, 10, 95), alpha), 48, 2.4f);
    dl->AddCircle(ImVec2(rx, ry), bloomPx, ScaleAlpha(col, alpha * 0.72f), 48, 1.15f);
}

ScopeTargetTelemetry ExtractTargetTelemetry(const CombatRenderSnapshot& snap) {
    ScopeTargetTelemetry t;
    if (snap.aimedLimb.valid) {
        t.hasTarget = true;
        t.distMeters = std::max(0.0f, snap.aimedLimb.distance * 0.1f);
        t.targetName = snap.aimedLimb.charName;
        t.lockLimb = snap.aimedLimb.limbName;
        t.lockHpFrac = std::clamp(snap.aimedLimb.health / std::max(1.0f, snap.aimedLimb.maxHealth), 0.0f, 1.0f);
    }
    if (snap.targetCard.valid) {
        if (!t.hasTarget) {
            t.hasTarget = true;
            t.distMeters = std::max(0.0f, snap.targetCard.distance * 0.1f);
            t.targetName = snap.targetCard.charName;
        }
        if (t.lockLimb.empty() && snap.targetCard.aimedLimbIdx >= 0 &&
            snap.targetCard.aimedLimbIdx < TargetCardInfo::kLimbSlots) {
            const auto& lb = snap.targetCard.limbs[snap.targetCard.aimedLimbIdx];
            if (lb.present) {
                t.lockLimb = lb.shortLabel;
                t.lockHpFrac = std::clamp(lb.health / std::max(1.0f, lb.maxHealth), 0.0f, 1.0f);
            }
        }
        // Scan for weakest non-severed limb for Thermal tactical readout
        float bestFrac = 2.0f;
        for (int i = 0; i < TargetCardInfo::kLimbSlots; ++i) {
            const auto& lb = snap.targetCard.limbs[i];
            if (!lb.present || lb.severed) continue;
            float f = std::clamp(lb.health / std::max(1.0f, lb.maxHealth), 0.0f, 1.0f);
            if (f < bestFrac) {
                bestFrac = f;
                t.weakestLimb = lb.shortLabel ? lb.shortLabel : "LIMB";
                t.weakestHpFrac = f;
                t.hasWeakest = true;
            }
        }
    }
    if (!t.lockLimb.empty()) {
        for (char& ch : t.lockLimb) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
    }
    if (!t.weakestLimb.empty()) {
        for (char& ch : t.weakestLimb) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
    }
    return t;
}

// ----------------------------------------------------------------------------
// 1. OPTIC_REFLEX — Wasteland Reflex Sight
// Open Kenshi bronze-steel reflex hood with subtle tinted glass & glowing dot+ring
// ----------------------------------------------------------------------------
void RenderReflexOptic(ImDrawList* dl, float cx, float cy, float sh, const ScopeRenderContext& ctx) {
    if (ctx.ads <= 0.25f) return;
    const float alpha = SmoothStep(0.25f, 0.85f, ctx.ads);
    if (alpha <= 0.01f) return;

    const float maxSway = sh * 0.14f;
    const float swX = std::isfinite(ctx.swayOffsetX) ? std::clamp(ctx.swayOffsetX, -maxSway, maxSway) : 0.0f;
    const float swY = std::isfinite(ctx.swayOffsetY) ? std::clamp(ctx.swayOffsetY, -maxSway, maxSway) : 0.0f;

    const float scale = 0.86f + 0.14f * alpha;
    const float hw = sh * 0.148f * scale;
    const float hh = sh * 0.106f * scale;
    const float ch = sh * 0.032f * scale; // upper corner chamfer
    const float dropY = (1.0f - alpha) * sh * 0.035f;
    // Reflex hood shifts subtly for optical parallax; glowing emitter stays locked on true swayed aim point (rx, ry)!
    const float hx = cx + swX * 0.35f;
    const float y0 = cy + dropY + swY * 0.35f;
    const float rx = cx + swX;
    const float ry = cy + swY;

    // 6-point chamfered reflex glass window (clockwise in screen space)
    const ImVec2 glassPoly[6] = {
        ImVec2(hx - hw + ch, y0 - hh),
        ImVec2(hx + hw - ch, y0 - hh),
        ImVec2(hx + hw,      y0 - hh + ch),
        ImVec2(hx + hw,      y0 + hh),
        ImVec2(hx - hw,      y0 + hh),
        ImVec2(hx - hw,      y0 - hh + ch),
    };

    // Subtle cool-amber coated reflex glass fill
    dl->AddConvexPolyFilled(glassPoly, 6, ScaleAlpha(IM_COL32(150, 198, 210, 16), alpha));

    // Faint diagonal specular glass sheen
    dl->AddLine(
        ImVec2(hx - hw + ch * 1.1f, y0 - hh + 4.0f),
        ImVec2(hx - hw + 4.0f, y0 - hh + ch * 1.1f + 16.0f),
        ScaleAlpha(IM_COL32(255, 248, 232, 26), alpha), 2.5f);
    dl->AddLine(
        ImVec2(hx + hw - ch * 1.4f, y0 - hh + 4.0f),
        ImVec2(hx + hw - 4.0f, y0 - hh + ch * 1.4f),
        ScaleAlpha(IM_COL32(255, 240, 210, 22), alpha), 1.6f);

    // Rugged machined steel-bronze outer reflex hood (multi-layer bevel)
    dl->AddPolyline(glassPoly, 6, ScaleAlpha(IM_COL32(10, 9, 8, 235), alpha), 10.0f, ImDrawFlags_Closed);
    dl->AddPolyline(glassPoly, 6, ScaleAlpha(IM_COL32(126, 98, 60, 235), alpha), 5.2f, ImDrawFlags_Closed);
    dl->AddPolyline(glassPoly, 6, ScaleAlpha(IM_COL32(214, 174, 108, 200), alpha), 1.4f, ImDrawFlags_Closed);

    // Sturdy base mount block + notched picatinny-style rail lugs
    const float baseH = sh * 0.024f * scale;
    const ImVec2 baseMin(hx - hw - 4.0f, y0 + hh - 1.0f);
    const ImVec2 baseMax(hx + hw + 4.0f, y0 + hh + baseH);
    dl->AddRectFilledMultiColor(
        baseMin, baseMax,
        ScaleAlpha(IM_COL32(46, 38, 28, 240), alpha),
        ScaleAlpha(IM_COL32(46, 38, 28, 240), alpha),
        ScaleAlpha(IM_COL32(16, 14, 12, 248), alpha),
        ScaleAlpha(IM_COL32(16, 14, 12, 248), alpha));
    dl->AddRect(baseMin, baseMax, ScaleAlpha(kColBronzeBorder, alpha), 2.0f, 1.4f);

    // Side bronze mounting rivets
    dl->AddCircleFilled(ImVec2(hx - hw + 8.0f, y0 + hh + baseH * 0.5f), 2.8f, ScaleAlpha(kColGoldAccent, alpha), 12);
    dl->AddCircleFilled(ImVec2(hx + hw - 8.0f, y0 + hh + baseH * 0.5f), 2.8f, ScaleAlpha(kColGoldAccent, alpha), 12);

    // Crisp glowing segmented outer reflex ring (centered on true swayed aim point rx, ry)
    const float ringR = sh * 0.025f;
    const ImU32 retGlow = ScaleAlpha(IM_COL32(255, 92, 34, 95), alpha);
    const ImU32 retCore = ScaleAlpha(IM_COL32(255, 138, 52, 245), alpha);
    const ImU32 dotCore = ScaleAlpha(IM_COL32(255, 228, 168, 255), alpha);

    // Dynamic skill+movement bloom circle projected accurately from camFovDeg
    const float bloomPx = ComputeBloomRadiusPx(ctx.bloomRad, ctx.camFovDeg, sh, hw * 0.90f);
    if (bloomPx > 2.0f) {
        DrawDynamicBloomRing(dl, rx, ry, bloomPx, alpha, IM_COL32(255, 168, 86, 185));
    }

    // 4 clean arc segments leaving small cardinal breathing gaps
    constexpr float kGap = 0.22f;
    for (int q = 0; q < 4; ++q) {
        float a0 = static_cast<float>(q) * (kTwoPi * 0.25f) + kGap;
        float a1 = static_cast<float>(q + 1) * (kTwoPi * 0.25f) - kGap;
        dl->PathClear();
        dl->PathArcTo(ImVec2(rx, ry), ringR, a0, a1, 14);
        dl->PathStroke(retGlow, 4.2f);
        dl->PathClear();
        dl->PathArcTo(ImVec2(rx, ry), ringR, a0, a1, 14);
        dl->PathStroke(retCore, 1.7f);
    }

    // Cardinal micro ticks
    const float tIn = ringR + 3.0f;
    const float tOut = ringR + 9.0f;
    dl->AddLine(ImVec2(rx - tOut, ry), ImVec2(rx - tIn, ry), retCore, 1.6f);
    dl->AddLine(ImVec2(rx + tIn, ry), ImVec2(rx + tOut, ry), retCore, 1.6f);
    dl->AddLine(ImVec2(rx, ry - tOut), ImVec2(rx, ry - tIn), retCore, 1.6f);
    dl->AddLine(ImVec2(rx, ry + tIn), ImVec2(rx, ry + tOut), retCore, 1.6f);

    // Glowing center dot
    dl->AddCircleFilled(ImVec2(rx, ry), 5.5f, ScaleAlpha(IM_COL32(255, 86, 32, 65), alpha), 16);
    dl->AddCircleFilled(ImVec2(rx, ry), 3.0f, retCore, 14);
    dl->AddCircleFilled(ImVec2(rx, ry), 1.5f, dotCore, 12);

    // Reload progress ring
    if (ctx.reloading) {
        DrawReloadRing(dl, rx, ry, ringR + 13.0f, ctx.reloadFrac, alpha, kColGoldAccent);
    }

    // Subtle base-rail etching
    ImFont* font = ImGui::GetFont();
    const char* tag = "REFLEX MK-I";
    ImVec2 sz = MeasureText(font, 11.5f, tag);
    DrawShadowText(dl, font, 11.5f, ImVec2(hx - sz.x * 0.5f, y0 + hh + (baseH - sz.y) * 0.5f), kColWarmSand, tag, alpha * 0.85f);
}

// ----------------------------------------------------------------------------
// 2. OPTIC_RECON_25X — 2.5x Recon Scope
// Circular optical tube, brushed bronze-steel bezel, amber sheen, FOV-calibrated mil-dots
// ----------------------------------------------------------------------------
void RenderRecon25xScope(ImDrawList* dl, float cx, float cy, float sw, float sh, const ScopeRenderContext& ctx) {
    if (ctx.ads <= 0.18f) return;
    const float alpha = SmoothStep(0.18f, 0.82f, ctx.ads);
    if (alpha <= 0.01f) return;

    const float R = sh * 0.31f * (0.88f + 0.12f * alpha);
    const float maxSway = R * 0.36f;
    const float swX = std::isfinite(ctx.swayOffsetX) ? std::clamp(ctx.swayOffsetX, -maxSway, maxSway) : 0.0f;
    const float swY = std::isfinite(ctx.swayOffsetY) ? std::clamp(ctx.swayOffsetY, -maxSway, maxSway) : 0.0f;
    const float rx = cx + swX;
    const float ry = cy + swY;

    // Dark peripheral mask outside tube (leaves slight tactical peripheral awareness)
    DrawCircularScopeMask(dl, cx, cy, sw, sh, R, WithAlpha(IM_COL32(6, 5, 5, 255), static_cast<int>(224.0f * alpha)));

    // Subtle warm amber optical coating + inner tube vignette
    dl->AddCircleFilled(ImVec2(cx, cy), R, WithAlpha(IM_COL32(215, 168, 84, 255), static_cast<int>(16.0f * alpha)), 72);
    DrawCircularLensVignette(dl, cx, cy, R, alpha, IM_COL32(8, 6, 4, 255));

    // Delicate top-left lens reflection arc
    dl->PathClear();
    dl->PathArcTo(ImVec2(cx, cy), R * 0.89f, -2.55f, -1.75f, 20);
    dl->PathStroke(ScaleAlpha(IM_COL32(255, 238, 198, 38), alpha), 2.8f);

    // Exact lens-circle chords for swayed crosshair wires so wires never poke outside bezel!
    const float chordHalfW = std::sqrt(std::max(1.0f, R * R * 0.96f - swY * swY));
    const float chordHalfH = std::sqrt(std::max(1.0f, R * R * 0.96f - swX * swX));
    const float leftEdge  = cx - chordHalfW;
    const float rightEdge = cx + chordHalfW;
    const float topEdge   = cy - chordHalfH;
    const float botEdge   = cy + chordHalfH;

    // Tactical crosshairs — thick outer posts tapering to fine center wires
    const ImU32 wireDark  = ScaleAlpha(IM_COL32(10, 9, 8, 228), alpha);
    const ImU32 wireBrass = ScaleAlpha(IM_COL32(236, 184, 92, 225), alpha);
    const float gap = 10.0f;
    const float postStart = R * 0.56f;

    const float lPost = std::max(leftEdge,  rx - postStart);
    const float rPost = std::min(rightEdge, rx + postStart);
    const float tPost = std::max(topEdge,   ry - postStart);
    const float bPost = std::min(botEdge,   ry + postStart);

    // Fine center hairs
    if (rx - gap > lPost) dl->AddLine(ImVec2(lPost, ry), ImVec2(rx - gap, ry), wireDark, 1.35f);
    if (rx + gap < rPost) dl->AddLine(ImVec2(rx + gap, ry), ImVec2(rPost, ry), wireDark, 1.35f);
    if (ry - gap > tPost) dl->AddLine(ImVec2(rx, tPost), ImVec2(rx, ry - gap), wireDark, 1.35f);
    if (ry + gap < bPost) dl->AddLine(ImVec2(rx, ry + gap), ImVec2(rx, bPost), wireDark, 1.35f);

    // Heavy duplex outer posts
    if (lPost > leftEdge)  dl->AddLine(ImVec2(leftEdge, ry), ImVec2(lPost, ry), wireDark, 4.4f);
    if (rightEdge > rPost) dl->AddLine(ImVec2(rPost, ry), ImVec2(rightEdge, ry), wireDark, 4.4f);
    if (botEdge > bPost)   dl->AddLine(ImVec2(rx, bPost), ImVec2(rx, botEdge), wireDark, 4.4f);
    if (tPost > topEdge)   dl->AddLine(ImVec2(rx, topEdge), ImVec2(rx, tPost), wireDark, 3.6f);

    // FOV-calibrated 20-mrad ballistic drop mil-dots below center with subtle windage ticks
    const float pxPerMrad = ComputePixelsPerMrad(ctx.camFovDeg, sh);
    const float milStep = std::clamp(pxPerMrad * 20.0f, R * 0.065f, R * 0.155f);
    for (int i = 1; i <= 3; ++i) {
        float y = ry + milStep * static_cast<float>(i);
        if (y >= botEdge - 8.0f) break;
        float halfW = 5.0f + static_cast<float>(i) * 3.5f;
        dl->AddLine(ImVec2(rx - halfW, y), ImVec2(rx + halfW, y), wireDark, 1.4f);
        dl->AddCircleFilled(ImVec2(rx, y), 2.4f, wireDark, 10);
        dl->AddCircleFilled(ImVec2(rx, y), 1.3f, wireBrass, 10);
    }

    // Horizontal lead ticks
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 1; i <= 3; ++i) {
            float x = rx + static_cast<float>(side) * milStep * static_cast<float>(i);
            if (x <= leftEdge + 8.0f || x >= rightEdge - 8.0f) continue;
            float h = (i == 2) ? 6.5f : 4.0f;
            dl->AddLine(ImVec2(x, ry - h), ImVec2(x, ry + h), wireDark, 1.35f);
        }
    }

    // Dynamic bloom ring projected accurately from camFovDeg
    const float bloomPx = ComputeBloomRadiusPx(ctx.bloomRad, ctx.camFovDeg, sh, R * 0.88f);
    if (bloomPx > 2.0f) {
        DrawDynamicBloomRing(dl, rx, ry, bloomPx, alpha, IM_COL32(236, 184, 92, 190));
    }

    // Illuminated warm amber center aim dot
    dl->AddCircleFilled(ImVec2(rx, ry), 4.2f, ScaleAlpha(IM_COL32(255, 146, 48, 70), alpha), 14);
    dl->AddCircleFilled(ImVec2(rx, ry), 2.0f, wireBrass, 12);

    // Reload progress ring
    if (ctx.reloading) {
        DrawReloadRing(dl, rx, ry, R * 0.14f, ctx.reloadFrac, alpha, kColGoldAccent);
    }

    // Dual-ring brushed bronze-steel bezel (seals mask seam cleanly)
    dl->AddCircle(ImVec2(cx, cy), R + 4.0f, ScaleAlpha(IM_COL32(14, 12, 11, 250), alpha), 72, 12.0f);
    dl->AddCircle(ImVec2(cx, cy), R + 8.5f, ScaleAlpha(IM_COL32(118, 92, 56, 235), alpha), 72, 3.2f);
    dl->AddCircle(ImVec2(cx, cy), R - 0.5f, ScaleAlpha(IM_COL32(184, 146, 88, 215), alpha), 72, 2.0f);

    // Tiny etched lens engraving at bottom inside rim
    ImFont* font = ImGui::GetFont();
    const char* label = "2.5x RECON";
    ImVec2 sz = MeasureText(font, 12.0f, label);
    DrawShadowText(dl, font, 12.0f, ImVec2(cx - sz.x * 0.5f, cy + R * 0.78f), kColWarmSand, label, alpha * 0.82f);
}

// ----------------------------------------------------------------------------
// 3. OPTIC_MARKSMAN_45X — 4.5x Skeleton Marksman Scope
// Full blackout sniper tube, FOV-calibrated mil-radian reticle, stadia & live lock readout
// ----------------------------------------------------------------------------
void RenderMarksman45xScope(ImDrawList* dl, float cx, float cy, float sw, float sh, const ScopeRenderContext& ctx) {
    if (ctx.ads <= 0.15f) return;
    const float alpha = SmoothStep(0.15f, 0.80f, ctx.ads);
    if (alpha <= 0.01f) return;

    const float R = sh * 0.37f * (0.90f + 0.10f * alpha);
    const float maxSway = R * 0.38f;
    const float swX = std::isfinite(ctx.swayOffsetX) ? std::clamp(ctx.swayOffsetX, -maxSway, maxSway) : 0.0f;
    const float swY = std::isfinite(ctx.swayOffsetY) ? std::clamp(ctx.swayOffsetY, -maxSway, maxSway) : 0.0f;
    const float rx = cx + swX;
    const float ry = cy + swY;

    // Full dark blackout mask outside tube
    DrawCircularScopeMask(dl, cx, cy, sw, sh, R, WithAlpha(IM_COL32(3, 3, 4, 255), static_cast<int>(250.0f * alpha)));

    // Crisp Oldworld coated glass tint + deeper lens vignette
    dl->AddCircleFilled(ImVec2(cx, cy), R, WithAlpha(IM_COL32(180, 198, 206, 255), static_cast<int>(12.0f * alpha)), 72);
    DrawCircularLensVignette(dl, cx, cy, R, alpha, IM_COL32(4, 4, 6, 255));

    const ImU32 wireDark  = ScaleAlpha(IM_COL32(8, 8, 9, 235), alpha);
    const ImU32 wireIllum = ScaleAlpha(IM_COL32(255, 114, 52, 240), alpha);
    const ImU32 wireGold  = ScaleAlpha(kColGoldAccent, alpha);

    // Exact circular lens chord endpoints for swayed mil-radian crosshairs
    const float chordHalfW = std::sqrt(std::max(1.0f, R * R * 0.98f - swY * swY));
    const float chordHalfH = std::sqrt(std::max(1.0f, R * R * 0.98f - swX * swX));
    const float leftEdge  = cx - chordHalfW;
    const float rightEdge = cx + chordHalfW;
    const float topEdge   = cy - chordHalfH;
    const float botEdge   = cy + chordHalfH;

    // Ultra-fine full-diameter mil-radian crosshairs
    const float postStart = R * 0.62f;
    const float lPost = std::max(leftEdge,  rx - postStart);
    const float rPost = std::min(rightEdge, rx + postStart);
    const float tPost = std::max(topEdge,   ry - postStart);
    const float bPost = std::min(botEdge,   ry + postStart);
    dl->AddLine(ImVec2(lPost, ry), ImVec2(rPost, ry), wireDark, 1.05f);
    dl->AddLine(ImVec2(rx, tPost), ImVec2(rx, bPost), wireDark, 1.05f);

    // Heavy machined duplex outer posts
    if (lPost > leftEdge)  dl->AddLine(ImVec2(leftEdge, ry), ImVec2(lPost, ry), wireDark, 5.2f);
    if (rightEdge > rPost) dl->AddLine(ImVec2(rPost, ry), ImVec2(rightEdge, ry), wireDark, 5.2f);
    if (tPost > topEdge)   dl->AddLine(ImVec2(rx, topEdge), ImVec2(rx, tPost), wireDark, 4.6f);
    if (botEdge > bPost)   dl->AddLine(ImVec2(rx, bPost), ImVec2(rx, botEdge), wireDark, 5.2f);

    // Dynamic bloom ring projected accurately from camFovDeg
    const float bloomPx = ComputeBloomRadiusPx(ctx.bloomRad, ctx.camFovDeg, sh, R * 0.88f);
    if (bloomPx > 2.0f) {
        DrawDynamicBloomRing(dl, rx, ry, bloomPx, alpha, IM_COL32(255, 160, 88, 185));
    }

    // Illuminated precision center cross
    const float illLen = R * 0.085f;
    dl->AddLine(ImVec2(rx - illLen, ry), ImVec2(rx + illLen, ry), wireIllum, 1.4f);
    dl->AddLine(ImVec2(rx, ry - illLen), ImVec2(rx, ry + illLen), wireIllum, 1.4f);
    dl->AddCircleFilled(ImVec2(rx, ry), 2.1f, ScaleAlpha(IM_COL32(255, 212, 130, 255), alpha), 12);

    // FOV-calibrated 10-mrad elevation drop ticks below center + alternating lead bars
    const float pxPerMrad = ComputePixelsPerMrad(ctx.camFovDeg, sh);
    const float dropStep = std::clamp(pxPerMrad * 10.0f, R * 0.048f, R * 0.115f);
    for (int i = 1; i <= 5; ++i) {
        float y = ry + dropStep * static_cast<float>(i);
        if (y >= botEdge - 8.0f) break;
        float w = (i % 2 == 0) ? (8.0f + static_cast<float>(i) * 3.8f) : (5.0f + static_cast<float>(i) * 2.0f);
        dl->AddLine(ImVec2(rx - w, y), ImVec2(rx + w, y), wireDark, 1.35f);
        if (i <= 3) {
            dl->AddCircleFilled(ImVec2(rx, y), 1.8f, wireIllum, 10);
        }
    }

    // Horizontal windage ticks (10-mrad calibrated)
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 1; i <= 5; ++i) {
            float x = rx + static_cast<float>(side) * dropStep * static_cast<float>(i);
            if (x <= leftEdge + 8.0f || x >= rightEdge - 8.0f) continue;
            float h = (i % 2 == 0) ? 7.0f : 4.0f;
            dl->AddLine(ImVec2(x, ry - h), ImVec2(x, ry + h), wireDark, 1.25f);
        }
    }

    // Stadia Rangefinder stair-step in bottom-left quadrant (20m / 40m / 60m / 80m)
    const float stX = cx - R * 0.56f;
    const float stY = cy + R * 0.44f;
    const float stW = R * 0.34f;
    dl->AddLine(ImVec2(stX, stY), ImVec2(stX + stW, stY), wireDark, 1.5f);
    constexpr float kStadiaH[4] = { 0.135f, 0.088f, 0.058f, 0.040f };
    constexpr const char* kStadiaLbl[4] = { "2", "4", "6", "8" };
    ImFont* font = ImGui::GetFont();
    for (int i = 0; i < 4; ++i) {
        float x0 = stX + stW * (static_cast<float>(i) * 0.25f);
        float x1 = stX + stW * (static_cast<float>(i + 1) * 0.25f);
        float h = R * kStadiaH[i];
        dl->AddLine(ImVec2(x0, stY - h), ImVec2(x1, stY - h), wireDark, 1.4f);
        dl->AddLine(ImVec2(x0, stY), ImVec2(x0, stY - h), wireDark, 1.0f);
        DrawShadowText(dl, font, 10.5f, ImVec2(x0 + 3.0f, stY - h - 12.0f), kColWarmSand, kStadiaLbl[i], alpha * 0.78f);
    }

    // Reload progress arc
    if (ctx.reloading) {
        DrawReloadRing(dl, rx, ry, R * 0.115f, ctx.reloadFrac, alpha, wireGold);
    }

    // Live Rangefinder & Limb Lock Readout (bottom-right inside scope)
    const ScopeTargetTelemetry& tel = ctx.tel;
    char rangeBuf[64];
    char lockBuf[64];
    if (tel.hasTarget) {
        std::snprintf(rangeBuf, sizeof(rangeBuf), "RANGE: %.1fm", tel.distMeters);
        std::snprintf(lockBuf, sizeof(lockBuf), "LOCK: [%s]", tel.lockLimb.empty() ? "BODY" : tel.lockLimb.c_str());
    } else {
        std::snprintf(rangeBuf, sizeof(rangeBuf), "RANGE: ---.-m");
        std::snprintf(lockBuf, sizeof(lockBuf), "LOCK: [---]");
    }
    const float readX = cx + R * 0.20f;
    const float readY = cy + R * 0.36f;
    ImU32 lockCol = kColWarmSand;
    if (tel.hasTarget) {
        lockCol = (tel.lockHpFrac < 0.35f) ? kColLossRed :
                  (tel.lockHpFrac < 0.70f) ? kColThermalAmber : kColGainGreen;
    }
    DrawShadowText(dl, font, 12.0f, ImVec2(readX, readY), kColGoldAccent, rangeBuf, alpha * 0.92f);
    DrawShadowText(dl, font, 12.0f, ImVec2(readX, readY + 15.0f), lockCol, lockBuf, alpha * 0.92f);

    // Machined Skeleton-steel bezel + elevation dial ticks on upper-right rim
    dl->AddCircle(ImVec2(cx, cy), R + 6.0f, ScaleAlpha(IM_COL32(12, 12, 14, 255), alpha), 80, 15.0f);
    dl->AddCircle(ImVec2(cx, cy), R + 11.5f, ScaleAlpha(IM_COL32(94, 102, 112, 230), alpha), 80, 2.8f);
    dl->AddCircle(ImVec2(cx, cy), R - 0.5f, ScaleAlpha(IM_COL32(174, 142, 90, 225), alpha), 80, 2.0f);

    for (int i = 0; i <= 12; ++i) {
        float ang = -1.35f + static_cast<float>(i) * 0.095f;
        float r0 = R + 2.5f;
        float r1 = R + ((i % 3 == 0) ? 11.0f : 7.0f);
        dl->AddLine(
            ImVec2(cx + std::cos(ang) * r0, cy + std::sin(ang) * r0),
            ImVec2(cx + std::cos(ang) * r1, cy + std::sin(ang) * r1),
            ScaleAlpha(IM_COL32(204, 174, 118, 200), alpha),
            (i % 3 == 0) ? 1.8f : 1.1f);
    }

    // Top inner engraving
    const char* title = "4.5x MK-II SKELETON OPTIC";
    ImVec2 tSz = MeasureText(font, 11.5f, title);
    DrawShadowText(dl, font, 11.5f, ImVec2(cx - tSz.x * 0.5f, cy - R * 0.85f), kColWarmSand, title, alpha * 0.82f);
}

// ----------------------------------------------------------------------------
// 4. OPTIC_THERMAL_RF — Skeleton Thermal Rangefinder
// Cybernetic octagonal optic, cyan-amber scanlines, weakest-limb lock & swayed chevron
// ----------------------------------------------------------------------------
void RenderThermalRangefinder(ImDrawList* dl, float cx, float cy, float sw, float sh, const ScopeRenderContext& ctx) {
    if (ctx.ads <= 0.18f) return;
    const float alpha = SmoothStep(0.18f, 0.82f, ctx.ads);
    if (alpha <= 0.01f) return;

    const float scale = 0.88f + 0.12f * alpha;
    const float hw = sh * 0.43f * scale;
    const float hh = sh * 0.30f * scale;
    const float ch = sh * 0.075f * scale;

    const float maxSwayX = hw * 0.35f;
    const float maxSwayY = hh * 0.35f;
    const float swX = std::isfinite(ctx.swayOffsetX) ? std::clamp(ctx.swayOffsetX, -maxSwayX, maxSwayX) : 0.0f;
    const float swY = std::isfinite(ctx.swayOffsetY) ? std::clamp(ctx.swayOffsetY, -maxSwayY, maxSwayY) : 0.0f;
    const float rx = cx + swX;
    const float ry = cy + swY;

    // 8-vertex chamfered octagon (clockwise in screen space)
    const ImVec2 oct[8] = {
        ImVec2(cx - hw + ch, cy - hh),
        ImVec2(cx + hw - ch, cy - hh),
        ImVec2(cx + hw,      cy - hh + ch),
        ImVec2(cx + hw,      cy + hh - ch),
        ImVec2(cx + hw - ch, cy + hh),
        ImVec2(cx - hw + ch, cy + hh),
        ImVec2(cx - hw,      cy + hh - ch),
        ImVec2(cx - hw,      cy - hh + ch),
    };

    // Dark peripheral visor mask outside the octagon (strictly clockwise quads)
    const float outerR = std::hypot(sw, sh) + 32.0f;
    const ImU32 maskCol = WithAlpha(IM_COL32(4, 10, 14, 255), static_cast<int>(218.0f * alpha));
    ImVec2 outPts[8];
    for (int i = 0; i < 8; ++i) {
        float dx = oct[i].x - cx;
        float dy = oct[i].y - cy;
        float len = std::max(1.0f, std::hypot(dx, dy));
        outPts[i] = ImVec2(cx + (dx / len) * outerR, cy + (dy / len) * outerR);
    }
    for (int i = 0; i < 8; ++i) {
        int next = (i + 1) % 8;
        dl->AddQuadFilled(oct[i], outPts[i], outPts[next], oct[next], maskCol);
    }

    // Subtle cyan thermal tint inside viewport
    dl->AddConvexPolyFilled(oct, 8, ScaleAlpha(IM_COL32(34, 148, 178, 18), alpha));

    // Delicate horizontal cyber-scanlines (kept very subtle so target stays crisp!)
    const ImU32 scanCol = ScaleAlpha(IM_COL32(72, 232, 255, 13), alpha);
    for (float y = cy - hh + 8.0f; y < cy + hh - 6.0f; y += 6.0f) {
        float dy = std::fabs(y - cy);
        float inset = (dy > hh - ch) ? (dy - (hh - ch)) : 0.0f;
        dl->AddLine(ImVec2(cx - hw + inset + 3.0f, y), ImVec2(cx + hw - inset - 3.0f, y), scanCol, 1.0f);
    }

    // Octagonal Skeleton cyber-optic housing frame
    dl->AddPolyline(oct, 8, ScaleAlpha(IM_COL32(8, 14, 18, 245), alpha), 9.0f, ImDrawFlags_Closed);
    dl->AddPolyline(oct, 8, ScaleAlpha(IM_COL32(58, 182, 212, 215), alpha), 2.4f, ImDrawFlags_Closed);
    dl->AddPolyline(oct, 8, ScaleAlpha(kColCyan, alpha * 0.85f), 1.1f, ImDrawFlags_Closed);

    // Amber-gold tactical inner corner lock brackets
    const ImU32 colCyan  = ScaleAlpha(kColCyan, alpha);
    const ImU32 colAmber = ScaleAlpha(kColThermalAmber, alpha);
    const float bx = hw * 0.72f;
    const float by = hh * 0.68f;
    const float bl = sh * 0.032f;
    // Top-left
    dl->AddLine(ImVec2(cx - bx, cy - by + bl), ImVec2(cx - bx, cy - by), colAmber, 2.0f);
    dl->AddLine(ImVec2(cx - bx, cy - by), ImVec2(cx - bx + bl, cy - by), colAmber, 2.0f);
    // Top-right
    dl->AddLine(ImVec2(cx + bx - bl, cy - by), ImVec2(cx + bx, cy - by), colAmber, 2.0f);
    dl->AddLine(ImVec2(cx + bx, cy - by), ImVec2(cx + bx, cy - by + bl), colAmber, 2.0f);
    // Bottom-left
    dl->AddLine(ImVec2(cx - bx, cy + by - bl), ImVec2(cx - bx, cy + by), colAmber, 2.0f);
    dl->AddLine(ImVec2(cx - bx, cy + by), ImVec2(cx - bx + bl, cy + by), colAmber, 2.0f);
    // Bottom-right
    dl->AddLine(ImVec2(cx + bx - bl, cy + by), ImVec2(cx + bx, cy + by), colAmber, 2.0f);
    dl->AddLine(ImVec2(cx + bx, cy + by), ImVec2(cx + bx, cy + by - bl), colAmber, 2.0f);

    // Dual-color center tactical chevron + cyan horizon rails (shifted by sway!)
    const float railGap = 24.0f;
    const float railLen = hw * 0.34f;
    const float railLeft  = std::max(cx - hw + ch * 0.5f, rx - railLen);
    const float railRight = std::min(cx + hw - ch * 0.5f, rx + railLen);
    const float railTop   = std::max(cy - hh + ch * 0.5f, ry - hh * 0.34f);
    if (rx - railGap > railLeft)  dl->AddLine(ImVec2(railLeft, ry), ImVec2(rx - railGap, ry), colCyan, 1.4f);
    if (rx + railGap < railRight) dl->AddLine(ImVec2(rx + railGap, ry), ImVec2(railRight, ry), colCyan, 1.4f);
    if (ry - railGap * 0.85f > railTop) dl->AddLine(ImVec2(rx, railTop), ImVec2(rx, ry - railGap * 0.85f), colCyan, 1.3f);

    // Dynamic bloom ring projected accurately from camFovDeg
    const float bloomPx = ComputeBloomRadiusPx(ctx.bloomRad, ctx.camFovDeg, sh, hh * 0.82f);
    if (bloomPx > 2.0f) {
        DrawDynamicBloomRing(dl, rx, ry, bloomPx, alpha, IM_COL32(72, 232, 255, 175));
    }

    // Illuminated inverted-V amber chevron whose apex sits precisely at (rx, ry)
    const float chevW = 13.0f;
    const float chevH = 11.0f;
    dl->AddLine(ImVec2(rx - chevW, ry + chevH), ImVec2(rx, ry), ScaleAlpha(IM_COL32(255, 140, 30, 95), alpha), 4.2f);
    dl->AddLine(ImVec2(rx, ry), ImVec2(rx + chevW, ry + chevH), ScaleAlpha(IM_COL32(255, 140, 30, 95), alpha), 4.2f);
    dl->AddLine(ImVec2(rx - chevW, ry + chevH), ImVec2(rx, ry), colAmber, 2.0f);
    dl->AddLine(ImVec2(rx, ry), ImVec2(rx + chevW, ry + chevH), colAmber, 2.0f);
    dl->AddCircleFilled(ImVec2(rx, ry), 1.8f, ScaleAlpha(IM_COL32(255, 244, 210, 255), alpha), 10);

    // FOV-calibrated ballistic range ticks (12-mrad step) below chevron
    const float pxPerMrad = ComputePixelsPerMrad(ctx.camFovDeg, sh);
    const float tickStep = std::clamp(pxPerMrad * 12.0f, 11.0f, 26.0f);
    for (int i = 1; i <= 3; ++i) {
        float y = ry + chevH + static_cast<float>(i) * tickStep;
        if (y >= cy + hh - 16.0f) break;
        float w = 3.5f + static_cast<float>(i) * 2.5f;
        dl->AddLine(ImVec2(rx - w, y), ImVec2(rx + w, y), colCyan, 1.3f);
    }

    if (ctx.reloading) {
        DrawReloadRing(dl, rx, ry, 32.0f, ctx.reloadFrac, alpha, kColCyan);
    }

    // Live Cyber-Telemetry Readouts in all 4 visor corners
    const ScopeTargetTelemetry& tel = ctx.tel;
    ImFont* font = ImGui::GetFont();

    // Top-left status
    DrawShadowText(dl, font, 12.0f, ImVec2(cx - bx + 8.0f, cy - by + 6.0f), kColCyan, "THERMAL OPTIC // ACTIVE", alpha * 0.92f);

    // Top-right rangefinder
    char rangeBuf[64];
    if (tel.hasTarget) {
        std::snprintf(rangeBuf, sizeof(rangeBuf), "RNG %.1fm", tel.distMeters);
    } else {
        std::snprintf(rangeBuf, sizeof(rangeBuf), "RNG ---.-m");
    }
    ImVec2 rSz = MeasureText(font, 12.5f, rangeBuf);
    DrawShadowText(dl, font, 12.5f, ImVec2(cx + bx - rSz.x - 8.0f, cy - by + 6.0f), kColThermalAmber, rangeBuf, alpha * 0.95f);

    // Bottom-left weakest limb scanner
    if (tel.hasTarget) {
        char weakBuf[96];
        if (tel.hasWeakest) {
            std::snprintf(weakBuf, sizeof(weakBuf), "WEAKEST: [%s] %.0f%%",
                          tel.weakestLimb.c_str(), tel.weakestHpFrac * 100.0f);
        } else {
            std::snprintf(weakBuf, sizeof(weakBuf), "TARGET: %s",
                          tel.targetName.empty() ? "HOSTILE" : tel.targetName.c_str());
        }
        DrawShadowText(dl, font, 12.0f, ImVec2(cx - bx + 8.0f, cy + by - 22.0f), kColThermalAmber, weakBuf, alpha * 0.95f);
    } else {
        DrawShadowText(dl, font, 11.5f, ImVec2(cx - bx + 8.0f, cy + by - 22.0f), kColCyan, "LIMB THERMAL: SCANNING...", alpha * 0.72f);
    }

    // Bottom-right limb lock
    char lockBuf[64];
    if (tel.hasTarget && !tel.lockLimb.empty()) {
        std::snprintf(lockBuf, sizeof(lockBuf), "LOCK: [%s]", tel.lockLimb.c_str());
    } else if (tel.hasTarget) {
        std::snprintf(lockBuf, sizeof(lockBuf), "LOCK: [ACQUIRED]");
    } else {
        std::snprintf(lockBuf, sizeof(lockBuf), "LOCK: [STANDBY]");
    }
    ImVec2 lSz = MeasureText(font, 12.0f, lockBuf);
    DrawShadowText(dl, font, 12.0f, ImVec2(cx + bx - lSz.x - 8.0f, cy + by - 22.0f),
                   tel.hasTarget ? kColThermalAmber : kColCyan, lockBuf, alpha * 0.92f);
}

void RenderScopeForOptic(ImDrawList* dl, float sw, float sh, OpticType optic, const ScopeRenderContext& ctx) {
    if (!dl || sw <= 1.0f || sh <= 1.0f || optic == OPTIC_IRON) return;
    const float cx = sw * 0.5f;
    const float cy = sh * 0.5f;
    switch (optic) {
        case OPTIC_REFLEX:
            RenderReflexOptic(dl, cx, cy, sh, ctx);
            break;
        case OPTIC_RECON_25X:
            RenderRecon25xScope(dl, cx, cy, sw, sh, ctx);
            break;
        case OPTIC_MARKSMAN_45X:
            RenderMarksman45xScope(dl, cx, cy, sw, sh, ctx);
            break;
        case OPTIC_THERMAL_RF:
            RenderThermalRangefinder(dl, cx, cy, sw, sh, ctx);
            break;
        case OPTIC_IRON:
        default:
            break;
    }
}

// Mini optic reticle preview badge drawn inside the Workbench right-hand panel
void DrawWorkbenchOpticPreview(ImDrawList* dl, const ImVec2& pMin, const ImVec2& pMax, OpticType optic) {
    dl->AddRectFilledMultiColor(pMin, pMax, IM_COL32(18, 16, 14, 240), IM_COL32(18, 16, 14, 240),
                                IM_COL32(9, 8, 8, 245), IM_COL32(9, 8, 8, 245));
    dl->AddRect(pMin, pMax, kColBronzeBorder, 3.0f, 1.2f);

    const float cx = (pMin.x + pMax.x) * 0.5f;
    const float cy = (pMin.y + pMax.y) * 0.5f;
    const float h = pMax.y - pMin.y;
    const float r = h * 0.34f;

    switch (optic) {
        case OPTIC_IRON: {
            // Classic 3-post 3D iron sight silhouette
            dl->AddLine(ImVec2(cx - r * 1.1f, cy + r * 0.45f), ImVec2(cx + r * 1.1f, cy + r * 0.45f), kColBronzeBorder, 2.2f);
            dl->AddRectFilled(ImVec2(cx - r * 0.65f, cy - r * 0.2f), ImVec2(cx - r * 0.42f, cy + r * 0.45f), kColWarmSand);
            dl->AddRectFilled(ImVec2(cx + r * 0.42f, cy - r * 0.2f), ImVec2(cx + r * 0.65f, cy + r * 0.45f), kColWarmSand);
            dl->AddRectFilled(ImVec2(cx - 2.0f, cy - r * 0.45f), ImVec2(cx + 2.0f, cy + r * 0.45f), kColGoldAccent);
            break;
        }
        case OPTIC_REFLEX: {
            dl->AddRect(ImVec2(cx - r * 1.15f, cy - r * 0.85f), ImVec2(cx + r * 1.15f, cy + r * 0.85f), kColBronzeBorder, 4.0f, 2.4f);
            dl->AddCircle(ImVec2(cx, cy), r * 0.48f, IM_COL32(255, 132, 52, 230), 24, 1.6f);
            dl->AddCircleFilled(ImVec2(cx, cy), 2.8f, IM_COL32(255, 220, 145, 255), 12);
            break;
        }
        case OPTIC_RECON_25X: {
            dl->AddCircleFilled(ImVec2(cx, cy), r, IM_COL32(210, 162, 78, 28), 32);
            dl->AddLine(ImVec2(cx - r, cy), ImVec2(cx + r, cy), kColWarmSand, 1.1f);
            dl->AddLine(ImVec2(cx, cy - r), ImVec2(cx, cy + r), kColWarmSand, 1.1f);
            for (int i = 1; i <= 3; ++i) {
                dl->AddCircleFilled(ImVec2(cx, cy + r * 0.22f * static_cast<float>(i)), 1.6f, kColGoldAccent, 8);
            }
            dl->AddCircle(ImVec2(cx, cy), r, kColGoldAccent, 32, 2.2f);
            break;
        }
        case OPTIC_MARKSMAN_45X: {
            dl->AddCircleFilled(ImVec2(cx, cy), r, IM_COL32(160, 184, 198, 24), 32);
            dl->AddLine(ImVec2(cx - r, cy), ImVec2(cx + r, cy), kColWarmSand, 1.0f);
            dl->AddLine(ImVec2(cx, cy - r), ImVec2(cx, cy + r), kColWarmSand, 1.0f);
            dl->AddLine(ImVec2(cx - r * 0.28f, cy), ImVec2(cx + r * 0.28f, cy), IM_COL32(255, 114, 52, 240), 1.5f);
            dl->AddLine(ImVec2(cx, cy - r * 0.28f), ImVec2(cx, cy + r * 0.28f), IM_COL32(255, 114, 52, 240), 1.5f);
            for (int i = 1; i <= 4; ++i) {
                float y = cy + r * 0.17f * static_cast<float>(i);
                dl->AddLine(ImVec2(cx - 5.0f, y), ImVec2(cx + 5.0f, y), kColWarmSand, 1.0f);
            }
            dl->AddCircle(ImVec2(cx, cy), r, IM_COL32(142, 152, 164, 240), 32, 2.5f);
            break;
        }
        case OPTIC_THERMAL_RF: {
            dl->AddRectFilled(ImVec2(cx - r * 1.25f, cy - r * 0.85f), ImVec2(cx + r * 1.25f, cy + r * 0.85f), IM_COL32(34, 148, 178, 34), 4.0f);
            dl->AddRect(ImVec2(cx - r * 1.25f, cy - r * 0.85f), ImVec2(cx + r * 1.25f, cy + r * 0.85f), kColCyan, 4.0f, 1.8f);
            dl->AddLine(ImVec2(cx - 8.0f, cy + 6.0f), ImVec2(cx, cy - 2.0f), kColThermalAmber, 2.0f);
            dl->AddLine(ImVec2(cx, cy - 2.0f), ImVec2(cx + 8.0f, cy + 6.0f), kColThermalAmber, 2.0f);
            break;
        }
        default:
            break;
    }

    ImFont* font = ImGui::GetFont();
    const char* name = WeaponModSystem::GetOpticName(optic);
    DrawShadowText(dl, font, 12.0f, ImVec2(pMin.x + 8.0f, pMin.y + 5.0f), kColGoldAccent, "OPTIC PREVIEW");
    DrawShadowText(dl, font, 11.5f, ImVec2(pMin.x + 8.0f, pMax.y - 17.0f), kColParchment, name);
}

// Live stat comparison bar: renders baseline tick + gain (green/gold) or loss (crimson)
void DrawStatComparisonBar(
    const char* label,
    float normalizedValue,  // 0.0 .. 1.0 fill
    float baselineNorm,     // 0.0 .. 1.0 tick position of stock baseline
    float deltaFromStock,   // >0 = better than stock, <0 = worse, 0 = stock
    const char* valueText)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float availW = ImGui::GetContentRegionAvail().x;
    const float rowH = 26.0f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(availW, rowH));

    ImFont* font = ImGui::GetFont();
    DrawShadowText(dl, font, 12.5f, ImVec2(p.x, p.y), kColWarmSand, label);

    ImU32 valCol = kColParchment;
    if (deltaFromStock > 0.005f) valCol = kColGainGreen;
    else if (deltaFromStock < -0.005f) valCol = kColLossRed;

    ImVec2 valSz = MeasureText(font, 12.5f, valueText);
    DrawShadowText(dl, font, 12.5f, ImVec2(p.x + availW - valSz.x, p.y), valCol, valueText);

    const ImVec2 barMin(p.x, p.y + 15.0f);
    const ImVec2 barMax(p.x + availW, p.y + 23.0f);
    const float barW = std::max(1.0f, barMax.x - barMin.x);

    dl->AddRectFilled(barMin, barMax, kColBarTrack, 2.0f);

    float normVal = std::clamp(normalizedValue, 0.0f, 1.0f);
    float baseN = std::clamp(baselineNorm, 0.0f, 1.0f);

    // Base portion up to min(normVal, baseN) in desert bronze
    float commonEnd = std::min(normVal, baseN);
    if (commonEnd > 0.002f) {
        dl->AddRectFilledMultiColor(
            barMin,
            ImVec2(barMin.x + barW * commonEnd, barMax.y),
            IM_COL32(198, 160, 92, 225),
            IM_COL32(198, 160, 92, 225),
            IM_COL32(138, 106, 56, 235),
            IM_COL32(138, 106, 56, 235));
    }

    // Gain highlight above baseline
    if (normVal > baseN + 0.002f) {
        dl->AddRectFilledMultiColor(
            ImVec2(barMin.x + barW * baseN, barMin.y),
            ImVec2(barMin.x + barW * normVal, barMax.y),
            IM_COL32(96, 224, 132, 240),
            IM_COL32(96, 224, 132, 240),
            IM_COL32(54, 152, 82, 245),
            IM_COL32(54, 152, 82, 245));
    } else if (normVal < baseN - 0.002f) {
        // Deficit highlight between normVal and baseline
        dl->AddRectFilled(
            ImVec2(barMin.x + barW * normVal, barMin.y),
            ImVec2(barMin.x + barW * baseN, barMax.y),
            IM_COL32(196, 58, 52, 165),
            1.0f);
    }

    // Baseline marker tick
    float tickX = barMin.x + barW * baseN;
    dl->AddLine(ImVec2(tickX, barMin.y - 1.5f), ImVec2(tickX, barMax.y + 1.5f), IM_COL32(250, 236, 200, 215), 1.5f);
    dl->AddRect(barMin, barMax, kColBronzeSubtle, 2.0f, 1.0f);
}

#endif // !BEEPFP_HEADLESS_TEST

} // namespace

// ============================================================================
// WeaponModLoadout
// ============================================================================

const std::string& WeaponModLoadout::GetSlotModId(WeaponModSlot slot) const {
    static const std::string kEmpty;
    switch (slot) {
        case RSLOT_OPTIC:   return opticId;
        case RSLOT_LIMBS:   return limbsId;
        case RSLOT_STOCK:   return stockId;
        case RSLOT_TRIGGER: return triggerId;
        case MSLOT_EDGE:    return edgeId;
        case MSLOT_GUARD:   return guardId;
        case MSLOT_BALANCE: return balanceId;
        default:            return kEmpty;
    }
}

void WeaponModLoadout::SetSlotModId(WeaponModSlot slot, const std::string& modId) {
    switch (slot) {
        case RSLOT_OPTIC:   opticId   = modId; break;
        case RSLOT_LIMBS:   limbsId   = modId; break;
        case RSLOT_STOCK:   stockId   = modId; break;
        case RSLOT_TRIGGER: triggerId = modId; break;
        case MSLOT_EDGE:    edgeId    = modId; break;
        case MSLOT_GUARD:   guardId   = modId; break;
        case MSLOT_BALANCE: balanceId = modId; break;
        default:            break;
    }
}

void WeaponModLoadout::ResetToStock(bool isCrossbow) {
    if (isCrossbow) {
        opticId   = "optic_iron";
        limbsId   = "limbs_standard";
        stockId   = "stock_standard";
        triggerId = "trigger_standard";
    } else {
        edgeId    = "edge_standard";
        guardId   = "guard_standard";
        balanceId = "balance_standard";
    }
}

void WeaponModLoadout::ResetAllToStock() {
    ResetToStock(true);
    ResetToStock(false);
}

bool WeaponModLoadout::IsStockForClass(bool isCrossbow) const {
    if (isCrossbow) {
        return opticId == "optic_iron" &&
               limbsId == "limbs_standard" &&
               stockId == "stock_standard" &&
               triggerId == "trigger_standard";
    }
    return edgeId == "edge_standard" &&
           guardId == "guard_standard" &&
           balanceId == "balance_standard";
}

bool WeaponModLoadout::IsAllStock() const {
    return IsStockForClass(true) && IsStockForClass(false);
}

// ============================================================================
// WeaponModStats
// ============================================================================

bool WeaponModStats::IsStock() const {
    return optic == OPTIC_IRON &&
           !thermalHighlight &&
           NearlyEqual(cutDamageMult, 1.0f) &&
           NearlyEqual(bluntDamageMult, 1.0f) &&
           NearlyEqual(bleedMult, 1.0f) &&
           NearlyEqual(severForceMult, 1.0f) &&
           NearlyEqual(armourPenBonus, 0.0f) &&
           NearlyEqual(swingSpeedMult, 1.0f) &&
           NearlyEqual(weaponReachMult, 1.0f) &&
           NearlyEqual(parryWindowMult, 1.0f) &&
           NearlyEqual(reloadSpeedMult, 1.0f) &&
           NearlyEqual(adsFovMult, 1.0f) &&
           NearlyEqual(adsSpeedMult, 1.0f) &&
           NearlyEqual(swayMult, 1.0f) &&
           NearlyEqual(spreadMult, 1.0f) &&
           NearlyEqual(recoilMult, 1.0f) &&
           NearlyEqual(projectileSpeedMult, 1.0f) &&
           NearlyEqual(rangeMult, 1.0f) &&
           NearlyEqual(targetOpticZoom, 1.0f);
}

// ============================================================================
// WeaponModSystem — Singleton & Construction
// ============================================================================

WeaponModSystem& GetWeaponMods() {
    static WeaponModSystem instance;
    return instance;
}

WeaponModSystem::WeaponModSystem() {
    registry_.reserve(64);
    RegisterBuiltInMods();
}

void WeaponModSystem::RegisterBuiltInMods() {
    // ------------------------------------------------------------------------
    // RANGED SLOT 0: RSLOT_OPTIC (5 Optical Sights & Scopes)
    // ------------------------------------------------------------------------
    {
        auto m = MakeMod(
            "optic_iron",
            "Standard Iron Sights",
            "1.0x BASELINE | UNOBSTRUCTED 3D RAIL",
            "Factory-calibrated 3D iron sight rail. Zero optical occlusion and instant target transition.",
            RSLOT_OPTIC, OPTIC_IRON);
        m.targetOpticZoom = 1.0f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "optic_reflex",
            "Wasteland Reflex Sight",
            "1.18x REFLEX | +25% ADS | -28% SWAY | -22% SPREAD",
            "Open desert-bronze reflex hood with a luminous amber-red ring & dot reticle for rapid close-mid target acquisition.",
            RSLOT_OPTIC, OPTIC_REFLEX);
        m.adsFovMult      = 0.88f;
        m.adsSpeedMult    = 1.25f;
        m.swayMult        = 0.72f;
        m.spreadMult      = 0.78f;
        m.targetOpticZoom = 1.18f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "optic_recon_25x",
            "2.5x Recon Scope",
            "2.5x ZOOM | -55% SPREAD | -38% SWAY | +5% CUT",
            "Tactical bronze-steel optical tube with amber-coated lens, ballistic mil-dots, and horizontal lead ticks.",
            RSLOT_OPTIC, OPTIC_RECON_25X);
        m.adsFovMult      = 0.56f;
        m.adsSpeedMult    = 0.92f;
        m.swayMult        = 0.62f;
        m.spreadMult      = 0.45f;
        m.cutDamageMult   = 1.05f;
        m.targetOpticZoom = 2.5f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "optic_marksman_45x",
            "4.5x Skeleton Marksman Scope",
            "4.5x SNIPER | -75% SPREAD | +12% CUT | +10% AP",
            "Oldworld precision sniper optic featuring a stadia rangefinder, elevation drop ticks, and live range & limb-lock telemetry.",
            RSLOT_OPTIC, OPTIC_MARKSMAN_45X);
        m.adsFovMult      = 0.34f;
        m.adsSpeedMult    = 0.80f;
        m.swayMult        = 0.52f;
        m.spreadMult      = 0.25f;
        m.cutDamageMult   = 1.12f;
        m.armourPenBonus  = 0.10f;
        m.targetOpticZoom = 4.5f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "optic_thermal_rf",
            "Skeleton Thermal Rangefinder",
            "THERMAL LIMB LOCK | 2.0x ZOOM | -58% SPREAD | +8% AP",
            "Cybernetic Skeleton visor optic that auto-highlights enemy limb capsules in thermal amber while ADSing and scans weakest limbs.",
            RSLOT_OPTIC, OPTIC_THERMAL_RF);
        m.setsThermalHighlight = true;
        m.adsFovMult      = 0.52f;
        m.adsSpeedMult    = 1.08f;
        m.swayMult        = 0.58f;
        m.spreadMult      = 0.42f;
        m.armourPenBonus  = 0.08f;
        m.targetOpticZoom = 2.0f;
        RegisterMod(m);
    }

    // ------------------------------------------------------------------------
    // RANGED SLOT 1: RSLOT_LIMBS (Bow Limbs / Prod)
    // ------------------------------------------------------------------------
    {
        auto m = MakeMod(
            "limbs_standard",
            "Standard Prod",
            "BASELINE DRAW WEIGHT",
            "Balanced stock bow prod offering predictable draw weight and reload cadence.",
            RSLOT_LIMBS);
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "limbs_reinforced_steel",
            "Reinforced Steel Limbs",
            "+22% DMG | +15% VEL | +12% RNG | +10% AP | -12% RLD",
            "Heavy laminated steel prod that punches bolts straight through samurai plate at the cost of slower cocking.",
            RSLOT_LIMBS);
        m.cutDamageMult       = 1.22f;
        m.bluntDamageMult     = 1.22f;
        m.armourPenBonus      = 0.10f;
        m.reloadSpeedMult     = 0.88f;
        m.projectileSpeedMult = 1.15f;
        m.rangeMult           = 1.12f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "limbs_quickdraw_composite",
            "Quick-Draw Composite Limbs",
            "+28% RLD | +15% ADS | +6% VEL | +4% RNG | -6% DMG",
            "Lightweight bone-and-sinew laminated limbs built for blistering fire rate and snappy snap-shooting.",
            RSLOT_LIMBS);
        m.reloadSpeedMult     = 1.28f;
        m.adsSpeedMult        = 1.15f;
        m.cutDamageMult       = 0.94f;
        m.bluntDamageMult     = 0.94f;
        m.projectileSpeedMult = 1.06f;
        m.rangeMult           = 1.04f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "limbs_oldworld_alloy",
            "Oldworld Alloy Prod",
            "+14% DMG | +24% VEL | +20% RNG | +14% RLD | -15% RECOIL",
            "Recovered Second Empire spring-alloy prod delivering high kinetic transfer with minimal string kick.",
            RSLOT_LIMBS);
        m.cutDamageMult       = 1.14f;
        m.bluntDamageMult     = 1.14f;
        m.reloadSpeedMult     = 1.14f;
        m.recoilMult          = 0.85f;
        m.projectileSpeedMult = 1.24f;
        m.rangeMult           = 1.20f;
        RegisterMod(m);
    }

    // ------------------------------------------------------------------------
    // RANGED SLOT 2: RSLOT_STOCK (Stock / Frame)
    // ------------------------------------------------------------------------
    {
        auto m = MakeMod(
            "stock_standard",
            "Standard Stock",
            "BASELINE ERGONOMICS",
            "Standard carved wood-and-iron crossbow chassis.",
            RSLOT_STOCK);
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "stock_padded_heavy",
            "Padded Heavy Stock",
            "-45% RECOIL | -35% SWAY",
            "Weighted hardwood stock with thick leather recoil pad to anchor long-range follow-up shots.",
            RSLOT_STOCK);
        m.recoilMult = 0.55f;
        m.swayMult   = 0.65f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "stock_skeletal_light",
            "Skeletal Light Frame",
            "+25% ADS SPD | -15% RECOIL",
            "Hollowed tubular frame machined for effortless shouldering and agile skirmishing.",
            RSLOT_STOCK);
        m.adsSpeedMult = 1.25f;
        m.recoilMult   = 0.85f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "stock_marksman_riser",
            "Marksman Cheek-Riser",
            "-30% SWAY | -25% SPREAD | +10% ADS SPD",
            "Adjustable cheek weld and forearm rest tuned for consistent optical eye-relief and tight groupings.",
            RSLOT_STOCK);
        m.swayMult     = 0.70f;
        m.spreadMult   = 0.75f;
        m.adsSpeedMult = 1.10f;
        RegisterMod(m);
    }

    // ------------------------------------------------------------------------
    // RANGED SLOT 3: RSLOT_TRIGGER (Trigger & Rail)
    // ------------------------------------------------------------------------
    {
        auto m = MakeMod(
            "trigger_standard",
            "Standard Sear",
            "BASELINE RELEASE",
            "Reliable stock nut-and-lever trigger mechanism.",
            RSLOT_TRIGGER);
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "trigger_hair_match",
            "Hair-Trigger Match Sear",
            "-32% SPREAD | +12% RELOAD SPD",
            "Crisp zero-creep precision sear that eliminates trigger pull deviation and speeds up bolt seating.",
            RSLOT_TRIGGER);
        m.spreadMult      = 0.68f;
        m.reloadSpeedMult = 1.12f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "trigger_broadhead_rail",
            "Broadhead Serrated Rail",
            "+25% BLEED | +15% SEVER | +10% CUT | -6% VEL",
            "Widened flight groove tuned to launch brutal broadhead bolts that tear arteries and sever weakened limbs.",
            RSLOT_TRIGGER);
        m.bleedMult           = 1.25f;
        m.severForceMult      = 1.15f;
        m.cutDamageMult       = 1.10f;
        m.projectileSpeedMult = 0.94f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "trigger_ap_track",
            "Armour-Piercing Track",
            "+22% AP | +22% VEL | +18% RNG | +12% DMG",
            "Low-friction hardened guide rail maximizing bolt velocity and hardened bodkin penetration.",
            RSLOT_TRIGGER);
        m.armourPenBonus      = 0.22f;
        m.cutDamageMult       = 1.12f;
        m.bluntDamageMult     = 1.12f;
        m.projectileSpeedMult = 1.22f;
        m.rangeMult           = 1.18f;
        RegisterMod(m);
    }

    // ------------------------------------------------------------------------
    // MELEE SLOT 0: MSLOT_EDGE (Blade Edge / Striking Head)
    // ------------------------------------------------------------------------
    {
        auto m = MakeMod(
            "edge_standard",
            "Standard Edge",
            "BASELINE PROFILE",
            "Unmodified factory-forged edge geometry.",
            MSLOT_EDGE);
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "edge_razor_honed",
            "Razor-Honed Edge",
            "+18% CUT | +25% BLEED",
            "Whetstone-mirror bevel honed to slice flesh cleanly and inflict rapid blood loss.",
            MSLOT_EDGE);
        m.cutDamageMult = 1.18f;
        m.bleedMult     = 1.25f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "edge_serrated_ripper",
            "Serrated Ripper Edge",
            "+35% SEVER | +35% BLEED | +10% CUT",
            "Saw-toothed wasteland bevel built to shred tendons and cleanly dismember targeted limbs.",
            MSLOT_EDGE);
        m.severForceMult = 1.35f;
        m.bleedMult      = 1.35f;
        m.cutDamageMult  = 1.10f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "edge_heavy_cleaver",
            "Heavy Cleaver Spine",
            "+24% BLUNT | +15% SEVER | -6% SPEED",
            "Thickened iron spine adding devastating crushing momentum through heavy armour.",
            MSLOT_EDGE);
        m.bluntDamageMult = 1.24f;
        m.severForceMult  = 1.15f;
        m.swingSpeedMult  = 0.94f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "edge_skeleton_mono",
            "Skeleton Mono-Edge",
            "+16% CUT | +18% AP | +12% SEVER",
            "Ancient Skeleton-smith micro-molecular edge capable of biting straight through masterwork plate.",
            MSLOT_EDGE);
        m.cutDamageMult  = 1.16f;
        m.armourPenBonus = 0.18f;
        m.severForceMult = 1.12f;
        RegisterMod(m);
    }

    // ------------------------------------------------------------------------
    // MELEE SLOT 1: MSLOT_GUARD (Guard / Grip)
    // ------------------------------------------------------------------------
    {
        auto m = MakeMod(
            "guard_standard",
            "Standard Grip",
            "BASELINE HANDLING",
            "Stock cloth-bound hilt and standard handguard.",
            MSLOT_GUARD);
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "guard_wrapped_leather",
            "Wrapped Leather Grip",
            "+15% SWING SPD | FASTER RECOVERY",
            "High-tack cured beak-thing leather wrap allowing explosive swing acceleration and crisp recovery.",
            MSLOT_GUARD);
        m.swingSpeedMult = 1.15f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "guard_spiked_parry",
            "Spiked Parrying Guard",
            "+35% PARRY WINDOW | +15% BLUNT",
            "Aggressive blade-catching flange with reinforced knuckle spikes that vastly widens timed parry windows.",
            MSLOT_GUARD);
        m.parryWindowMult = 1.35f;
        m.bluntDamageMult = 1.15f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "guard_reinforced_cross",
            "Reinforced Crossguard",
            "+22% PARRY WINDOW | +10% CUT",
            "Forged steel crossguard providing disciplined blade leverage for cleaner deflections and ripostes.",
            MSLOT_GUARD);
        m.parryWindowMult = 1.22f;
        m.cutDamageMult   = 1.10f;
        RegisterMod(m);
    }

    // ------------------------------------------------------------------------
    // MELEE SLOT 2: MSLOT_BALANCE (Pommel / Haft)
    // ------------------------------------------------------------------------
    {
        auto m = MakeMod(
            "balance_standard",
            "Standard Balance",
            "BASELINE WEIGHTING",
            "Standard point-of-balance and factory shaft length.",
            MSLOT_BALANCE);
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "balance_weighted_counter",
            "Weighted Counterbalance",
            "+10% SWING SPD | +12% BLUNT",
            "Dense bronze pommel pulling the center of mass toward the grip for brisk swings with heavier follow-through.",
            MSLOT_BALANCE);
        m.swingSpeedMult  = 1.10f;
        m.bluntDamageMult = 1.12f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "balance_extended_haft",
            "Extended Haft",
            "+18% REACH | -5% SWING SPD",
            "Reinforced lengthened shaft extending lethal blade sweep range to control engagements from afar.",
            MSLOT_BALANCE);
        m.weaponReachMult = 1.18f;
        m.swingSpeedMult  = 0.95f;
        RegisterMod(m);
    }
    {
        auto m = MakeMod(
            "balance_heavy_pommel",
            "Heavy Severing Pommel",
            "+20% SEVER | +10% CUT & BLUNT",
            "Forward-biased cleaving counter-weight engineered to drive blows cleanly through bone and joint.",
            MSLOT_BALANCE);
        m.severForceMult  = 1.20f;
        m.cutDamageMult   = 1.10f;
        m.bluntDamageMult = 1.10f;
        RegisterMod(m);
    }
}

// ============================================================================
// Registry API
// ============================================================================

void WeaponModSystem::RegisterMod(const WeaponModDef& def) {
    if (def.id.empty()) return;
    WeaponModDef clean = def;
    clean.isRanged        = IsRangedSlot(clean.slot);
    clean.cutDamageMult   = SanitizeMult(clean.cutDamageMult,   0.25f, 4.0f);
    clean.bluntDamageMult = SanitizeMult(clean.bluntDamageMult, 0.25f, 4.0f);
    clean.bleedMult       = SanitizeMult(clean.bleedMult,       0.25f, 4.0f);
    clean.severForceMult  = SanitizeMult(clean.severForceMult,  0.25f, 4.0f);
    clean.swingSpeedMult  = SanitizeMult(clean.swingSpeedMult,  0.40f, 2.5f);
    clean.weaponReachMult = SanitizeMult(clean.weaponReachMult, 0.60f, 2.0f);
    clean.parryWindowMult = SanitizeMult(clean.parryWindowMult, 0.40f, 2.5f);
    clean.reloadSpeedMult = SanitizeMult(clean.reloadSpeedMult, 0.35f, 3.0f);
    clean.adsFovMult      = SanitizeMult(clean.adsFovMult,      0.18f, 1.25f);
    clean.adsSpeedMult    = SanitizeMult(clean.adsSpeedMult,    0.35f, 3.0f);
    clean.swayMult            = SanitizeMult(clean.swayMult,            0.10f, 2.5f);
    clean.spreadMult          = SanitizeMult(clean.spreadMult,          0.10f, 2.5f);
    clean.recoilMult          = SanitizeMult(clean.recoilMult,          0.10f, 2.5f);
    clean.projectileSpeedMult = SanitizeMult(clean.projectileSpeedMult, 0.50f, 2.0f);
    clean.rangeMult           = SanitizeMult(clean.rangeMult,           0.50f, 2.0f);
    clean.targetOpticZoom     = SanitizeMult(clean.targetOpticZoom,     1.00f, 8.0f);
    clean.armourPenBonus      = SanitizeAdd(clean.armourPenBonus,      -0.50f, 0.85f);

    std::lock_guard<std::mutex> lock(mutex_);
    auto it = idToIndex_.find(clean.id);
    if (it != idToIndex_.end()) {
        registry_[it->second] = std::move(clean);
    } else {
        idToIndex_[clean.id] = registry_.size();
        registry_.push_back(std::move(clean));
    }
}

std::vector<WeaponModDef> WeaponModSystem::GetModsForSlot(WeaponModSlot slot) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<WeaponModDef> out;
    for (const auto& def : registry_) {
        if (def.slot == slot) {
            out.push_back(def);
        }
    }
    return out;
}

const WeaponModDef* WeaponModSystem::FindModByIdUnlocked(const std::string& id) const {
    auto it = idToIndex_.find(id);
    if (it == idToIndex_.end() || it->second >= registry_.size()) return nullptr;
    return &registry_[it->second];
}

const WeaponModDef* WeaponModSystem::FindModById(const std::string& id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return FindModByIdUnlocked(id);
}

const WeaponModDef* WeaponModSystem::GetDefaultModForSlotUnlocked(WeaponModSlot slot) const {
    for (const auto& def : registry_) {
        if (def.slot == slot) return &def;
    }
    return nullptr;
}

const WeaponModDef* WeaponModSystem::GetDefaultModForSlot(WeaponModSlot slot) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return GetDefaultModForSlotUnlocked(slot);
}

const char* WeaponModSystem::GetSlotName(WeaponModSlot slot) {
    switch (slot) {
        case RSLOT_OPTIC:   return "Optic / Sight";
        case RSLOT_LIMBS:   return "Bow Limbs / Prod";
        case RSLOT_STOCK:   return "Stock / Frame";
        case RSLOT_TRIGGER: return "Trigger & Rail";
        case MSLOT_EDGE:    return "Blade Edge / Head";
        case MSLOT_GUARD:   return "Guard / Grip";
        case MSLOT_BALANCE: return "Pommel / Haft";
        default:            return "Unknown Slot";
    }
}

const char* WeaponModSystem::GetSlotIniKey(WeaponModSlot slot) {
    switch (slot) {
        case RSLOT_OPTIC:   return "optic";
        case RSLOT_LIMBS:   return "limbs";
        case RSLOT_STOCK:   return "stock";
        case RSLOT_TRIGGER: return "trigger";
        case MSLOT_EDGE:    return "edge";
        case MSLOT_GUARD:   return "guard";
        case MSLOT_BALANCE: return "balance";
        default:            return "unknown";
    }
}

const char* WeaponModSystem::GetOpticName(OpticType optic) {
    switch (optic) {
        case OPTIC_IRON:         return "Standard Iron Sights";
        case OPTIC_REFLEX:       return "Wasteland Reflex Sight";
        case OPTIC_RECON_25X:    return "2.5x Recon Scope";
        case OPTIC_MARKSMAN_45X: return "4.5x Skeleton Marksman Scope";
        case OPTIC_THERMAL_RF:   return "Skeleton Thermal Rangefinder";
        default:                 return "Standard Iron Sights";
    }
}

bool WeaponModSystem::IsRangedSlot(WeaponModSlot slot) {
    return slot >= RSLOT_OPTIC && slot < RSLOT_COUNT;
}

std::string WeaponModSystem::NormalizeWeaponLookupKey(const std::string& rawKey) {
    std::string norm;
    norm.reserve(rawKey.size());
    for (char ch : rawKey) {
        if (ch == '[' || ch == ']' || ch == '\r' || ch == '\n' || ch == '=') continue;
        unsigned char uch = static_cast<unsigned char>(ch);
        if (uch < 0x20u || std::isspace(uch)) continue;
        norm.push_back(static_cast<char>(std::tolower(uch)));
    }
    return norm;
}

std::string WeaponModSystem::SanitizeWeaponKey(const std::string& rawKey, bool isCrossbowFallback) {
    std::string out;
    out.reserve(rawKey.size());
    bool prevSpace = false;
    for (char ch : rawKey) {
        if (ch == '[' || ch == ']' || ch == '\r' || ch == '\n' || ch == '=') {
            continue;
        }
        unsigned char uch = static_cast<unsigned char>(ch);
        if (uch < 0x20u) continue;
        if (std::isspace(uch)) {
            if (!out.empty() && !prevSpace) {
                out.push_back(' ');
                prevSpace = true;
            }
            continue;
        }
        prevSpace = false;
        out.push_back(ch);
    }
    out = TrimWhitespace(out);
    if (out.empty()) {
        return isCrossbowFallback ? "Default Crossbow" : "Default Melee";
    }
    if (out.size() > 96) {
        out.resize(96);
    }

    // Canonicalize known Kenshi spacing/case aliases (e.g. Dev Room "Tooth Pick" -> "Toothpick")
    const std::string norm = NormalizeWeaponLookupKey(out);
    if (norm == "toothpick")         return "Toothpick";
    if (norm == "junkbow")           return "Junkbow";
    if (norm == "ranger")            return "Ranger";
    if (norm == "springbat")         return "Spring Bat";
    if (norm == "oldworldbowmki")    return "Oldworld Bow MkI";
    if (norm == "oldworldbowmkii")   return "Oldworld Bow MkII";
    if (norm == "eagle'scross" || norm == "eaglescross") return "Eagle's Cross";

    return out;
}

std::string WeaponModSystem::ResolveLoadoutKeyUnlocked(const std::string& sanitizedKey) const {
    if (loadouts_.find(sanitizedKey) != loadouts_.end()) {
        return sanitizedKey;
    }
    const std::string wantNorm = NormalizeWeaponLookupKey(sanitizedKey);
    if (!wantNorm.empty()) {
        for (const auto& kv : loadouts_) {
            if (NormalizeWeaponLookupKey(kv.first) == wantNorm) {
                return kv.first;
            }
        }
    }
    return sanitizedKey;
}

// ============================================================================
// Loadout & Stat Computation
// ============================================================================

WeaponModLoadout WeaponModSystem::GetLoadout(const std::string& weaponKey) const {
    std::string key = SanitizeWeaponKey(weaponKey, activeIsCrossbow_);
    std::lock_guard<std::mutex> lock(mutex_);
    std::string resolved = ResolveLoadoutKeyUnlocked(key);
    auto it = loadouts_.find(resolved);
    if (it != loadouts_.end()) {
        return it->second;
    }
    return WeaponModLoadout{};
}

bool WeaponModSystem::SetSlotMod(const std::string& weaponKey, WeaponModSlot slot, const std::string& modId) {
    std::string key = SanitizeWeaponKey(weaponKey, IsRangedSlot(slot));
    bool shouldSave = false;
    std::string iniPathCopy;
    std::unordered_map<std::string, WeaponModLoadout> snapshotCopy;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        const WeaponModDef* def = FindModByIdUnlocked(modId);
        if (!def || def->slot != slot) {
            return false;
        }
        std::string resolved = ResolveLoadoutKeyUnlocked(key);
        auto& loadout = loadouts_[resolved];
        loadout.SetSlotModId(slot, def->id);
        if (autoSave_) {
            shouldSave = true;
            iniPathCopy = defaultIniPath_;
            snapshotCopy = loadouts_;
        }
    }

    if (shouldSave) {
        SaveIfAutoSaveUnlocked(iniPathCopy, snapshotCopy);
    }
    return true;
}

void WeaponModSystem::ResetWeaponToStock(const std::string& weaponKey, bool isCrossbow) {
    std::string key = SanitizeWeaponKey(weaponKey, isCrossbow);
    bool shouldSave = false;
    std::string iniPathCopy;
    std::unordered_map<std::string, WeaponModLoadout> snapshotCopy;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::string resolved = ResolveLoadoutKeyUnlocked(key);
        auto it = loadouts_.find(resolved);
        if (it != loadouts_.end()) {
            it->second.ResetToStock(isCrossbow);
        }
        if (autoSave_) {
            shouldSave = true;
            iniPathCopy = defaultIniPath_;
            snapshotCopy = loadouts_;
        }
    }

    if (shouldSave) {
        SaveIfAutoSaveUnlocked(iniPathCopy, snapshotCopy);
    }
}

void WeaponModSystem::ResetAllLoadouts() {
    std::lock_guard<std::mutex> lock(mutex_);
    loadouts_.clear();
}

WeaponModStats WeaponModSystem::ComputeStatsUnlocked(const std::string& weaponKey, bool isCrossbow) const {
    WeaponModStats st;
    std::string key = SanitizeWeaponKey(weaponKey, isCrossbow);
    std::string resolved = ResolveLoadoutKeyUnlocked(key);

    auto it = loadouts_.find(resolved);
    if (it == loadouts_.end()) {
        return st;
    }
    const WeaponModLoadout& lo = it->second;

    const int firstSlot = isCrossbow ? static_cast<int>(RSLOT_OPTIC) : static_cast<int>(MSLOT_FIRST);
    const int endSlot   = isCrossbow ? static_cast<int>(RSLOT_COUNT) : static_cast<int>(MOD_SLOT_TOTAL);

    for (int s = firstSlot; s < endSlot; ++s) {
        const auto slot = static_cast<WeaponModSlot>(s);
        const WeaponModDef* def = FindModByIdUnlocked(lo.GetSlotModId(slot));
        if (!def || def->slot != slot) {
            def = GetDefaultModForSlotUnlocked(slot);
        }
        if (!def) continue;

        if (slot == RSLOT_OPTIC) {
            st.optic = def->opticType;
            st.opticName = GetOpticName(st.optic);
            st.targetOpticZoom = def->targetOpticZoom;
            if (def->setsThermalHighlight) {
                st.thermalHighlight = true;
            }
        }

        st.cutDamageMult       *= def->cutDamageMult;
        st.bluntDamageMult     *= def->bluntDamageMult;
        st.bleedMult           *= def->bleedMult;
        st.severForceMult      *= def->severForceMult;
        st.armourPenBonus      += def->armourPenBonus;

        st.swingSpeedMult      *= def->swingSpeedMult;
        st.weaponReachMult     *= def->weaponReachMult;
        st.parryWindowMult     *= def->parryWindowMult;

        st.reloadSpeedMult     *= def->reloadSpeedMult;
        st.adsFovMult          *= def->adsFovMult;
        st.adsSpeedMult        *= def->adsSpeedMult;
        st.swayMult            *= def->swayMult;
        st.spreadMult          *= def->spreadMult;
        st.recoilMult          *= def->recoilMult;
        st.projectileSpeedMult *= def->projectileSpeedMult;
        st.rangeMult           *= def->rangeMult;
    }

    // Clamp every computed stat to sane, finite bounds
    st.cutDamageMult       = SanitizeMult(st.cutDamageMult,       0.25f, 4.00f);
    st.bluntDamageMult     = SanitizeMult(st.bluntDamageMult,     0.25f, 4.00f);
    st.bleedMult           = SanitizeMult(st.bleedMult,           0.25f, 4.00f);
    st.severForceMult      = SanitizeMult(st.severForceMult,      0.25f, 4.00f);
    st.armourPenBonus      = SanitizeAdd(st.armourPenBonus,      -0.50f, 0.85f);

    st.swingSpeedMult      = SanitizeMult(st.swingSpeedMult,      0.40f, 2.50f);
    st.weaponReachMult     = SanitizeMult(st.weaponReachMult,     0.60f, 2.00f);
    st.parryWindowMult     = SanitizeMult(st.parryWindowMult,     0.40f, 2.50f);

    st.reloadSpeedMult     = SanitizeMult(st.reloadSpeedMult,     0.35f, 3.00f);
    st.adsFovMult          = SanitizeMult(st.adsFovMult,          0.18f, 1.25f);
    st.adsSpeedMult        = SanitizeMult(st.adsSpeedMult,        0.35f, 3.00f);
    st.swayMult            = SanitizeMult(st.swayMult,            0.10f, 2.50f);
    st.spreadMult          = SanitizeMult(st.spreadMult,          0.10f, 2.50f);
    st.recoilMult          = SanitizeMult(st.recoilMult,          0.10f, 2.50f);
    st.projectileSpeedMult = SanitizeMult(st.projectileSpeedMult, 0.50f, 2.00f);
    st.rangeMult           = SanitizeMult(st.rangeMult,           0.50f, 2.00f);
    st.targetOpticZoom     = SanitizeMult(st.targetOpticZoom,     1.00f, 8.00f);

    return st;
}

WeaponModStats WeaponModSystem::ComputeStats(const std::string& weaponKey, bool isCrossbow) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ComputeStatsUnlocked(weaponKey, isCrossbow);
}

std::string WeaponModSystem::CycleSlotMod(const std::string& weaponKey, WeaponModSlot slot, int delta) {
    std::string key = SanitizeWeaponKey(weaponKey, IsRangedSlot(slot));
    std::string equippedName;
    bool shouldSave = false;
    std::string iniPathCopy;
    std::unordered_map<std::string, WeaponModLoadout> snapshotCopy;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<const WeaponModDef*> slotMods;
        for (const auto& def : registry_) {
            if (def.slot == slot) {
                slotMods.push_back(&def);
            }
        }
        if (slotMods.empty()) return "";

        std::string resolved = ResolveLoadoutKeyUnlocked(key);
        auto& lo = loadouts_[resolved];
        const std::string& curId = lo.GetSlotModId(slot);
        int curIdx = 0;
        for (size_t i = 0; i < slotMods.size(); ++i) {
            if (slotMods[i]->id == curId) {
                curIdx = static_cast<int>(i);
                break;
            }
        }
        int n = static_cast<int>(slotMods.size());
        int nextIdx = (curIdx + (delta % n) + n) % n;
        const WeaponModDef* nextDef = slotMods[static_cast<size_t>(nextIdx)];
        lo.SetSlotModId(slot, nextDef->id);
        equippedName = nextDef->name;

        if (autoSave_) {
            shouldSave = true;
            iniPathCopy = defaultIniPath_;
            snapshotCopy = loadouts_;
        }
    }

    if (shouldSave) {
        SaveIfAutoSaveUnlocked(iniPathCopy, snapshotCopy);
    }
    return equippedName;
}

std::string WeaponModSystem::CycleRangedOptic(const std::string& weaponKey) {
    std::string name = CycleSlotMod(weaponKey, RSLOT_OPTIC, 1);
    if (!name.empty()) {
        bool shouldPersist = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            shouldPersist = !autoSave_ && iniPathLoaded_ && !defaultIniPath_.empty();
        }
        if (shouldPersist) {
            SaveToFile();
        }
    }
    return name;
}

std::vector<std::string> WeaponModSystem::GetSavedWeaponKeys() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> keys;
    keys.reserve(loadouts_.size());
    for (const auto& kv : loadouts_) {
        keys.push_back(kv.first);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

// ============================================================================
// Active Equipped Weapon Bridge
// ============================================================================

void WeaponModSystem::SetActiveWeapon(const std::string& weaponKey, bool isCrossbow, WeaponStyle style) {
    std::string clean = SanitizeWeaponKey(weaponKey, isCrossbow);
    std::lock_guard<std::mutex> lock(mutex_);
    activeWeaponKey_ = std::move(clean);
    activeIsCrossbow_ = isCrossbow;
    activeWeaponStyle_ = style;
}

std::string WeaponModSystem::GetActiveWeaponKey() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return activeWeaponKey_;
}

bool WeaponModSystem::IsActiveWeaponCrossbow() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return activeIsCrossbow_;
}

WeaponStyle WeaponModSystem::GetActiveWeaponStyle() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return activeWeaponStyle_;
}

WeaponModStats WeaponModSystem::GetActiveWeaponStats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ComputeStatsUnlocked(activeWeaponKey_, activeIsCrossbow_);
}

// ============================================================================
// INI Persistence (BeepFP_weapon_mods.ini)
// ============================================================================

void WeaponModSystem::SetDefaultIniPath(const std::string& path) {
    if (path.empty()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    defaultIniPath_ = path;
    iniPathLoaded_ = true;
}

std::string WeaponModSystem::GetDefaultIniPath() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return defaultIniPath_;
}

void WeaponModSystem::SetAutoSave(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    autoSave_ = enabled;
}

bool WeaponModSystem::IsAutoSaveEnabled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return autoSave_;
}

bool WeaponModSystem::LoadFromFile(const char* path) {
    std::string targetPath;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (path && *path) {
            defaultIniPath_ = path;
        }
        targetPath = defaultIniPath_;
        if (!targetPath.empty()) {
            iniPathLoaded_ = true;
        }
    }

    std::unordered_map<std::string, WeaponModLoadout> parsed;
    {
        std::lock_guard<std::mutex> fileLock(fileMutex_);
        std::ifstream f(targetPath);
        if (!f.is_open()) {
            return false;
        }

        std::string currentWeapon;
        std::string rawLine;

        while (std::getline(f, rawLine)) {
            std::string line = TrimWhitespace(rawLine);
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;

            if (line.front() == '[' && line.back() == ']' && line.size() >= 3) {
                std::string rawSection = line.substr(1, line.size() - 2);
                currentWeapon = SanitizeWeaponKey(rawSection, true);
                parsed.emplace(currentWeapon, WeaponModLoadout{});
                continue;
            }

            if (currentWeapon.empty()) continue;

            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;

            std::string k = ToLowerAscii(TrimWhitespace(line.substr(0, eq)));
            std::string v = TrimWhitespace(line.substr(eq + 1));
            if (v.empty()) continue;

            WeaponModSlot slot = MOD_SLOT_TOTAL;
            if      (k == "optic")   slot = RSLOT_OPTIC;
            else if (k == "limbs")   slot = RSLOT_LIMBS;
            else if (k == "stock")   slot = RSLOT_STOCK;
            else if (k == "trigger") slot = RSLOT_TRIGGER;
            else if (k == "edge")    slot = MSLOT_EDGE;
            else if (k == "guard")   slot = MSLOT_GUARD;
            else if (k == "balance") slot = MSLOT_BALANCE;
            else continue;

            parsed[currentWeapon].SetSlotModId(slot, v);
        }
    }

    // Validate all mod IDs against the registry under lock
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& kv : parsed) {
            WeaponModLoadout& lo = kv.second;
            for (int s = 0; s < static_cast<int>(MOD_SLOT_TOTAL); ++s) {
                const auto slot = static_cast<WeaponModSlot>(s);
                const WeaponModDef* def = FindModByIdUnlocked(lo.GetSlotModId(slot));
                if (!def || def->slot != slot) {
                    const WeaponModDef* defFallback = GetDefaultModForSlotUnlocked(slot);
                    if (defFallback) {
                        lo.SetSlotModId(slot, defFallback->id);
                    }
                }
            }
            loadouts_[kv.first] = lo;
        }
    }

#ifndef BEEPFP_HEADLESS_TEST
    LogInfo("[WMOD] Loaded %zu weapon loadout(s) from %s", parsed.size(), targetPath.c_str());
#endif
    return true;
}

bool WeaponModSystem::WriteLoadoutsToIni(
    const std::string& path,
    const std::unordered_map<std::string, WeaponModLoadout>& loadoutsSnapshot) const
{
    std::lock_guard<std::mutex> fileLock(fileMutex_);
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) {
#ifndef BEEPFP_HEADLESS_TEST
        LogWarn("[WMOD] Failed to save weapon loadouts to %s", path.c_str());
#endif
        return false;
    }

    std::fprintf(f, "; BeepFP Weapon & Optics Modding Loadouts\n");
    std::fprintf(f, "; Configure in-game via Workbench [F7] or cycle optics with [O]\n\n");

    std::vector<std::string> sortedKeys;
    sortedKeys.reserve(loadoutsSnapshot.size());
    for (const auto& kv : loadoutsSnapshot) {
        sortedKeys.push_back(kv.first);
    }
    std::sort(sortedKeys.begin(), sortedKeys.end());

    for (const std::string& key : sortedKeys) {
        const auto& lo = loadoutsSnapshot.at(key);
        std::fprintf(f, "[%s]\n", key.c_str());
        std::fprintf(f, "optic = %s\n",   lo.opticId.c_str());
        std::fprintf(f, "limbs = %s\n",   lo.limbsId.c_str());
        std::fprintf(f, "stock = %s\n",   lo.stockId.c_str());
        std::fprintf(f, "trigger = %s\n", lo.triggerId.c_str());
        std::fprintf(f, "edge = %s\n",    lo.edgeId.c_str());
        std::fprintf(f, "guard = %s\n",   lo.guardId.c_str());
        std::fprintf(f, "balance = %s\n\n", lo.balanceId.c_str());
    }

    std::fclose(f);
    return true;
}

void WeaponModSystem::SaveIfAutoSaveUnlocked(
    const std::string& pathCopy,
    const std::unordered_map<std::string, WeaponModLoadout>& loadoutsCopy) const
{
    WriteLoadoutsToIni(pathCopy, loadoutsCopy);
}

bool WeaponModSystem::SaveToFile(const char* path) const {
    std::string targetPath;
    std::unordered_map<std::string, WeaponModLoadout> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        targetPath = (path && *path) ? std::string(path) : defaultIniPath_;
        snapshot = loadouts_;
    }
    bool ok = WriteLoadoutsToIni(targetPath, snapshot);
#ifndef BEEPFP_HEADLESS_TEST
    if (ok) {
        LogInfo("[WMOD] Saved %zu weapon loadout(s) to %s", snapshot.size(), targetPath.c_str());
    }
#endif
    return ok;
}

// ============================================================================
// Workbench Open/Close State
// ============================================================================

void WeaponModSystem::ToggleWorkbench() {
    bool prev = workbenchOpen_.load(std::memory_order_acquire);
    workbenchOpen_.store(!prev, std::memory_order_release);
}

void WeaponModSystem::SetWorkbenchOpen(bool open) {
    workbenchOpen_.store(open, std::memory_order_release);
}

bool WeaponModSystem::IsWorkbenchOpen() const {
    return workbenchOpen_.load(std::memory_order_acquire);
}

// ============================================================================
// Live Scope & Sight Optics Renderer + Interactive Workbench Overlay
// ============================================================================

void WeaponModSystem::DrawScopeOverlay(
    ImDrawList* dl,
    float sw,
    float sh,
    const CombatRenderSnapshot& snap,
    const WeaponModStats& stats,
    float swayOffsetX,
    float swayOffsetY,
    float bloomRad,
    float camFovDeg) const
{
#ifdef BEEPFP_HEADLESS_TEST
    (void)dl; (void)sw; (void)sh; (void)snap; (void)stats;
    (void)swayOffsetX; (void)swayOffsetY; (void)bloomRad; (void)camFovDeg;
    return;
#else
    if (!dl || sw <= 1.0f || sh <= 1.0f) return;
    if (!snap.fpEnabled || !snap.crossbowEquipped || snap.hideFpHudForUi) return;
    if (stats.optic == OPTIC_IRON) return; // Keep calibrated 3D iron sights unobstructed

    ScopeRenderContext ctx;
    ctx.ads = std::clamp(snap.crossbowAdsBlend, 0.0f, 1.0f);
    ctx.reloading = snap.crossbowReloading;
    ctx.reloadFrac = snap.crossbowReloadFrac;
    ctx.swayOffsetX = swayOffsetX;
    ctx.swayOffsetY = swayOffsetY;
    ctx.bloomRad = bloomRad;
    float derivedFov = (std::isfinite(snap.camFovYRad) && snap.camFovYRad > 0.05f)
        ? (snap.camFovYRad * RAD2DEG)
        : 60.0f;
    ctx.camFovDeg = (std::isfinite(camFovDeg) && camFovDeg >= 5.0f && camFovDeg <= 150.0f)
        ? camFovDeg
        : derivedFov;
    ctx.tel = ExtractTargetTelemetry(snap);

    RenderScopeForOptic(dl, sw, sh, stats.optic, ctx);
#endif
}

void WeaponModSystem::DrawScopeOverlay(
    ImDrawList* dl,
    float sw,
    float sh,
    const CombatRenderSnapshot& snap,
    float swayOffsetX,
    float swayOffsetY,
    float bloomRad,
    float camFovDeg) const
{
    DrawScopeOverlay(dl, sw, sh, snap, GetActiveWeaponStats(), swayOffsetX, swayOffsetY, bloomRad, camFovDeg);
}

void WeaponModSystem::DrawScopeOverlay(
    ImDrawList* dl,
    float sw,
    float sh,
    float adsBlend,
    const WeaponModStats& stats,
    float rangeM,
    bool limbLocked,
    const char* aimedLimbName,
    bool isLoaded,
    float reloadFrac,
    float swayOffsetX,
    float swayOffsetY,
    float bloomRad,
    float camFovDeg) const
{
#ifdef BEEPFP_HEADLESS_TEST
    (void)dl; (void)sw; (void)sh; (void)adsBlend; (void)stats; (void)rangeM;
    (void)limbLocked; (void)aimedLimbName; (void)isLoaded; (void)reloadFrac;
    (void)swayOffsetX; (void)swayOffsetY; (void)bloomRad; (void)camFovDeg;
    return;
#else
    if (!dl || sw <= 1.0f || sh <= 1.0f || stats.optic == OPTIC_IRON) return;
    const float ads = std::isfinite(adsBlend) ? std::clamp(adsBlend, 0.0f, 1.0f) : 0.0f;
    if (ads <= 0.01f) return;

    ScopeRenderContext ctx;
    ctx.ads = ads;
    ctx.reloading = !isLoaded && std::isfinite(reloadFrac) && reloadFrac > 0.005f && reloadFrac < 0.995f;
    ctx.reloadFrac = std::isfinite(reloadFrac) ? std::clamp(reloadFrac, 0.0f, 1.0f) : 0.0f;
    ctx.swayOffsetX = swayOffsetX;
    ctx.swayOffsetY = swayOffsetY;
    ctx.bloomRad = bloomRad;
    ctx.camFovDeg = (std::isfinite(camFovDeg) && camFovDeg >= 5.0f && camFovDeg <= 150.0f) ? camFovDeg : 60.0f;

    ctx.tel.hasTarget = limbLocked || (std::isfinite(rangeM) && rangeM > 0.05f);
    ctx.tel.distMeters = (std::isfinite(rangeM) && rangeM > 0.0f) ? rangeM : 0.0f;
    if (aimedLimbName && *aimedLimbName) {
        ctx.tel.lockLimb = aimedLimbName;
        for (char& ch : ctx.tel.lockLimb) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
    }
    RenderScopeForOptic(dl, sw, sh, stats.optic, ctx);
#endif
}

void WeaponModSystem::DrawWorkbenchOverlay(
    const CombatRenderSnapshot& snap,
    const WeaponInfo* liveWeapon,
    const char* liveWeaponName)
{
#ifdef BEEPFP_HEADLESS_TEST
    (void)snap; (void)liveWeapon; (void)liveWeaponName;
    return;
#else
    if (!IsWorkbenchOpen()) return;

    // Determine currently equipped weapon info
    std::string equippedKey = GetActiveWeaponKey();
    bool equippedIsXbow = IsActiveWeaponCrossbow();
    if (liveWeaponName && *liveWeaponName) {
        equippedKey = SanitizeWeaponKey(liveWeaponName, liveWeapon ? liveWeapon->isCrossbow : snap.crossbowEquipped);
    }
    if (liveWeapon) {
        equippedIsXbow = liveWeapon->isCrossbow;
    } else if (snap.crossbowEquipped) {
        equippedIsXbow = true;
    }

    if (wbSelectedWeapon_.empty() || wbFollowEquipped_) {
        wbSelectedWeapon_ = equippedKey;
        wbSelectedIsCrossbow_ = equippedIsXbow;
    }

    // Decay "Saved!" toast feedback timer
    if (wbSaveFeedbackTimer_ > 0.0f) {
        wbSaveFeedbackTimer_ = std::max(0.0f, wbSaveFeedbackTimer_ - ImGui::GetIO().DeltaTime);
    }

    // Style the Workbench window with Kenshi Desert-Bronze x Elden Ring Obsidian palette
    ImGui::PushStyleColor(ImGuiCol_WindowBg,       ImVec4(0.055f, 0.050f, 0.047f, 0.94f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg,        ImVec4(0.090f, 0.074f, 0.052f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive,  ImVec4(0.145f, 0.114f, 0.072f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_Border,         ImVec4(0.620f, 0.495f, 0.305f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg,        ImVec4(0.075f, 0.068f, 0.062f, 0.78f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0.125f, 0.108f, 0.088f, 0.92f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.215f, 0.175f, 0.120f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_Button,         ImVec4(0.165f, 0.135f, 0.095f, 0.92f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.285f, 0.228f, 0.142f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.390f, 0.310f, 0.185f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Header,         ImVec4(0.320f, 0.250f, 0.145f, 0.90f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,  ImVec4(0.410f, 0.320f, 0.185f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_Text,           ImVec4(0.957f, 0.925f, 0.855f, 1.00f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,  3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,  4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,  ImVec2(14.0f, 12.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,    ImVec2(8.0f, 6.0f));

    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(800.0f, 560.0f), ImGuiCond_FirstUseEver);
    if (disp.x > 100.0f && disp.y > 100.0f) {
        ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    }

    bool openFlag = true;
    const ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoCollapse;
    if (ImGui::Begin("Weapon & Optics Workbench [F7]###BeepFP_WeaponWorkbench", &openFlag, winFlags)) {
        // --------------------------------------------------------------------
        // Header: Weapon Name + Class Badge + Arsenal Switcher Dropdown
        // --------------------------------------------------------------------
        ImGui::TextColored(ImVec4(0.895f, 0.745f, 0.455f, 1.0f), "%s", wbSelectedWeapon_.c_str());
        ImGui::SameLine(0.0f, 12.0f);
        if (wbSelectedIsCrossbow_) {
            ImGui::TextColored(ImVec4(0.32f, 0.88f, 0.98f, 1.0f), "[ CROSSBOW ]");
        } else {
            ImGui::TextColored(ImVec4(0.96f, 0.68f, 0.30f, 1.0f), "[ MELEE ]");
        }
        if (wbSelectedWeapon_ == equippedKey) {
            ImGui::SameLine(0.0f, 8.0f);
            ImGui::TextColored(ImVec4(0.45f, 0.88f, 0.52f, 1.0f), "(EQUIPPED)");
        }

        // Quick weapon switcher dropdown + class toggle
        ImGui::SetNextItemWidth(260.0f);
        if (ImGui::BeginCombo("##ArsenalSelector", wbSelectedWeapon_.c_str())) {
            // 1. Currently equipped weapon at top
            {
                std::string eqLabel = equippedKey + " (Equipped)";
                bool isSel = (wbSelectedWeapon_ == equippedKey && wbFollowEquipped_);
                if (ImGui::Selectable(eqLabel.c_str(), isSel)) {
                    wbSelectedWeapon_ = equippedKey;
                    wbSelectedIsCrossbow_ = equippedIsXbow;
                    wbFollowEquipped_ = true;
                }
            }
            ImGui::Separator();

            // 2. Saved weapons in INI
            auto savedKeys = GetSavedWeaponKeys();
            if (!savedKeys.empty()) {
                ImGui::TextDisabled("Saved Arsenal");
                for (const auto& k : savedKeys) {
                    if (k == equippedKey) continue;
                    bool isSel = (wbSelectedWeapon_ == k);
                    if (ImGui::Selectable(k.c_str(), isSel)) {
                        wbSelectedWeapon_ = k;
                        wbFollowEquipped_ = false;
                        // Infer class from preset table or existing non-stock mods
                        bool inferredXbow = false;
                        bool matchedPreset = false;
                        for (const auto& pr : kPresetWeapons) {
                            if (k == pr.name) {
                                inferredXbow = pr.isCrossbow;
                                matchedPreset = true;
                                break;
                            }
                        }
                        if (!matchedPreset) {
                            auto lo = GetLoadout(k);
                            inferredXbow = !lo.IsStockForClass(true);
                        }
                        wbSelectedIsCrossbow_ = inferredXbow;
                    }
                }
                ImGui::Separator();
            }

            // 3. Curated Kenshi Presets
            ImGui::TextDisabled("Kenshi Weapons (Presets)");
            for (const auto& pr : kPresetWeapons) {
                std::string lbl = std::string(pr.name) + (pr.isCrossbow ? "  [Crossbow]" : "  [Melee]");
                bool isSel = (wbSelectedWeapon_ == pr.name);
                if (ImGui::Selectable(lbl.c_str(), isSel)) {
                    wbSelectedWeapon_ = pr.name;
                    wbSelectedIsCrossbow_ = pr.isCrossbow;
                    wbFollowEquipped_ = (wbSelectedWeapon_ == equippedKey);
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();
        if (ImGui::Button(wbSelectedIsCrossbow_ ? "View: Crossbow" : "View: Melee")) {
            wbSelectedIsCrossbow_ = !wbSelectedIsCrossbow_;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::BeginTooltip();
            ImGui::TextUnformatted("Switch between Crossbow (4 slots) and Melee (3 slots) configuration views.");
            ImGui::EndTooltip();
        }

        if (wbSelectedIsCrossbow_) {
            ImGui::SameLine();
            if (ImGui::Button("Cycle Optic [O]")) {
                CycleRangedOptic(wbSelectedWeapon_);
                SaveToFile();
                wbSaveFeedbackTimer_ = 2.0f;
            }
        }

        ImGui::Separator();

        // Capture current loadout & computed stats for the selected weapon
        const WeaponModLoadout curLoadout = GetLoadout(wbSelectedWeapon_);
        const WeaponModStats curStats = ComputeStats(wbSelectedWeapon_, wbSelectedIsCrossbow_);

        const float totalW = ImGui::GetContentRegionAvail().x;
        const float leftW = std::max(320.0f, totalW * 0.56f);
        const float bodyH = std::max(260.0f, ImGui::GetContentRegionAvail().y - 40.0f);

        // --------------------------------------------------------------------
        // Left Column: Mod Slots & Clickable Cards
        // --------------------------------------------------------------------
        if (ImGui::BeginChild("##ModSlotsPane", ImVec2(leftW, bodyH), ImGuiChildFlags_Borders)) {
            const int firstSlot = wbSelectedIsCrossbow_ ? static_cast<int>(RSLOT_OPTIC) : static_cast<int>(MSLOT_FIRST);
            const int endSlot   = wbSelectedIsCrossbow_ ? static_cast<int>(RSLOT_COUNT) : static_cast<int>(MOD_SLOT_TOTAL);

            for (int s = firstSlot; s < endSlot; ++s) {
                const auto slot = static_cast<WeaponModSlot>(s);
                const std::string& eqId = curLoadout.GetSlotModId(slot);
                auto slotMods = GetModsForSlot(slot);

                ImGui::PushID(s);
                ImGui::TextColored(ImVec4(0.895f, 0.745f, 0.455f, 1.0f), "%s", GetSlotName(slot));

                for (size_t i = 0; i < slotMods.size(); ++i) {
                    const auto& def = slotMods[i];
                    const bool equipped = (def.id == eqId);

                    ImGui::PushID(static_cast<int>(i));
                    if (equipped) {
                        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.33f, 0.25f, 0.13f, 0.96f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.40f, 0.31f, 0.16f, 1.00f));
                        ImGui::PushStyleColor(ImGuiCol_Border,        ImVec4(0.92f, 0.76f, 0.44f, 1.00f));
                    } else {
                        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.11f, 0.10f, 0.09f, 0.88f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.17f, 0.12f, 0.94f));
                        ImGui::PushStyleColor(ImGuiCol_Border,        ImVec4(0.42f, 0.34f, 0.22f, 0.65f));
                    }
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, equipped ? 1.6f : 1.0f);
                    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));

                    if (ImGui::Button("##modBtn", ImVec2(-1.0f, 38.0f))) {
                        if (SetSlotMod(wbSelectedWeapon_, slot, def.id)) {
                            SaveToFile();
                            wbSaveFeedbackTimer_ = 2.0f;
                        }
                    }
                    {
                        ImVec2 bMin = ImGui::GetItemRectMin();
                        ImVec2 bMax = ImGui::GetItemRectMax();
                        ImDrawList* bdl = ImGui::GetWindowDrawList();
                        ImFont* bFont = ImGui::GetFont();
                        bdl->PushClipRect(ImVec2(bMin.x + 4.0f, bMin.y + 1.0f), ImVec2(bMax.x - 4.0f, bMax.y - 1.0f), true);
                        std::string titleLine = (equipped ? "[*] " : "[ ] ") + def.name;
                        DrawShadowText(bdl, bFont, 13.0f, ImVec2(bMin.x + 8.0f, bMin.y + 4.0f),
                                       equipped ? kColGoldAccent : kColParchment, titleLine.c_str());
                        DrawShadowText(bdl, bFont, 11.0f, ImVec2(bMin.x + 26.0f, bMin.y + 21.0f),
                                       equipped ? kColGainGreen : kColWarmSand, def.shortSummary.c_str());
                        bdl->PopClipRect();
                    }

                    ImGui::PopStyleVar(2);
                    ImGui::PopStyleColor(3);

                    if (ImGui::IsItemHovered()) {
                        ImGui::BeginTooltip();
                        ImGui::TextColored(ImVec4(0.92f, 0.77f, 0.46f, 1.0f), "%s", def.name.c_str());
                        ImGui::PushTextWrapPos(300.0f);
                        ImGui::TextUnformatted(def.description.c_str());
                        ImGui::PopTextWrapPos();
                        ImGui::Separator();
                        ImGui::TextColored(ImVec4(0.58f, 0.90f, 0.65f, 1.0f), "%s", def.shortSummary.c_str());
                        ImGui::EndTooltip();
                    }

                    ImGui::PopID();
                }

                if (s + 1 < endSlot) {
                    ImGui::Spacing();
                    ImGui::Separator();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // --------------------------------------------------------------------
        // Right Column: Optic Reticle Preview + Live Stat Comparison Bars
        // --------------------------------------------------------------------
        if (ImGui::BeginChild("##StatsPreviewPane", ImVec2(0.0f, bodyH), ImGuiChildFlags_Borders)) {
            ImGui::TextColored(ImVec4(0.895f, 0.745f, 0.455f, 1.0f), "LIVE STAT PREVIEW");
            ImGui::Separator();

            if (wbSelectedIsCrossbow_) {
                // Visual mini optic reticle preview
                const float pw = ImGui::GetContentRegionAvail().x;
                const float ph = 92.0f;
                ImVec2 pMin = ImGui::GetCursorScreenPos();
                ImVec2 pMax(pMin.x + pw, pMin.y + ph);
                ImGui::Dummy(ImVec2(pw, ph));
                DrawWorkbenchOpticPreview(ImGui::GetWindowDrawList(), pMin, pMax, curStats.optic);

                if (curStats.thermalHighlight) {
                    ImGui::TextColored(ImVec4(0.32f, 0.90f, 1.0f, 1.0f),
                                       "THERMAL MODE: Auto-highlights enemy limb capsules while ADS");
                }
                ImGui::Spacing();

                char buf[64];

                // 1. Damage
                float dmgPct = (curStats.cutDamageMult - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "%.0f%% (%+.0f%%)", curStats.cutDamageMult * 100.0f, dmgPct);
                DrawStatComparisonBar("Bolt Damage", curStats.cutDamageMult / 1.75f, 1.0f / 1.75f, dmgPct, buf);

                // 2. Optic Zoom
                float zoom = curStats.EffectiveZoom();
                std::snprintf(buf, sizeof(buf), "%.2fx", zoom);
                DrawStatComparisonBar("Optic Zoom", zoom / 5.0f, 1.0f / 5.0f, zoom - 1.0f, buf);

                // 3. Bolt Velocity & Range
                float ballistics = 0.5f * curStats.projectileSpeedMult + 0.5f * curStats.rangeMult;
                float ballisticsPct = (ballistics - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "VEL %+.0f%% | RNG %+.0f%%",
                              (curStats.projectileSpeedMult - 1.0f) * 100.0f,
                              (curStats.rangeMult - 1.0f) * 100.0f);
                DrawStatComparisonBar("Velocity & Range", ballistics / 1.75f, 1.0f / 1.75f, ballisticsPct, buf);

                // 3. Precision (lower spreadMult is better!)
                float precFactor = 1.0f / std::max(0.15f, curStats.spreadMult);
                float spreadPct = (1.0f - curStats.spreadMult) * 100.0f;
                std::snprintf(buf, sizeof(buf), "%+.0f%% tight", spreadPct);
                DrawStatComparisonBar("Precision", precFactor / 5.0f, 1.0f / 5.0f, spreadPct, buf);

                // 4. Stability (lower sway & recoil is better!)
                float stabRaw = 0.5f * curStats.swayMult + 0.5f * curStats.recoilMult;
                float stabFactor = 1.0f / std::max(0.20f, stabRaw);
                float stabPct = (1.0f - stabRaw) * 100.0f;
                std::snprintf(buf, sizeof(buf), "%+.0f%% steady", stabPct);
                DrawStatComparisonBar("Stability (Sway/Recoil)", stabFactor / 2.6f, 1.0f / 2.6f, stabPct, buf);

                // 5. Reload & ADS Speed
                float handling = 0.55f * curStats.reloadSpeedMult + 0.45f * curStats.adsSpeedMult;
                float handlingPct = (handling - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "RLD %.0f%% | ADS %.0f%%",
                              curStats.reloadSpeedMult * 100.0f, curStats.adsSpeedMult * 100.0f);
                DrawStatComparisonBar("Reload & ADS Speed", handling / 1.65f, 1.0f / 1.65f, handlingPct, buf);

                // 6. Armour Penetration
                float apPct = curStats.armourPenBonus * 100.0f;
                std::snprintf(buf, sizeof(buf), "%+.0f%% AP", apPct);
                DrawStatComparisonBar("Armour Penetration", (0.20f + curStats.armourPenBonus) / 0.70f, 0.20f / 0.70f, apPct, buf);

                // 7. Sever & Bleed
                float gore = 0.5f * curStats.severForceMult + 0.5f * curStats.bleedMult;
                float gorePct = (gore - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "SEV %+.0f%% | BLD %+.0f%%",
                              (curStats.severForceMult - 1.0f) * 100.0f,
                              (curStats.bleedMult - 1.0f) * 100.0f);
                DrawStatComparisonBar("Sever & Bleed", gore / 1.60f, 1.0f / 1.60f, gorePct, buf);
            } else {
                ImGui::Spacing();
                char buf[64];

                // 1. Cut Damage
                float cutPct = (curStats.cutDamageMult - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "%.0f%% (%+.0f%%)", curStats.cutDamageMult * 100.0f, cutPct);
                DrawStatComparisonBar("Cut Damage", curStats.cutDamageMult / 1.65f, 1.0f / 1.65f, cutPct, buf);

                // 2. Blunt Damage
                float bluntPct = (curStats.bluntDamageMult - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "%.0f%% (%+.0f%%)", curStats.bluntDamageMult * 100.0f, bluntPct);
                DrawStatComparisonBar("Blunt Damage", curStats.bluntDamageMult / 1.65f, 1.0f / 1.65f, bluntPct, buf);

                // 3. Swing Speed
                float spdPct = (curStats.swingSpeedMult - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "%.0f%% (%+.0f%%)", curStats.swingSpeedMult * 100.0f, spdPct);
                DrawStatComparisonBar("Swing Speed", curStats.swingSpeedMult / 1.50f, 1.0f / 1.50f, spdPct, buf);

                // 4. Weapon Reach
                float reachPct = (curStats.weaponReachMult - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "%.0f%% (%+.0f%%)", curStats.weaponReachMult * 100.0f, reachPct);
                DrawStatComparisonBar("Weapon Reach", curStats.weaponReachMult / 1.45f, 1.0f / 1.45f, reachPct, buf);

                // 5. Parry Window
                float parryPct = (curStats.parryWindowMult - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "%.0f%% (%+.0f%%)", curStats.parryWindowMult * 100.0f, parryPct);
                DrawStatComparisonBar("Parry Window", curStats.parryWindowMult / 1.60f, 1.0f / 1.60f, parryPct, buf);

                // 6. Armour Penetration
                float apPct = curStats.armourPenBonus * 100.0f;
                std::snprintf(buf, sizeof(buf), "%+.0f%% AP", apPct);
                DrawStatComparisonBar("Armour Penetration", (0.20f + curStats.armourPenBonus) / 0.70f, 0.20f / 0.70f, apPct, buf);

                // 7. Sever & Bleed
                float gore = 0.5f * curStats.severForceMult + 0.5f * curStats.bleedMult;
                float gorePct = (gore - 1.0f) * 100.0f;
                std::snprintf(buf, sizeof(buf), "SEV %+.0f%% | BLD %+.0f%%",
                              (curStats.severForceMult - 1.0f) * 100.0f,
                              (curStats.bleedMult - 1.0f) * 100.0f);
                DrawStatComparisonBar("Sever & Bleed", gore / 1.70f, 1.0f / 1.70f, gorePct, buf);
            }
        }
        ImGui::EndChild();

        // --------------------------------------------------------------------
        // Footer Action Bar
        // --------------------------------------------------------------------
        ImGui::Spacing();
        if (ImGui::Button("Reset to Stock", ImVec2(140.0f, 26.0f))) {
            ResetWeaponToStock(wbSelectedWeapon_, wbSelectedIsCrossbow_);
            SaveToFile();
            wbSaveFeedbackTimer_ = 2.0f;
        }
        ImGui::SameLine();
        if (ImGui::Button("Save Loadouts", ImVec2(140.0f, 26.0f))) {
            if (SaveToFile()) {
                wbSaveFeedbackTimer_ = 2.5f;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Close [F7]", ImVec2(110.0f, 26.0f))) {
            openFlag = false;
        }
        if (wbSaveFeedbackTimer_ > 0.0f) {
            ImGui::SameLine(0.0f, 14.0f);
            ImGui::TextColored(ImVec4(0.45f, 0.90f, 0.55f, 1.0f), "Saved to %s", GetDefaultIniPath().c_str());
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(5);
    ImGui::PopStyleColor(13);

    if (!openFlag) {
        SetWorkbenchOpen(false);
    }
#endif
}

} // namespace bfp
