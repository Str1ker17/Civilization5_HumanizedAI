#!/bin/sh
set -u
RUN=${1:?usage: replay.sh RUNDIR TURNS}
TURNS=${2:?usage: replay.sh RUNDIR TURNS}
REPO=$(cd "$(dirname "$0")/../../.." && pwd)
H=$REPO/runs/headless
HOST=${HOST:-$H/bin/Headless.exe}
PROTON="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files"
WINE=$PROTON/bin/wine
GAME="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"
WINEPREFIX=$H/pfx/wjp
WINEDEBUG=${WINEDEBUG:--all}
WINEDLLOVERRIDES='mscoree,mshtml=;winedbg.exe=d'
[ "${WINEDBG:-0}" = 1 ] && WINEDLLOVERRIDES='mscoree,mshtml='
export WINEPREFIX WINEDEBUG WINEDLLOVERRIDES
win() {
	printf 'Z:%s' "$1" | sed 's|/|\\|g'
}
WINEPATH=$(win "$GAME")
export WINEPATH
val() {
	sed -n "s/^$1 //p" "$RUN/run.txt"
}
seed=$(val seed)
minors=$(val minors)
civs=$(val civs)
opts=$(val options)
dll=$(val dll)
case $(val map) in
tpan) script='Assets\Maps\Pangaea.lua' ;;
tfra) script='Assets\Maps\Fractal.lua' ;;
tarc) script='Assets\Maps\Archipelago.lua' ;;
tcon) script='Assets\Maps\Continents.lua' ;;
tfc) script='Assets\Maps\Four_Corners.lua' ;;
tring) script='Assets\Maps\Ring.lua' ;;
*) echo "unknown map in $RUN/run.txt"; exit 1 ;;
esac
set --
[ "${FLUSH:-1}" = 1 ] && set -- "$@" --flush-logs
[ -n "${SAVE:-}" ] && set -- "$@" --save "$(win "$SAVE")" --save-turn "${SAVE_TURN:?SAVE needs SAVE_TURN}" --save-at start
mkdir -p "$REPO/runs/replay"
WORK=$(mktemp -d "$REPO/runs/replay/r.XXXXXX")
cp "$H/db/Civ5DebugDatabase.db" "$WORK/"
ln -s "$H/db/Localization-Merged.db" "$WORK/Localization-Merged.db"
cd "$WORK" && ${RUNNER:-} "$WINE" "$(win "$HOST")" --game "$(win "$GAME")" --dll "$(win "$dll")" \
	--db "$(win "$WORK/Civ5DebugDatabase.db")" --locdb "$(win "$WORK/Localization-Merged.db")" --cache "$(win "$WORK")" \
	--mistakes "1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY" \
	--seed "$seed" --turns "$TURNS" --map "$script" --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
	--civs "$civs" --minors "$minors" --options "$opts" "$@" --journal-out journal.hj --quiet > "$WORK/host.out" 2>&1
echo "rc=$? work $WORK"
grep -E "save: wrote|done turn|game over|stuck" "$WORK/host.out" | tail -3
