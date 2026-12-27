#ifndef BEEPFP_HEADLESS_TEST

#include "rpg/quest_ui.h"
#include "core/config.h"
#include "input/input_manager.h"

#include <windows.h>
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace bfp {

namespace {

// ============================================================================
// Visual Palette — Kenshi Desert-Bronze x Elden Ring Obsidian x FNV / Mass Effect
// Matches FPHud (src/rpg/fp_hud.cpp) 1:1 for seamless in-game integration.
// ============================================================================
constexpr ImU32 kColObsidianTop    = IM_COL32(22, 19, 16, 220);
constexpr ImU32 kColObsidianBot    = IM_COL32(10, 9, 9, 232);
constexpr ImU32 kColBronzeBorder   = IM_COL32(152, 121, 74, 205);
constexpr ImU32 kColBronzeSubtle   = IM_COL32(118, 94, 58, 138);
constexpr ImU32 kColGoldAccent     = IM_COL32(224, 186, 112, 245);
constexpr ImU32 kColBrightGold     = IM_COL32(252, 218, 116, 255);
constexpr ImU32 kColParchment      = IM_COL32(244, 236, 218, 250);
constexpr ImU32 kColWarmSand       = IM_COL32(194, 178, 150, 224);
constexpr ImU32 kColMutedAsh       = IM_COL32(138, 128, 114, 195);
constexpr ImU32 kColBarTrack       = IM_COL32(28, 25, 22, 232);

constexpr ImU32 kColParagonCyan    = IM_COL32(82, 214, 252, 255);
constexpr ImU32 kColRenegadeFlame  = IM_COL32(252, 118, 56, 255);
constexpr ImU32 kColEmeraldOk      = IM_COL32(84, 224, 134, 255);
constexpr ImU32 kColCrimsonFail    = IM_COL32(232, 68, 62, 245);
constexpr ImU32 kColNightViolet    = IM_COL32(186, 132, 255, 255);
constexpr ImU32 kColDayAmber       = IM_COL32(246, 192, 74, 255);

// ImVec4 palette for Dear ImGui interactive windows
const ImVec4 kVecObsidianBg     (0.068f, 0.060f, 0.052f, 0.96f);
const ImVec4 kVecObsidianPane   (0.098f, 0.086f, 0.072f, 0.96f);
const ImVec4 kVecObsidianCard   (0.118f, 0.102f, 0.084f, 0.95f);
const ImVec4 kVecBronzeBorder   (0.60f,  0.47f,  0.28f,  0.86f);
const ImVec4 kVecGold           (0.92f,  0.76f,  0.42f,  1.00f);
const ImVec4 kVecBrightGold     (0.99f,  0.86f,  0.44f,  1.00f);
const ImVec4 kVecParchment      (0.95f,  0.92f,  0.85f,  1.00f);
const ImVec4 kVecWarmSand       (0.76f,  0.70f,  0.59f,  1.00f);
const ImVec4 kVecMutedAsh       (0.55f,  0.50f,  0.45f,  1.00f);
const ImVec4 kVecParagon        (0.34f,  0.84f,  0.99f,  1.00f);
const ImVec4 kVecRenegade       (0.99f,  0.46f,  0.22f,  1.00f);
const ImVec4 kVecEmerald        (0.34f,  0.88f,  0.53f,  1.00f);
const ImVec4 kVecCrimson        (0.91f,  0.29f,  0.27f,  1.00f);
const ImVec4 kVecViolet         (0.73f,  0.52f,  0.99f,  1.00f);
const ImVec4 kVecAmber          (0.97f,  0.76f,  0.30f,  1.00f);

inline ImU32 LerpColor(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const int ar = (a >> IM_COL32_R_SHIFT) & 0xFF;
    const int ag = (a >> IM_COL32_G_SHIFT) & 0xFF;
    const int ab = (a >> IM_COL32_B_SHIFT) & 0xFF;
    const int aa = (a >> IM_COL32_A_SHIFT) & 0xFF;

    const int br = (b >> IM_COL32_R_SHIFT) & 0xFF;
    const int bg = (b >> IM_COL32_G_SHIFT) & 0xFF;
    const int bb = (b >> IM_COL32_B_SHIFT) & 0xFF;
    const int ba = (b >> IM_COL32_A_SHIFT) & 0xFF;

    return IM_COL32(
        static_cast<int>(ar + (br - ar) * t),
        static_cast<int>(ag + (bg - ag) * t),
        static_cast<int>(ab + (bb - ab) * t),
        static_cast<int>(aa + (ba - aa) * t));
}

inline ImU32 WithAlpha(ImU32 col, int alpha) {
    alpha = std::clamp(alpha, 0, 255);
    return (col & ~(0xFFu << IM_COL32_A_SHIFT)) | (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
}

ImVec2 MeasureText(ImFont* font, float size, const char* text) {
    if (!font || !text || !*text) return ImVec2(0.0f, size);
    return font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
}

void DrawShadowText(ImDrawList* dl, ImFont* font, float size, const ImVec2& pos, ImU32 col, const char* text) {
    if (!dl || !font || !text || !*text) return;
    int a = static_cast<int>((col >> IM_COL32_A_SHIFT) & 0xFF);
    dl->AddText(font, size, ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, std::min(185, a)), text);
    dl->AddText(font, size, pos, col, text);
}

void TruncateTextToWidth(ImFont* font, float size, const std::string& src, float maxW, char* dst, size_t dstCap) {
    if (!dst || dstCap == 0) return;
    dst[0] = '\0';
    if (src.empty()) return;
    if (!font || maxW <= 8.0f || MeasureText(font, size, src.c_str()).x <= maxW) {
        std::snprintf(dst, dstCap, "%s", src.c_str());
        return;
    }
    const std::string ell = "...";
    size_t lo = 0;
    size_t hi = src.size();
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        std::string cand = src.substr(0, mid) + ell;
        if (MeasureText(font, size, cand.c_str()).x <= maxW) lo = mid;
        else hi = mid - 1;
    }
    std::string out = (lo > 0) ? (src.substr(0, lo) + ell) : ell;
    std::snprintf(dst, dstCap, "%s", out.c_str());
}

std::vector<std::string> WrapTextLines(ImFont* font, float size, const std::string& text, float maxW, int maxLines) {
    std::vector<std::string> lines;
    if (text.empty() || maxLines <= 0) return lines;
    if (!font || maxW <= 20.0f) {
        lines.push_back(text);
        return lines;
    }

    size_t pos = 0;
    while (pos < text.size() && static_cast<int>(lines.size()) < maxLines) {
        while (pos < text.size() && text[pos] == ' ') ++pos;
        if (pos >= text.size()) break;

        std::string current;
        size_t scan = pos;
        while (scan < text.size()) {
            if (text[scan] == '\n') {
                ++scan;
                break;
            }
            size_t nextSpace = text.find_first_of(" \n", scan);
            size_t wordEnd = (nextSpace == std::string::npos) ? text.size() : nextSpace;
            std::string word = text.substr(scan, wordEnd - scan);
            std::string candidate = current.empty() ? word : (current + " " + word);

            if (MeasureText(font, size, candidate.c_str()).x <= maxW) {
                current = std::move(candidate);
                scan = wordEnd;
                if (scan < text.size() && text[scan] == ' ') ++scan;
            } else {
                if (current.empty()) {
                    // Single word longer than maxW: hard-truncate cleanly
                    char truncBuf[128];
                    TruncateTextToWidth(font, size, word, maxW, truncBuf, sizeof(truncBuf));
                    current = truncBuf;
                    scan = wordEnd;
                }
                break;
            }
        }
        pos = scan;
        if (static_cast<int>(lines.size()) == maxLines - 1 && pos < text.size()) {
            // Remaining text overflows maxLines: append ellipsis cleanly
            char truncBuf[160];
            TruncateTextToWidth(font, size, current + "...", maxW, truncBuf, sizeof(truncBuf));
            current = truncBuf;
        }
        lines.push_back(std::move(current));
    }
    return lines;
}

std::string FormatCatsCommas(int cats) {
    bool neg = cats < 0;
    long long v = neg ? -static_cast<long long>(cats) : static_cast<long long>(cats);
    std::string raw = std::to_string(v);
    std::string out;
    out.reserve(raw.size() + raw.size() / 3 + 2);
    if (neg) out.push_back('-');
    int rem = static_cast<int>(raw.size()) % 3;
    for (size_t i = 0; i < raw.size(); ++i) {
        if (i > 0 && static_cast<int>(i) % 3 == rem) out.push_back(',');
        out.push_back(raw[i]);
    }
    return out;
}

std::string FormatDistanceMeters(float meters) {
    char buf[32];
    if (meters >= 1000.0f) {
        std::snprintf(buf, sizeof(buf), "%.1fkm", meters * 0.001f);
    } else {
        std::snprintf(buf, sizeof(buf), "%.0fm", std::max(0.0f, meters));
    }
    return buf;
}

std::string PrettifyFlagName(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool capNext = true;
    for (char c : raw) {
        if (c == '_' || c == '-' || c == '.') {
            out.push_back(' ');
            capNext = true;
        } else {
            unsigned char uc = static_cast<unsigned char>(c);
            out.push_back(capNext ? static_cast<char>(std::toupper(uc)) : static_cast<char>(uc));
            capNext = false;
        }
    }
    return out;
}

void DrawOrnatePanel(
    ImDrawList* dl,
    const ImVec2& pMin,
    const ImVec2& pMax,
    float rounding = 3.5f,
    bool highlight = false,
    ImU32 overrideBorder = 0)
{
    dl->AddRectFilled(
        ImVec2(pMin.x - 2.0f, pMin.y - 1.0f),
        ImVec2(pMax.x + 2.0f, pMax.y + 3.0f),
        IM_COL32(0, 0, 0, 120),
        rounding + 2.0f);

    ImU32 topCol = highlight ? IM_COL32(42, 31, 20, 228) : kColObsidianTop;
    ImU32 botCol = highlight ? IM_COL32(20, 15, 11, 236) : kColObsidianBot;
    dl->AddRectFilledMultiColor(pMin, pMax, topCol, topCol, botCol, botCol);

    ImU32 borderCol = (overrideBorder != 0) ? overrideBorder : (highlight ? kColGoldAccent : kColBronzeBorder);
    dl->AddRect(pMin, pMax, borderCol, rounding, highlight ? 1.6f : 1.1f);
    dl->AddRect(
        ImVec2(pMin.x + 1.5f, pMin.y + 1.5f),
        ImVec2(pMax.x - 1.5f, pMax.y - 1.5f),
        IM_COL32(225, 192, 130, highlight ? 75 : 32),
        std::max(0.0f, rounding - 1.0f), 1.0f);

    const float fLen = 7.5f;
    ImU32 fCol = (overrideBorder != 0)
        ? overrideBorder
        : (highlight ? IM_COL32(252, 220, 146, 245) : IM_COL32(198, 162, 100, 185));

    // Corner filigree L-brackets
    dl->AddLine(ImVec2(pMin.x, pMin.y + fLen), pMin, fCol, 1.5f);
    dl->AddLine(pMin, ImVec2(pMin.x + fLen, pMin.y), fCol, 1.5f);
    dl->AddLine(ImVec2(pMax.x - fLen, pMin.y), ImVec2(pMax.x, pMin.y), fCol, 1.5f);
    dl->AddLine(ImVec2(pMax.x, pMin.y), ImVec2(pMax.x, pMin.y + fLen), fCol, 1.5f);
    dl->AddLine(ImVec2(pMin.x, pMax.y - fLen), ImVec2(pMin.x, pMax.y), fCol, 1.5f);
    dl->AddLine(ImVec2(pMin.x, pMax.y), ImVec2(pMin.x + fLen, pMax.y), fCol, 1.5f);
    dl->AddLine(ImVec2(pMax.x - fLen, pMax.y), pMax, fCol, 1.5f);
    dl->AddLine(pMax, ImVec2(pMax.x, pMax.y - fLen), fCol, 1.5f);
}

void DrawStyledBar(
    ImDrawList* dl,
    const ImVec2& pMin,
    const ImVec2& pMax,
    float frac,
    ImU32 fillTop,
    ImU32 fillBot,
    ImU32 borderCol = kColBronzeSubtle,
    bool rightToLeft = false)
{
    frac = std::clamp(frac, 0.0f, 1.0f);
    dl->AddRectFilled(pMin, pMax, kColBarTrack, 2.0f);
    const float w = pMax.x - pMin.x;
    if (frac > 0.002f && w > 1.0f) {
        ImVec2 fMin = rightToLeft ? ImVec2(pMax.x - w * frac, pMin.y) : pMin;
        ImVec2 fMax = rightToLeft ? pMax : ImVec2(pMin.x + w * frac, pMax.y);
        dl->AddRectFilledMultiColor(fMin, fMax, fillTop, fillTop, fillBot, fillBot);
        dl->AddLine(
            ImVec2(fMin.x + 1.0f, fMin.y + 0.5f),
            ImVec2(std::max(fMin.x + 1.0f, fMax.x - 1.0f), fMin.y + 0.5f),
            IM_COL32(255, 250, 235, 72),
            1.0f);
    }
    dl->AddRect(pMin, pMax, borderCol, 2.0f, 1.0f);
}

void DrawDiamond(ImDrawList* dl, const ImVec2& c, float r, ImU32 fill, ImU32 outline, float thickness = 1.4f) {
    ImVec2 pts[4] = {
        {c.x,     c.y - r},
        {c.x + r, c.y},
        {c.x,     c.y + r},
        {c.x - r, c.y}
    };
    dl->AddConvexPolyFilled(pts, 4, fill);
    if (outline != 0 && thickness > 0.0f) {
        dl->AddPolyline(pts, 4, outline, thickness, ImDrawFlags_Closed);
    }
}

void DrawCrossedBladesIcon(ImDrawList* dl, const ImVec2& c, float r, ImU32 col) {
    // Two crisp crossed blades drawn with primitives (no missing Unicode glyphs)
    dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), IM_COL32(0, 0, 0, 155), 3.6f);
    dl->AddLine(ImVec2(c.x + r, c.y + r), ImVec2(c.x - r, c.y - r), IM_COL32(0, 0, 0, 155), 3.6f);
    dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), col, 1.8f);
    dl->AddLine(ImVec2(c.x + r, c.y + r), ImVec2(c.x - r, c.y - r), col, 1.8f);
    // Small crossguards
    dl->AddLine(ImVec2(c.x - r * 0.65f, c.y + r * 0.20f), ImVec2(c.x - r * 0.20f, c.y + r * 0.65f), col, 1.6f);
    dl->AddLine(ImVec2(c.x + r * 0.65f, c.y + r * 0.20f), ImVec2(c.x + r * 0.20f, c.y + r * 0.65f), col, 1.6f);
}

void DrawPillBadge(
    ImDrawList* dl,
    ImFont* font,
    float fontSize,
    const ImVec2& pMin,
    const char* text,
    ImU32 txtCol,
    ImU32 bgCol,
    ImU32 borderCol,
    float padX = 6.0f,
    float height = 17.0f,
    float* outWidth = nullptr)
{
    ImVec2 sz = MeasureText(font, fontSize, text);
    const float w = sz.x + padX * 2.0f;
    ImVec2 pMax(pMin.x + w, pMin.y + height);
    dl->AddRectFilled(pMin, pMax, bgCol, 3.0f);
    dl->AddRect(pMin, pMax, borderCol, 3.0f, 1.1f);
    DrawShadowText(dl, font, fontSize, ImVec2(pMin.x + padX, pMin.y + (height - sz.y) * 0.5f), txtCol, text);
    if (outWidth) *outWidth = w;
}

const char* AlignmentBadgeLabel(int score) {
    if (score >= 15)  return "LIBERATOR";
    if (score <= -15) return "RUTHLESS";
    return "DRIFTER";
}

ImU32 AlignmentColorU32(int score) {
    if (score >= 15)  return kColParagonCyan;
    if (score <= -15) return kColRenegadeFlame;
    return kColGoldAccent;
}

ImVec4 AlignmentColorVec(int score) {
    if (score >= 15)  return kVecParagon;
    if (score <= -15) return kVecRenegade;
    return kVecGold;
}

ImVec4 FactionRepColorVec(int rep) {
    if (rep >= 40)  return kVecEmerald;
    if (rep >= 15)  return ImVec4(0.62f, 0.88f, 0.52f, 1.0f);
    if (rep <= -40) return kVecCrimson;
    if (rep <= -15) return kVecRenegade;
    return kVecWarmSand;
}

