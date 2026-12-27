#include "core/sigscan.h"
#include "core/log.h"
#include <windows.h>
#include <vector>
#include <cstdlib>

namespace bfp {

static uintptr_t g_gameBase = 0;

uintptr_t GetGameBase() {
    if (!g_gameBase) {
        g_gameBase = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    }
    return g_gameBase;
}

static bool GetTextSection(uintptr_t base, const uint8_t*& start, size_t& size) {
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sec[i].Name, ".text", 5) == 0) {
            start = reinterpret_cast<const uint8_t*>(base + sec[i].VirtualAddress);
            size = sec[i].Misc.VirtualSize;
            return true;
        }
    }
    return false;
}

static std::vector<int> ParsePattern(const char* pattern) {
    std::vector<int> bytes;
    const char* p = pattern;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        if (*p == '?') {
            bytes.push_back(-1);
            ++p;
            if (*p == '?') ++p;
        } else {
            char* end = nullptr;
            long v = std::strtol(p, &end, 16);
            if (end == p) break;
            bytes.push_back(static_cast<int>(v & 0xFF));
            p = end;
        }
    }
    return bytes;
}

bool VerifyTextPatternAt(uintptr_t rva, const char* pattern) {
    if (!rva || !pattern) return false;
    uintptr_t base = GetGameBase();
    const uint8_t* start = nullptr;
    size_t size = 0;
    if (!GetTextSection(base, start, size)) return false;

    auto bytes = ParsePattern(pattern);
    if (bytes.empty()) return false;

    const uint8_t* addr = reinterpret_cast<const uint8_t*>(base + rva);
    if (addr < start || (addr + bytes.size()) > (start + size)) return false;
    for (size_t j = 0; j < bytes.size(); ++j) {
        if (bytes[j] >= 0 && addr[j] != static_cast<uint8_t>(bytes[j])) return false;
    }
    return true;
}

uintptr_t ScanTextPattern(const char* pattern) {
    uintptr_t base = GetGameBase();
    const uint8_t* start = nullptr;
    size_t size = 0;
    if (!GetTextSection(base, start, size)) return 0;

    auto bytes = ParsePattern(pattern);
    if (bytes.empty() || bytes.size() > size) return 0;

    const size_t n = bytes.size();
    const size_t limit = size - n;
    for (size_t i = 0; i <= limit; ++i) {
        bool ok = true;
        for (size_t j = 0; j < n; ++j) {
            if (bytes[j] >= 0 && start[i + j] != static_cast<uint8_t>(bytes[j])) {
                ok = false;
                break;
            }
        }
        if (ok) {
            return reinterpret_cast<uintptr_t>(start + i) - base;
        }
    }
    return 0;
}

bool VerifyAndResolveRVAs(EngineRVAs& rva) {
    uintptr_t base = GetGameBase();
    LogInfo("Game base = 0x%llx", static_cast<unsigned long long>(base));

    auto tryResolve = [&](const char* name, uintptr_t& slot, const char* sig) {
        if (VerifyTextPatternAt(slot, sig)) {
            LogInfo("RVA %s verified: 0x%llx", name, (unsigned long long)slot);
            return;
        }
        uintptr_t found = ScanTextPattern(sig);
        if (found) {
            LogWarn("RVA %s resolved via sigscan: 0x%llx (default was 0x%llx)",
                    name, (unsigned long long)found, (unsigned long long)slot);
            slot = found;
        } else {
            LogWarn("RVA %s sigscan miss, keeping 1.0.68 RVA 0x%llx", name, (unsigned long long)slot);
        }
    };

    tryResolve("mainLoop",          rva.mainLoop,          "48 8B C4 56 57 41 54 48 83 EC 70 48 C7 44 24 20 FE FF FF FF 48 89 58 10");
    tryResolve("camUpdate",         rva.camUpdate,         "40 55 53 57 48 8B EC 48 81 EC 80 00 00 00 80 B9 BF 00 00 00 00 0F B6 FA 48 8B D9 74");
    tryResolve("getBoneWorldPos",   rva.getBoneWorldPos,   "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 8B 01 49 8B D8 48 8B FA 48 8B F1 FF");
    tryResolve("setDirectMove",     rva.setDirectMove,     "48 89 5C 24 08 57 48 83 EC 30 48 8B DA BA 02 00 00 00 0F 29 74 24 20 0F 28 F2 48 8B");
    tryResolve("faceDirection",     rva.faceDirection,     "48 89 5C 24 08 57 48 83 EC 20 48 8B FA 48 8B 15 ?? ?? BE 01 48 8B D9 48 8B CF FF 15");
    tryResolve("animPlayTechnique", rva.animPlayTechnique, "40 53 55 57 41 54 48 81 EC C8 00 00 00 48 C7 44");
    tryResolve("medApplyDamage",    rva.medApplyDamage,    "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 F3 41 0F 10 08 F3 0F 10 41 70");
    tryResolve("medUpdate",         rva.medUpdate,         "48 8B C4 48 89 58 20 55 56 57 48 81 EC D0 00 00 00 0F 29 70 D8 0F 29 78 C8");

    return rva.mainLoop != 0 && rva.camUpdate != 0;
}

} // namespace bfp
