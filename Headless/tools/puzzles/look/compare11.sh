#!/bin/sh
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
D=/home/striker/tmp/claude/civ5/work/3d
TAG=$1
shift
LEVELS=${LEVELS:-2 1}
for spec in "$@"; do
	n=${spec%%:*}
	base=${spec#*:}
	id=$(awk -v n="$n" '$1 == n {print $2}' "$HERE/shots/shots.txt")
	P=$(python3 "$HERE/cam11.py" "$n")
	for q in $LEVELS; do
		lv=high
		[ "$q" = 1 ] && lv=medium
		[ "$q" = 0 ] && lv=low
		ref=$HERE/shots/$base-dx11-$lv.png
		[ -f "$ref" ] || continue
		rm -f "$D/t/$TAG-q$q-$n-plots.json"
		for try in 1 2 3; do
			[ -s "$D/t/$TAG-q$q-$n-plots.json" ] && break
			GFX=$q W=1920 H=1200 sh "$HERE/shoot3.sh" "$TAG-q$q-$n" "$id" "$P" "$ref" > /dev/null 2>&1
			echo "$TAG-q$q-$n try $try"
		done
		python3 "$HERE/bytype2.py" "$P" "$D/t/$TAG-q$q-$n-w.png" "$D/t/$TAG-q$q-$n-plots.json" "$ref" > "$D/t/$TAG-q$q-$n.types"
	done
done
for q in $LEVELS; do
	echo "level $q"
	python3 "$HERE/fitsum.py" "$D"/t/"$TAG"-q"$q"-*.types
done
