#pragma once
#include <cstdarg>

namespace bfp {

void LogInit(const char* path);
void LogShutdown();
void LogInfo(const char* fmt, ...);
void LogWarn(const char* fmt, ...);
void LogError(const char* fmt, ...);

} // namespace bfp
