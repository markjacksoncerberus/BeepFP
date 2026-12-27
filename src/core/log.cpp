#include "core/log.h"
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <mutex>

namespace bfp {

static FILE* g_logFile = nullptr;
static std::mutex g_logMutex;
static ULONGLONG g_startTick = 0;
static std::atomic<bool> g_logActive{false};

void LogInit(const char* path) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile) return;
    g_startTick = GetTickCount64();
    g_logFile = std::fopen(path, "w");
    if (g_logFile) {
        std::fprintf(g_logFile, "=== BeepFP First-Person & Limb Combat Plugin ===\n");
        std::fflush(g_logFile);
        g_logActive.store(true, std::memory_order_release);
    }
}

void LogShutdown() {
    g_logActive.store(false, std::memory_order_release);
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile) {
        std::fprintf(g_logFile, "=== BeepFP Shutdown ===\n");
        std::fflush(g_logFile);
        std::fclose(g_logFile);
        g_logFile = nullptr;
    }
}

static void LogV(const char* level, const char* fmt, va_list ap) {
    if (!g_logActive.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (!g_logActive.load(std::memory_order_acquire) || !g_logFile) return;
    double elapsed = (GetTickCount64() - g_startTick) / 1000.0;
    std::fprintf(g_logFile, "[%8.3f][%s] ", elapsed, level);
    std::vfprintf(g_logFile, fmt, ap);
    std::fprintf(g_logFile, "\n");
    std::fflush(g_logFile);
}

void LogInfo(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    LogV("INFO", fmt, ap);
    va_end(ap);
}

void LogWarn(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    LogV("WARN", fmt, ap);
    va_end(ap);
}

void LogError(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    LogV("ERR ", fmt, ap);
    va_end(ap);
}

} // namespace bfp
