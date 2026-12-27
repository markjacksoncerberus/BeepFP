#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"

find_kenshi_dir() {
    if [ -n "${KENSHI_DIR:-}" ] && [ -f "$KENSHI_DIR/kenshi_x64.exe" ]; then
        echo "$KENSHI_DIR"
        return 0
    fi
    local candidates=(
        "$HOME/.local/share/Steam/steamapps/common/Kenshi"
        "$HOME/.steam/steam/steamapps/common/Kenshi"
        "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/common/Kenshi"
    )
    # Also scan Steam libraryfolders.vdf for custom drives / SD cards (e.g. Steam Deck)
    for vdf in \
        "$HOME/.local/share/Steam/steamapps/libraryfolders.vdf" \
        "$HOME/.steam/steam/steamapps/libraryfolders.vdf" \
        "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/libraryfolders.vdf"; do
        if [ -f "$vdf" ]; then
            while IFS= read -r lib; do
                candidates+=("$lib/steamapps/common/Kenshi")
            done < <(grep -oE '"path"[[:space:]]+"[^"]+"' "$vdf" | sed -E 's/"path"[[:space:]]+"([^"]+)"/\1/')
        fi
    done
    for c in "${candidates[@]}"; do
        if [ -f "$c/kenshi_x64.exe" ]; then
            echo "$c"
            return 0
        fi
    done
    return 1
}

KENSHI_DIR="$(find_kenshi_dir || true)"
if [ -z "$KENSHI_DIR" ]; then
    echo "ERROR: Could not find Kenshi (kenshi_x64.exe)."
    echo "Run with: KENSHI_DIR='/path/to/Kenshi' $0"
    exit 1
fi

CFG="$KENSHI_DIR/Plugins_x64.cfg"
SHADER_DST="$KENSHI_DIR/data/materials/deferred/character.hlsl"

if [ "${1:-}" = "--uninstall" ]; then
    rm -f "$KENSHI_DIR/BeepFP_x64.dll"
    if [ -f "$CFG.beepfp.bak" ]; then
        cp -f "$CFG.beepfp.bak" "$CFG"
        echo "Restored $CFG from backup."
    elif [ -f "$CFG" ]; then
        sed -i '/Plugin=BeepFP_x64/d' "$CFG"
        echo "Removed Plugin=BeepFP_x64 from $CFG."
    fi
    if [ -f "$SHADER_DST.beepfp.bak" ]; then
        cp -f "$SHADER_DST.beepfp.bak" "$SHADER_DST"
        echo "Restored original character.hlsl from backup."
    fi
    echo "Uninstalled BeepFP_x64 cleanly."
    exit 0
fi

# Support both pre-built release bundles (BeepFP_x64.dll next to deploy.sh) and source builds (build/BeepFP_x64.dll)
if [ -f "$ROOT/BeepFP_x64.dll" ]; then
    DLL="$ROOT/BeepFP_x64.dll"
elif [ -f "$ROOT/build/BeepFP_x64.dll" ]; then
    DLL="$ROOT/build/BeepFP_x64.dll"
elif [ -x "$ROOT/build.sh" ]; then
    echo "DLL not found, building from source first..."
    "$ROOT/build.sh"
    DLL="$ROOT/build/BeepFP_x64.dll"
else
    echo "ERROR: BeepFP_x64.dll not found next to deploy.sh."
    exit 1
fi

cp -f "$DLL" "$KENSHI_DIR/BeepFP_x64.dll"

if [ ! -f "$CFG.beepfp.bak" ] && [ -f "$CFG" ]; then
    cp -f "$CFG" "$CFG.beepfp.bak"
fi

if ! grep -q "Plugin=BeepFP_x64" "$CFG" 2>/dev/null; then
    printf '\r\nPlugin=BeepFP_x64\r\n' >> "$CFG"
    echo "Added Plugin=BeepFP_x64 to $CFG"
else
    echo "Plugin=BeepFP_x64 already registered in $CFG"
fi

if [ -f "$SHADER_DST" ]; then
    if [ ! -f "$SHADER_DST.beepfp.bak" ]; then
        cp -f "$SHADER_DST" "$SHADER_DST.beepfp.bak"
    fi
    python3 - "$SHADER_DST.beepfp.bak" "$SHADER_DST" <<'PY'
import sys
src_path, dst_path = sys.argv[1], sys.argv[2]
text = open(src_path, "r", encoding="utf-8", errors="ignore").read()
marker = "clip( -wet.z );"
snippet = (
    "\n\n     // BeepFP: ultra-close eye-socket clip ONLY (< 1.6 units).\n"
    "     // The player's own head/neck/hair/beard/helmet are already hidden per-character via pre-skinning\n"
    "     // bone collapse + AppearanceHuman hide in fp_viewmodel.cpp, so we NEVER clip NPC faces at melee range!\n"
    "     float bfpCamDist = length( worldPos.xyz - cameraPos );\n"
    "     if ( bfpCamDist < 1.6 ) clip( -1 );"
)
if "bfpCamDist" not in text and marker in text:
    patched = text.replace(marker, marker + snippet, 1)
    open(dst_path, "w", encoding="utf-8", newline="").write(patched)
    print(f"Patched FP eye-socket clip into {dst_path} (original backed up)")
else:
    print(f"Shader already patched or marker absent: {dst_path}")
PY
fi

echo ""
echo "Installed BeepFP_x64.dll -> $KENSHI_DIR/BeepFP_x64.dll"
echo "Launch Kenshi and press Right Alt to toggle First-Person Mode! (F10 for settings)"
echo "Run '$0 --uninstall' anytime to cleanly revert."
