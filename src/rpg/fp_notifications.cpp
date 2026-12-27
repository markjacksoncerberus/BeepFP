#include "rpg/fp_notifications.h"
#include "core/config.h"
#include "core/log.h"
#include "core/math.h"
#include "engine/kenshi_api.h"
#include "engine/ogre_bridge.h"
#include "rpg/fp_hud.h"
#include "rpg/fp_interact.h"
#include "rpg/quest_engine.h"

#include <windows.h>
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace bfp {

namespace {

// ============================================================================
// MyGUIEngine_x64.dll runtime exports (all verified against Kenshi 1.0.68)
// ============================================================================
struct MyGuiIntPoint {
    int left = 0;
    int top  = 0;
};

using FnGuiGetInstance      = void* (*)();
using FnWgtGetChildCount    = size_t (*)(void*);
using FnWgtGetChildAt       = void* (*)(void*, size_t);
using FnWgtGetName          = const MsvcString* (*)(void*);
using FnWgtGetVisible       = bool (*)(void*);
using FnWgtGetInhVisible    = bool (*)(void*);
using FnWgtGetAlpha         = float (*)(void*);
using FnEditGetCaption      = const void* (*)(void*);
using FnTextGetCaption      = const void* (*)(void*);
using FnUStrAsUTF8CStr      = const char* (*)(const void*);
using FnRectGetAbsPos       = const MyGuiIntPoint* (*)(const void*);
using FnObjGetTypeName      = const MsvcString* (*)(const void*);

struct MyGuiNotifFns {
    FnGuiGetInstance   getGui         = nullptr;
    FnWgtGetChildCount getChildCount  = nullptr;
    FnWgtGetChildAt    getChildAt     = nullptr;
    FnWgtGetName       getName        = nullptr;
    FnWgtGetVisible    getVisible     = nullptr;
    FnWgtGetInhVisible getInhVisible  = nullptr;
    FnWgtGetAlpha      getAlpha       = nullptr;
    FnEditGetCaption   editGetCaption = nullptr;
    FnTextGetCaption   textGetCaption = nullptr;
    FnUStrAsUTF8CStr   ustrAsUTF8     = nullptr;
    FnRectGetAbsPos    rectGetAbsPos  = nullptr;
};

MyGuiNotifFns   g_mg;
FPNotifications g_notifications;

constexpr double kDedupWindowSec    = 4.0;
constexpr double kDedupPruneAgeSec  = 10.0;
constexpr float  kPollIntervalSec   = 0.12f;
constexpr size_t kMaxToasts         = 4;
constexpr size_t kMaxSubtitles      = 3;
constexpr size_t kMaxReadTextBytes  = 512;

template <typename T>
void ResolveSymbol(HMODULE mod, T& out, const char* sym) {
    out = reinterpret_cast<T>(GetProcAddress(mod, sym));
    if (!out) {
        LogWarn("[NOTIF] Missing MyGUI symbol: %s", sym);
    }
}

bool SafeReadMsvcString(const MsvcString* ms, std::string& out, size_t maxLen = kMaxReadTextBytes) {
    out.clear();
    if (!IsValidPtr(ms)) return false;
    uint64_t sz  = ms->size;
    uint64_t cap = ms->capacity;
    if (sz == 0) return true;
    if (sz > 8192 || cap > 65536 || sz > cap) return false;

    const char* data = nullptr;
    if (cap >= 16) {
        if (!IsValidPtr(ms->ptr)) return false;
        data = ms->ptr;
    } else {
        data = ms->buf;
    }

    size_t copyLen = static_cast<size_t>(std::min<uint64_t>(sz, maxLen));
    out.assign(data, copyLen);
    return true;
}

std::string ToLowerAscii(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (unsigned char c : s) {
        r.push_back(static_cast<char>(std::tolower(c)));
    }
    return r;
}

bool ContainsAny(const std::string& hayLower, const char* const* needles, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (hayLower.find(needles[i]) != std::string::npos) return true;
    }
    return false;
}

int HexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

bool ParseHex6(const char* p, uint8_t& r, uint8_t& g, uint8_t& b) {
    int h[6];
    for (int i = 0; i < 6; ++i) {
        h[i] = HexVal(p[i]);
        if (h[i] < 0) return false;
    }
    r = static_cast<uint8_t>((h[0] << 4) | h[1]);
    g = static_cast<uint8_t>((h[2] << 4) | h[3]);
    b = static_cast<uint8_t>((h[4] << 4) | h[5]);
    return true;
}

uint32_t ScaleAlpha(uint32_t col, float factor) {
    float a = static_cast<float>((col >> 24) & 0xFFu) * std::clamp(factor, 0.0f, 1.0f);
    uint32_t ua = static_cast<uint32_t>(std::clamp(a, 0.0f, 255.0f));
    return (col & 0x00FFFFFFu) | (ua << 24);
}

// Wrap a single paragraph into screen-fitted lines using ImGui's active font metrics.
std::vector<std::string> WrapTextLines(const std::string& text, float maxWidthPx, size_t maxLines) {
    std::vector<std::string> lines;
    if (text.empty()) return lines;

    size_t pos = 0;
    while (pos < text.size() && lines.size() < maxLines) {
        // Respect explicit line breaks
        size_t nl = text.find('\n', pos);
        std::string para = (nl == std::string::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? text.size() : (nl + 1);

        if (para.empty()) continue;

        size_t start = 0;
        while (start < para.size() && lines.size() < maxLines) {
            while (start < para.size() && para[start] == ' ') ++start;
            if (start >= para.size()) break;

            std::string remain = para.substr(start);
            if (ImGui::CalcTextSize(remain.c_str()).x <= maxWidthPx) {
                lines.push_back(std::move(remain));
                break;
            }

            // Greedy word break
            size_t bestEnd = start;
            size_t cur = start;
            while (cur < para.size()) {
                size_t sp = para.find(' ', cur);
                size_t candEnd = (sp == std::string::npos) ? para.size() : sp;
                std::string candidate = para.substr(start, candEnd - start);
                if (ImGui::CalcTextSize(candidate.c_str()).x <= maxWidthPx) {
                    bestEnd = candEnd;
                    if (sp == std::string::npos) break;
                    cur = sp + 1;
                } else {
                    break;
                }
            }

            if (bestEnd == start) {
                // Single long token: split by character count on UTF-8 codepoint boundary
                size_t lo = 1, hi = para.size() - start;
                while (lo < hi) {
                    size_t mid = (lo + hi + 1) / 2;
                    std::string sub = para.substr(start, mid);
                    if (ImGui::CalcTextSize(sub.c_str()).x <= maxWidthPx) lo = mid;
                    else hi = mid - 1;
                }
                while (lo > 1 && (static_cast<unsigned char>(para[start + lo]) & 0xC0) == 0x80) {
                    --lo;
                }
                bestEnd = start + lo;
            }

            lines.push_back(para.substr(start, bestEnd - start));
            start = bestEnd;
        }
    }

    if (lines.size() == maxLines && (pos < text.size() || lines.back().size() > 3)) {
        // Only append "..." when text was actually truncated
        size_t totalEmitted = 0;
        for (const auto& ln : lines) totalEmitted += ln.size();
        if (totalEmitted + 2 < text.size()) {
            std::string& last = lines.back();
            if (last.size() > 3) {
                size_t cut = last.size() - 3;
                while (cut > 0 && (static_cast<unsigned char>(last[cut]) & 0xC0) == 0x80) --cut;
                last.resize(cut);
                last += "...";
            }
        }
    }
    return lines;
}

void DrawCategoryGlyph(ImDrawList* dl, NotificationCategory cat, ImVec2 center, float r, ImU32 col) {
    switch (cat) {
        case NotificationCategory::Discovery: {
            // Crisp 4-point compass diamond
            ImVec2 pts[4] = {
                {center.x, center.y - r},
                {center.x + r, center.y},
                {center.x, center.y + r},
                {center.x - r, center.y}
            };
            dl->AddConvexPolyFilled(pts, 4, col);
            break;
        }
        case NotificationCategory::Trade: {
            // Gold coin ring + center dot
            dl->AddCircle(center, r, col, 16, 1.8f);
            dl->AddCircleFilled(center, r * 0.42f, col, 12);
            break;
        }
        case NotificationCategory::Combat: {
            // Crossed blades X
            float d = r * 0.85f;
            dl->AddLine({center.x - d, center.y - d}, {center.x + d, center.y + d}, col, 2.0f);
            dl->AddLine({center.x + d, center.y - d}, {center.x - d, center.y + d}, col, 2.0f);
            break;
        }
        case NotificationCategory::Crime: {
            // Warning triangle
            ImVec2 a{center.x, center.y - r};
            ImVec2 b{center.x + r * 0.95f, center.y + r * 0.85f};
            ImVec2 c{center.x - r * 0.95f, center.y + r * 0.85f};
            dl->AddTriangle(a, b, c, col, 1.8f);
            dl->AddCircleFilled({center.x, center.y + r * 0.40f}, 1.4f, col);
            break;
        }
        case NotificationCategory::Parry: {
            // Hex/shield chevron
            ImVec2 pts[5] = {
                {center.x - r * 0.8f, center.y - r * 0.7f},
                {center.x + r * 0.8f, center.y - r * 0.7f},
                {center.x + r * 0.8f, center.y + r * 0.1f},
                {center.x,            center.y + r * 1.0f},
                {center.x - r * 0.8f, center.y + r * 0.1f}
            };
            dl->AddPolyline(pts, 5, col, 1.8f, ImDrawFlags_Closed);
            break;
        }
        case NotificationCategory::System: {
            // Diamond ring
            dl->AddCircle(center, r * 0.85f, col, 16, 1.6f);
            dl->AddCircleFilled(center, r * 0.28f, col, 8);
            break;
        }
        case NotificationCategory::XP: {
            // Double upward chevron
            float w = r * 0.85f;
            dl->AddLine({center.x - w, center.y + r * 0.15f}, {center.x, center.y - r * 0.75f}, col, 2.0f);
            dl->AddLine({center.x + w, center.y + r * 0.15f}, {center.x, center.y - r * 0.75f}, col, 2.0f);
            dl->AddLine({center.x - w * 0.75f, center.y + r * 0.80f}, {center.x, center.y + r * 0.05f}, col, 1.8f);
            dl->AddLine({center.x + w * 0.75f, center.y + r * 0.80f}, {center.x, center.y + r * 0.05f}, col, 1.8f);
            break;
        }
        case NotificationCategory::Heal: {
            // Medical plus cross
            float arm = r * 0.9f;
            dl->AddLine({center.x - arm, center.y}, {center.x + arm, center.y}, col, 2.4f);
            dl->AddLine({center.x, center.y - arm}, {center.x, center.y + arm}, col, 2.4f);
            break;
        }
    }
}

} // namespace

FPNotifications& GetFPNotifications() { return g_notifications; }

// ============================================================================
// MyGUI symbol initialization
// ============================================================================
bool FPNotifications::Init() {
    if (myguiReady_) return true;

    HMODULE mod = GetModuleHandleA("MyGUIEngine_x64.dll");
    if (!mod) {
        if (!initAttempted_) {
            initAttempted_ = true;
            LogWarn("[NOTIF] MyGUIEngine_x64.dll not loaded yet — will retry lazily");
        }
        return false;
    }

    initAttempted_ = true;
    ResolveSymbol(mod, g_mg.getGui,         "?getInstancePtr@?$Singleton@VGui@MyGUI@@@MyGUI@@SAPEAVGui@2@XZ");
    ResolveSymbol(mod, g_mg.getChildCount,  "?getChildCount@Widget@MyGUI@@QEAA_KXZ");
    ResolveSymbol(mod, g_mg.getChildAt,     "?getChildAt@Widget@MyGUI@@QEAAPEAV12@_K@Z");
    ResolveSymbol(mod, g_mg.getName,        "?getName@Widget@MyGUI@@QEBAAEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@XZ");
    ResolveSymbol(mod, g_mg.getVisible,     "?getVisible@Widget@MyGUI@@QEBA_NXZ");
    ResolveSymbol(mod, g_mg.getInhVisible,  "?getInheritedVisible@Widget@MyGUI@@QEBA_NXZ");
    ResolveSymbol(mod, g_mg.getAlpha,       "?getAlpha@Widget@MyGUI@@QEBAMXZ");
    ResolveSymbol(mod, g_mg.editGetCaption, "?getCaption@EditBox@MyGUI@@UEAAAEBVUString@2@XZ");
    ResolveSymbol(mod, g_mg.textGetCaption, "?getCaption@TextBox@MyGUI@@UEAAAEBVUString@2@XZ");
    ResolveSymbol(mod, g_mg.ustrAsUTF8,     "?asUTF8_c_str@UString@MyGUI@@QEBAPEBDXZ");
    ResolveSymbol(mod, g_mg.rectGetAbsPos,  "?getAbsolutePosition@ICroppedRectangle@MyGUI@@QEBAAEBU?$TPoint@H@types@2@XZ");

    myguiReady_ = (g_mg.getGui && g_mg.getChildCount && g_mg.getChildAt &&
                   g_mg.getName && g_mg.getVisible && g_mg.editGetCaption &&
                   g_mg.textGetCaption && g_mg.ustrAsUTF8);

    LogInfo("[NOTIF] FPNotifications MyGUI polling initialized: %s (showMessage RVA=0x%llX)",
            myguiReady_ ? "OK" : "PARTIAL",
            static_cast<unsigned long long>(GetShowMessageRVA()));
    return myguiReady_;
}

// ============================================================================
// Text sanitization & category classification
// ============================================================================
std::string FPNotifications::SanitizeMyGuiText(const char* raw, uint32_t* outColorHintRGBA) {
    if (outColorHintRGBA) *outColorHintRGBA = 0;
    if (!raw || !*raw) return {};

    size_t len = strnlen(raw, kMaxReadTextBytes);
    std::string out;
    out.reserve(len);

    bool foundColor = false;
    for (size_t i = 0; i < len; ++i) {
        char c = raw[i];
        // Strip MyGUI #RRGGBB color tags; convert "##" escape to literal '#'
        if (c == '#') {
            if (i + 1 < len && raw[i + 1] == '#') {
                out.push_back('#');
                ++i;
                continue;
            }
            if (i + 6 < len) {
                uint8_t r = 0, g = 0, b = 0;
                if (ParseHex6(raw + i + 1, r, g, b)) {
                    if (!foundColor && outColorHintRGBA) {
                        *outColorHintRGBA = IM_COL32(r, g, b, 255);
                        foundColor = true;
                    }
                    i += 6;
                    continue;
                }
            }
        }
        if (c == '\r') continue;
        if (c == '\t') c = ' ';
        // Filter non-printable ASCII control chars except '\n'
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x20 && c != '\n') continue;
        out.push_back(c);
    }

    // Trim leading & trailing whitespace/newlines
    size_t first = 0;
    while (first < out.size() && (out[first] == ' ' || out[first] == '\n')) ++first;
    size_t last = out.size();
    while (last > first && (out[last - 1] == ' ' || out[last - 1] == '\n')) --last;

    if (first >= last) return {};
    return out.substr(first, last - first);
}

