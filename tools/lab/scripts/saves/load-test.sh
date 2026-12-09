#!/bin/sh
set -u
SAVE=${1:?usage: civ5-load-test.sh SAVE TURNS DLL}
TURNS=${2:?}
DLL=${3:?}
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
WORK=$(mktemp -d "${CIV5_WORK:-$HOME/tmp/claude/civ5}/work/loadtest.XXXXXX")
cp "$H/db/Civ5DebugDatabase.db" "$WORK/"
ln -s "$H/db/Localization-Merged.db" "$WORK/Localization-Merged.db"
cd "$WORK" && "$WINE" "$(win "$REPO/Headless/out/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$DLL")" \
	--db "$(win "$WORK/Civ5DebugDatabase.db")" --locdb "$(win "$WORK/Localization-Merged.db")" --cache "$(win "$WORK")" \
	--load "$(win "$SAVE")" --keep-humans --keep-game-type --turns "$TURNS" > "$WORK/host.out" 2>&1
echo "rc=$? log $WORK/host.out"
grep -E 'load: header|slot [01] |done turn|game over|stuck|error' "$WORK/host.out" | tail -6