const char* QuestStatusLabel(QuestStatus st) {
    switch (st) {
        case QuestStatus::Locked:    return "LOCKED";
        case QuestStatus::Available: return "AVAILABLE";
        case QuestStatus::Active:    return "ACTIVE";
        case QuestStatus::Completed: return "COMPLETED";
        case QuestStatus::Failed:    return "FAILED";
        default:                     return "UNKNOWN";
    }
}

ImVec4 QuestStatusColor(QuestStatus st) {
    switch (st) {
        case QuestStatus::Active:    return kVecBrightGold;
        case QuestStatus::Available: return kVecParagon;
        case QuestStatus::Completed: return kVecEmerald;
        case QuestStatus::Failed:    return kVecCrimson;
        default:                     return kVecMutedAsh;
    }
}

const char* RewardKindTag(RewardKind kind) {
    switch (kind) {
        case RewardKind::Cats:                  return "CATS PAYOUT";
        case RewardKind::SkillUpgrade:          return "SKILL TRAINING";
        case RewardKind::WeaponForgeUpgrade:    return "MASTER FORGE";
        case RewardKind::RecruitCompanion:      return "RECRUIT ALLY";
        case RewardKind::BuildingOwnershipDeed: return "PROPERTY DEED";
        case RewardKind::QuestRelicItem:        return "QUEST RELIC";
        case RewardKind::FactionReputation:     return "FACTION STANDING";
        default:                                return "REWARD";
    }
}

ImVec4 RewardKindColor(RewardKind kind) {
    switch (kind) {
        case RewardKind::Cats:                  return kVecBrightGold;
        case RewardKind::SkillUpgrade:          return kVecEmerald;
        case RewardKind::WeaponForgeUpgrade:    return kVecRenegade;
        case RewardKind::RecruitCompanion:      return kVecParagon;
        case RewardKind::BuildingOwnershipDeed: return kVecAmber;
        case RewardKind::QuestRelicItem:        return kVecViolet;
        case RewardKind::FactionReputation:     return kVecGold;
        default:                                return kVecParchment;
    }
}

std::string BuildRewardDetailsText(const RewardChoice& rc) {
    std::string out;
    auto appendPart = [&](const std::string& part) {
        if (part.empty()) return;
        if (!out.empty()) out += "  |  ";
        out += part;
    };

    char buf[128];
    if (rc.kind == RewardKind::Cats || rc.amount > 0) {
        if (rc.kind == RewardKind::Cats) {
            std::snprintf(buf, sizeof(buf), "+%s Cats", FormatCatsCommas(rc.amount).c_str());
            appendPart(buf);
        } else if (rc.kind == RewardKind::FactionReputation && rc.amount != 0) {
            std::snprintf(buf, sizeof(buf), "%+d %s Rep", rc.amount, QuestEngine::GetFactionName(rc.faction));
            appendPart(buf);
        }
    }
    if (rc.kind == RewardKind::SkillUpgrade && rc.skillStat < SKILL_STAT_COUNT && rc.skillDelta != 0.0f) {
        std::snprintf(buf, sizeof(buf), "+%.0f %s", rc.skillDelta, KenshiAPI::GetSkillStatName(rc.skillStat));
        appendPart(buf);
        if (rc.skillStat2 < SKILL_STAT_COUNT && rc.skillDelta2 != 0.0f) {
            std::snprintf(buf, sizeof(buf), "+%.0f %s", rc.skillDelta2, KenshiAPI::GetSkillStatName(rc.skillStat2));
            appendPart(buf);
        }
    }
    if (rc.kind == RewardKind::WeaponForgeUpgrade) {
        if (rc.cutBonus > 0.0f || rc.bluntBonus > 0.0f) {
            std::snprintf(buf, sizeof(buf), "+%.2f Cut / +%.2f Blunt", rc.cutBonus, rc.bluntBonus);
            appendPart(buf);
        } else {
            appendPart("Masterwork Weapon Forge");
        }
        if (rc.amount > 0) {
            std::snprintf(buf, sizeof(buf), "+%s Cats", FormatCatsCommas(rc.amount).c_str());
            appendPart(buf);
        }
    }
    if (rc.kind == RewardKind::RecruitCompanion) {
        appendPart("Joins Playable Squad");
    }
    if (rc.kind == RewardKind::BuildingOwnershipDeed) {
        if (!rc.townId.empty()) {
            std::snprintf(buf, sizeof(buf), "Town Sovereignty Deed: %s", PrettifyFlagName(rc.townId).c_str());
            appendPart(buf);
        } else {
            appendPart("Transfers Town Building Deed");
        }
    }
    if (rc.kind == RewardKind::QuestRelicItem && !rc.relicItemName.empty()) {
        std::snprintf(buf, sizeof(buf), "Relic: %s", rc.relicItemName.c_str());
        appendPart(buf);
    }
    if (rc.factionRep != 0 && rc.kind != RewardKind::FactionReputation) {
        std::snprintf(buf, sizeof(buf), "%+d %s", rc.factionRep, QuestEngine::GetFactionName(rc.faction));
        appendPart(buf);
    }
    if (rc.paragonDelta != 0) {
        std::snprintf(buf, sizeof(buf), "%+d %s",
                      std::abs(rc.paragonDelta),
                      rc.paragonDelta > 0 ? "Liberator" : "Ruthless");
        appendPart(buf);
    }
    return out;
}

struct ScopedChroniclesStyle {
    ScopedChroniclesStyle() {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_TabRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 6.0f));

        ImGui::PushStyleColor(ImGuiCol_WindowBg, kVecObsidianBg);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, kVecObsidianPane);
        ImGui::PushStyleColor(ImGuiCol_Border, kVecBronzeBorder);
        ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.11f, 0.09f, 0.07f, 0.98f));
        ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.18f, 0.14f, 0.09f, 0.98f));
        ImGui::PushStyleColor(ImGuiCol_Text, kVecParchment);
        ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(0.54f, 0.43f, 0.25f, 0.65f));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.19f, 0.15f, 0.10f, 0.95f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.32f, 0.25f, 0.15f, 0.98f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.45f, 0.34f, 0.17f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.14f, 0.12f, 0.09f, 0.95f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.22f, 0.18f, 0.13f, 0.98f));
        ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.34f, 0.26f, 0.14f, 0.88f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.44f, 0.33f, 0.17f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.52f, 0.39f, 0.19f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Tab, ImVec4(0.14f, 0.12f, 0.09f, 0.94f));
        ImGui::PushStyleColor(ImGuiCol_TabHovered, ImVec4(0.34f, 0.26f, 0.14f, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_TabSelected, ImVec4(0.42f, 0.31f, 0.15f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_TabSelectedOverline, kVecBrightGold);
        ImGui::PushStyleColor(ImGuiCol_TabDimmed, ImVec4(0.11f, 0.09f, 0.07f, 0.90f));
        ImGui::PushStyleColor(ImGuiCol_TabDimmedSelected, ImVec4(0.26f, 0.20f, 0.11f, 0.95f));
        ImGui::PushStyleColor(ImGuiCol_CheckMark, kVecBrightGold);
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.06f, 0.05f, 0.04f, 0.80f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.42f, 0.33f, 0.19f, 0.85f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.62f, 0.49f, 0.28f, 0.95f));
    }

    ~ScopedChroniclesStyle() {
        ImGui::PopStyleColor(25);
        ImGui::PopStyleVar(7);
    }

    ScopedChroniclesStyle(const ScopedChroniclesStyle&) = delete;
    ScopedChroniclesStyle& operator=(const ScopedChroniclesStyle&) = delete;
};

void DrawSignedBarWidget(const char* id, float width, float height, int value, int minVal, int maxVal, ImU32 posCol, ImU32 negCol) {
    ImVec2 pMin = ImGui::GetCursorScreenPos();
    ImVec2 pMax(pMin.x + width, pMin.y + height);
    ImGui::InvisibleButton(id, ImVec2(width, height));

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pMin, pMax, kColBarTrack, 3.0f);

    const float span = static_cast<float>(std::max(1, maxVal - minVal));
    const float zeroT = static_cast<float>(0 - minVal) / span;
    const float valT  = std::clamp(static_cast<float>(value - minVal) / span, 0.0f, 1.0f);
    const float zeroX = pMin.x + width * zeroT;
    const float valX  = pMin.x + width * valT;

    if (value > 0) {
        dl->AddRectFilledMultiColor(
            ImVec2(zeroX, pMin.y + 1.0f), ImVec2(valX, pMax.y - 1.0f),
            posCol, posCol, LerpColor(posCol, IM_COL32(12, 16, 14, 240), 0.38f), LerpColor(posCol, IM_COL32(12, 16, 14, 240), 0.38f));
    } else if (value < 0) {
        dl->AddRectFilledMultiColor(
            ImVec2(valX, pMin.y + 1.0f), ImVec2(zeroX, pMax.y - 1.0f),
            negCol, negCol, LerpColor(negCol, IM_COL32(18, 10, 10, 240), 0.38f), LerpColor(negCol, IM_COL32(18, 10, 10, 240), 0.38f));
    }

    // Center tick line at 0
    dl->AddLine(ImVec2(zeroX, pMin.y), ImVec2(zeroX, pMax.y), IM_COL32(224, 198, 146, 185), 1.5f);
    // Pip at current value
    DrawDiamond(dl, ImVec2(valX, (pMin.y + pMax.y) * 0.5f), height * 0.42f, kColBrightGold, IM_COL32(20, 16, 10, 240), 1.2f);
    dl->AddRect(pMin, pMax, kColBronzeSubtle, 3.0f, 1.1f);
}

inline void SameLineRightAligned(float itemWidth, float minGap = 12.0f) {
    const float prevRight = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
    const float targetX   = ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - itemWidth;
    ImGui::SameLine(std::max(prevRight + minGap, targetX));
}

// ============================================================================
// Scalable 105-Chain Browser & World Atlas Helpers (file-local UI state)
// ============================================================================
constexpr const char* kSagaFilters[] = {
    "All Sagas",
    "Core Chronicles",
    "Iron Vanguard Saga",
    "Order of the Ashborn",
    "Red Sands Corsairs",
    "The Unbound Hive",
    "The Gilded Conclave",
    "The Verdant Covenant",
    "Borderlands & Shatterglass",
    "Saltbone Prison & Slaver Wars",
    "Kiln of the Ancients",
    "Crimson Arena & Continent Legends"
};
constexpr int kSagaFilterCount = static_cast<int>(sizeof(kSagaFilters) / sizeof(kSagaFilters[0]));

char        s_questSearchBuf[128]  = {};
int         s_sagaFilterIdx        = 0;
char        s_atlasSearchBuf[96]   = {};
int         s_atlasFilterMode      = 0; // 0=All, 1=New Strongholds, 2=Classic Cities, 3=Discovered, 4=Player Owned
std::string s_lastWaypointTownName;
float       s_waypointToastTimer   = 0.0f;

std::string ToLowerAscii(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    for (char c : src) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

bool ContainsIgnoreCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    if (haystack.empty()) return false;
    return ToLowerAscii(haystack).find(ToLowerAscii(needle)) != std::string::npos;
}

bool QuestMatchesSagaFilter(const QuestDef& q, int sagaIdx) {
    if (sagaIdx <= 0 || sagaIdx >= kSagaFilterCount) return true;

    const std::string& filterLabel = kSagaFilters[sagaIdx];
    if (!q.sagaName.empty() && ContainsIgnoreCase(q.sagaName, filterLabel)) {
        return true;
    }

    const std::string hay = q.sagaName.empty() ? q.chainName : q.sagaName;
    switch (sagaIdx) {
        case 1:  return q.sagaName.empty() || ContainsIgnoreCase(hay, "core") || ContainsIgnoreCase(hay, "chronicles");
        case 2:  return ContainsIgnoreCase(hay, "iron vanguard") || (q.sagaName.empty() && q.primaryFaction == QuestFactionId::IronVanguard);
        case 3:  return ContainsIgnoreCase(hay, "ashborn") || (q.sagaName.empty() && q.primaryFaction == QuestFactionId::AshbornOrder);
        case 4:  return ContainsIgnoreCase(hay, "red sands") || ContainsIgnoreCase(hay, "corsair") || (q.sagaName.empty() && q.primaryFaction == QuestFactionId::RedSandsCorsairs);
        case 5:  return ContainsIgnoreCase(hay, "unbound hive") || ContainsIgnoreCase(hay, "hivehaven") || (q.sagaName.empty() && q.primaryFaction == QuestFactionId::HiveExiles);
        case 6:  return ContainsIgnoreCase(hay, "gilded conclave") || ContainsIgnoreCase(hay, "glass market") || (q.sagaName.empty() && q.primaryFaction == QuestFactionId::GildedConclave);
        case 7:  return ContainsIgnoreCase(hay, "verdant") || ContainsIgnoreCase(hay, "emerald oasis") || (q.sagaName.empty() && q.primaryFaction == QuestFactionId::VerdantCovenant);
        case 8:  return ContainsIgnoreCase(hay, "borderland") || ContainsIgnoreCase(hay, "shatterglass");
        case 9:  return ContainsIgnoreCase(hay, "saltbone") || ContainsIgnoreCase(hay, "slaver war") || ContainsIgnoreCase(hay, "prison");
        case 10: return ContainsIgnoreCase(hay, "kiln") || ContainsIgnoreCase(hay, "ancient");
        case 11: return ContainsIgnoreCase(hay, "crimson") || ContainsIgnoreCase(hay, "continent legend") || ContainsIgnoreCase(hay, "arena");
        default: return true;
    }
}

bool QuestMatchesSearch(const QuestEngine& qe, const QuestDef& q, const std::string& query) {
    if (query.empty()) return true;
    if (ContainsIgnoreCase(q.title, query)) return true;
    if (ContainsIgnoreCase(q.chainName, query)) return true;
    if (ContainsIgnoreCase(q.sagaName, query)) return true;
    if (ContainsIgnoreCase(q.regionName, query)) return true;
    if (ContainsIgnoreCase(q.summary, query)) return true;
    if (ContainsIgnoreCase(QuestEngine::GetFactionName(q.primaryFaction), query)) return true;

    if (!q.giverPersonaId.empty()) {
        if (const QuestPersonaDef* giver = qe.FindPersonaDef(q.giverPersonaId)) {
            if (ContainsIgnoreCase(giver->displayName, query) ||
                ContainsIgnoreCase(giver->homeTown, query) ||
                ContainsIgnoreCase(giver->roleTitle, query)) {
                return true;
            }
        }
    }
    for (const auto& s : q.stages) {
        if (ContainsIgnoreCase(s.targetZoneName, query) ||
            ContainsIgnoreCase(s.title, query) ||
            ContainsIgnoreCase(s.objectiveText, query)) {
            return true;
        }
        if (!s.targetPersonaId.empty()) {
            if (const QuestPersonaDef* p = qe.FindPersonaDef(s.targetPersonaId)) {
                if (ContainsIgnoreCase(p->displayName, query) ||
                    ContainsIgnoreCase(p->homeTown, query)) {
                    return true;
                }
            }
        }
    }
    return false;
}

std::string ResolveQuestRegionTag(const QuestEngine& qe, const QuestDef& q) {
    if (!q.regionName.empty()) return q.regionName;
    if (!q.giverPersonaId.empty()) {
        if (const QuestPersonaDef* giver = qe.FindPersonaDef(q.giverPersonaId)) {
            if (!giver->homeTown.empty()) return giver->homeTown;
        }
    }
    for (const auto& s : q.stages) {
        if (!s.targetZoneName.empty()) return s.targetZoneName;
    }
    return "Frontier";
}

const char* ProsperityTierLabel(int prosperity) {
    switch (std::clamp(prosperity, 1, 4)) {
        case 1:  return "Ruined";
        case 2:  return "Outpost";
        case 3:  return "Thriving";
        default: return "Citadel";
    }
}