NotificationCategory FPNotifications::ClassifyMessage(const std::string& text, uint32_t colorHintRGBA) {
    std::string lower = ToLowerAscii(text);

    static const char* const kCrimeKw[] = {
        "bounty", "crime", "stolen", "stealing", "trespass", "assault",
        "kidnap", "terroris", "arrest", "prison", "slave", "smuggl", "illegal",
        "wanted", "caught"
    };
    if (ContainsAny(lower, kCrimeKw, sizeof(kCrimeKw) / sizeof(kCrimeKw[0]))) {
        return NotificationCategory::Crime;
    }

    static const char* const kCombatKw[] = {
        "attack", "under attack", "severed", "amputat", "bleed", "unconscious",
        "dying", "killed", "dead", "knocked out", "crippled", "wound", "hit",
        "hostile", "ambush", "raid", "enemy", "ko!"
    };
    if (ContainsAny(lower, kCombatKw, sizeof(kCombatKw) / sizeof(kCombatKw[0]))) {
        return NotificationCategory::Combat;
    }

    static const char* const kParryKw[] = {
        "parry", "parried", "riposte", "deflect", "perfect block", "guard"
    };
    if (ContainsAny(lower, kParryKw, sizeof(kParryKw) / sizeof(kParryKw[0]))) {
        return NotificationCategory::Parry;
    }

    static const char* const kHealKw[] = {
        "heal", "first aid", "bandage", "splint", "recover", "repaired",
        "restored", "well rested", "fed"
    };
    if (ContainsAny(lower, kHealKw, sizeof(kHealKw) / sizeof(kHealKw[0]))) {
        return NotificationCategory::Heal;
    }

    static const char* const kXpKw[] = {
        "level up", "skill", "xp", "trained", "research complete", "blueprint",
        "unlocked", "masterwork", "upgraded", "crafted"
    };
    if (ContainsAny(lower, kXpKw, sizeof(kXpKw) / sizeof(kXpKw[0]))) {
        return NotificationCategory::XP;
    }

    static const char* const kTradeKw[] = {
        "cats", "bought", "sold", "purchased", "trade", "merchant", "shop",
        "price", "money", "afford", "paid", "reward", "loot", "picked up", "inventory"
    };
    if (ContainsAny(lower, kTradeKw, sizeof(kTradeKw) / sizeof(kTradeKw[0]))) {
        return NotificationCategory::Trade;
    }

    static const char* const kDiscoveryKw[] = {
        "discovered", "entering", "location", "outpost", "settlement", "ruins",
        "city", "town", "village", "waystation", "region", "territory", "faction"
    };
    if (ContainsAny(lower, kDiscoveryKw, sizeof(kDiscoveryKw) / sizeof(kDiscoveryKw[0]))) {
        return NotificationCategory::Discovery;
    }

    // Optional fallback: infer from Kenshi's native MyGUI #RRGGBB color tag if non-white
    if (colorHintRGBA != 0) {
        uint8_t r = static_cast<uint8_t>(colorHintRGBA & 0xFFu);
        uint8_t g = static_cast<uint8_t>((colorHintRGBA >> 8) & 0xFFu);
        uint8_t b = static_cast<uint8_t>((colorHintRGBA >> 16) & 0xFFu);
        if (r > 180 && g < 110 && b < 110) return NotificationCategory::Combat;
        if (g > 170 && r < 120 && b < 130) return NotificationCategory::XP;
        if (r > 190 && g > 145 && b < 110) return NotificationCategory::Discovery;
    }

    return NotificationCategory::System;
}

