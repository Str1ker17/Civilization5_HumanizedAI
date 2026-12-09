#!/bin/sh
set -eu
D=/home/striker/tmp/claude/civ5/work/3d
cd "$D"
TAG=$1
EXTRA=${2:-0}
SHOTS=${3:-asia snow desert jungle mixed56 mixed64 forest45}
export EXTRA
for n in $SHOTS; do
	id=$(awk -v n="$n" '$1 == n {print $2}' t/shots.txt)
	png=$(awk -v n="$n" '$1 == n {print $3}' t/shots.txt)
	[ -f "$png" ] || continue
	cam=$(python3 t/camjson.py "$(sed -n "s/^$n //p" shots/cams.txt)")
	t/shoot2.sh "$TAG-$n" "$id" "$cam" "$png" > /dev/null
	python3 t/bytype2.py "$cam" "t/$TAG-$n-w.png" "t/$TAG-$n-plots.json" "$png" > "t/$TAG-$n.types"
done
python3 t/fitsum.py $(for n in $SHOTS; do [ -f "t/$TAG-$n.types" ] && echo "t/$TAG-$n.types"; done) | tail -3
python3 t/forestfit.py "$TAG" $SHOTS