void DrawStarPrimitive(ImDrawList* dl, const ImVec2& center, float outerR, float innerR, ImU32 fillCol, ImU32 outlineCol) {
    ImVec2 pts[10];
    constexpr float kPi = 3.14159265358979323846f;
    for (int i = 0; i < 10; ++i) {
        float angle = -kPi * 0.5f + static_cast<float>(i) * (kPi / 5.0f);
        float r = (i % 2 == 0) ? outerR : innerR;
        pts[i] = ImVec2(center.x + std::cos(angle) * r, center.y + std::sin(angle) * r);
    }
    if (fillCol != 0) {
        for (int i = 0; i < 10; ++i) {
            dl->AddTriangleFilled(center, pts[i], pts[(i + 1) % 10], fillCol);
        }
    }
    if (outlineCol != 0) {
        dl->AddPolyline(pts, 10, outlineCol, 1.1f, ImDrawFlags_Closed);
    }
}

void DrawProsperityStarsWidget(const char* id, int prosperity, int maxStars = 4) {
    const int filled = std::clamp(prosperity, 0, maxStars);
    const float starR = 5.4f;
    const float stepX = 13.5f;
    const float totalW = static_cast<float>(maxStars) * stepX + 4.0f;
    const float totalH = 14.0f;

    ImVec2 pMin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(id, ImVec2(totalW, totalH));

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float cy = pMin.y + totalH * 0.5f;
    for (int i = 0; i < maxStars; ++i) {
        ImVec2 c(pMin.x + 6.5f + static_cast<float>(i) * stepX, cy);
        if (i < filled) {
            DrawStarPrimitive(dl, c, starR, starR * 0.44f, kColBrightGold, IM_COL32(138, 96, 26, 255));
        } else {
            DrawStarPrimitive(dl, c, starR, starR * 0.44f, IM_COL32(34, 30, 26, 200), IM_COL32(104, 92, 74, 170));
        }
    }
}

void DrawTownAtlasCard(QuestEngine& qe, const FrontierTownDef& town, int cardIndex) {
    ImGui::PushID(town.id.empty() ? cardIndex : static_cast<int>(std::hash<std::string>{}(town.id)));

    const float now = static_cast<float>(ImGui::GetTime());
    const float pulse = 0.5f + 0.5f * std::sin(now * 3.8f);

    ImVec4 cardBorder = kVecBronzeBorder;
    ImVec4 cardBg     = kVecObsidianCard;
    if (town.playerOwned) {
        cardBorder = ImVec4(0.24f + 0.14f * pulse, 0.86f + 0.10f * pulse, 0.48f + 0.12f * pulse, 1.0f);
        cardBg     = ImVec4(0.082f, 0.132f, 0.098f, 0.96f);
    } else if (town.isNewTown) {
        cardBorder = kVecGold;
        cardBg     = ImVec4(0.132f, 0.110f, 0.080f, 0.96f);
    }

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, cardBorder);
    ImGui::BeginChild("##town_card", ImVec2(0.0f, 182.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);

    // Row 1: Town Name + [NEW TOWN] gold badge + right-aligned Discovery badge
    {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.08f);
        ImGui::TextColored(town.playerOwned ? kVecEmerald : (town.isNewTown ? kVecBrightGold : kVecParchment),
                           "%s", town.name.c_str());
        ImGui::PopFont();

        if (town.isNewTown) {
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.36f, 0.27f, 0.09f, 0.96f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.36f, 0.27f, 0.09f, 0.96f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.36f, 0.27f, 0.09f, 0.96f));
            ImGui::PushStyleColor(ImGuiCol_Text, kVecBrightGold);
            ImGui::SmallButton("NEW TOWN");
            ImGui::PopStyleColor(4);
        }

        const char* discLabel = town.discovered ? "DISCOVERED" : "UNCHARTED";
        ImVec4 discCol = town.discovered ? kVecEmerald : kVecMutedAsh;
        ImVec2 dSz = ImGui::CalcTextSize(discLabel);
        SameLineRightAligned(dSz.x + 12.0f, 8.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, town.discovered
                                  ? ImVec4(0.08f, 0.24f, 0.14f, 0.92f)
                                  : ImVec4(0.14f, 0.13f, 0.12f, 0.90f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, town.discovered
                                  ? ImVec4(0.08f, 0.24f, 0.14f, 0.92f)
                                  : ImVec4(0.14f, 0.13f, 0.12f, 0.90f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, town.discovered
                                  ? ImVec4(0.08f, 0.24f, 0.14f, 0.92f)
                                  : ImVec4(0.14f, 0.13f, 0.12f, 0.90f));
        ImGui::PushStyleColor(ImGuiCol_Text, discCol);
        ImGui::SmallButton(discLabel);
        ImGui::PopStyleColor(4);
    }

    // Row 2: Region + Prosperity Stars (1..4)
    {
        ImGui::TextColored(kVecWarmSand, "Region: %s", town.region.empty() ? "Shattered Frontier" : town.region.c_str());
        ImGui::SameLine();
        ImGui::TextColored(kVecMutedAsh, "  |  Prosperity: ");
        ImGui::SameLine(0.0f, 2.0f);
        DrawProsperityStarsWidget("##prosp_stars", town.prosperity, 4);
        ImGui::SameLine(0.0f, 4.0f);
        ImGui::TextColored(kVecGold, "(%s)", ProsperityTierLabel(town.prosperity));
    }

    // Row 3: Live Controlling Faction OR Glowing Emerald [PLAYER OWNED] Banner
    if (town.playerOwned) {
        ImVec4 glowBg(0.09f, 0.30f + 0.08f * pulse, 0.17f + 0.05f * pulse, 0.98f);
        ImVec4 glowBorder(0.32f, 0.94f, 0.56f, 0.85f + 0.15f * pulse);
        ImGui::PushStyleColor(ImGuiCol_Button, glowBg);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, glowBg);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, glowBg);
        ImGui::PushStyleColor(ImGuiCol_Border, glowBorder);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.86f, 1.00f, 0.90f, 1.00f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.4f);
        ImGui::Button("[PLAYER OWNED]  Claimed Under Your Banner", ImVec2(ImGui::GetContentRegionAvail().x, 22.0f));
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(5);
    } else {
        const int facRep = qe.GetFactionRep(town.controllerFaction);
        ImGui::TextColored(kVecMutedAsh, "Controller: ");
        ImGui::SameLine(0.0f, 2.0f);
        ImGui::TextColored(FactionRepColorVec(facRep), "%s  (%s)",
                           QuestEngine::GetFactionName(town.controllerFaction),
                           QuestEngine::GetFactionStandingLabel(facRep));
    }

    // Row 4: Lore description (scrollable, bounded neatly above footer action bar)
    {
        const float descH = 48.0f;
        ImGui::BeginChild("##town_desc", ImVec2(0.0f, descH), ImGuiChildFlags_None);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kVecWarmSand, "%s", town.description.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
    }

    // Row 5: Coordinates + Set GPS Waypoint button
    {
        ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), 148.0f));
        ImGui::TextColored(kVecMutedAsh, "Coords: %.0f, %.0f", town.worldPos.x, town.worldPos.z);

        const float wpBtnW = 148.0f;
        SameLineRightAligned(wpBtnW, 8.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.24f, 0.34f, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.36f, 0.50f, 0.98f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.26f, 0.46f, 0.62f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Text, kVecParagon);
        if (ImGui::Button("Set GPS Waypoint", ImVec2(wpBtnW, 24.0f))) {
            qe.QueueSetTownWaypoint(town.id);
            s_lastWaypointTownName = town.name;
            s_waypointToastTimer   = 3.0f;
        }
        ImGui::PopStyleColor(4);
    }

    ImGui::EndChild();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    ImGui::PopID();
}

void DrawJournalWorldAtlasTab(QuestEngine& qe, const QuestHudSnapshot& hudSnap) {
    (void)hudSnap;
    const auto& allTowns = qe.GetAllTowns();

    int totalTowns = static_cast<int>(allTowns.size());
    int newTownTotal = 0;
    int classicTownTotal = 0;
    int discoveredTotal = 0;
    int playerOwnedTotal = 0;
    for (const auto& t : allTowns) {
        if (t.isNewTown) ++newTownTotal;
        else ++classicTownTotal;
        if (t.discovered) ++discoveredTotal;
        if (t.playerOwned) ++playerOwnedTotal;
    }

    // ---- Top Atlas Filter & Search Toolbar (2 clean rows so it never clips at 1280x720) ----
    // Row 1: Search + Discovery stats
    {
        ImGui::SetNextItemWidth(260.0f);
        ImGui::InputTextWithHint("##atlas_search", "Search towns, regions, factions...", s_atlasSearchBuf, sizeof(s_atlasSearchBuf));
        if (s_atlasSearchBuf[0] != '\0') {
            ImGui::SameLine();
            if (ImGui::SmallButton("X##atlas_clear")) s_atlasSearchBuf[0] = '\0';
        }

        char statsBuf[96];
        std::snprintf(statsBuf, sizeof(statsBuf), "Discovered: %d/%d  |  Owned: %d",
                      discoveredTotal, totalTowns, playerOwnedTotal);
        ImVec2 sSz = ImGui::CalcTextSize(statsBuf);
        SameLineRightAligned(sSz.x + 4.0f, 10.0f);
        ImGui::TextColored(playerOwnedTotal > 0 ? kVecEmerald : kVecWarmSand, "%s", statsBuf);
    }
    // Row 2: Filter pills
    {
        auto atlasFilterBtn = [&](const char* label, int mode, bool isLast = false) {
            bool active = (s_atlasFilterMode == mode);
            if (active) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.42f, 0.31f, 0.15f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text, kVecBrightGold);
            }
            if (ImGui::SmallButton(label)) s_atlasFilterMode = mode;
            if (active) ImGui::PopStyleColor(2);
            if (!isLast) ImGui::SameLine();
        };

        char lblAll[32], lblNew[32], lblCls[32];
        std::snprintf(lblAll, sizeof(lblAll), "All (%d)", totalTowns);
        std::snprintf(lblNew, sizeof(lblNew), "New Towns (%d)", newTownTotal);
        std::snprintf(lblCls, sizeof(lblCls), "Classic (%d)", classicTownTotal);

        atlasFilterBtn(lblAll, 0);
        atlasFilterBtn(lblNew, 1);
        atlasFilterBtn(lblCls, 2);
        atlasFilterBtn("Discovered", 3);
        atlasFilterBtn("Player Owned", 4, true);
    }

    if (s_waypointToastTimer > 0.0f && !s_lastWaypointTownName.empty()) {
        ImGui::TextColored(kVecParagon, "[GPS WAYPOINT LOCKED]  Compass & HUD navigating to %s",
                           s_lastWaypointTownName.c_str());
    }

    ImGui::Separator();

    const std::string query(s_atlasSearchBuf);
    auto matchesAtlasFilter = [&](const FrontierTownDef& t) -> bool {
        if (s_atlasFilterMode == 1 && !t.isNewTown) return false;
        if (s_atlasFilterMode == 2 && t.isNewTown) return false;
        if (s_atlasFilterMode == 3 && !t.discovered) return false;
        if (s_atlasFilterMode == 4 && !t.playerOwned) return false;
        if (!query.empty()) {
            bool hit = ContainsIgnoreCase(t.name, query) ||
                       ContainsIgnoreCase(t.region, query) ||
                       ContainsIgnoreCase(t.description, query) ||
                       ContainsIgnoreCase(QuestEngine::GetFactionName(t.controllerFaction), query) ||
                       (t.playerOwned && ContainsIgnoreCase("player owned", query));
            if (!hit) return false;
        }
        return true;
    };

    std::vector<const FrontierTownDef*> newStrongholds;
    std::vector<const FrontierTownDef*> classicCities;
    for (const auto& t : allTowns) {
        if (!matchesAtlasFilter(t)) continue;
        if (t.isNewTown) newStrongholds.push_back(&t);
        else classicCities.push_back(&t);
    }

    ImGui::BeginChild("##atlas_scroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);

    if (newStrongholds.empty() && classicCities.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(kVecMutedAsh, "No settlements match your current filter.");
    }

    if (!newStrongholds.empty()) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.08f);
        ImGui::TextColored(kVecBrightGold, "10 BRAND-NEW FRONTIER STRONGHOLDS & SETTLEMENTS  (%zu shown)",
                           newStrongholds.size());
        ImGui::PopFont();
        ImGui::Separator();

        if (ImGui::BeginTable("##atlas_new_grid", 2, ImGuiTableFlags_SizingStretchSame)) {
            for (size_t i = 0; i < newStrongholds.size(); ++i) {
                ImGui::TableNextColumn();
                DrawTownAtlasCard(qe, *newStrongholds[i], static_cast<int>(i));
            }
            ImGui::EndTable();
        }
        ImGui::Spacing();
    }

    if (!classicCities.empty()) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.08f);
        ImGui::TextColored(kVecGold, "14 CLASSIC KENSHI CITIES  (%zu shown)", classicCities.size());
        ImGui::PopFont();
        ImGui::Separator();

        if (ImGui::BeginTable("##atlas_classic_grid", 2, ImGuiTableFlags_SizingStretchSame)) {
            for (size_t i = 0; i < classicCities.size(); ++i) {
                ImGui::TableNextColumn();
                DrawTownAtlasCard(qe, *classicCities[i], static_cast<int>(100 + i));
            }
            ImGui::EndTable();
        }
    }

    ImGui::EndChild();
}

} // namespace

// ============================================================================
// Component 1: HUD Active Quest Tracker + Honor Duel Banner + 3D Markers
// ============================================================================
void QuestUI::DrawHudAndMarkers(ImDrawList* dl, float sw, float sh, const CombatRenderSnapshot& combatSnap) {
    if (!dl || sw <= 1.0f || sh <= 1.0f) return;
    if (!ImGui::GetFont()) return;

    const QuestHudSnapshot hudSnap = GetQuestEngine().CaptureHudSnapshot();

    // 1. 3D Projected World Overhead Quest Markers (drawn beneath HUD panels)
    DrawOverheadMarkers(dl, sw, sh, combatSnap, hudSnap);

    // 2. Top-Right Sleek Obsidian-Bronze Active Quest Tracker
    if (!combatSnap.hideFpHudForUi) {
        DrawActiveQuestTracker(dl, sw, hudSnap);
    } else {
        trackerBottomY_.store(0.0f, std::memory_order_relaxed);
    }

    // 3. Dramatic Centered Honor Duel Banner (when a 1v1 quest duel is active)
    if (hudSnap.duel.active) {
        DrawHonorDuelBanner(dl, sw, hudSnap);
    }
}

