#!/bin/sh
set -u
SAVE=${1:?usage: seat.sh SAVE PLAYER OUTSAVE GAMETYPE DLL}
SEAT=${2:?usage: seat.sh SAVE PLAYER OUTSAVE GAMETYPE DLL}
OUTSAVE=${3:?usage: seat.sh SAVE PLAYER OUTSAVE GAMETYPE DLL}
GAMETYPE=${4:?usage: seat.sh SAVE PLAYER OUTSAVE GAMETYPE DLL}
DLL=${5:?usage: seat.sh SAVE PLAYER OUTSAVE GAMETYPE DLL}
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
WORK=$(mktemp -d "$REPO/runs/replay/s.XXXXXX")
cp "$H/db/Civ5DebugDatabase.db" "$WORK/"
ln -s "$H/db/Localization-Merged.db" "$WORK/Localization-Merged.db"
cd "$WORK" && "$WINE" "$(win "$HOST")" --game "$(win "$GAME")" --dll "$(win "$DLL")" \
	--db "$(win "$WORK/Civ5DebugDatabase.db")" --locdb "$(win "$WORK/Localization-Merged.db")" --cache "$(win "$WORK")" \
	--load "$(win "$SAVE")" --seat "$SEAT" --game-type "$GAMETYPE" --resave "$(win "$OUTSAVE")" --turns 0 > "$WORK/host.out" 2>&1
echo "rc=$? work $WORK"
grep -E 'seated|observer|game type|slot [0-3] |save: wrote' "$WORK/host.out"
