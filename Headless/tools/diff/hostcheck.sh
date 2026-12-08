#!/bin/sh
set -u
SELF=$(readlink -f "$0")
REPO=$(cd "$(dirname "$SELF")/../../.." && pwd)
H=${HWORK:-$REPO/runs/headless}
DLL=${DLL:-$REPO/CvGameCoreDLL_Expansion2/BuildOutput/VS2013_ModWin32/CvGameCore_Expansion2.dll}
HOST=${HOST:-$REPO/Headless/out/Headless.exe}
SLOT=p10
XVFB_DISPLAY=:109
LOCK=$H/p10.lock
PROTON="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files"
GAME="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"
MYGAMES="$HOME/snap/steam/common/civ5-par/$SLOT/pfx/drive_c/users/steamuser/Documents/My Games/Sid Meier's Civilization 5"
LOCDB=${LOCDB:-$MYGAMES/cache/Localization-Merged.db}
CIVS=CIVILIZATION_ROME,CIVILIZATION_GREECE,CIVILIZATION_EGYPT,CIVILIZATION_CHINA
MISTAKES=1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY
RANDLOG=${RANDLOG:-0}

usage() {
	echo "usage: hostcheck.sh SEED dueln|duelr tpan|tfra TURNS" >&2
	echo "env: DLL HOST HWORK OUT REAL (reuse real logs dir) DB (host database file) LOCDB RANDLOG" >&2
	exit 2
}

[ $# -eq 4 ] || [ "${1:-}" = __real ] || usage

options() {
	case $1 in
	duelr) barb=GAMEOPTION_RAGING_BARBARIANS=1 ;;
	dueln) barb=GAMEOPTION_NO_BARBARIANS=1 ;;
	*) usage ;;
	esac
	echo "GAMEOPTION_AI_TWEAKS=0 $barb GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1"
}

mapscript() {
	case $1 in
	tpan) echo 'Assets\Maps\Pangaea.lua' ;;
	tfra) echo 'Assets\Maps\Fractal.lua' ;;
	*) usage ;;
	esac
}

ini_set() {
	sed -i "s/^$2 = .*\r\$/$2 = $3\r/" "$1"
}

if [ "${1:-}" = __real ]; then
	shift
	seed=$1 mode=$2 map=$3 turns=$4 dll=$5 out=$6
	old=$(sed -n 's/^RandLog = \(.*\)\r$/\1/p' "$MYGAMES/config.ini")
	trap 'ini_set "$MYGAMES/config.ini" RandLog "$old"' EXIT
	ini_set "$MYGAMES/config.ini" RandLog "$RANDLOG"
	"$REPO/tools/game/slotgame.sh" "$SLOT" "$dll" || exit 1
	SLOT=$SLOT XVFB_DISPLAY=$XVFB_DISPLAY SEED=$seed TURNS=$turns WORLDSIZE=WORLDSIZE_TINY \
		MAPSCRIPT=$(mapscript "$map") CIVS=$CIVS MINORCIVS=4 GAMEOPTIONS=$(options "$mode") MISTAKES=$MISTAKES OUT=$out \
		"$REPO/tools/game/autoplay.sh"
	exit $?
fi

SEED=$1 MODE=$2 MAP=$3 TURNS=$4
OPTS=$(options "$MODE")
SCRIPT=$(mapscript "$MAP")
OUT=${OUT:-$H/check/s$SEED-$MODE-$MAP-t$TURNS}
for f in "$DLL" "$HOST"; do
	[ -f "$f" ] || { echo "missing $f" >&2; exit 2; }
done
mkdir -p "$OUT" "$H"
cp "$DLL" "$OUT/CvGameCore_Expansion2.dll"
DLLMD5=$(md5sum < "$OUT/CvGameCore_Expansion2.dll" | cut -d' ' -f1)
echo "seed $SEED $MODE $MAP turns $TURNS dll $DLLMD5 host $(md5sum < "$HOST" | cut -d' ' -f1)"

if [ -n "${REAL:-}" ]; then
	RDIR=$REAL
	echo "real logs reused from $RDIR"
else
	RDIR=$OUT/real
	rm -rf "$RDIR"
	start=$(date +%s)
	flock "$LOCK" nice -n 19 ionice -c 3 sg render -c "exec '$SELF' __real '$SEED' '$MODE' '$MAP' '$TURNS' '$OUT/CvGameCore_Expansion2.dll' '$RDIR'" > "$OUT/real.out" 2>&1
	rc=$?
	echo "real exe: $(grep -E 'done at turn|did not|no progress|gone|failed|already running' "$OUT/real.out" | tail -n 1) ($(($(date +%s) - start))s)"
	if [ $rc -ne 0 ] || ! grep -q "done at turn $TURNS" "$OUT/real.out"; then
		echo "real run failed, see $OUT/real.out" >&2
		exit 2
	fi
fi

DBFILE=${DB:-$MYGAMES/cache/Civ5DebugDatabase.db}
W=$OUT/host-run
rm -rf "$W" "$OUT/host"
mkdir -p "$W"
cp "$DBFILE" "$W/Civ5DebugDatabase.db"
ln -s "$LOCDB" "$W/Localization-Merged.db"
WINEPREFIX=${WINEPREFIX:-$REPO/.toolchain/wineprefix}
WINEDEBUG=-all
WINEDLLOVERRIDES='mscoree,mshtml=;winedbg.exe=d'
export WINEPREFIX WINEDEBUG WINEDLLOVERRIDES
win() {
	printf 'Z:%s' "$1" | sed 's|/|\\|g'
}
WINEPATH=$(win "$GAME")
export WINEPATH
start=$(date +%s)
(cd "$W" && nice -n 19 ionice -c 3 timeout 3600 "$PROTON/bin/wine" "$(win "$HOST")" --game "$(win "$GAME")" --dll "$(win "$OUT/CvGameCore_Expansion2.dll")" \
	--db "$(win "$W/Civ5DebugDatabase.db")" --locdb "$(win "$W/Localization-Merged.db")" --cache "$(win "$W")" \
	--seed "$SEED" --turns "$TURNS" --map "$SCRIPT" --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
	--civs "$CIVS" --minors 4 --mistakes "$MISTAKES" --options "$OPTS" --randlog "$RANDLOG" --quiet) > "$OUT/host.out" 2>&1
rc=$?
mv "$W/Logs" "$OUT/host"
[ -f "$W/Lua.log" ] && mv "$W/Lua.log" "$OUT/host/"
rm -rf "$W"
echo "host: $(grep 'done turn' "$OUT/host.out" | tail -n 1) ($(($(date +%s) - start))s)"
if [ $rc -ne 0 ] || ! grep -q "done turn $TURNS " "$OUT/host.out"; then
	echo "host run failed, see $OUT/host.out" >&2
	exit 2
fi

python3 -I "$REPO/Headless/tools/diff/hostdiff.py" "$RDIR" "$OUT/host" "$TURNS"