void QuestUI::DrawOverheadMarkers(
    ImDrawList* dl,
    float sw,
    float sh,
    const CombatRenderSnapshot& combatSnap,
    const QuestHudSnapshot& hudSnap) const
{
    if (!combatSnap.viewProjValid || hudSnap.markers.empty()) return;

    ImFont* font = ImGui::GetFont();
    const float now = static_cast<float>(ImGui::GetTime());

    for (const auto& m : hudSnap.markers) {
        if (m.markerKind == NpcMarkerKind::None) continue;
        if (!m.worldPos.IsFinite()) continue;
        const float maxDist = m.isTrackedTarget
            ? 28.0f
            : (m.markerKind == NpcMarkerKind::QuestTurnIn ? 20.0f : 11.5f);
        const float fadeStart = m.isTrackedTarget
            ? 18.0f
            : (m.markerKind == NpcMarkerKind::QuestTurnIn ? 13.0f : 7.0f);
        if (m.distanceMeters > maxDist) continue;

        Vec3 anchor = m.worldPos + Vec3{0.0f, 23.0f, 0.0f};
        float sx = 0.0f, sy = 0.0f;
        if (!combatSnap.viewProj.ProjectPoint(anchor, sw, sh, sx, sy)) continue;
        if (sx < -90.0f || sx > sw + 90.0f || sy < -70.0f || sy > sh + 70.0f) continue;

        float distFade = 1.0f;
        if (m.distanceMeters > fadeStart) {
            distFade = std::clamp(1.0f - (m.distanceMeters - fadeStart) / std::max(1.0f, maxDist - fadeStart), 0.0f, 1.0f);
            if (m.isTrackedTarget) distFade = std::max(distFade, 0.40f);
        }
        const int alpha = static_cast<int>(distFade * 245.0f);
        if (alpha <= 8) continue;

        ImU32 badgeCol = kColGoldAccent;
        const char* tag = "!";
        bool glyphInDiamond = false;

        switch (m.markerKind) {
            case NpcMarkerKind::QuestAvailable:
                badgeCol = IM_COL32(236, 192, 86, 255);
                tag = "!";
                glyphInDiamond = true;
                break;
            case NpcMarkerKind::QuestTurnIn:
                badgeCol = kColBrightGold;
                tag = "?";
                glyphInDiamond = true;
                break;
            case NpcMarkerKind::DuelChampion:
                badgeCol = IM_COL32(248, 122, 54, 255);
                tag = "DUEL";
                break;
            case NpcMarkerKind::AssassinationTarget:
                badgeCol = IM_COL32(238, 56, 52, 255);
                tag = "TARGET";
                break;
            case NpcMarkerKind::EnslavedCaptive:
                badgeCol = kColParagonCyan;
                tag = "CAPTIVE";
                break;
            case NpcMarkerKind::RelicBroker:
                badgeCol = kColNightViolet;
                tag = "RELIC";
                break;
            case NpcMarkerKind::CompanionCandidate:
                badgeCol = kColEmeraldOk;
                tag = "ALLY";
                break;
            default:
                continue;
        }

        const float bob = m.isTrackedTarget ? (std::sin(now * 3.4f) * 2.5f) : 0.0f;
        const float px = std::floor(sx);
        const float py = std::floor(sy + bob);
        const ImU32 colA = WithAlpha(badgeCol, alpha);
        const ImU32 bgA  = IM_COL32(14, 12, 10, static_cast<int>(alpha * 0.86f));

        float labelTopY = py + 14.0f;

        if (glyphInDiamond) {
            const float dRad = m.isTrackedTarget ? 12.5f : 10.5f;
            if (m.isTrackedTarget) {
                float pulse = 0.5f + 0.5f * std::sin(now * 5.0f);
                DrawDiamond(dl, ImVec2(px, py), dRad + 3.5f + pulse * 1.5f,
                            IM_COL32(0, 0, 0, 0), WithAlpha(badgeCol, static_cast<int>(alpha * 0.45f)), 1.6f);
            }
            DrawDiamond(dl, ImVec2(px, py), dRad, bgA, colA, m.isTrackedTarget ? 2.0f : 1.5f);

            ImVec2 gSz = MeasureText(font, 14.0f, tag);
            DrawShadowText(dl, font, 14.0f, ImVec2(px - gSz.x * 0.5f, py - gSz.y * 0.5f), colA, tag);
            labelTopY = py + dRad + 3.0f;
        } else {
            // Word badge pill sitting above a compact colored diamond pointer
            const float dRad = 5.5f;
            DrawDiamond(dl, ImVec2(px, py), dRad, colA, IM_COL32(16, 13, 10, alpha), 1.3f);

            ImVec2 tSz = MeasureText(font, 11.0f, tag);
            const float pw = tSz.x + 12.0f;
            const float ph = 17.0f;
            ImVec2 bMin(px - pw * 0.5f, py - dRad - ph - 3.0f);
            ImVec2 bMax(px + pw * 0.5f, py - dRad - 3.0f);
            dl->AddRectFilled(bMin, bMax, bgA, 3.0f);
            dl->AddRect(bMin, bMax, colA, 3.0f, m.isTrackedTarget ? 1.6f : 1.2f);
            DrawShadowText(dl, font, 11.0f, ImVec2(bMin.x + 6.0f, bMin.y + (ph - tSz.y) * 0.5f), colA, tag);
            labelTopY = py + dRad + 4.0f;
        }

        // Speaker name + distance pill underneath
        std::string distStr = FormatDistanceMeters(m.distanceMeters);
        char caption[96];
        if (!m.displayName.empty()) {
            std::snprintf(caption, sizeof(caption), "%s  %s", m.displayName.c_str(), distStr.c_str());
        } else {
            std::snprintf(caption, sizeof(caption), "%s", distStr.c_str());
        }

        ImVec2 cSz = MeasureText(font, 11.5f, caption);
        const float padX = 6.0f;
        ImVec2 cMin(px - cSz.x * 0.5f - padX, labelTopY);
        ImVec2 cMax(px + cSz.x * 0.5f + padX, labelTopY + cSz.y + 4.0f);
        dl->AddRectFilled(cMin, cMax, IM_COL32(10, 9, 8, static_cast<int>(alpha * 0.72f)), 3.0f);
        dl->AddRect(cMin, cMax, WithAlpha(kColBronzeSubtle, static_cast<int>(alpha * 0.75f)), 3.0f, 1.0f);
        DrawShadowText(dl, font, 11.5f, ImVec2(cMin.x + padX, cMin.y + 2.0f), WithAlpha(kColParchment, alpha), caption);
    }
}

void QuestUI::DrawActiveQuestTracker(ImDrawList* dl, float sw, const QuestHudSnapshot& hudSnap) const {
    ImFont* font = ImGui::GetFont();
    const float now = static_cast<float>(ImGui::GetTime());

    const float panelW  = 320.0f;
    const float marginX = 22.0f;
    const float marginY = 18.0f;
    const float innerW  = panelW - 24.0f;

    // Pre-wrap objective lines so panel height is pixel-exact
    std::vector<std::string> objLines;
    if (hudSnap.hasTrackedQuest && !hudSnap.trackedObjective.empty()) {
        objLines = WrapTextLines(font, 12.5f, hudSnap.trackedObjective, innerW - 6.0f, 3);
    }

    float contentH = 10.0f; // top padding
    contentH += 20.0f;      // Row 1: Clock + Day/Night + [L] CHRONICLES
    contentH += 22.0f;      // Row 2: Alignment badge + Cats
    contentH += 10.0f;      // Divider + spacing

    if (hudSnap.hasTrackedQuest) {
        if (!hudSnap.trackedChain.empty()) contentH += 15.0f;
        contentH += 19.0f; // Title
        contentH += static_cast<float>(std::max<size_t>(1, objLines.size())) * 15.5f + 4.0f;
        if (!hudSnap.trackedProgressText.empty()) contentH += 18.0f;
        if (!hudSnap.trackedTimerText.empty())    contentH += 18.0f;
    } else {
        contentH += 20.0f;
    }
    contentH += 10.0f; // bottom padding

    ImVec2 pMin(std::floor(sw - marginX - panelW), marginY);
    ImVec2 pMax(pMin.x + panelW, pMin.y + contentH);
    trackerBottomY_.store(pMax.y, std::memory_order_relaxed);

    // Pulse border crimson-amber when tracked quest deadline is urgent!
    ImU32 urgentBorder = 0;
    if (hudSnap.hasTrackedQuest && hudSnap.timerUrgent && !hudSnap.trackedTimerText.empty()) {
        float pulse = 0.5f + 0.5f * std::sin(now * 7.5f);
        urgentBorder = LerpColor(IM_COL32(236, 146, 54, 230), IM_COL32(252, 60, 56, 255), pulse);
    }
    DrawOrnatePanel(dl, pMin, pMax, 4.0f, false, urgentBorder);

    const float x0 = pMin.x + 12.0f;
    const float x1 = pMax.x - 12.0f;
    float y = pMin.y + 9.0f;

    // Row 1: Live In-Game Clock + [DAY]/[NIGHT] pill + [L] CHRONICLES hint
    char clockBuf[32];
    std::snprintf(clockBuf, sizeof(clockBuf), "DAY %d  %02d:%02d", hudSnap.gameDay, hudSnap.gameHour, hudSnap.gameMinute);
    ImVec2 clockSz = MeasureText(font, 12.5f, clockBuf);
    DrawShadowText(dl, font, 12.5f, ImVec2(x0, y + 1.5f), kColParchment, clockBuf);

    const char* todLabel = hudSnap.isNightWindow ? "NIGHT" : "DAY";
    ImU32 todTxt = hudSnap.isNightWindow ? kColNightViolet : kColDayAmber;
    ImU32 todBg  = hudSnap.isNightWindow ? IM_COL32(34, 18, 52, 232) : IM_COL32(48, 34, 14, 228);
    DrawPillBadge(dl, font, 10.5f, ImVec2(x0 + clockSz.x + 8.0f, y), todLabel, todTxt, todBg, todTxt, 6.0f, 16.5f);

    const char* hintTxt = "[L] CHRONICLES";
    ImVec2 hintSz = MeasureText(font, 10.5f, hintTxt);
    DrawShadowText(dl, font, 10.5f, ImVec2(x1 - hintSz.x, y + 2.5f), kColGoldAccent, hintTxt);

    y += 21.0f;

    // Row 2: Alignment Badge (LIBERATOR / DRIFTER / RUTHLESS) + Cats counter
    const char* alignLbl = AlignmentBadgeLabel(hudSnap.alignmentScore);
    ImU32 alignCol = AlignmentColorU32(hudSnap.alignmentScore);
    ImU32 alignBg  = (hudSnap.alignmentScore >= 15)
        ? IM_COL32(14, 36, 48, 228)
        : ((hudSnap.alignmentScore <= -15) ? IM_COL32(48, 20, 12, 228) : IM_COL32(34, 28, 20, 224));

    char alignText[32];
    if (hudSnap.alignmentScore != 0) {
        std::snprintf(alignText, sizeof(alignText), "%s (%+d)", alignLbl, hudSnap.alignmentScore);
    } else {
        std::snprintf(alignText, sizeof(alignText), "%s", alignLbl);
    }
    DrawPillBadge(dl, font, 10.5f, ImVec2(x0, y), alignText, alignCol, alignBg, WithAlpha(alignCol, 210), 6.0f, 16.5f);

    std::string catsStr = FormatCatsCommas(hudSnap.playerCats) + " c";
    ImVec2 catsSz = MeasureText(font, 11.5f, catsStr.c_str());
    DrawShadowText(dl, font, 11.5f, ImVec2(x1 - catsSz.x, y + 2.0f), kColBrightGold, catsStr.c_str());

    y += 22.0f;
    dl->AddLine(ImVec2(x0, y), ImVec2(x1, y), IM_COL32(152, 121, 74, 115), 1.0f);
    y += 7.0f;

    if (!hudSnap.hasTrackedQuest) {
        DrawShadowText(dl, font, 12.0f, ImVec2(x0, y), kColMutedAsh, "No tracked quest  -  Press [L] for Chronicles");
        return;
    }

    // Tracked Quest Chain + Waypoint Distance
    if (!hudSnap.trackedChain.empty()) {
        float distReserved = 0.0f;
        if (hudSnap.hasWaypoint) {
            std::string distTxt = FormatDistanceMeters(hudSnap.waypointDistMeters);
            ImVec2 dSz = MeasureText(font, 11.0f, distTxt.c_str());
            DrawShadowText(dl, font, 11.0f, ImVec2(x1 - dSz.x, y), kColBrightGold, distTxt.c_str());
            distReserved = dSz.x + 10.0f;
        }
        char chainBuf[80];
        TruncateTextToWidth(font, 11.0f, hudSnap.trackedChain, std::max(40.0f, innerW - distReserved), chainBuf, sizeof(chainBuf));
        DrawShadowText(dl, font, 11.0f, ImVec2(x0, y), kColGoldAccent, chainBuf);
        y += 15.0f;
    }

    // Tracked Quest Title
    char titleBuf[96];
    TruncateTextToWidth(font, 14.5f, hudSnap.trackedTitle, innerW, titleBuf, sizeof(titleBuf));
    DrawShadowText(dl, font, 14.5f, ImVec2(x0, y), kColParchment, titleBuf);
    y += 19.0f;

    // Active Objective (wrapped lines with subtle gold vertical accent bar)
    if (!objLines.empty()) {
        const float objStartY = y;
        for (const auto& line : objLines) {
            DrawShadowText(dl, font, 12.5f, ImVec2(x0 + 8.0f, y), kColWarmSand, line.c_str());
            y += 15.5f;
        }
        dl->AddLine(ImVec2(x0 + 2.0f, objStartY + 2.0f), ImVec2(x0 + 2.0f, y - 3.0f), kColBronzeBorder, 2.0f);
        y += 3.0f;
    } else {
        y += 16.0f;
    }

    // Live Progress Line (e.g. "2 / 3 Iron Plates" or "READY TO TURN IN")
    if (!hudSnap.trackedProgressText.empty()) {
        std::string upper = hudSnap.trackedProgressText;
        for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        bool isReady = (upper.find("READY") != std::string::npos || upper.find("COMPLETE") != std::string::npos);

        ImU32 progCol = isReady ? kColEmeraldOk : kColBrightGold;
        DrawDiamond(dl, ImVec2(x0 + 4.0f, y + 6.5f), 3.4f, progCol, IM_COL32(16, 14, 10, 220), 1.0f);
        char progBuf[96];
        TruncateTextToWidth(font, 12.0f, hudSnap.trackedProgressText, innerW - 14.0f, progBuf, sizeof(progBuf));
        DrawShadowText(dl, font, 12.0f, ImVec2(x0 + 13.0f, y), progCol, progBuf);
        y += 18.0f;
    }

    // Ticking Deadline Countdown (pulses crimson-amber when timerUrgent)
    if (!hudSnap.trackedTimerText.empty()) {
        ImU32 timerCol = kColDayAmber;
        if (hudSnap.timerUrgent) {
            float pulse = 0.5f + 0.5f * std::sin(now * 8.0f);
            timerCol = LerpColor(IM_COL32(252, 160, 56, 255), IM_COL32(255, 64, 58, 255), pulse);
        }
        char timeBuf[96];
        TruncateTextToWidth(font, 11.5f, hudSnap.trackedTimerText, innerW, timeBuf, sizeof(timeBuf));
        DrawShadowText(dl, font, 11.5f, ImVec2(x0, y), timerCol, timeBuf);
    }
}

void QuestUI::DrawHonorDuelBanner(ImDrawList* dl, float sw, const QuestHudSnapshot& hudSnap) const {
    ImFont* font = ImGui::GetFont();
    const float now = static_cast<float>(ImGui::GetTime());
    const float pulse = 0.5f + 0.5f * std::sin(now * 5.5f);

    const float bannerW = std::clamp(sw * 0.34f, 410.0f, 520.0f);
    const float bannerH = (hudSnap.duel.wagerCats > 0) ? 84.0f : 72.0f;
    const float cx = sw * 0.5f;
    const float topY = 66.0f;

    ImVec2 pMin(std::floor(cx - bannerW * 0.5f), topY);
    ImVec2 pMax(pMin.x + bannerW, topY + bannerH);

    ImU32 duelBorder = LerpColor(IM_COL32(216, 152, 66, 230), IM_COL32(236, 76, 58, 250), pulse * 0.65f);
    DrawOrnatePanel(dl, pMin, pMax, 4.5f, true, duelBorder);

    // Header: Crossed blades icon + "HONOR DUEL vs <Opponent>" + Crossed blades icon
    const std::string oppName = hudSnap.duel.opponentName.empty() ? "Challenger" : hudSnap.duel.opponentName;
    char titleBuf[128];
    std::snprintf(titleBuf, sizeof(titleBuf), "HONOR DUEL  vs  %s", oppName.c_str());
    ImVec2 titleSz = MeasureText(font, 15.0f, titleBuf);
    const float titleX = cx - titleSz.x * 0.5f;
    const float titleY = pMin.y + 8.0f;

    DrawCrossedBladesIcon(dl, ImVec2(titleX - 15.0f, titleY + titleSz.y * 0.5f), 6.0f, kColBrightGold);
    DrawShadowText(dl, font, 15.0f, ImVec2(titleX, titleY), kColBrightGold, titleBuf);
    DrawCrossedBladesIcon(dl, ImVec2(titleX + titleSz.x + 15.0f, titleY + titleSz.y * 0.5f), 6.0f, kColBrightGold);

    // Dual opposing HP bars meeting at a central VS diamond
    const float barY    = pMin.y + 42.0f;
    const float barH    = 14.0f;
    const float padX    = 16.0f;
    const float vsGap   = 26.0f;
    const float halfW   = (bannerW - padX * 2.0f - vsGap) * 0.5f;

    const float pFrac = std::clamp(hudSnap.duel.playerHpFrac, 0.0f, 1.0f);
    const float oFrac = std::clamp(hudSnap.duel.opponentHpFrac, 0.0f, 1.0f);

    // Left: Player HP bar (Gold-Emerald)
    ImVec2 pBarMin(pMin.x + padX, barY);
    ImVec2 pBarMax(pBarMin.x + halfW, barY + barH);
    DrawShadowText(dl, font, 11.0f, ImVec2(pBarMin.x, barY - 14.5f), kColParchment, "YOU");
    char pPct[16];
    std::snprintf(pPct, sizeof(pPct), "%d%%", static_cast<int>(std::round(pFrac * 100.0f)));
    ImVec2 pPctSz = MeasureText(font, 11.0f, pPct);
    DrawShadowText(dl, font, 11.0f, ImVec2(pBarMax.x - pPctSz.x, barY - 14.5f), kColBrightGold, pPct);
    DrawStyledBar(
        dl, pBarMin, pBarMax, pFrac,
        IM_COL32(246, 198, 84, 245),
        IM_COL32(174, 118, 34, 245),
        kColGoldAccent,
        false);

    // Right: Opponent HP bar (Crimson-Amber, draining toward center)
    ImVec2 oBarMin(pMax.x - padX - halfW, barY);
    ImVec2 oBarMax(pMax.x - padX, barY + barH);
    char oPct[16];
    std::snprintf(oPct, sizeof(oPct), "%d%%", static_cast<int>(std::round(oFrac * 100.0f)));
    DrawShadowText(dl, font, 11.0f, ImVec2(oBarMin.x, barY - 14.5f), IM_COL32(252, 118, 92, 255), oPct);

    char oppShort[40];
    TruncateTextToWidth(font, 11.0f, oppName, std::max(40.0f, halfW - 38.0f), oppShort, sizeof(oppShort));
    ImVec2 oppSz = MeasureText(font, 11.0f, oppShort);
    DrawShadowText(dl, font, 11.0f, ImVec2(oBarMax.x - oppSz.x, barY - 14.5f), kColParchment, oppShort);
    DrawStyledBar(
        dl, oBarMin, oBarMax, oFrac,
        IM_COL32(236, 66, 56, 248),
        IM_COL32(146, 24, 24, 248),
        IM_COL32(226, 98, 72, 225),
        true);

    // Central VS diamond emblem
    ImVec2 vsCenter(cx, barY + barH * 0.5f);
    DrawDiamond(dl, vsCenter, 12.0f, IM_COL32(24, 16, 12, 248), duelBorder, 1.6f);
    ImVec2 vsSz = MeasureText(font, 10.5f, "VS");
    DrawShadowText(dl, font, 10.5f, ImVec2(vsCenter.x - vsSz.x * 0.5f, vsCenter.y - vsSz.y * 0.5f), kColBrightGold, "VS");

    // Optional wager footer
    if (hudSnap.duel.wagerCats > 0) {
        char wagerBuf[64];
        std::snprintf(wagerBuf, sizeof(wagerBuf), "WAGER: %s CATS", FormatCatsCommas(hudSnap.duel.wagerCats).c_str());
        ImVec2 wSz = MeasureText(font, 11.0f, wagerBuf);
        DrawShadowText(dl, font, 11.0f, ImVec2(cx - wSz.x * 0.5f, barY + barH + 6.0f), kColGoldAccent, wagerBuf);
    }
}

