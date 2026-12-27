#!/usr/bin/env bash
set -euo pipefail

# BeepFP Fast Dev Loop:
#   1. Closes any running Kenshi cleanly
#   2. Incremental rebuild + deploy (~1.5s)
#   3. Bypasses Steam Play & Kenshi Launcher GUI completely via direct Proton launch
#   4. Skips intro splash screens (0.0s) & auto-loads dedicated dev save straight into First Person!
#
# Usage:
#   ./dev.sh                  # Build, deploy, launch straight into BeepFP_DevRoom in First Person
#   ./dev.sh --no-build       # Skip build/deploy, just relaunch straight into BeepFP_DevRoom
#   ./dev.sh --save MySave    # Auto-load a specific save name (under AppData/Local/kenshi/save/)
#   ./dev.sh --no-fp          # Auto-load save but start in 3rd person
#   ./dev.sh --menu           # Fast-boot to Main Menu without auto-loading a save

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
STEAM_ROOT="${STEAM_ROOT:-$HOME/.local/share/Steam}"
KENSHI_DIR="$STEAM_ROOT/steamapps/common/Kenshi"
COMPAT_DATA="$STEAM_ROOT/steamapps/compatdata/233860"
SAVE_DIR="$COMPAT_DATA/pfx/drive_c/users/steamuser/AppData/Local/kenshi/save"
PROTON_BIN="$STEAM_ROOT/steamapps/common/Proton - Experimental/proton"

DO_BUILD=1
SAVE_NAME="BeepFP_DevRoom"
AUTO_FP=1
DO_AUTOLOAD=1

while [[ $# -gt 0 ]]; do
    case "$1" in
        --no-build) DO_BUILD=0; shift ;;
        --save)     SAVE_NAME="$2"; shift 2 ;;
        --no-fp)    AUTO_FP=0; shift ;;
        --menu)     DO_AUTOLOAD=0; shift ;;
        -h|--help)
            sed -n '3,16p' "$0"
            exit 0
            ;;
        *) echo "Unknown arg: $1"; exit 1 ;;
    esac
done

# 1. Stop any running Kenshi instance cleanly
python3 - <<'PY'
import os, signal, time
killed = []
for pid in os.listdir("/proc"):
    if not pid.isdigit(): continue
    try:
        cmd = open(f"/proc/{pid}/cmdline", "rb").read().decode("utf-8", "ignore")
        if "kenshi_x64.exe" in cmd and "python" not in cmd:
            os.kill(int(pid), signal.SIGTERM)
            killed.append(int(pid))
    except Exception:
        pass
if killed:
    time.sleep(0.8)
    for p in killed:
        try: os.kill(p, signal.SIGKILL)
        except Exception: pass
    print(f"[dev] Closed previous Kenshi PID(s): {killed}")
PY

# 2. Incremental build & deploy
if [[ "$DO_BUILD" -eq 1 ]]; then
    "$SCRIPT_DIR/build.sh"
    "$SCRIPT_DIR/deploy.sh"
fi

# 3. Arm one-shot dev auto-load if requested & save exists
rm -f "$KENSHI_DIR/BeepFP_autoload.txt" "$KENSHI_DIR/BeepFP_cmd.txt"
if [[ "$DO_AUTOLOAD" -eq 1 ]]; then
    if [[ -d "$SAVE_DIR/$SAVE_NAME" ]]; then
        echo "$SAVE_NAME $AUTO_FP" > "$KENSHI_DIR/BeepFP_autoload.txt"
        echo "[dev] Armed instant autoload -> save='$SAVE_NAME' (autoFP=$AUTO_FP)"
    elif [[ -d "$SAVE_DIR/quicksave" ]]; then
        echo "quicksave $AUTO_FP" > "$KENSHI_DIR/BeepFP_autoload.txt"
        echo "[dev] Save '$SAVE_NAME' not found yet; falling back to 'quicksave' (save as '$SAVE_NAME' in-game to pin a dev save!)"
    else
        echo "[dev] No '$SAVE_NAME' save found yet at $SAVE_DIR/$SAVE_NAME — booting fast to Main Menu."
        echo "[dev] Save once in-game as '$SAVE_NAME' (or F5 quicksave) to enable instant auto-load!"
    fi
fi

# 4. Direct Proton launch (skips Steam UI & Kenshi Launcher popup!)
if [[ ! -x "$PROTON_BIN" ]]; then
    echo "[dev] Proton not found at $PROTON_BIN — falling back to Steam launch"
    DISPLAY="${DISPLAY:-:1}" steam steam://rungameid/233860 >/dev/null 2>&1 &
    exit 0
fi

echo "[dev] Launching kenshi_x64.exe directly via Proton Experimental..."
cd "$KENSHI_DIR"
export DISPLAY="${DISPLAY:-:1}"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$STEAM_ROOT"
export STEAM_COMPAT_DATA_PATH="$COMPAT_DATA"
export SteamAppId=233860
export SteamGameId=233860
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-}"

nohup "$PROTON_BIN" run "$KENSHI_DIR/kenshi_x64.exe" >/tmp/beepfp_kenshi_stdout.log 2>&1 &
KENSHI_PID=$!
echo "[dev] Kenshi launched (PID $KENSHI_PID) — auto-clicking Kenshi Launcher dialog..."

# 5. Auto-click the 488x575 Kenshi Launcher "Launch" button as soon as it appears (zero manual clicks!)
python3 - <<'PY'
import ctypes, os, re, subprocess, time
x11 = ctypes.CDLL("libX11.so.6")
xtst = ctypes.CDLL("libXtst.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
d = x11.XOpenDisplay(os.environ.get("DISPLAY", ":1").encode())
if not d:
    raise SystemExit(0)
for _ in range(60):
    try:
        out = subprocess.check_output(["xwininfo", "-root", "-tree"], text=True, stderr=subprocess.DEVNULL)
        for line in out.splitlines():
            if "Kenshi 1.0.68" in line and "488x575" in line:
                m = re.search(r"488x575\+(\d+)\+(\d+)", line)
                if m:
                    lx, ly = int(m.group(1)), int(m.group(2))
                    time.sleep(0.35)
                    xtst.XTestFakeMotionEvent(d, -1, lx + 360, ly + 555, 0); x11.XFlush(d); time.sleep(0.10)
                    xtst.XTestFakeButtonEvent(d, 1, 1, 0); x11.XFlush(d); time.sleep(0.10)
                    xtst.XTestFakeButtonEvent(d, 1, 0, 0); x11.XFlush(d)
                    print(f"[dev] Clicked Launcher automatically @ ({lx+360}, {ly+555})!")
                    x11.XCloseDisplay(d)
                    raise SystemExit(0)
    except SystemExit:
        raise
    except Exception:
        pass
    time.sleep(0.25)
x11.XCloseDisplay(d)
PY
echo "[dev] Ready! Tail log with: tail -f '$KENSHI_DIR/BeepFP.log'"
