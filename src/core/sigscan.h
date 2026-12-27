#pragma once
#include <cstdint>
#include "engine/offsets.h"

namespace bfp {

uintptr_t GetGameBase();
bool VerifyTextPatternAt(uintptr_t rva, const char* pattern);
uintptr_t ScanTextPattern(const char* pattern);
bool VerifyAndResolveRVAs(EngineRVAs& outRvas);

} // namespace bfp