// ============================================================================
// Component 2: Top-Center Compass Quest Waypoint Pip
// ============================================================================
void QuestUI::DrawCompassWaypointPip(ImDrawList* dl, float sw, float camYawRad) const {
    if (!dl || sw <= 1.0f) return;
    ImFont* font = ImGui::GetFont();
    if (!font) return;

    const QuestHudSnapshot hudSnap = GetQuestEngine().CaptureHudSnapshot();
    if (!hudSnap.hasTrackedQuest || !hudSnap.hasWaypoint) return;

    // Exact compass geometry matching FPHud::DrawCompassStrip
    const float cx             = sw * 0.5f;
    const float barW           = std::clamp(sw * 0.28f, 280.0f, 420.0f);
    const float barH           = 26.0f;
    const float topY           = 16.0f;
    const float visibleSpanDeg = 170.0f;
    const float pxPerDeg       = barW / visibleSpanDeg;

    float safeCamYaw = std::isfinite(camYawRad) ? camYawRad : 0.0f;
    float safeWpYaw  = std::isfinite(hudSnap.waypointYawRad) ? hudSnap.waypointYawRad : 0.0f;

    float headingDeg = std::fmod(-safeCamYaw * RAD2DEG, 360.0f);
    if (headingDeg < 0.0f) headingDeg += 360.0f;

    float targetDeg = std::fmod(-safeWpYaw * RAD2DEG, 360.0f);
    if (targetDeg < 0.0f) targetDeg += 360.0f;

    float deltaDeg = targetDeg - headingDeg;
    while (deltaDeg > 180.0f)  deltaDeg -= 360.0f;
    while (deltaDeg < -180.0f) deltaDeg += 360.0f;

    const float halfVisible = visibleSpanDeg * 0.48f;
    const bool offEdgeLeft  = (deltaDeg < -halfVisible);
    const bool offEdgeRight = (deltaDeg >  halfVisible);
    const float clampedDeg  = std::clamp(deltaDeg, -halfVisible, halfVisible);

    const float x = cx + clampedDeg * pxPerDeg;
    const float y = topY + barH * 0.5f;

    const float now = static_cast<float>(ImGui::GetTime());
    const float pulse = 0.5f + 0.5f * std::sin(now * 4.5f);
    const int alpha = (offEdgeLeft || offEdgeRight) ? 185 : 250;

    // Outer subtle gold halo + crisp obsidian-rimmed golden quest diamond
    DrawDiamond(dl, ImVec2(x, y), 7.8f + pulse * 1.2f, IM_COL32(0, 0, 0, 0),
                WithAlpha(kColBrightGold, static_cast<int>(alpha * 0.45f)), 1.5f);
    DrawDiamond(dl, ImVec2(x, y), 6.0f, IM_COL32(18, 14, 10, alpha), WithAlpha(kColBrightGold, alpha), 1.8f);
    DrawDiamond(dl, ImVec2(x, y), 2.8f, WithAlpha(kColBrightGold, alpha), 0, 0.0f);

    // Edge directional chevron when target is behind/outside compass FOV
    if (offEdgeLeft) {
        ImVec2 tri[3] = {{x - 12.0f, y}, {x - 7.5f, y - 3.5f}, {x - 7.5f, y + 3.5f}};
        dl->AddTriangleFilled(tri[0], tri[1], tri[2], WithAlpha(kColBrightGold, alpha));
    } else if (offEdgeRight) {
        ImVec2 tri[3] = {{x + 12.0f, y}, {x + 7.5f, y - 3.5f}, {x + 7.5f, y + 3.5f}};
        dl->AddTriangleFilled(tri[0], tri[1], tri[2], WithAlpha(kColBrightGold, alpha));
    }

    // Distance readout neatly anchored below the compass bottom rail
    std::string distStr = FormatDistanceMeters(hudSnap.waypointDistMeters);
    ImVec2 dSz = MeasureText(font, 10.5f, distStr.c_str());
    ImVec2 dMin(x - dSz.x * 0.5f - 4.0f, topY + barH + 2.5f);
    ImVec2 dMax(x + dSz.x * 0.5f + 4.0f, dMin.y + dSz.y + 2.0f);
    dl->AddRectFilled(dMin, dMax, IM_COL32(12, 10, 9, 195), 2.5f);
    dl->AddRect(dMin, dMax, WithAlpha(kColBronzeBorder, 165), 2.5f, 1.0f);
    DrawShadowText(dl, font, 10.5f, ImVec2(dMin.x + 4.0f, dMin.y + 1.0f), WithAlpha(kColBrightGold, alpha), distStr.c_str());
}

