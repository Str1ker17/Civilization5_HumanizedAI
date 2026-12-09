#!/bin/sh
set -u
RUN=${1:?usage: civ5-pos-save.sh RUNDIR TURN OUTSAVE}
TURN=${2:?}
OUTSAVE=${3:?}
REPO=$(cd "$(dirname "$0")/../../../.." && pwd)
H=$REPO/runs/headless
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
val() {
	sed -n "s/^$1 //p" "$RUN/run.txt"
}
mode=$(val mode)
map=$(val map)
seed=$(val seed)
minors=$(val minors)
civs=$(val civs)
opts=$(val options)
dll=$(val dll)
case $map in
tpan) script='Assets\Maps\Pangaea.lua' ;;
tcon) script='Assets\Maps\Continents.lua' ;;
tfc) script='Assets\Maps\Four_Corners.lua' ;;
tring) script='Assets\Maps\Ring.lua' ;;
*) echo "unknown map $map"; exit 1 ;;
esac
WORK=$(mktemp -d "${CIV5_WORK:-$HOME/tmp/claude/civ5}/work/possave.XXXXXX")
cp "$H/db/Civ5DebugDatabase.db" "$WORK/"
ln -s "$H/db/Localization-Merged.db" "$WORK/Localization-Merged.db"
cd "$WORK" && "$WINE" "$(win "$H/bin/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$dll")" \
	--db "$(win "$WORK/Civ5DebugDatabase.db")" --locdb "$(win "$WORK/Localization-Merged.db")" --cache "$(win "$WORK")" \
	--mistakes "1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY" \
	--seed "$seed" --turns $((TURN + 1)) --map "$script" --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
	--civs "$civs" --minors "$minors" --options "$opts" --save "$(win "$OUTSAVE")" --save-turn "$TURN" --save-at start \
	--journal-out journal.hj --quiet > "$WORK/host.out" 2>&1
echo "rc=$? work $WORK mode $mode"
grep -E 'save: wrote|done turn|game over' "$WORK/host.out" | tail -3