uint32_t FPNotifications::DefaultCategoryColor(NotificationCategory cat) {
    switch (cat) {
        case NotificationCategory::Discovery: return IM_COL32(244, 198, 86, 255);  // Warm Gold
        case NotificationCategory::Trade:     return IM_COL32(236, 184, 68, 255);  // Amber Gold
        case NotificationCategory::Combat:    return IM_COL32(242, 74, 74, 255);   // Crimson Red
        case NotificationCategory::Crime:     return IM_COL32(255, 92, 58, 255);   // Alert Red-Orange
        case NotificationCategory::Parry:     return IM_COL32(62, 232, 255, 255);  // Electric Cyan
        case NotificationCategory::System:    return IM_COL32(102, 208, 248, 255); // Ice Cyan
        case NotificationCategory::XP:        return IM_COL32(82, 228, 126, 255);  // Emerald Green
        case NotificationCategory::Heal:      return IM_COL32(94, 240, 162, 255);  // Mint Green
    }
    return IM_COL32(102, 208, 248, 255);
}

const char* FPNotifications::CategoryTag(NotificationCategory cat) {
    switch (cat) {
        case NotificationCategory::Discovery: return "DISCOVERY";
        case NotificationCategory::Trade:     return "TRADE";
        case NotificationCategory::Combat:    return "COMBAT";
        case NotificationCategory::Crime:     return "BOUNTY";
        case NotificationCategory::Parry:     return "PARRY";
        case NotificationCategory::System:    return "NOTICE";
        case NotificationCategory::XP:        return "SKILL";
        case NotificationCategory::Heal:      return "MEDICAL";
    }
    return "NOTICE";
}

