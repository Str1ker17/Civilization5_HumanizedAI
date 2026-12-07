#!/bin/sh
set -u
SAVE=${1:?usage: load-test.sh SAVE TURNS DLL}
TURNS=${2:?usage: load-test.sh SAVE TURNS DLL}
DLL=${3:?usage: load-test.sh SAVE TURNS DLL}
REPO=$(cd "$(dirname "$0")/../../.." && pwd)
H=$REPO/runs/headless
HOST=${HOST:-$H/bin/Headless.exe}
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
mkdir -p "$REPO/runs/replay"
WORK=$(mktemp -d "$REPO/runs/replay/l.XXXXXX")
cp "$H/db/Civ5DebugDatabase.db" "$WORK/"
ln -s "$H/db/Localization-Merged.db" "$WORK/Localization-Merged.db"
cd "$WORK" && "$WINE" "$(win "$HOST")" --game "$(win "$GAME")" --dll "$(win "$DLL")" \
	--db "$(win "$WORK/Civ5DebugDatabase.db")" --locdb "$(win "$WORK/Localization-Merged.db")" --cache "$(win "$WORK")" \
	--load "$(win "$SAVE")" --keep-humans --keep-game-type --turns "$TURNS" > "$WORK/host.out" 2>&1
echo "rc=$? work $WORK"
grep -E 'load: header|slot [01] |done turn|game over|stuck' "$WORK/host.out" | tail -6
