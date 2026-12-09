#!/bin/sh
set -u
REPO=$(cd "$(dirname "$0")/../../../.." && pwd)
H=$REPO/runs/headless
SAVE=${1:?usage: civ5-seat2.sh SAVE PLAYER OUTSAVE GAMETYPE [DLL]}
SEAT=${2:?}
OUTSAVE=${3:?}
GAMETYPE=${4:?}
DLL=${5:?}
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
WORK=$(mktemp -d "${CIV5_WORK:-$HOME/tmp/claude/civ5}/work/seat.XXXXXX")
cp "$H/db/Civ5DebugDatabase.db" "$WORK/"
ln -s "$H/db/Localization-Merged.db" "$WORK/Localization-Merged.db"
cd "$WORK" && "$WINE" "$(win "$REPO/Headless/out/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$DLL")" \
	--db "$(win "$WORK/Civ5DebugDatabase.db")" --locdb "$(win "$WORK/Localization-Merged.db")" --cache "$(win "$WORK")" \
	--load "$(win "$SAVE")" --seat "$SEAT" --game-type "$GAMETYPE" --resave "$(win "$OUTSAVE")" --turns 0 > "$WORK/host.out" 2>&1
echo "rc=$? log $WORK/host.out"
grep -E 'seated|switched|observer|game type|slot [0-3] |save: wrote|load: header' "$WORK/host.out"
