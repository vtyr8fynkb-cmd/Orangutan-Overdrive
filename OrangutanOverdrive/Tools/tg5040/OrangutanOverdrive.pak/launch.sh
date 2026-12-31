#!/bin/sh
PAK_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
USERDATA_PATH="${USERDATA_PATH:-/mnt/SDCARD/.userdata/tg5040}"
mkdir -p "$USERDATA_PATH/logs"
export HOME="$USERDATA_PATH"
export SDL_VIDEODRIVER=fbcon
export SDL_FBDEV=/dev/fb0
export SDL_AUDIODRIVER=alsa
export SDL_NOMOUSE=1
SYNC_PID=""
if command -v syncsettings.elf >/dev/null 2>&1; then
    syncsettings.elf &
    SYNC_PID=$!
fi
"$PAK_DIR/orangutan-overdrive" > "$USERDATA_PATH/logs/orangutan-overdrive.log" 2>&1
if [ -n "${SYNC_PID:-}" ]; then
    kill "$SYNC_PID" 2>/dev/null || true
fi
