#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
RUN=${1:?usage: replay-dbg.sh RUNDIR TURNS DLL OUTDIR}
TURNS=${2:?}
DLL=${3:?}
OUT=${4:?}
H=$ROOT/runs/headless
PROTON="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files"
GAME="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"
case $OUT in
"$HOME"/tmp/claude/civ5/debug/runs/*) ;;
*) echo "refusing output dir $OUT"; exit 1 ;;
esac
[ -e "$OUT" ] && { echo "exists: $OUT"; exit 1; }
mkdir -p "$OUT"
val() { sed -n "s/^$1 //p" "$RUN/run.txt"; }
case $(val map) in
tpan) script='Assets\Maps\Pangaea.lua' ;;
tcon) script='Assets\Maps\Continents.lua' ;;
tfc) script='Assets\Maps\Four_Corners.lua' ;;
tring) script='Assets\Maps\Ring.lua' ;;
*) echo "unknown map"; exit 1 ;;
esac
cp "$H/db/Civ5DebugDatabase.db" "$OUT/"
ln -s "$H/db/Localization-Merged.db" "$OUT/Localization-Merged.db"
win() { printf 'Z:%s' "$1" | sed 's|/|\\|g'; }
WINEPATH=$(win "$GAME")
export WINEPATH
export WINEPREFIX="$H/pfx/wjp" WINEDEBUG=-all WINEDLLOVERRIDES='mscoree,mshtml=;winedbg.exe=d'
cd "$OUT"
nice -n 10 "$PROTON/bin/wine" "$(win "$H/bin/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$DLL")" \
	--db "$(win "$OUT/Civ5DebugDatabase.db")" --locdb "$(win "$OUT/Localization-Merged.db")" --cache "$(win "$OUT")" \
	--mistakes "1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY" \
	--seed "$(val seed)" --turns "$TURNS" --map "$script" --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
	--civs "$(val civs)" --minors "$(val minors)" --options "$(val options)" --journal-out journal.hj --quiet > "$OUT/host.out" 2>&1 || echo "exit $?"
grep -E 'done turn|game over' "$OUT/host.out" | tail -1
