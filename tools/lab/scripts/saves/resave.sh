#!/bin/sh
set -u
REPO=$(cd "$(dirname "$0")/../../../.." && pwd)
H=$REPO/runs/headless
SAVE=${1:?usage: civ5-resave.sh SAVE OUTSAVE DLL}
OUTSAVE=${2:?}
DLL=${3:?}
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
WORK=$(mktemp -d "${CIV5_WORK:-$HOME/tmp/claude/civ5}/work/resave.XXXXXX")
cp "$H/db/Civ5DebugDatabase.db" "$WORK/"
ln -s "$H/db/Localization-Merged.db" "$WORK/Localization-Merged.db"
cd "$WORK" && "$WINE" "$(win "$REPO/Headless/out/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$DLL")" \
	--db "$(win "$WORK/Civ5DebugDatabase.db")" --locdb "$(win "$WORK/Localization-Merged.db")" --cache "$(win "$WORK")" \
	--load "$(win "$SAVE")" --keep-humans --keep-game-type --resave "$(win "$OUTSAVE")" --turns 0 > "$WORK/host.out" 2>&1
echo "rc=$? log $WORK/host.out"
grep -E 'switched|slot [0-3] |save: wrote|load: header' "$WORK/host.out"
