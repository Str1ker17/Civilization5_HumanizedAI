#!/bin/sh
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
PROTON=${PROTON:-$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files}
WINE=$PROTON/bin/wine
GAME=${GAME:-"$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"}
DLL=${DLL:-$ROOT/CvGameCoreDLL_Expansion2/BuildOutput/VS2013_ModWin32/CvGameCore_Expansion2.dll}
HWORK=${HWORK:-$ROOT/runs/headless}
DB=${DB:-$HWORK/db}
RUN=${RUN:-$HWORK/runs/host-$(date +%Y%m%d-%H%M%S)}
WINEPREFIX=${WINEPREFIX:-$ROOT/.toolchain/wineprefix}
WINEDEBUG=${WINEDEBUG:--all}
WINEDLLOVERRIDES=${WINEDLLOVERRIDES:-'mscoree,mshtml=;winedbg.exe=d'}
export WINEPREFIX WINEDEBUG WINEDLLOVERRIDES

winpath() {
	"$WINE" winepath -w "$1" 2>/dev/null | tr -d '\r'
}

[ -f "$DB/Civ5DebugDatabase.db" ] || DBDIR=$DB "$HERE/getdb.sh"
mkdir -p "$RUN"
cp "$DB/Civ5DebugDatabase.db" "$RUN/Civ5DebugDatabase.db"
ln -sfn "$DB/Localization-Merged.db" "$RUN/Localization-Merged.db"
WGAME=$(winpath "$GAME")
WRUN=$(winpath "$RUN")
export WINEPATH="$WGAME"
cd "$RUN"
if [ -n "${DBG:-}" ]; then
	printf "%b" "$DBG" | "$WINE" winedbg "$(winpath "$HERE/out/Headless.exe")" --game "$WGAME" --dll "$(winpath "$DLL")" \
		--db "$WRUN\\Civ5DebugDatabase.db" --locdb "$WRUN\\Localization-Merged.db" --cache "$WRUN" "$@"
	exit $?
fi
exec "$WINE" "$(winpath "$HERE/out/Headless.exe")" --game "$WGAME" --dll "$(winpath "$DLL")" \
	--db "$WRUN\\Civ5DebugDatabase.db" --locdb "$WRUN\\Localization-Merged.db" --cache "$WRUN" "$@"