// ============================================================================
// Deduplication & Queue Management
// ============================================================================
bool FPNotifications::IsDuplicateLocked(std::unordered_map<std::string, double>& table,
                                        const std::string& key, double nowSec, bool recordIfNew) {
    auto it = table.find(key);
    if (it != table.end() && (nowSec - it->second) < kDedupWindowSec) {
        return true;
    }
    if (recordIfNew) {
        table[key] = nowSec;
    }
    return false;
}

void FPNotifications::PruneDedupTablesLocked(double nowSec) {
    for (auto it = toastDedup_.begin(); it != toastDedup_.end(); ) {
        if ((nowSec - it->second) > kDedupPruneAgeSec) it = toastDedup_.erase(it);
        else ++it;
    }
    for (auto it = subtitleDedup_.begin(); it != subtitleDedup_.end(); ) {
        if ((nowSec - it->second) > kDedupPruneAgeSec) it = subtitleDedup_.erase(it);
        else ++it;
    }
}

void FPNotifications::PushToastInternal(NotificationCategory category, const std::string& cleanText,
                                        uint32_t rgba, bool queued, float durationSec) {
    if (cleanText.empty()) return;

    std::lock_guard<std::mutex> lock(mutex_);
    if (IsDuplicateLocked(toastDedup_, cleanText, elapsedSec_, true)) {
        return;
    }

    ToastItem item;
    item.category    = category;
    item.text        = cleanText;
    item.accentRGBA  = (rgba != 0) ? rgba : DefaultCategoryColor(category);
    item.ageSec      = 0.0f;
    item.durationSec = std::clamp(durationSec, 2.0f, 8.0f);
    item.queued      = queued;

    toasts_.push_front(std::move(item));
    while (toasts_.size() > kMaxToasts) {
        toasts_.pop_back();
    }
}

void FPNotifications::PushOrRefreshSubtitleInternal(const std::string& cleanText,
                                                    const std::string& speaker,
                                                    float distanceMeters,
                                                    float durationSec,
                                                    bool fromLivePoll) {
    if (cleanText.empty()) return;
    bool hasAlnum = false;
    for (unsigned char c : cleanText) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            hasAlnum = true;
            break;
        }
    }
    if (!hasAlnum) return;

    std::lock_guard<std::mutex> lock(mutex_);

    // If this exact subtitle is already active on screen, smoothly keep it alive
    // while the NPC speech bubble remains visible without re-triggering or duplicating.
    for (auto& sub : subtitles_) {
        if (sub.text == cleanText) {
            if (fromLivePoll) {
                // Keep hold steady before fade-out phase while live bubble is visible
                float holdFloor = std::min(sub.ageSec, 0.35f);
                sub.ageSec = holdFloor;
                sub.lastLiveRefreshSec = static_cast<float>(elapsedSec_);
                if (!speaker.empty() && sub.speaker.empty()) {
                    sub.speaker = speaker;
                }
                if (distanceMeters >= 0.0f) {
                    sub.distanceMeters = distanceMeters;
                }
                subtitleDedup_[cleanText] = elapsedSec_;
            }
            return;
        }
    }

    // Deduplicate repeats within 4.0 seconds
    if (IsDuplicateLocked(subtitleDedup_, cleanText, elapsedSec_, true)) {
        return;
    }

    SubtitleItem item;
    item.speaker            = speaker;
    item.text               = cleanText;
    item.distanceMeters     = distanceMeters;
    item.ageSec             = 0.0f;
    item.durationSec        = std::clamp(durationSec, 2.2f, 8.0f);
    item.lastLiveRefreshSec = static_cast<float>(elapsedSec_);

    subtitles_.push_back(std::move(item));
    while (subtitles_.size() > kMaxSubtitles) {
        subtitles_.pop_front();
    }
}

