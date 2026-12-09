#!/bin/sh
set -u
SAVE=${1:?usage: load-opt.sh SAVE TURNS DLL OUTDIR [OPTIONS]}
TURNS=${2:?}
DLL=${3:?}
OUT=${4:?}
OPTS=${5:-}
REPO=$(cd "$(dirname "$0")/../../.." && pwd)
H=$REPO/runs/headless
EXE=${CIV5_WORK:-$HOME/tmp/claude/civ5}/headless-load/Headless.exe
PROTON="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files"
WINE=$PROTON/bin/wine
GAME="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"
WINEPREFIX=$H/pfx/wjp
WINEDEBUG=-all
WINEDLLOVERRIDES='mscoree,mshtml=;winedbg.exe=d'
export WINEPREFIX WINEDEBUG WINEDLLOVERRIDES
win() {
	printf 'Z:%s' "$1" | sed 's|/|\\|g'
}
WINEPATH=$(win "$GAME")
export WINEPATH
case $OUT in
"$HOME"/tmp/claude/civ5/ruletest/runs/*) ;;
*) echo "refusing output dir $OUT"; exit 1 ;;
esac
[ -e "$OUT" ] && { echo "exists: $OUT"; exit 1; }
mkdir -p "$OUT"
cp "$H/db/Civ5DebugDatabase.db" "$OUT/"
ln -s "$H/db/Localization-Merged.db" "$OUT/Localization-Merged.db"
cd "$OUT" && nice -n 10 "$WINE" "$(win "$EXE")" --game "$(win "$GAME")" --dll "$(win "$DLL")" \
	--db "$(win "$OUT/Civ5DebugDatabase.db")" --locdb "$(win "$OUT/Localization-Merged.db")" --cache "$(win "$OUT")" \
	--mistakes "1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY" \
	--load "$(win "$SAVE")" --keep-humans --keep-game-type --turns "$TURNS" --options "$OPTS" --journal-out journal.hj --quiet > "$OUT/host.out" 2>&1
echo "rc=$? $OUT"
grep -E 'load option|done turn|game over|stuck|error' "$OUT/host.out" | tail -4
