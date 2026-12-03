#!/bin/sh
set -eu

SAVE=${1:?usage: analyze.sh SAVE OUTDIR}
OUT=${2:?usage: analyze.sh SAVE OUTDIR}
HERE=$(cd "$(dirname "$0")" && pwd)
HEADLESS=$(cd "$HERE/../.." && pwd)
PROTON=${PROTON:-$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files}
WINEPREFIX=${WINEPREFIX:-$HEADLESS/../.toolchain/wineprefix}
export WINEPREFIX

winpath() {
	"$PROTON/bin/wine" winepath -w "$1" 2>/dev/null | tr -d '\r'
}

mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
cp "$SAVE" "$OUT/game.Civ5Save"

RUN=$OUT/timeline nice -n 19 "$HEADLESS/run.sh" --load "$(winpath "$OUT/game.Civ5Save")" --turns 0 \
	--lua "$(winpath "$HERE/replayevents.lua")" --no-autosave --quiet > "$OUT/timeline.out" 2>&1
cp "$OUT/timeline/timeline.txt" "$OUT/timeline.txt"
echo "timeline: $(wc -l < "$OUT/timeline.txt") lines in $OUT/timeline.txt"

if ! python3 "$HERE/journal.py" extract "$OUT/game.Civ5Save" "$OUT/journal.hj"; then
	echo "no journal in the save, only the timeline"
	exit 0
fi
python3 "$HERE/journal.py" stats "$OUT/journal.hj" > "$OUT/journal-stats.txt"
RUN=$OUT/replay nice -n 19 "$HEADLESS/run.sh" --replay "$(winpath "$OUT/journal.hj")" --journal-out replay.hj \
	--save replay.Civ5Save --randlog 1 > "$OUT/replay.out" 2>&1 || true
grep -E 'replay fin|stuck|lua error' "$OUT/replay.out" || true
python3 "$HERE/journal.py" cmp "$OUT/journal.hj" "$OUT/replay/replay.hj" || true
grep -E 'random state|diverged' "$OUT/replay/Logs/HumanizedJournal.log" 2>/dev/null | head -3 || true
echo "AI logs of the replay: $OUT/replay/Logs"