// ============================================================================
// Public Hook & Subsystem API
// ============================================================================
void FPNotifications::OnShowPlayerMessage(const char* text, bool queued) {
    if (!text || !*text) return;

    uint32_t colorHint = 0;
    std::string clean = SanitizeMyGuiText(text, &colorHint);
    if (clean.empty()) return;

    NotificationCategory cat = ClassifyMessage(clean, colorHint);
    float duration = std::clamp(3.6f + static_cast<float>(clean.size()) * 0.025f, 3.8f, 6.2f);
    PushToastInternal(cat, clean, 0, queued, duration);
}

void FPNotifications::OnShowPlayerMessage(const MsvcString* msg, bool queued) {
    std::string raw;
    if (!SafeReadMsvcString(msg, raw) || raw.empty()) return;
    OnShowPlayerMessage(raw.c_str(), queued);
}

void FPNotifications::PushToast(NotificationCategory category, const char* text, uint32_t rgba) {
    if (!text || !*text) return;
    std::string clean = SanitizeMyGuiText(text);
    if (clean.empty()) return;
    float duration = std::clamp(3.4f + static_cast<float>(clean.size()) * 0.022f, 3.6f, 5.8f);
    PushToastInternal(category, clean, rgba, false, duration);
}

void FPNotifications::PushToast(NotificationCategory category, const std::string& text, uint32_t rgba) {
    PushToast(category, text.c_str(), rgba);
}

void FPNotifications::PushSubtitle(const char* text, const char* speaker,
                                   float distanceMeters, float durationSec) {
    if (!text || !*text) return;
    std::string clean = SanitizeMyGuiText(text);
    // Ignore bare ellipses or punctuation-only placeholder bubbles ("...", ".", "-"),
    // while preserving ALL non-ASCII UTF-8 languages (Japanese/Chinese/Korean/Cyrillic)!
    bool hasAlnum = false;
    for (unsigned char c : clean) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 0x80) {
            hasAlnum = true;
            break;
        }
    }
    if (clean.empty() || !hasAlnum) return;
    std::string spk = (speaker && *speaker) ? SanitizeMyGuiText(speaker) : std::string{};
    PushOrRefreshSubtitleInternal(clean, spk, distanceMeters, durationSec, false);
}

void FPNotifications::Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    toasts_.clear();
    subtitles_.clear();
    toastDedup_.clear();
    subtitleDedup_.clear();
}

size_t FPNotifications::GetActiveToastCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return toasts_.size();
}

size_t FPNotifications::GetActiveSubtitleCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return subtitles_.size();
}

// ============================================================================
// Safe MyGUI Widget Text Reading & SpeechPanel / MessagePanel Polling
// ============================================================================
bool FPNotifications::TryReadWidgetText(void* widget, std::string& outRaw) const {
    outRaw.clear();
    if (!myguiReady_ || !IsValidPtr(widget)) return false;

    // Verify dynamic widget class via primary IObject vtable slot 0 (getTypeName)
    // before invoking EditBox::getCaption or TextBox::getCaption!
    void** vtable = *reinterpret_cast<void***>(widget);
    if (!IsValidPtr(vtable) || !IsValidPtr(vtable[0])) return false;

    auto getTypeName = reinterpret_cast<FnObjGetTypeName>(vtable[0]);
    const MsvcString* typeStr = getTypeName(widget);
    std::string typeName;
    if (!SafeReadMsvcString(typeStr, typeName, 64)) return false;

    const void* ustr = nullptr;
    if (typeName == "EditBox") {
        ustr = g_mg.editGetCaption(widget);
    } else if (typeName == "TextBox") {
        ustr = g_mg.textGetCaption(widget);
    } else {
        return false;
    }

    if (!IsValidPtr(ustr)) return false;

    const char* utf8 = g_mg.ustrAsUTF8(ustr);
    if (!IsValidPtr(utf8)) return false;

    size_t len = strnlen(utf8, kMaxReadTextBytes);
    if (len == 0) return false;
    outRaw.assign(utf8, len);
    return true;
}

bool FPNotifications::ResolveSpeakerFromScreenPos(float screenX, float screenY,
                                                  std::string& outSpeaker,
                                                  float& outDistMeters) const {
    outSpeaker.clear();
    outDistMeters = -1.0f;

    auto& kenshi = GetKenshi();
    auto& ogre   = GetOgre();
    if (!ogre.initialized) return false;

    void* ogreCam = kenshi.GetOgreCamera();
    void* player  = kenshi.GetControlledCharacter();
    if (!IsValidPtr(ogreCam) || !IsValidPtr(player)) return false;

    Mat4 vp{};
    if (!ogre.CameraGetViewProj(ogreCam, vp)) return false;

    Vec3 playerPos = kenshi.GetCharacterPosition(player);
    std::vector<void*> candidates = kenshi.GetNearbyCharacters(playerPos, 380.0f, nullptr);
    // Include player character for self-barks (e.g., "Beep!")
    candidates.push_back(player);

    float sw = lastScreenW_;
    float sh = lastScreenH_;
    if (sw < 100.0f || sh < 100.0f) return false;

    void* bestChar = nullptr;
    float bestScorePx = 260.0f; // max pixel matching radius from speech bubble to speaker head
    float bestDistUnits = 0.0f;

    for (void* ch : candidates) {
        if (!IsValidPtr(ch)) continue;
        Vec3 pos = kenshi.GetCharacterPosition(ch);
        if (!pos.IsFinite()) continue;

        // Project speaker's head/speech anchor (~1.9m above feet in Kenshi units)
        Vec3 headAnchor{pos.x, pos.y + 19.0f, pos.z};
        float px = 0.0f, py = 0.0f;
        if (!vp.ProjectPoint(headAnchor, sw, sh, px, py)) continue;

        float dx = px - screenX;
        // Speech bubble floats slightly above the character's head
        float dy = (py - 28.0f) - screenY;
        float distPx = std::sqrt(dx * dx + dy * dy);
        if (distPx < bestScorePx) {
            bestScorePx = distPx;
            bestChar = ch;
            bestDistUnits = (pos - playerPos).Length();
        }
    }

    if (!IsValidPtr(bestChar)) return false;

    const char* name = kenshi.GetCharacterName(bestChar);
    if (name && *name) {
        outSpeaker = SanitizeMyGuiText(name);
    }
    // Kenshi world scale is ~10 units per meter
    outDistMeters = (bestChar == player) ? 0.0f : (bestDistUnits * 0.1f);
    return !outSpeaker.empty();
}

