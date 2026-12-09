#!/bin/sh
set -u
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
G=${CIV5_WORK:-$HOME/tmp/claude/civ5}/research/graphs
H=$ROOT/Headless
NAME=${1:?usage: rdrun.sh NAME DLL}
DLLFILE=${2:?}
win() {
	printf 'Z:%s' "$1" | sed 's|/|\\|g'
}
RUN=$G/run-$NAME
[ -d "$RUN" ] && [ "$(dirname "$RUN")" = "$G" ] && rm -r "$RUN"
RUN=$RUN DLL=$DLLFILE nice -n 19 ionice -c 3 timeout 900 "$H/run.sh" --load "$(win "$G/eliz.Civ5Save")" \
	--keep-humans --keep-game-type --turns 1 --quiet --lua "$(win "$G/rdcheck.lua")" > "$G/run-$NAME.out" 2>&1
echo "exit $?"
tail -5 "$G/run-$NAME.out"
cat "$RUN/rdcheck.txt" 2>/dev/null
