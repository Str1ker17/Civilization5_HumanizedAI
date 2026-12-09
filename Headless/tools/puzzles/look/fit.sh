#!/bin/sh
set -eu
D=/home/striker/tmp/claude/civ5/work/3d
cd "$D"
TAG=$1
EXTRA=${2:-0}
export EXTRA
for n in asia snow desert; do
	case $n in
	asia) id=hunW18-duelr-tpan-s64-p1-t076; png=shots/asia-s64-t076.png ;;
	snow) id=hunW18-dueln-tfc-s43-p1-t146; png=shots/snow-s43-t146.png ;;
	desert) id=hunW18-dueln-tpan-s50-p1-t175; png=shots/desert-s50-t175.png ;;
	esac
	cam=$(python3 t/camjson.py "$(sed -n "s/^$n //p" shots/cams.txt)")
	t/shoot2.sh "$TAG-$n" "$id" "$cam" "$png" > /dev/null
	python3 t/bytype2.py "$cam" "t/$TAG-$n-w.png" "t/$TAG-$n-plots.json" "$png" > "t/$TAG-$n.types"
done
python3 t/fitsum.py t/"$TAG"-asia.types t/"$TAG"-snow.types t/"$TAG"-desert.types
