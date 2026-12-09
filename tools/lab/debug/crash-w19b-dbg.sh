#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
H=$ROOT/runs/headless
RUN=$ROOT/runs/h8-hunW19bR-dueln-tfc-s61
W=${CIV5_WORK:-$HOME/tmp/claude/civ5}/debug/w19b-s61
PROTON="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files"
GAME="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"
DLLDIR=${CIV5_WORK:-$HOME/tmp/claude/civ5}/debug/gen69
cp "$H/db/Civ5DebugDatabase.db" "$W/"
win() { printf 'Z:%s' "$1" | sed 's|/|\\|g'; }
opts=$(sed -n 's/^options //p' "$RUN/run.txt")
WINEPATH=$(win "$GAME")
export WINEPATH
export WINEPREFIX="$H/pfx/w1" WINEDEBUG=-all WINEDLLOVERRIDES='mscoree,mshtml='
cd "$W"
printf 'cont\nx /256x %sesp\nquit\n' '$' | "$PROTON/bin/wine" winedbg "$(win "$H/bin/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$DLLDIR/CvGameCore_Expansion2.dll")" \
	--db "$(win "$W/Civ5DebugDatabase.db")" --locdb "$(win "$W/Localization-Merged.db")" --cache "$(win "$W")" \
	--mistakes "1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY" \
	--seed 61 --turns 200 --map 'Assets\Maps\Four_Corners.lua' --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
	--civs CIVILIZATION_HUNS,CIVILIZATION_SIAM,CIVILIZATION_POLAND,CIVILIZATION_KOREA --minors 8 --options "$opts" --quiet > "$W/dbg.out" 2>&1 || true
grep -v '^turn ' "$W/dbg.out" | tail -60
