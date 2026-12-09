#!/bin/sh
set -u
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
G=${CIV5_WORK:-$HOME/tmp/claude/civ5}/research/graphs
H=$ROOT/Headless
NAME=${1:?usage: rdplay.sh NAME DLL TURNS SAVE}
DLLFILE=${2:?}
TURNS=${3:?}
SAVE=${4:?}
win() {
	printf 'Z:%s' "$1" | sed 's|/|\\|g'
}
for part in play check; do
	RUN=$G/run-$NAME-$part
	[ -d "$RUN" ] && [ "$(dirname "$RUN")" = "$G" ] && rm -r "$RUN"
done
OUT=$G/run-$NAME.Civ5Save
[ -f "$OUT" ] && rm "$OUT"
RUN=$G/run-$NAME-play DLL=$DLLFILE nice -n 19 ionice -c 3 timeout 1800 "$H/run.sh" --load "$(win "$SAVE")" \
	--keep-game-type --turns "$TURNS" --quiet --lua "$(win "$G/resume.lua")" --save-turn "$TURNS" --save-at end --save "$(win "$OUT")" > "$G/run-$NAME-play.out" 2>&1
echo "play exit $?"
grep -E 'done turn|save: wrote|game over' "$G/run-$NAME-play.out" | tail -4
RUN=$G/run-$NAME-check DLL=$DLLFILE nice -n 19 ionice -c 3 timeout 900 "$H/run.sh" --load "$(win "$OUT")" \
	--keep-game-type --turns 1 --quiet --lua "$(win "$G/rdcheck.lua")" > "$G/run-$NAME-check.out" 2>&1
echo "check exit $?"
grep -E 'gametype|game type' "$G/run-$NAME-check.out" | head -2
cat "$G/run-$NAME-check/rdcheck.txt" 2>/dev/null