// ============================================================================
// Component 3: Native Kenshi Scrap-Iron Branching Dialogue & Bounty Reward Picker
// ============================================================================
void QuestUI::DrawDialogueWindow() {
    auto& qe = GetQuestEngine();
    const QuestDialogueRenderState dlgSnap = qe.CaptureDialogueState();
    if (!dlgSnap.open) {
        std::memset(prevDlgKeyDown_, 0, sizeof(prevDlgKeyDown_));
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const float sw = io.DisplaySize.x;
    const float sh = io.DisplaySize.y;
    if (sw <= 1.0f || sh <= 1.0f) return;

    // Authentic native Kenshi scrap-iron colors (matching data/gui/colours/ & Kenshi_UI.png)
    const ImVec4 kKenshiIronBg     (0.118f, 0.106f, 0.098f, 0.96f); // #1E1B19 scrap-iron panel
    const ImVec4 kKenshiWellBg     (0.071f, 0.063f, 0.059f, 0.97f); // #12100F recessed text well
    const ImVec4 kKenshiHeaderBg   (0.173f, 0.149f, 0.129f, 0.98f); // #2C2621 header bar
    const ImVec4 kKenshiIronBorder (0.33f,  0.29f,  0.25f,  0.90f); // #544B41 worn steel seam
    const ImVec4 kKenshiSandMain   (0.686f, 0.651f, 0.545f, 1.00f); // #AFA68B Kenshi Main
    const ImVec4 kKenshiSpeechTxt  (0.886f, 0.863f, 0.816f, 1.00f); // #E2DCD0 clean parchment
    const ImVec4 kKenshiMutedTxt   (0.55f,  0.52f,  0.46f,  1.00f); // dusty khaki secondary
    const ImVec4 kKenshiGoodOlive  (0.659f, 0.718f, 0.455f, 1.00f); // #A8B774 Kenshi Good
    const ImVec4 kKenshiBadRust    (0.749f, 0.282f, 0.204f, 1.00f); // #BF4834 Kenshi BadBright
    const ImVec4 kKenshiSteelHonor (0.50f,  0.66f,  0.73f,  1.00f); // weathered steel-blue
    const ImVec4 kKenshiDriedRust  (0.77f,  0.42f,  0.29f,  1.00f); // scorched ochre-rust
    const ImVec4 kKenshiTarnBrass  (0.80f,  0.69f,  0.44f,  1.00f); // tarnished brass

    const ImU32 kU32IronOut   = IM_COL32(12, 10, 9, 255);
    const ImU32 kU32IronIn    = IM_COL32(84, 75, 65, 215);
    const ImU32 kU32RustTint  = IM_COL32(73, 38, 32, 120);
    const ImU32 kU32Rivet     = IM_COL32(98, 88, 76, 215);
    const ImU32 kU32OliveGood = IM_COL32(168, 183, 116, 255);

    const float winW = std::clamp(sw * 0.52f, 600.0f, 860.0f);
    const float winH = std::clamp(sh * 0.46f, 345.0f, 480.0f);
    const float posX = std::floor((sw - winW) * 0.5f);
    const float posY = std::floor(sh - winH - std::max(24.0f, sh * 0.045f));

    // Sharp 0px Kenshi industrial styling (no rounded arcade pills!)
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, 5.0f));

    ImGui::PushStyleColor(ImGuiCol_WindowBg, kKenshiIronBg);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kKenshiWellBg);
    ImGui::PushStyleColor(ImGuiCol_Border, kKenshiIronBorder);
    ImGui::PushStyleColor(ImGuiCol_Text, kKenshiSpeechTxt);
    ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(0.36f, 0.32f, 0.27f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.145f, 0.129f, 0.114f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.220f, 0.196f, 0.153f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.275f, 0.243f, 0.180f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.06f, 0.055f, 0.05f, 0.90f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.32f, 0.28f, 0.24f, 0.90f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.46f, 0.41f, 0.34f, 0.95f));

    ImGui::SetNextWindowPos(ImVec2(posX, posY), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);

    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoTitleBar;

    // Helper: check number key 1..6 or ESC via ImGui + focus-aware Win32 edge detection fallback
    auto consumeKeyEdge = [&](int slot, ImGuiKey igKey, int vk) -> bool {
        const bool canAccept = GetInput().IsWindowFocused() && !GetConfig().showOverlayMenu && !io.WantTextInput;
        bool downNow = canAccept && ((GetAsyncKeyState(vk) & 0x8000) != 0);
        bool winEdge = downNow && !prevDlgKeyDown_[slot];
        prevDlgKeyDown_[slot] = downNow;
        if (!canAccept) return false;
        return ImGui::IsKeyPressed(igKey, false) || winEdge;
    };

    if (ImGui::Begin("##BeepFP_QuestDialogue", nullptr, flags)) {
        ImDrawList* wdl = ImGui::GetWindowDrawList();
        const ImVec2 wPos = ImGui::GetWindowPos();
        const ImVec2 wSz  = ImGui::GetWindowSize();
        const ImVec2 wMax(wPos.x + wSz.x, wPos.y + wSz.y);

        // Weathered rust corner patina + double iron seam + industrial corner rivets (Kenshi_FloatingPanelSkin!)
        wdl->AddRectFilledMultiColor(wPos, ImVec2(wPos.x + 110.0f, wPos.y + 44.0f),
                                     kU32RustTint, IM_COL32(73, 38, 32, 0), IM_COL32(73, 38, 32, 0), IM_COL32(73, 38, 32, 0));
        wdl->AddRectFilledMultiColor(ImVec2(wMax.x - 110.0f, wMax.y - 44.0f), wMax,
                                     IM_COL32(73, 38, 32, 0), IM_COL32(73, 38, 32, 0), kU32RustTint, IM_COL32(73, 38, 32, 0));
        // Header strip background
        wdl->AddRectFilled(ImVec2(wPos.x + 2.0f, wPos.y + 2.0f), ImVec2(wMax.x - 2.0f, wPos.y + 38.0f),
                           ImGui::ColorConvertFloat4ToU32(kKenshiHeaderBg));
        wdl->AddLine(ImVec2(wPos.x + 2.0f, wPos.y + 38.0f), ImVec2(wMax.x - 2.0f, wPos.y + 38.0f), kU32IronIn, 1.0f);
        // Sharp double border + rivets
        wdl->AddRect(wPos, wMax, kU32IronOut, 0.0f, 2.0f);
        wdl->AddRect(ImVec2(wPos.x + 2.0f, wPos.y + 2.0f), ImVec2(wMax.x - 2.0f, wMax.y - 2.0f), kU32IronIn, 0.0f, 1.0f);
        auto rivet = [&](float rx, float ry) {
            wdl->AddRectFilled(ImVec2(rx - 1.5f, ry - 1.5f), ImVec2(rx + 1.5f, ry + 1.5f), kU32Rivet);
            wdl->AddRect(ImVec2(rx - 2.0f, ry - 2.0f), ImVec2(rx + 2.0f, ry + 2.0f), kU32IronOut, 0.0f, 1.0f);
        };
        rivet(wPos.x + 6.0f, wPos.y + 6.0f);
        rivet(wMax.x - 6.0f, wPos.y + 6.0f);
        rivet(wPos.x + 6.0f, wMax.y - 6.0f);
        rivet(wMax.x - 6.0f, wMax.y - 6.0f);

        // ---- Header: Speaker Name, Role Title, Faction Standing ----
        {
            const std::string speaker = dlgSnap.speakerName.empty() ? "Stranger" : dlgSnap.speakerName;
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.12f);
            ImGui::TextColored(kKenshiSandMain, "%s", speaker.c_str());
            ImGui::PopFont();

            if (!dlgSnap.speakerTitle.empty()) {
                ImGui::SameLine();
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 2.0f);
                ImGui::TextColored(kKenshiMutedTxt, "  /  %s", dlgSnap.speakerTitle.c_str());
            }

            if (!dlgSnap.factionLabel.empty()) {
                char facBuf[128];
                std::snprintf(facBuf, sizeof(facBuf), "%s  [%s %+d]",
                              dlgSnap.factionLabel.c_str(),
                              QuestEngine::GetFactionStandingLabel(dlgSnap.factionRep),
                              dlgSnap.factionRep);
                ImVec2 fSz = ImGui::CalcTextSize(facBuf);
                SameLineRightAligned(fSz.x + 6.0f, 12.0f);
                ImVec4 fCol = (dlgSnap.factionRep >= 15) ? kKenshiGoodOlive
                            : (dlgSnap.factionRep <= -15) ? kKenshiBadRust
                                                          : kKenshiSandMain;
                ImGui::TextColored(fCol, "%s", facBuf);
            }
        }

        ImGui::Dummy(ImVec2(0.0f, 6.0f));

        // ---- Optional Time Window Notice (muted Kenshi desert-amber bar) ----
        if (!dlgSnap.timeWindowHint.empty()) {
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.14f, 0.11f, 0.08f, 0.96f));
            ImGui::PushStyleColor(ImGuiCol_Border, kKenshiTarnBrass);
            ImGui::BeginChild("##dlg_time_banner", ImVec2(0.0f, 28.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
            ImGui::TextColored(kKenshiTarnBrass, "TIME WINDOW:  %s", dlgSnap.timeWindowHint.c_str());
            ImGui::EndChild();
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar();
        }

        // ---- Recessed NPC Speech Well (Kenshi_GenericTextBox) ----
        const float bodyH = dlgSnap.inRewardPicker ? 76.0f : std::clamp(winH * 0.28f, 88.0f, 128.0f);
        ImGui::BeginChild("##dlg_body", ImVec2(0.0f, bodyH), ImGuiChildFlags_Borders);
        {
            ImGui::Indent(6.0f);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kKenshiSpeechTxt, "%s", dlgSnap.bodyText.c_str());
            ImGui::PopTextWrapPos();
            ImGui::Unindent(6.0f);
        }
        ImGui::EndChild();

        // Thin bolted iron divider strap between NPC Speech & Player Replies
        {
            ImVec2 dPos = ImGui::GetCursorScreenPos();
            const float dW = ImGui::GetContentRegionAvail().x;
            wdl->AddLine(ImVec2(dPos.x, dPos.y + 3.0f), ImVec2(dPos.x + dW, dPos.y + 3.0f), kU32IronOut, 2.0f);
            wdl->AddLine(ImVec2(dPos.x, dPos.y + 4.5f), ImVec2(dPos.x + dW, dPos.y + 4.5f), kU32IronIn, 1.0f);
            ImGui::Dummy(ImVec2(dW, 7.0f));
        }

        // ---- Main Interactive Area: Flat Kenshi Reply List OR Requisition Reward Picker ----
        const float footerReserve = 30.0f;
        const float choiceAreaH = std::max(100.0f, ImGui::GetContentRegionAvail().y - footerReserve);

        if (!dlgSnap.inRewardPicker) {
            ImGui::BeginChild("##dlg_choices", ImVec2(0.0f, choiceAreaH), ImGuiChildFlags_Borders);
            const int optCount = static_cast<int>(dlgSnap.options.size());
            ImDrawList* cdl = ImGui::GetWindowDrawList();
            const ImVec2 mousePos = io.MousePos;

            for (int i = 0; i < optCount; ++i) {
                const auto& opt = dlgSnap.options[i];
                ImGui::PushID(i);

                bool keyTriggered = false;
                if (i < 6) {
                    keyTriggered = consumeKeyEdge(i, static_cast<ImGuiKey>(ImGuiKey_1 + i), '1' + i);
                }

                // Grounded Kenshi earth-tone left bar & tag (no neon arcade buttons!)
                ImU32 stripCol = IM_COL32(94, 84, 72, 200);
                ImU32 tagCol   = IM_COL32(175, 166, 139, 255);
                ImU32 txtCol   = IM_COL32(188, 184, 174, 250);
                std::string effectiveTag = opt.tagLabel;

                if (!opt.passedCond) {
                    stripCol = IM_COL32(142, 62, 52, 220);
                    tagCol   = IM_COL32(191, 72, 52, 230);
                    txtCol   = IM_COL32(128, 108, 102, 210);
                    if (effectiveTag.empty()) effectiveTag = "[LOCKED]";
                } else if (opt.isParagon) {
                    stripCol = ImGui::ColorConvertFloat4ToU32(kKenshiSteelHonor);
                    tagCol   = stripCol;
                    if (effectiveTag.empty()) effectiveTag = "[HONOR]";
                } else if (opt.isRenegade) {
                    stripCol = ImGui::ColorConvertFloat4ToU32(kKenshiDriedRust);
                    tagCol   = stripCol;
                    if (effectiveTag.empty()) effectiveTag = "[RUTHLESS]";
                } else if (opt.isSpecial) {
                    stripCol = ImGui::ColorConvertFloat4ToU32(kKenshiTarnBrass);
                    tagCol   = stripCol;
                } else if (!effectiveTag.empty()) {
                    stripCol = kU32OliveGood;
                    tagCol   = kU32OliveGood;
                }

                // Compose clean display text (tag + body)
                std::string bodyStr;
                if (!effectiveTag.empty()) {
                    bodyStr += effectiveTag;
                    if (!opt.passedCond) bodyStr += " (REQ)";
                    bodyStr += "  ";
                }
                bodyStr += opt.text;

                const float rowW  = ImGui::GetContentRegionAvail().x;
                const float numW  = 24.0f;
                const float wrapW = std::max(120.0f, rowW - numW - 22.0f);
                ImVec2 txtSz = ImGui::CalcTextSize(bodyStr.c_str(), nullptr, false, wrapW);
                const float rowH = std::max(28.0f, txtSz.y + 10.0f);

                ImVec2 rMin = ImGui::GetCursorScreenPos();
                ImVec2 rMax(rMin.x + rowW, rMin.y + rowH);
                bool clicked = ImGui::InvisibleButton("##q_opt", ImVec2(rowW, rowH));
                bool hovered = opt.passedCond && ImGui::IsItemHovered() &&
                               (mousePos.x >= rMin.x && mousePos.x <= rMax.x &&
                                mousePos.y >= rMin.y && mousePos.y <= rMax.y);

                ImU32 rowBg = !opt.passedCond ? IM_COL32(28, 20, 19, 195)
                            : hovered         ? IM_COL32(54, 48, 37, 240)
                                              : IM_COL32(24, 21, 19, 215);
                ImU32 rowBd = hovered ? IM_COL32(142, 154, 98, 220) : IM_COL32(48, 42, 37, 195);

                cdl->AddRectFilled(rMin, rMax, rowBg, 0.0f);
                cdl->AddRectFilled(rMin, ImVec2(rMin.x + 3.0f, rMax.y), hovered ? kU32OliveGood : stripCol, 0.0f);
                cdl->AddRect(rMin, rMax, rowBd, 0.0f, 1.0f);

                char numTag[12];
                if (i < 6) std::snprintf(numTag, sizeof(numTag), "%d.", i + 1);
                else       std::snprintf(numTag, sizeof(numTag), "-");

                cdl->AddText(ImVec2(rMin.x + 10.0f, rMin.y + (rowH - ImGui::GetFontSize()) * 0.5f),
                             hovered ? kU32OliveGood : (opt.passedCond ? IM_COL32(175, 166, 139, 255) : IM_COL32(128, 88, 82, 220)),
                             numTag);
                cdl->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                             ImVec2(rMin.x + 10.0f + numW, rMin.y + (rowH - txtSz.y) * 0.5f),
                             hovered ? IM_COL32(232, 242, 198, 255) : (!effectiveTag.empty() ? tagCol : txtCol),
                             bodyStr.c_str(), nullptr, wrapW);

                if (opt.passedCond && (clicked || keyTriggered)) {
                    qe.QueueDialogueOption(opt.optionIndex);
                }

                ImGui::PopID();
            }
            for (int k = optCount; k < 6; ++k) prevDlgKeyDown_[k] = false;

            ImGui::EndChild();
        } else {
            // ---- Native Kenshi Bounty / Requisition Reward Picker ----
            ImGui::TextColored(kKenshiSandMain, "SELECT CONTRACT PAYOUT / REQUISITION:");
            ImGui::Spacing();

            const float listH = std::max(72.0f, ImGui::GetContentRegionAvail().y - footerReserve);
            ImGui::BeginChild("##dlg_rewards", ImVec2(0.0f, listH), ImGuiChildFlags_None);

            const int rewardCount = static_cast<int>(dlgSnap.rewardChoices.size());
            const bool twoCols = (rewardCount >= 2 && ImGui::GetContentRegionAvail().x >= 540.0f);

            auto drawRewardSlip = [&](int idx, float cardH) {
                const auto& rc = dlgSnap.rewardChoices[idx];
                ImGui::PushID(idx);
                bool keyTriggered = (idx < 6) && consumeKeyEdge(idx, static_cast<ImGuiKey>(ImGuiKey_1 + idx), '1' + idx);

                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.105f, 0.094f, 0.086f, 0.96f));
                ImGui::PushStyleColor(ImGuiCol_Border, kKenshiIronBorder);
                ImGui::BeginChild("##rcard", ImVec2(0.0f, cardH), ImGuiChildFlags_Borders);

                ImGui::TextColored(kKenshiMutedTxt, "%d. %s", idx + 1, RewardKindTag(rc.kind));
                ImGui::TextColored(kKenshiSandMain, "%s", rc.title.c_str());

                std::string details = BuildRewardDetailsText(rc);
                if (!details.empty()) {
                    ImGui::TextColored(kKenshiGoodOlive, "%s", details.c_str());
                }
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(kKenshiSpeechTxt, "%s", rc.description.c_str());
                ImGui::PopTextWrapPos();

                ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), cardH - 30.0f));
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.16f, 0.13f, 0.96f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.28f, 0.27f, 0.19f, 0.98f));
                ImGui::PushStyleColor(ImGuiCol_Text, kKenshiGoodOlive);
                bool claim = ImGui::Button("CLAIM", ImVec2(ImGui::GetContentRegionAvail().x, 22.0f));
                ImGui::PopStyleColor(3);

                ImGui::EndChild();
                ImGui::PopStyleColor(2);
                ImGui::PopStyleVar();

                if (claim || keyTriggered) {
                    qe.QueueRewardChoice(idx);
                }
                ImGui::PopID();
            };

            if (twoCols && ImGui::BeginTable("##reward_grid", 2, ImGuiTableFlags_SizingStretchSame)) {
                for (int idx = 0; idx < rewardCount; ++idx) {
                    ImGui::TableNextColumn();
                    drawRewardSlip(idx, 124.0f);
                }
                ImGui::EndTable();
            } else {
                for (int idx = 0; idx < rewardCount; ++idx) {
                    drawRewardSlip(idx, 104.0f);
                }
            }
            for (int k = rewardCount; k < 6; ++k) prevDlgKeyDown_[k] = false;
            ImGui::EndChild();
        }

        // ---- Footer Bar ----
        ImGui::Spacing();
        ImGui::TextColored(kKenshiMutedTxt, "[1-6] Select   |   [ESC] End Conversation");
        const float closeW = 112.0f;
        SameLineRightAligned(closeW, 12.0f);
        bool escPressed = consumeKeyEdge(6, ImGuiKey_Escape, VK_ESCAPE);
        if (ImGui::Button("Leave [ESC]", ImVec2(closeW, 22.0f)) || escPressed) {
            qe.QueueCloseDialogue();
        }
    }
    ImGui::End();

    ImGui::PopStyleColor(11);
    ImGui::PopStyleVar(6);
}

