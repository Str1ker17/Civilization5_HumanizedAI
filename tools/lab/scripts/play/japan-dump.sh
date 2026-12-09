#!/bin/sh
set -u
REPO=$(cd "$(dirname "$0")/../../../.." && pwd)
H=$REPO/runs/headless
D=$REPO/runs/mp-japan-1
OUT=$D/${1:?usage: civ5-japan-dump.sh OUTDIR TURNS [LUA] [DLL]}
TURNS=${2:?}
LUA=${3:-}
DLL=${4:-$D/war15.dll}
LOAD=${LOAD:-$D/oda-0157.Civ5Save}
PROTON="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files"
WINE=$PROTON/bin/wine
GAME="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"
WINEPREFIX=$H/pfx/wjp
WINEDEBUG=-all
WINEDLLOVERRIDES='mscoree,mshtml=;winedbg.exe=d'
export WINEPREFIX WINEDEBUG WINEDLLOVERRIDES
[ -d "$WINEPREFIX" ] || "$WINE" wineboot -i > /dev/null 2>&1
win() {
	printf 'Z:%s' "$1" | sed 's|/|\\|g'
}
WINEPATH=$(win "$GAME")
export WINEPATH
[ -e "$OUT" ] && { echo "exists: $OUT"; exit 1; }
mkdir -p "$OUT"
cp "$H/db/Civ5DebugDatabase.db" "$OUT/"
ln -s "$H/db/Localization-Merged.db" "$OUT/Localization-Merged.db"
set -- --load "$(win "$LOAD")" --turns "$TURNS" --flush-logs
[ -n "${SAVETURN:-}" ] && set -- "$@" --save "$(win "$OUT/end.Civ5Save")" --save-turn "$SAVETURN"
[ -n "$LUA" ] && set -- "$@" --lua "$(win "$LUA")"
cd "$OUT" && nice -n 19 ionice -c 3 "$WINE" "$(win "$H/bin/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$DLL")" \
	--db "$(win "$OUT/Civ5DebugDatabase.db")" --locdb "$(win "$OUT/Localization-Merged.db")" --cache "$(win "$OUT")" \
	"$@" > "$OUT/host.out" 2>&1
echo "rc=$?"