void FPNotifications::PollMyGuiPanels() {
    if (!myguiReady_ && !Init()) return;
    if (!g_mg.getGui) return;

    void* gui = g_mg.getGui();
    if (!IsValidPtr(gui)) return;

    // Verified MyGUI::Gui root vector offsets (matching MyGuiBridge):
    //   gui + 0x28 = Widget** begin, gui + 0x30 = Widget** end
    void** beg = ReadField<void**>(gui, 0x28, nullptr);
    void** end = ReadField<void**>(gui, 0x30, nullptr);
    if (!IsValidPtr(beg) || !IsValidPtr(end) || end < beg || (end - beg) > 4096) {
        return;
    }

    size_t rootCount = static_cast<size_t>(end - beg);
    std::vector<PolledSpeech> liveSpeeches;
    std::string liveMessageBanner;
    uint32_t    liveMessageColor = 0;
    std::string liveBiomeBanner;

    auto walk = [&](auto&& self, void* w, int depth, void* rootPanel,
                    bool inSpeechTree, bool inMessageTree, bool inBiomeTree) -> void {
        if (!IsValidPtr(w) || depth > 4) return;
        if (!g_mg.getVisible(w)) return;
        if (g_mg.getInhVisible && !g_mg.getInhVisible(w)) return;
        if (g_mg.getAlpha && g_mg.getAlpha(w) <= 0.04f) return;

        const MsvcString* nm = g_mg.getName(w);
        std::string name;
        SafeReadMsvcString(nm, name, 128);

        bool isSpeech  = inSpeechTree  || (name.find("SpeechText") != std::string::npos)
                                       || (name.find("SpeechPanel") != std::string::npos);
        bool isMessage = inMessageTree || (name.find("MessageTextBox") != std::string::npos)
                                       || (name.find("MessagePanel") != std::string::npos);
        bool isBiome   = inBiomeTree   || (name.find("BiomeText") != std::string::npos);

        if (isSpeech && (name.find("SpeechText") != std::string::npos || depth >= 1)) {
            std::string raw;
            if (TryReadWidgetText(w, raw)) {
                std::string clean = SanitizeMyGuiText(raw.c_str());
                if (!clean.empty()) {
                    PolledSpeech ps;
                    ps.text = std::move(clean);

                    // Match speech bubble screen position to nearest NPC speaker
                    if (g_mg.rectGetAbsPos && IsValidPtr(rootPanel)) {
                        // ICroppedRectangle base subobject is at Widget + 0x08 (verified!)
                        const void* rectObj = reinterpret_cast<const uint8_t*>(rootPanel) + 0x08;
                        const MyGuiIntPoint* pt = g_mg.rectGetAbsPos(rectObj);
                        if (IsValidPtr(pt)) {
                            // Kenshi_SpeechPanel.layout width is 0.234375 * screenW
                            float centerX = static_cast<float>(pt->left) + lastScreenW_ * 0.117f;
                            float centerY = static_cast<float>(pt->top)  + lastScreenH_ * 0.011f;
                            ResolveSpeakerFromScreenPos(centerX, centerY, ps.speaker, ps.distanceMeters);
                        }
                    }
                    liveSpeeches.push_back(std::move(ps));
                }
            }
        } else if (isMessage && name.find("MessageTextBox") != std::string::npos) {
            std::string raw;
            if (TryReadWidgetText(w, raw)) {
                uint32_t hint = 0;
                std::string clean = SanitizeMyGuiText(raw.c_str(), &hint);
                if (!clean.empty()) {
                    liveMessageBanner = std::move(clean);
                    liveMessageColor  = hint;
                }
            }
        } else if (isBiome) {
            std::string raw;
            if (TryReadWidgetText(w, raw)) {
                std::string clean = SanitizeMyGuiText(raw.c_str());
                if (!clean.empty()) {
                    liveBiomeBanner = std::move(clean);
                }
            }
        }

        size_t nKids = g_mg.getChildCount(w);
        if (nKids == 0 || nKids > 256) return;
        for (size_t i = 0; i < nKids; ++i) {
            void* child = g_mg.getChildAt(w, i);
            self(self, child, depth + 1, rootPanel, isSpeech, isMessage, isBiome);
        }
    };

    for (size_t i = 0; i < rootCount; ++i) {
        void* root = beg[i];
        if (!IsValidPtr(root)) continue;
        walk(walk, root, 0, root, false, false, false);
    }

    // Emit polled speech bubbles as cinematic bottom-center RPG subtitles
    for (const auto& ps : liveSpeeches) {
        float dur = std::clamp(3.6f + static_cast<float>(ps.text.size()) * 0.032f, 3.8f, 6.5f);
        PushOrRefreshSubtitleInternal(ps.text, ps.speaker, ps.distanceMeters, dur, true);
    }

    // Fallback toast capture from MessageTextBox (deduplicated against hook within 4s)
    if (!liveMessageBanner.empty()) {
        NotificationCategory cat = ClassifyMessage(liveMessageBanner, liveMessageColor);
        float dur = std::clamp(3.6f + static_cast<float>(liveMessageBanner.size()) * 0.025f, 3.8f, 6.2f);
        PushToastInternal(cat, liveMessageBanner, 0, false, dur);
    }

    // Biome entry banner -> Gold Discovery toast
    if (!liveBiomeBanner.empty()) {
        PushToastInternal(NotificationCategory::Discovery, liveBiomeBanner, 0, false, 4.6f);
    }
}