// ============================================================================
// Component 4: 5-Tab Chronicles Journal & World Atlas Window ([L] Key)
// ============================================================================
void QuestUI::DrawJournalWindow() {
    auto& qe = GetQuestEngine();
    if (!qe.IsJournalOpen()) return;

    const ImGuiIO& io = ImGui::GetIO();
    const float sw = io.DisplaySize.x;
    const float sh = io.DisplaySize.y;
    if (sw <= 1.0f || sh <= 1.0f) return;

    if (saveToastTimer_ > 0.0f) {
        saveToastTimer_ = std::max(0.0f, saveToastTimer_ - io.DeltaTime);
    }
    if (s_waypointToastTimer > 0.0f) {
        s_waypointToastTimer = std::max(0.0f, s_waypointToastTimer - io.DeltaTime);
    }

    const QuestHudSnapshot hudSnap = qe.CaptureHudSnapshot();

    // Soft obsidian backdrop behind journal modal
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(sw, sh), IM_COL32(6, 5, 4, 155));

    ScopedChroniclesStyle styleGuard;

    const float winW = std::clamp(sw * 0.78f, 880.0f, 1260.0f);
    const float winH = std::clamp(sh * 0.80f, 560.0f, 840.0f);
    ImGui::SetNextWindowPos(ImVec2((sw - winW) * 0.5f, (sh - winH) * 0.5f), ImGuiCond_Appearing);
    ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints(ImVec2(780.0f, 520.0f), ImVec2(sw * 0.95f, sh * 0.93f));

    bool openFlag = true;
    const ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoCollapse;

    if (ImGui::Begin("BEEPFP CHRONICLES  -  SHATTERED CONTINENT JOURNAL & WORLD ATLAS###BeepFP_ChroniclesJournal", &openFlag, winFlags)) {
        std::lock_guard<std::recursive_mutex> stLk(qe.GetStateMutex());

        // ---- Top Chronicles Progress Banner ----
        {
            int activeCnt = 0;
            int completedChains = 0;
            int totalChains = 0;
            for (const auto& q : qe.GetAllQuests()) {
                const auto* st = qe.GetQuestState(q.id);
                if (!q.isRadiant) {
                    ++totalChains;
                    if (st && st->status == QuestStatus::Completed) ++completedChains;
                }
                if (st && st->status == QuestStatus::Active) ++activeCnt;
            }

            const auto& allTowns = qe.GetAllTowns();
            const int totalTowns = static_cast<int>(allTowns.size());
            int newTownCnt = 0;
            int discoveredCnt = 0;
            int ownedTownCnt = 0;
            for (const auto& t : allTowns) {
                if (t.isNewTown) ++newTownCnt;
                if (t.discovered) ++discoveredCnt;
                if (t.playerOwned) ++ownedTownCnt;
            }
            const int factionCnt = static_cast<int>(QuestFactionId::COUNT);

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, kVecObsidianCard);
            ImGui::PushStyleColor(ImGuiCol_Border, kVecGold);
            ImGui::BeginChild("##chronicles_top_banner", ImVec2(0.0f, 64.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);

            // Row 1: Day/Time, Alignment Title, Cats, Active Count
            {
                const char* todStr = hudSnap.isNightWindow ? "[NIGHT]" : "[DAY]";
                ImGui::TextColored(kVecBrightGold, "DAY %d  %02d:%02d", hudSnap.gameDay, hudSnap.gameHour, hudSnap.gameMinute);
                ImGui::SameLine();
                ImGui::TextColored(hudSnap.isNightWindow ? kVecViolet : kVecAmber, "%s", todStr);
                ImGui::SameLine();
                ImGui::TextColored(kVecMutedAsh, "  |  ");
                ImGui::SameLine();
                ImGui::TextColored(AlignmentColorVec(hudSnap.alignmentScore), "ALIGNMENT: %s (%+d)",
                                   QuestEngine::GetAlignmentTitle(hudSnap.alignmentScore), hudSnap.alignmentScore);
                ImGui::SameLine();
                ImGui::TextColored(kVecMutedAsh, "  |  ");
                ImGui::SameLine();
                ImGui::TextColored(kVecBrightGold, "CATS: %s", FormatCatsCommas(hudSnap.playerCats).c_str());

                char rightBuf[96];
                if (ownedTownCnt > 0) {
                    std::snprintf(rightBuf, sizeof(rightBuf), "Active: %d  |  Owned Strongholds: %d", activeCnt, ownedTownCnt);
                } else {
                    std::snprintf(rightBuf, sizeof(rightBuf), "Active Quests: %d", activeCnt);
                }
                ImVec2 rSz = ImGui::CalcTextSize(rightBuf);
                SameLineRightAligned(rSz.x + 6.0f, 12.0f);
                ImGui::TextColored(ownedTownCnt > 0 ? kVecEmerald : kVecWarmSand, "%s", rightBuf);
            }

            // Row 2: Shattered Continent Progress Counters + Mini Progress Bar
            {
                ImGui::TextColored(kVecGold, "CHAINS COMPLETED:");
                ImGui::SameLine(0.0f, 5.0f);
                ImGui::TextColored(completedChains > 0 ? kVecEmerald : kVecBrightGold, "%d / %d", completedChains, totalChains);
                ImGui::SameLine();
                ImGui::TextColored(kVecMutedAsh, "  |  ");
                ImGui::SameLine();
                ImGui::TextColored(kVecGold, "FACTIONS:");
                ImGui::SameLine(0.0f, 5.0f);
                ImGui::TextColored(kVecParchment, "%d", factionCnt);
                ImGui::SameLine();
                ImGui::TextColored(kVecMutedAsh, "  |  ");
                ImGui::SameLine();
                ImGui::TextColored(kVecGold, "NEW TOWNS:");
                ImGui::SameLine(0.0f, 5.0f);
                ImGui::TextColored(kVecBrightGold, "%d", newTownCnt);
                ImGui::SameLine();
                ImGui::TextColored(kVecMutedAsh, "  |  ");
                ImGui::SameLine();
                ImGui::TextColored(kVecGold, "DISCOVERED:");
                ImGui::SameLine(0.0f, 5.0f);
                ImGui::TextColored(kVecParagon, "%d / %d", discoveredCnt, totalTowns);

                // Sleek right-aligned Chronicles completion bar
                const float barW = 148.0f;
                const float barH = 12.0f;
                SameLineRightAligned(barW + 4.0f, 14.0f);
                ImVec2 bMin = ImGui::GetCursorScreenPos();
                bMin.y += 2.0f;
                ImVec2 bMax(bMin.x + barW, bMin.y + barH);
                ImGui::InvisibleButton("##chron_prog_bar", ImVec2(barW, barH + 2.0f));
                const float frac = (totalChains > 0) ? (static_cast<float>(completedChains) / static_cast<float>(totalChains)) : 0.0f;
                DrawStyledBar(ImGui::GetWindowDrawList(), bMin, bMax, frac, kColBrightGold, kColBronzeBorder, kColBronzeSubtle, false);
            }

            ImGui::EndChild();
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar();
        }

        ImGui::Spacing();

        // ---- 5-Tab Chronicle Body ----
        const float footerReserve = 38.0f;
        const float tabBodyH = std::max(260.0f, ImGui::GetContentRegionAvail().y - footerReserve);

        ImGui::BeginChild("##chronicles_tabs_host", ImVec2(0.0f, tabBodyH), ImGuiChildFlags_None);
        if (ImGui::BeginTabBar("##ChroniclesTabs", ImGuiTabBarFlags_None)) {
            if (ImGui::BeginTabItem("  Quests & Chains  ")) {
                DrawJournalQuestsTab(hudSnap);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("  World State & 12 Factions  ")) {
                DrawJournalWorldStateTab(hudSnap);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("  Quest Satchel  ")) {
                DrawJournalSatchelTab();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("  Infinite Radiant Board  ")) {
                DrawJournalRadiantTab(hudSnap);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("  World Atlas (24 Towns)  ")) {
                DrawJournalWorldAtlasTab(qe, hudSnap);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::EndChild();

        // ---- Footer Bar: Save Progress + Close ----
        ImGui::Separator();
        if (ImGui::Button("Save Quest Progress (BeepFP_quests.sav)", ImVec2(290.0f, 26.0f))) {
            qe.QueueSaveProgress();
            saveToastTimer_ = 2.5f;
        }
        if (saveToastTimer_ > 0.0f) {
            ImGui::SameLine();
            ImGui::TextColored(kVecEmerald, "  Saved to BeepFP_quests.sav!");
        }

        const float closeW = 160.0f;
        SameLineRightAligned(closeW, 12.0f);
        if (ImGui::Button("Close [L / ESC]", ImVec2(closeW, 26.0f))) {
            openFlag = false;
        }

        if (!io.WantTextInput && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
            ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            openFlag = false;
        }
    }
    ImGui::End();

    if (!openFlag) {
        qe.SetJournalOpen(false);
    }
}

void QuestUI::DrawJournalQuestsTab(const QuestHudSnapshot& hudSnap) {
    auto& qe = GetQuestEngine();
    const auto& allQuests = qe.GetAllQuests();

    // ---- Row 1: Search Input + Saga / Faction Filter Combo ----
    {
        const float availW = ImGui::GetContentRegionAvail().x;
        const float sagaW  = std::clamp(availW * 0.30f, 220.0f, 300.0f);
        const float clearW = (s_questSearchBuf[0] != '\0') ? 32.0f : 0.0f;
        const float searchW = std::max(180.0f, availW - sagaW - clearW - 64.0f);

        ImGui::SetNextItemWidth(searchW);
        ImGui::InputTextWithHint("##qsearch", "Search 105+ chains, NPCs, towns...", s_questSearchBuf, sizeof(s_questSearchBuf));
        if (s_questSearchBuf[0] != '\0') {
            ImGui::SameLine(0.0f, 4.0f);
            if (ImGui::Button("X##qsearch_clear", ImVec2(24.0f, 0.0f))) {
                s_questSearchBuf[0] = '\0';
            }
        }

        ImGui::SameLine();
        ImGui::TextColored(kVecGold, "Saga:");
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::SetNextItemWidth(sagaW);
        if (ImGui::BeginCombo("##qsaga_filter", kSagaFilters[s_sagaFilterIdx])) {
            for (int i = 0; i < kSagaFilterCount; ++i) {
                const bool sel = (s_sagaFilterIdx == i);
                if (ImGui::Selectable(kSagaFilters[i], sel)) {
                    s_sagaFilterIdx = i;
                }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
    }

    // ---- Row 2: Status Filter Pills + Sandbox DevRoom Toggle + Time Skip ----
    {
        auto filterBtn = [&](const char* label, int mode, const ImVec4& activeCol) {
            bool active = (journalFilterMode_ == mode);
            if (active) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(activeCol.x * 0.36f, activeCol.y * 0.36f, activeCol.z * 0.36f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text, activeCol);
            }
            if (ImGui::SmallButton(label)) journalFilterMode_ = mode;
            if (active) ImGui::PopStyleColor(2);
            ImGui::SameLine();
        };
        filterBtn("All", 0, kVecBrightGold);
        filterBtn("Active", 1, kVecBrightGold);
        filterBtn("Available", 2, kVecParagon);
        filterBtn("Completed", 3, kVecEmerald);
        filterBtn("Failed", 4, kVecCrimson);

        ImGui::Dummy(ImVec2(10.0f, 0.0f));
        ImGui::SameLine();

        bool sandbox = qe.IsSandboxLocalMode();
        if (ImGui::Checkbox("Sandbox Local Mode (DevRoom)", &sandbox)) {
            qe.SetSandboxLocalMode(sandbox);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("+4 Hours (Wait for Night)")) {
            qe.QueueAdvanceHours(4.0f);
        }
    }

    ImGui::Separator();

    // Filter eligible quests once per frame so match counts and grouped lists stay 100% consistent
    const std::string searchQuery(s_questSearchBuf);
    int totalEligible = 0;
    std::vector<const QuestDef*> filteredByStatus[4]; // 0=Active, 1=Available, 2=Completed, 3=Failed

    for (const auto& q : allQuests) {
        const auto* st = qe.GetQuestState(q.id);
        QuestStatus effStatus = st ? st->status : QuestStatus::Available;
        // Keep unaccepted radiant board contracts on the Radiant Board tab cleanly
        if (q.isRadiant && effStatus == QuestStatus::Available) continue;

        ++totalEligible;

        if (journalFilterMode_ == 1 && effStatus != QuestStatus::Active) continue;
        if (journalFilterMode_ == 2 && effStatus != QuestStatus::Available) continue;
        if (journalFilterMode_ == 3 && effStatus != QuestStatus::Completed) continue;
        if (journalFilterMode_ == 4 && effStatus != QuestStatus::Failed) continue;

        if (!QuestMatchesSagaFilter(q, s_sagaFilterIdx)) continue;
        if (!QuestMatchesSearch(qe, q, searchQuery)) continue;

        switch (effStatus) {
            case QuestStatus::Active:    filteredByStatus[0].push_back(&q); break;
            case QuestStatus::Available: filteredByStatus[1].push_back(&q); break;
            case QuestStatus::Completed: filteredByStatus[2].push_back(&q); break;
            case QuestStatus::Failed:    filteredByStatus[3].push_back(&q); break;
            default: break;
        }
    }

    const int matchedCount = static_cast<int>(
        filteredByStatus[0].size() + filteredByStatus[1].size() +
        filteredByStatus[2].size() + filteredByStatus[3].size());

    // Auto-select tracked quest or first relevant quest if selection is empty/invalid
    if (selectedJournalQuestId_.empty() || !qe.FindQuestDef(selectedJournalQuestId_)) {
        if (hudSnap.hasTrackedQuest && qe.FindQuestDef(hudSnap.trackedQuestId)) {
            selectedJournalQuestId_ = hudSnap.trackedQuestId;
        } else {
            for (int b = 0; b < 4; ++b) {
                if (!filteredByStatus[b].empty()) {
                    selectedJournalQuestId_ = filteredByStatus[b].front()->id;
                    break;
                }
            }
            if (selectedJournalQuestId_.empty() && !allQuests.empty()) {
                selectedJournalQuestId_ = allQuests.front().id;
            }
        }
    }

    const float totalW = ImGui::GetContentRegionAvail().x;
    const float leftW  = std::clamp(totalW * 0.40f, 280.0f, 430.0f);

    // ---- Left Pane: Scalable 105-Chain Grouped List ----
    ImGui::BeginChild("##journal_quest_list", ImVec2(leftW, 0.0f), ImGuiChildFlags_Borders);
    {
        ImGui::TextColored(kVecGold, "Showing %d of %d chains", matchedCount, totalEligible);
        if (s_questSearchBuf[0] != '\0' || s_sagaFilterIdx != 0 || journalFilterMode_ != 0) {
            SameLineRightAligned(64.0f, 8.0f);
            if (ImGui::SmallButton("Reset##qfilter_reset")) {
                s_questSearchBuf[0] = '\0';
                s_sagaFilterIdx = 0;
                journalFilterMode_ = 0;
            }
        }
        ImGui::Separator();

        if (matchedCount == 0) {
            ImGui::Spacing();
            ImGui::TextColored(kVecMutedAsh, "No quest chains match your current search/filters.");
        } else {
            struct GroupDef { const char* title; ImVec4 col; };
            const GroupDef groups[4] = {
                {"ACTIVE QUESTS",   kVecBrightGold},
                {"AVAILABLE LEADS", kVecParagon},
                {"COMPLETED",       kVecEmerald},
                {"FAILED",          kVecCrimson}
            };

            for (int g = 0; g < 4; ++g) {
                const auto& bucket = filteredByStatus[g];
                if (bucket.empty()) continue;

                char hdrBuf[64];
                std::snprintf(hdrBuf, sizeof(hdrBuf), "%s (%zu)###qgrp_%d", groups[g].title, bucket.size(), g);
                ImGui::PushStyleColor(ImGuiCol_Text, groups[g].col);
                bool openGrp = ImGui::CollapsingHeader(hdrBuf, ImGuiTreeNodeFlags_DefaultOpen);
                ImGui::PopStyleColor();
                if (!openGrp) continue;

                for (size_t i = 0; i < bucket.size(); ++i) {
                    const QuestDef* q = bucket[i];
                    const bool isSelected = (selectedJournalQuestId_ == q->id);
                    const bool isTracked  = (hudSnap.hasTrackedQuest && hudSnap.trackedQuestId == q->id);

                    ImGui::PushID(q->id.c_str());
                    std::string rowLabel;
                    if (isTracked) rowLabel += "[*] ";
                    rowLabel += q->title;

                    if (ImGui::Selectable(rowLabel.c_str(), isSelected)) {
                        selectedJournalQuestId_ = q->id;
                    }

                    // Compact metadata line: [LvXX] badge + [Region] tag + Saga/Chain
                    const std::string regionTag = ResolveQuestRegionTag(qe, *q);
                    const std::string& sagaLbl  = !q->sagaName.empty() ? q->sagaName : q->chainName;
                    ImGui::Indent(10.0f);
                    ImGui::TextColored(kVecAmber, "[Lv%d]", q->recommendedLevel);
                    ImGui::SameLine(0.0f, 5.0f);
                    ImGui::TextColored(kVecParagon, "[%s]", regionTag.c_str());
                    if (!sagaLbl.empty()) {
                        ImGui::SameLine(0.0f, 5.0f);
                        ImGui::TextColored(kVecMutedAsh, "%s", sagaLbl.c_str());
                    }
                    ImGui::Unindent(10.0f);
                    ImGui::PopID();
                }
                ImGui::Spacing();
            }
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // ---- Right Pane: Selected Quest Dossier ----
    ImGui::BeginChild("##journal_quest_detail", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    {
        const QuestDef* q = qe.FindQuestDef(selectedJournalQuestId_);
        if (!q) {
            ImGui::TextColored(kVecMutedAsh, "Select a quest chain from the left list to inspect its dossier.");
        } else {
            const ActiveQuestState* st = qe.GetQuestState(q->id);
            const QuestStatus status = st ? st->status : QuestStatus::Available;
            const bool isTracked = (hudSnap.hasTrackedQuest && hudSnap.trackedQuestId == q->id);
            const std::string regionTag = ResolveQuestRegionTag(qe, *q);

            // Header: Saga / Chain + Region Tag + Title
            if (!q->sagaName.empty() || !q->chainName.empty()) {
                const std::string& headerLine = !q->sagaName.empty() ? q->sagaName : q->chainName;
                ImGui::TextColored(kVecGold, "%s", headerLine.c_str());
                ImGui::SameLine();
                ImGui::TextColored(kVecParagon, "  [%s]", regionTag.c_str());
            }
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.22f);
            ImGui::TextColored(kVecParchment, "%s", q->title.c_str());
            ImGui::PopFont();

            ImGui::TextColored(QuestStatusColor(status), "[%s]", QuestStatusLabel(status));
            ImGui::SameLine();
            ImGui::TextColored(kVecWarmSand, "  Faction: %s   |   Recommended ",
                               QuestEngine::GetFactionName(q->primaryFaction));
            ImGui::SameLine(0.0f, 2.0f);
            ImGui::TextColored(kVecAmber, "Lv%d", q->recommendedLevel);

            // Determine best contact persona for Holo-Comm
            std::string contactPersonaId = q->giverPersonaId;
            if (st) {
                if (const QuestStageDef* curStage = QuestEngine::FindStageDef(*q, st->currentStage)) {
                    if (!curStage->targetPersonaId.empty()) {
                        contactPersonaId = curStage->targetPersonaId;
                    }
                }
            }
            const QuestPersonaDef* contactDef = qe.FindPersonaDef(contactPersonaId);

            // Action Buttons: Track Quest + Holo-Comm / Speak to Contact
            ImGui::Spacing();
            if (isTracked) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.34f, 0.20f, 0.95f));
                ImGui::Button("Tracked on HUD [OK]", ImVec2(165.0f, 26.0f));
                ImGui::PopStyleColor();
            } else {
                if (ImGui::Button("Track Quest", ImVec2(140.0f, 26.0f))) {
                    qe.QueueTrackQuest(q->id);
                }
            }

            if (!contactPersonaId.empty()) {
                ImGui::SameLine();
                char commBtn[128];
                std::snprintf(commBtn, sizeof(commBtn), "Holo-Comm / Speak to %s",
                              contactDef ? contactDef->displayName.c_str() : "Contact");
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.25f, 0.33f, 0.95f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.37f, 0.48f, 0.98f));
                if (ImGui::Button(commBtn, ImVec2(0.0f, 26.0f))) {
                    qe.QueueOpenPersona(contactPersonaId);
                }
                ImGui::PopStyleColor(2);
            }

            ImGui::Separator();

            // Summary
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kVecWarmSand, "%s", q->summary.c_str());
            ImGui::PopTextWrapPos();
            ImGui::Spacing();

            // Active Stage & Progress Card
            if (const QuestStageDef* activeStage = (st && status == QuestStatus::Active)
                                                       ? QuestEngine::FindStageDef(*q, st->currentStage)
                                                       : nullptr)
            {
                const auto& stage = *activeStage;
                ImGui::PushStyleColor(ImGuiCol_ChildBg, kVecObsidianCard);
                ImGui::PushStyleColor(ImGuiCol_Border, kVecGold);
                ImGui::BeginChild("##active_stage_card", ImVec2(0.0f, 108.0f), ImGuiChildFlags_Borders);

                ImGui::TextColored(kVecBrightGold, "CURRENT OBJECTIVE  -  %s", stage.title.c_str());
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(kVecParchment, "%s", stage.objectiveText.c_str());
                ImGui::PopTextWrapPos();

                if (!stage.targetZoneName.empty() || contactDef) {
                    ImGui::TextColored(kVecWarmSand, "Location: %s   |   Contact: %s",
                                       stage.targetZoneName.empty() ? regionTag.c_str() : stage.targetZoneName.c_str(),
                                       contactDef ? contactDef->displayName.c_str() : "None");
                }
                if (st->progressMax > 0) {
                    if (!stage.reqItemName.empty()) {
                        ImGui::TextColored(kVecEmerald, "Progress: %d / %d %s",
                                           st->progressCount, st->progressMax, stage.reqItemName.c_str());
                    } else {
                        ImGui::TextColored(kVecEmerald, "Progress: %d / %d", st->progressCount, st->progressMax);
                    }
                }
                if (stage.windowStartHour >= 0 && stage.windowEndHour >= 0) {
                    bool inWin = qe.IsTimeInWindow(stage.windowStartHour, stage.windowEndHour);
                    ImGui::SameLine();
                    ImGui::TextColored(inWin ? kVecViolet : kVecAmber, "   |   Window %02d:00-%02d:00 (%s)",
                                       stage.windowStartHour, stage.windowEndHour, inWin ? "OPEN" : "WAIT");
                }
                if (st->stageDeadlineHour > 0.0) {
                    double remHours = st->stageDeadlineHour - qe.GetGameClockHours();
                    ImGui::TextColored(remHours < 4.0 ? kVecCrimson : kVecAmber,
                                       "Deadline Remaining: %.1f in-game hours", std::max(0.0, remHours));
                }

                ImGui::EndChild();
                ImGui::PopStyleColor(2);
                ImGui::Spacing();
            }

            // Stage Progression List
            if (!q->stages.empty()) {
                ImGui::TextColored(kVecGold, "STAGE PROGRESSION");
                int curIdx = st ? st->currentStage : -1;
                // Detect if curIdx is a higher-index alternate timeout branch so the bypassed Climax stage is NOT marked [OK]!
                int timeoutOriginIdx = -1;
                if (st && (status == QuestStatus::Active || status == QuestStatus::Failed)) {
                    for (const auto& s : q->stages) {
                        if (s.timeoutStage == curIdx) {
                            timeoutOriginIdx = s.stageIndex;
                            break;
                        }
                    }
                }
                for (const auto& s : q->stages) {
                    bool curr = (status == QuestStatus::Active && st && s.stageIndex == curIdx);
                    bool done = (status == QuestStatus::Completed);
                    if (!done && st && (status == QuestStatus::Active || status == QuestStatus::Failed)) {
                        done = (timeoutOriginIdx >= 0) ? (s.stageIndex < timeoutOriginIdx) : (s.stageIndex < curIdx);
                    }
                    const char* mark = done ? "[OK]" : (curr ? "[>]" : "[ ]");
                    ImVec4 col = done ? kVecEmerald : (curr ? kVecBrightGold : kVecMutedAsh);
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(col, "  %s  %s: %s", mark, s.title.c_str(), s.objectiveText.c_str());
                    ImGui::PopTextWrapPos();
                }
                ImGui::Spacing();
            }

            // Reward Choices Preview / Claimed Reward
            if (!q->rewardChoices.empty()) {
                ImGui::TextColored(kVecGold, "REWARD CHOICES PREVIEW");
                if (st && st->rewardClaimed && !st->chosenRewardTitle.empty()) {
                    ImGui::TextColored(kVecEmerald, "  [CLAIMED]  %s", st->chosenRewardTitle.c_str());
                } else {
                    for (const auto& rc : q->rewardChoices) {
                        const ImVec4 rCol = RewardKindColor(rc.kind);
                        std::string details = BuildRewardDetailsText(rc);
                        ImGui::TextColored(rCol, "  [%s]", RewardKindTag(rc.kind));
                        ImGui::SameLine(0.0f, 6.0f);
                        ImGui::TextColored(kVecBrightGold, "%s", rc.title.c_str());
                        if (!details.empty()) {
                            ImGui::SameLine(0.0f, 6.0f);
                            ImGui::TextColored(kVecEmerald, "(%s)", details.c_str());
                        }
                        if (!rc.description.empty()) {
                            ImGui::Indent(16.0f);
                            ImGui::PushTextWrapPos(0.0f);
                            ImGui::TextColored(kVecMutedAsh, "%s", rc.description.c_str());
                            ImGui::PopTextWrapPos();
                            ImGui::Unindent(16.0f);
                        }
                    }
                }
                ImGui::Spacing();
            }

            // Journal Decision History
            if (st && (!st->journalLog.empty() || !st->outcomeNotes.empty())) {
                ImGui::TextColored(kVecGold, "CHRONICLE DECISION LOG");
                ImGui::Separator();
                if (!st->outcomeNotes.empty()) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(kVecBrightGold, "Outcome: %s", st->outcomeNotes.c_str());
                    ImGui::PopTextWrapPos();
                }
                for (const auto& entry : st->journalLog) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(kVecWarmSand, "  - %s", entry.c_str());
                    ImGui::PopTextWrapPos();
                }
            }
        }
    }
    ImGui::EndChild();
}

