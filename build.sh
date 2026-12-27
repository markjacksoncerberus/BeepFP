#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"

if [ -n "${LLVM_MINGW_BIN:-}" ] && [ -x "$LLVM_MINGW_BIN/x86_64-w64-mingw32-clang++" ]; then
    TOOLCHAIN="$LLVM_MINGW_BIN"
elif [ -x "$ROOT/.toolchain/llvm-mingw/bin/x86_64-w64-mingw32-clang++" ]; then
    TOOLCHAIN="$ROOT/.toolchain/llvm-mingw/bin"
elif command -v x86_64-w64-mingw32-clang++ >/dev/null 2>&1; then
    TOOLCHAIN="$(dirname "$(command -v x86_64-w64-mingw32-clang++)")"
else
    echo "ERROR: llvm-mingw (x86_64-w64-mingw32-clang++) not found."
    echo "Install llvm-mingw into '$ROOT/.toolchain/llvm-mingw' or set LLVM_MINGW_BIN."
    exit 1
fi

mkdir -p "$ROOT/build"
cmake -S "$ROOT" -B "$ROOT/build" -G Ninja \
    -DCMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_SYSTEM_PROCESSOR=AMD64 \
    -DCMAKE_C_COMPILER="$TOOLCHAIN/x86_64-w64-mingw32-clang" \
    -DCMAKE_CXX_COMPILER="$TOOLCHAIN/x86_64-w64-mingw32-clang++" \
    -DCMAKE_RC_COMPILER="$TOOLCHAIN/x86_64-w64-mingw32-windres" \
    -DCMAKE_BUILD_TYPE=Release

cmake --build "$ROOT/build" -j "$(nproc)"
echo ""
echo "Built: $ROOT/build/BeepFP_x64.dll"
"$TOOLCHAIN/llvm-objdump" -p "$ROOT/build/BeepFP_x64.dll" | grep -A 12 "Export Table" || true