// ============================================================================
// Per-frame Update (called on game thread)
// ============================================================================
void FPNotifications::Update(float dt) {
    float clampedDt = std::isfinite(dt) ? std::clamp(dt, 0.0f, 0.1f) : 0.0f;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        elapsedSec_ += static_cast<double>(clampedDt);
    }

    // Throttled MyGUI poll (~8 Hz) for SpeechPanel / MessageTextBox / BiomeTextPanel
    pollAccumSec_ += clampedDt;
    if (pollAccumSec_ >= kPollIntervalSec) {
        pollAccumSec_ = 0.0f;
        PollMyGuiPanels();
    }

    std::lock_guard<std::mutex> lock(mutex_);

    for (auto it = toasts_.begin(); it != toasts_.end(); ) {
        it->ageSec += clampedDt;
        if (it->ageSec >= it->durationSec) {
            it = toasts_.erase(it);
        } else {
            ++it;
        }
    }

    for (auto it = subtitles_.begin(); it != subtitles_.end(); ) {
        it->ageSec += clampedDt;
        if (it->ageSec >= it->durationSec) {
            it = subtitles_.erase(it);
        } else {
            ++it;
        }
    }

    PruneDedupTablesLocked(elapsedSec_);
}

// ============================================================================
// D3D11 ImGui Overlay Renderer
// ============================================================================
void FPNotifications::DrawOverlay(float screenW, float screenH) {
    if (screenW < 64.0f || screenH < 64.0f) return;
    if (!ImGui::GetCurrentContext()) return;

    lastScreenW_ = screenW;
    lastScreenH_ = screenH;

    // Take lightweight lock-free snapshot
    std::vector<ToastItem>    toastsSnap;
    std::vector<SubtitleItem> subsSnap;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (toasts_.empty() && subtitles_.empty()) return;
        toastsSnap.assign(toasts_.begin(), toasts_.end());
        subsSnap.assign(subtitles_.begin(), subtitles_.end());
    }

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (!dl) return;

    const float cx = screenW * 0.5f;

    // ------------------------------------------------------------------------
    // 1. TOP-CENTER SLEEK RPG NOTIFICATION TOASTS
    // ------------------------------------------------------------------------
    if (!toastsSnap.empty()) {
        const float maxCardW = std::min(560.0f, screenW * 0.46f);
        const float padX     = 14.0f;
        const float padY     = 8.0f;
        const float accentW  = 4.0f;
        const float glyphCol = 22.0f;
        const float lineH    = ImGui::GetTextLineHeight();
        float curY = 68.0f;

        for (const auto& t : toastsSnap) {
            constexpr float kInSec  = 0.22f;
            constexpr float kOutSec = 0.65f;

            float inT = std::clamp(t.ageSec / kInSec, 0.0f, 1.0f);
            float easeIn = 1.0f - (1.0f - inT) * (1.0f - inT) * (1.0f - inT); // easeOutCubic

            float rem = t.durationSec - t.ageSec;
            float fadeOut = std::clamp(rem / kOutSec, 0.0f, 1.0f);
            float alpha = easeIn * fadeOut;
            if (alpha <= 0.01f) continue;

            const char* tag = CategoryTag(t.category);
            std::string prefix = std::string(tag) + "  |  ";
            float prefixW = ImGui::CalcTextSize(prefix.c_str()).x;

            float availTextW = std::max(140.0f, maxCardW - accentW - glyphCol - padX * 2.0f);
            std::vector<std::string> lines = WrapTextLines(t.text, availTextW - prefixW * 0.25f, 3);
            if (lines.empty()) continue;

            float widestLine = 0.0f;
            for (size_t li = 0; li < lines.size(); ++li) {
                float lw = ImGui::CalcTextSize(lines[li].c_str()).x;
                if (li == 0) lw += prefixW;
                if (lw > widestLine) widestLine = lw;
            }

            float cardW = std::clamp(accentW + glyphCol + padX * 2.0f + widestLine, 210.0f, maxCardW);
            float cardH = padY * 2.0f + static_cast<float>(lines.size()) * (lineH + 2.0f) - 2.0f;

            float slideOffsetY = (1.0f - easeIn) * -14.0f;
            float bx0 = std::floor(cx - cardW * 0.5f);
            float by0 = std::floor(curY + slideOffsetY);
            float bx1 = bx0 + cardW;
            float by1 = by0 + cardH;

            ImU32 accentCol  = ScaleAlpha(t.accentRGBA, alpha);
            ImU32 bgCol      = ScaleAlpha(IM_COL32(10, 12, 18, 212), alpha);
            ImU32 borderCol  = ScaleAlpha(IM_COL32(255, 255, 255, 38), alpha);
            ImU32 accentGlow = ScaleAlpha(t.accentRGBA, alpha * 0.16f);
            ImU32 shadowCol  = ScaleAlpha(IM_COL32(0, 0, 0, 195), alpha);
            ImU32 textCol    = ScaleAlpha(IM_COL32(244, 246, 250, 255), alpha);

            // Soft drop shadow + translucent obsidian body
            dl->AddRectFilled({bx0 + 2.0f, by0 + 3.0f}, {bx1 + 2.0f, by1 + 3.0f},
                              ScaleAlpha(IM_COL32(0, 0, 0, 110), alpha), 6.0f);
            dl->AddRectFilled({bx0, by0}, {bx1, by1}, bgCol, 5.0f);

            // Subtle left-side category tint wash
            dl->AddRectFilledMultiColor(
                {bx0 + accentW, by0 + 1.0f}, {bx0 + std::min(cardW * 0.45f, 140.0f), by1 - 1.0f},
                accentGlow, IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), accentGlow);

            // Outer rim + crisp left accent bar
            dl->AddRect({bx0, by0}, {bx1, by1}, borderCol, 5.0f, 1.0f);
            dl->AddRectFilled({bx0, by0}, {bx0 + accentW, by1}, accentCol, 5.0f, ImDrawFlags_RoundLeft);

            // Vector category glyph
            ImVec2 glyphCenter{bx0 + accentW + padX * 0.85f + 4.0f, by0 + cardH * 0.5f};
            DrawCategoryGlyph(dl, t.category, glyphCenter, 5.2f, accentCol);

            // Text lines (tag in accent color + crisp white message)
            float tx = bx0 + accentW + glyphCol + padX * 0.8f;
            float ty = by0 + padY;
            for (size_t li = 0; li < lines.size(); ++li) {
                float lx = tx;
                if (li == 0) {
                    dl->AddText({lx + 1.0f, ty + 1.0f}, shadowCol, prefix.c_str());
                    dl->AddText({lx, ty}, accentCol, prefix.c_str());
                    lx += prefixW;
                }
                dl->AddText({lx + 1.0f, ty + 1.0f}, shadowCol, lines[li].c_str());
                dl->AddText({lx, ty}, textCol, lines[li].c_str());
                ty += lineH + 2.0f;
            }

            curY += cardH + 7.0f;
        }
    }

    // ------------------------------------------------------------------------
    // 2. BOTTOM-CENTER CINEMATIC NPC SUBTITLES
    // ------------------------------------------------------------------------
    const bool dialogueOpen = GetFPInteract().IsInDialogue() || GetQuestEngine().IsDialogueOpen();
    if (!subsSnap.empty() && !dialogueOpen) {
        const auto& cfg = GetConfig();
        // Never overlap Kenshi's minimal bottom Stats / Health / Squad HUD (or 2-row custom Squad Bar)!
        const size_t squadCount = GetFPHud().GetSnapshot().squad.size();
        const float bottomClearance = cfg.hideAllVanillaHud
            ? ((squadCount > 8) ? 116.0f : 78.0f)
            : 190.0f;
        const float maxPillW        = std::min(720.0f, screenW * 0.62f);
        const float padX            = 16.0f;
        const float padY            = 7.0f;
        const float lineH           = ImGui::GetTextLineHeight();

        // Stack upward from bottomClearance (newest subtitle closest to bottom)
        float curBottomY = screenH - bottomClearance;

        for (auto it = subsSnap.rbegin(); it != subsSnap.rend(); ++it) {
            const auto& s = *it;
            constexpr float kInSec  = 0.18f;
            constexpr float kOutSec = 0.60f;

            float fadeIn  = std::clamp(s.ageSec / kInSec, 0.0f, 1.0f);
            float fadeOut = std::clamp((s.durationSec - s.ageSec) / kOutSec, 0.0f, 1.0f);

            // Smooth spatial distance attenuation (full clarity <= 12m, gentle fade out to 38m)
            float distFade = 1.0f;
            if (s.distanceMeters > 12.0f) {
                float t = std::clamp((s.distanceMeters - 12.0f) / 26.0f, 0.0f, 1.0f);
                distFade = 1.0f - t * 0.55f;
            }

            float alpha = fadeIn * fadeOut * distFade;
            if (alpha <= 0.01f) continue;

            // Build optional speaker header ("Beep: " or "Shopkeeper (4m): ")
            std::string speakerTag;
            if (!s.speaker.empty()) {
                if (s.distanceMeters >= 1.0f) {
                    char buf[96];
                    std::snprintf(buf, sizeof(buf), "%s (%.0fm): ", s.speaker.c_str(), s.distanceMeters);
                    speakerTag = buf;
                } else {
                    speakerTag = s.speaker + ": ";
                }
            }

            float speakerW = speakerTag.empty() ? 0.0f : ImGui::CalcTextSize(speakerTag.c_str()).x;
            float availW   = std::max(180.0f, maxPillW - padX * 2.0f);

            std::vector<std::string> lines = WrapTextLines(s.text, availW - std::min(speakerW, availW * 0.35f), 2);
            if (lines.empty()) continue;

            float widest = 0.0f;
            for (size_t li = 0; li < lines.size(); ++li) {
                float lw = ImGui::CalcTextSize(lines[li].c_str()).x;
                if (li == 0) lw += speakerW;
                if (lw > widest) widest = lw;
            }

            float pillW = std::clamp(widest + padX * 2.0f, 120.0f, maxPillW);
            float pillH = padY * 2.0f + static_cast<float>(lines.size()) * (lineH + 2.0f) - 2.0f;

            float px0 = std::floor(cx - pillW * 0.5f);
            float py1 = std::floor(curBottomY);
            float py0 = py1 - pillH;
            float px1 = px0 + pillW;

            ImU32 pillBg     = ScaleAlpha(IM_COL32(8, 10, 14, 198), alpha);
            ImU32 pillBorder = ScaleAlpha(IM_COL32(232, 205, 145, 52), alpha);
            ImU32 shadowCol  = ScaleAlpha(IM_COL32(0, 0, 0, 220), alpha);
            ImU32 speakerCol = ScaleAlpha(IM_COL32(244, 206, 110, 255), alpha);
            ImU32 bodyCol    = ScaleAlpha(IM_COL32(246, 244, 236, 255), alpha);

            dl->AddRectFilled({px0, py0}, {px1, py1}, pillBg, 8.0f);
            dl->AddRect({px0, py0}, {px1, py1}, pillBorder, 8.0f, 1.0f);

            float ty = py0 + padY;
            for (size_t li = 0; li < lines.size(); ++li) {
                float lineW = ImGui::CalcTextSize(lines[li].c_str()).x + (li == 0 ? speakerW : 0.0f);
                float lx = std::floor(cx - lineW * 0.5f);
                if (li == 0 && !speakerTag.empty()) {
                    dl->AddText({lx + 1.0f, ty + 1.0f}, shadowCol, speakerTag.c_str());
                    dl->AddText({lx, ty}, speakerCol, speakerTag.c_str());
                    lx += speakerW;
                }
                dl->AddText({lx + 1.0f, ty + 1.0f}, shadowCol, lines[li].c_str());
                dl->AddText({lx, ty}, bodyCol, lines[li].c_str());
                ty += lineH + 2.0f;
            }

            curBottomY = py0 - 6.0f;
        }
    }
}

} // namespace bfp