void QuestUI::DrawJournalWorldStateTab(const QuestHudSnapshot& hudSnap) {
    auto& qe = GetQuestEngine();

    ImGui::BeginChild("##ws_scroll_host", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    const float availW = ImGui::GetContentRegionAvail().x;

    // ---- 1. Mass Effect Paragon (LIBERATOR) <-> Renegade (RUTHLESS) Spectrum ----
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kVecObsidianCard);
    ImGui::BeginChild("##ws_alignment_card", ImVec2(0.0f, 88.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
    {
        const int score = hudSnap.alignmentScore;
        const char* title = QuestEngine::GetAlignmentTitle(score);
        ImGui::TextColored(kVecGold, "MORAL ALIGNMENT SPECTRUM  -  ");
        ImGui::SameLine();
        ImGui::TextColored(AlignmentColorVec(score), "%s  [%s] (%+d)", title, AlignmentBadgeLabel(score), score);

        const float barW = std::max(240.0f, ImGui::GetContentRegionAvail().x - 8.0f);
        ImGui::TextColored(kVecRenegade, "RUTHLESS (-100)");
        ImGui::SameLine(std::max(150.0f, barW * 0.5f - 28.0f));
        ImGui::TextColored(kVecWarmSand, "DRIFTER");
        ImGui::SameLine(std::max(240.0f, barW - 118.0f));
        ImGui::TextColored(kVecParagon, "LIBERATOR (+100)");

        DrawSignedBarWidget("##align_bar", barW, 16.0f, score, -100, 100, kColParagonCyan, kColRenegadeFlame);
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();

    ImGui::Spacing();

    // ---- 2. All 12 Continent Factions in a Crisp 2-Column Grid ----
    const int facCount = static_cast<int>(QuestFactionId::COUNT);
    ImGui::TextColored(kVecGold, "ALL %d CONTINENT FACTIONS  (LIVE STANDING & REPUTATION)", facCount);
    if (ImGui::BeginTable("##ws_factions", 2, ImGuiTableFlags_SizingStretchSame)) {
        for (int i = 0; i < facCount; ++i) {
            const auto fac = static_cast<QuestFactionId>(i);
            const int rep  = qe.GetFactionRep(fac);
            const char* name = QuestEngine::GetFactionName(fac);
            const char* standing = QuestEngine::GetFactionStandingLabel(rep);

            ImGui::TableNextColumn();
            ImGui::PushID(i);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 6.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, kVecObsidianCard);
            ImGui::PushStyleColor(ImGuiCol_Border, rep >= 40 ? kVecEmerald
                                                 : (rep <= -40 ? kVecCrimson : kVecBronzeBorder));
            ImGui::BeginChild("##fac_card", ImVec2(0.0f, 58.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);

            ImGui::TextColored(kVecParchment, "%s", name);
            char stBuf[56];
            std::snprintf(stBuf, sizeof(stBuf), "%s (%+d)", standing, rep);
            ImVec2 stSz = ImGui::CalcTextSize(stBuf);
            SameLineRightAligned(stSz.x + 4.0f, 8.0f);
            ImGui::TextColored(FactionRepColorVec(rep), "%s", stBuf);

            const float fw = std::max(120.0f, ImGui::GetContentRegionAvail().x - 4.0f);
            ImU32 posBarCol = (rep >= 60) ? kColParagonCyan : kColEmeraldOk;
            ImU32 negBarCol = (rep <= -60) ? kColCrimsonFail : kColRenegadeFlame;
            DrawSignedBarWidget("##fbar", fw, 10.0f, rep, -100, 100, posBarCol, negBarCol);

            ImGui::EndChild();
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    ImGui::Spacing();

    // ---- 3. Bottom Split: Scheduled World Events | World-State Flags Chronicle ----
    const float halfW = std::max(200.0f, (availW - 8.0f) * 0.5f);
    const float bottomH = std::max(170.0f, ImGui::GetContentRegionAvail().y);

    ImGui::BeginChild("##ws_events", ImVec2(halfW, bottomH), ImGuiChildFlags_Borders);
    {
        ImGui::TextColored(kVecGold, "SCHEDULED WORLD EVENTS");
        ImGui::Separator();
        const auto& events = qe.GetScheduledEvents();
        if (events.empty()) {
            ImGui::TextColored(kVecMutedAsh, "No pending world events. Your choices in Chronicles will ripple forward in time.");
        } else {
            const double nowH = qe.GetGameClockHours();
            for (const auto& ev : events) {
                ImGui::TextColored(ev.fired ? kVecEmerald : kVecBrightGold, "%s", ev.title.c_str());
                ImGui::SameLine();
                if (ev.fired) {
                    ImGui::TextColored(kVecEmerald, " [TRIGGERED]");
                } else {
                    double rem = std::max(0.0, ev.triggerAtGameHour - nowH);
                    ImGui::TextColored(kVecAmber, " [In %.1fh]", rem);
                }
                if (!ev.description.empty()) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(kVecWarmSand, "  %s", ev.description.c_str());
                    ImGui::PopTextWrapPos();
                }
                ImGui::Spacing();
            }
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("##ws_flags", ImVec2(0.0f, bottomH), ImGuiChildFlags_Borders);
    {
        ImGui::TextColored(kVecGold, "WORLD-STATE FLAGS CHRONICLE");
        ImGui::Separator();
        const auto& flags = qe.GetAllWorldFlags();
        std::vector<std::pair<std::string, int>> sortedFlags;
        sortedFlags.reserve(flags.size());
        for (const auto& kv : flags) {
            if (kv.second != 0) sortedFlags.emplace_back(kv.first, kv.second);
        }
        std::sort(sortedFlags.begin(), sortedFlags.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });

        if (sortedFlags.empty()) {
            ImGui::TextColored(kVecMutedAsh, "No permanent world-state flags recorded yet.");
        } else {
            for (const auto& kv : sortedFlags) {
                std::string nice = PrettifyFlagName(kv.first);
                ImGui::TextColored(kVecParchment, "  * %s", nice.c_str());
                ImGui::SameLine();
                ImGui::TextColored(kVecParagon, " (%d)", kv.second);
            }
        }
    }
    ImGui::EndChild();

    ImGui::EndChild(); // ##ws_scroll_host
}

void QuestUI::DrawJournalSatchelTab() {
    auto& qe = GetQuestEngine();
    const auto& satchel = qe.GetSatchel();

    ImGui::TextColored(kVecGold, "CROSS-ZONE RELICS, CIPHER SHARDS, LEDGERS, SIGNETS & PROPERTY DEEDS");
    ImGui::Separator();

    if (satchel.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(kVecMutedAsh, "Your Quest Satchel is currently empty.");
        ImGui::TextColored(kVecWarmSand, "Collect rare Cross-Zone Relics, Cipher Shards, Slaver Ledgers, and Ownership Deeds through Chronicles quests.");
        return;
    }

    ImGui::BeginChild("##satchel_scroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    if (ImGui::BeginTable("##satchel_grid", 2, ImGuiTableFlags_SizingStretchSame)) {
        for (size_t i = 0; i < satchel.size(); ++i) {
            const auto& item = satchel[i];
            ImGui::TableNextColumn();
            ImGui::PushID(static_cast<int>(i));

            ImGui::PushStyleColor(ImGuiCol_ChildBg, kVecObsidianCard);
            ImGui::PushStyleColor(ImGuiCol_Border, kVecViolet);
            ImGui::BeginChild("##satchel_card", ImVec2(0.0f, 96.0f), ImGuiChildFlags_Borders);

            ImGui::TextColored(kVecBrightGold, "%s", item.name.c_str());
            if (item.quantity > 1) {
                ImGui::SameLine();
                ImGui::TextColored(kVecViolet, "  x%d", item.quantity);
            }
            if (!item.originQuest.empty()) {
                ImGui::TextColored(kVecMutedAsh, "Origin: %s", item.originQuest.c_str());
            }
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(kVecWarmSand, "%s", item.description.c_str());
            ImGui::PopTextWrapPos();

            ImGui::EndChild();
            ImGui::PopStyleColor(2);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

void QuestUI::DrawJournalRadiantTab(const QuestHudSnapshot& hudSnap) {
    auto& qe = GetQuestEngine();

    ImGui::TextColored(kVecGold, "INFINITE RADIANT CONTRACT BOARD");
    const float refreshW = 210.0f;
    SameLineRightAligned(refreshW, 16.0f);
    if (ImGui::Button("Refresh Bounty Board", ImVec2(refreshW, 25.0f))) {
        qe.QueueRefreshRadiant();
    }
    ImGui::Separator();

    std::vector<const QuestDef*> radiants;
    for (const auto& q : qe.GetAllQuests()) {
        if (q.isRadiant) radiants.push_back(&q);
    }

    if (radiants.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(kVecMutedAsh, "No contracts posted yet. Click 'Refresh Bounty Board' to generate new frontier contracts.");
        return;
    }

    ImGui::BeginChild("##radiant_list", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    for (size_t i = 0; i < radiants.size(); ++i) {
        const QuestDef* q = radiants[i];
        const ActiveQuestState* st = qe.GetQuestState(q->id);
        const QuestStatus status = st ? st->status : QuestStatus::Available;
        const bool isTracked = (hudSnap.hasTrackedQuest && hudSnap.trackedQuestId == q->id);

        ImGui::PushID(q->id.c_str());
        ImVec4 borderCol = (status == QuestStatus::Active) ? kVecBrightGold
                         : ((status == QuestStatus::Completed) ? kVecEmerald : kVecBronzeBorder);

        ImGui::PushStyleColor(ImGuiCol_ChildBg, kVecObsidianCard);
        ImGui::PushStyleColor(ImGuiCol_Border, borderCol);
        ImGui::BeginChild("##rad_card", ImVec2(0.0f, 112.0f), ImGuiChildFlags_Borders);

        ImGui::TextColored(kVecBrightGold, "%s", q->title.c_str());
        ImGui::SameLine();
        ImGui::TextColored(QuestStatusColor(status), "  [%s]", QuestStatusLabel(status));
        ImGui::SameLine();
        ImGui::TextColored(kVecWarmSand, "  |  %s  |  Tier Lv %d",
                           QuestEngine::GetFactionName(q->primaryFaction), q->recommendedLevel);

        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kVecParchment, "%s", q->summary.c_str());
        ImGui::PopTextWrapPos();

        if (!q->rewardChoices.empty()) {
            std::string preview;
            for (size_t r = 0; r < q->rewardChoices.size(); ++r) {
                if (r > 0) preview += "  OR  ";
                std::string det = BuildRewardDetailsText(q->rewardChoices[r]);
                preview += det.empty() ? q->rewardChoices[r].title : det;
            }
            ImGui::TextColored(kVecEmerald, "Rewards: %s", preview.c_str());
        }

        if (status == QuestStatus::Available) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.34f, 0.20f, 0.96f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.46f, 0.27f, 0.98f));
            if (ImGui::Button("Accept Contract", ImVec2(150.0f, 24.0f))) {
                qe.QueueAcceptRadiant(q->id);
            }
            ImGui::PopStyleColor(2);
        } else if (status == QuestStatus::Active) {
            if (!isTracked) {
                if (ImGui::Button("Track Contract", ImVec2(135.0f, 24.0f))) {
                    qe.QueueTrackQuest(q->id);
                }
                ImGui::SameLine();
            } else {
                ImGui::TextColored(kVecBrightGold, "[TRACKED]");
                ImGui::SameLine();
            }
            if (!q->giverPersonaId.empty()) {
                if (ImGui::Button("Holo-Comm Contact", ImVec2(155.0f, 24.0f))) {
                    qe.QueueOpenPersona(q->giverPersonaId);
                }
            }
        } else {
            ImGui::TextColored(QuestStatusColor(status), "Contract %s", QuestStatusLabel(status));
        }

        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopID();
    }
    ImGui::EndChild();
}

QuestUI& GetQuestUI() {
    static QuestUI inst;
    return inst;
}

} // namespace bfp

#endif // BEEPFP_HEADLESS_TEST
