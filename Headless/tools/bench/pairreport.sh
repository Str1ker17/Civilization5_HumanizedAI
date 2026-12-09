#!/bin/sh
set -u
BASE=${BASE:-hunW21}
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
OUT=${OUT:-$ROOT/runs/reports}
B=Headless/tools/bench
mkdir -p "$OUT"
cd "$ROOT" || exit 1
for v in "$@"; do
	{
		echo "=== $BASE vs $v"
		nice -n 5 python3 "$B/fates.py" "$BASE" "$v"
		nice -n 5 python3 "$B/killdetail.py" "$BASE" "$v"
		nice -n 5 python3 "$B/warstat.py" "$BASE" "$v" > "$OUT/war-$v.txt" 2>&1
		python3 "$B/warpair.py" "$OUT/war-$v.txt" "$BASE" "$v"
		nice -n 5 python3 "$B/rulemetrics.py" "$BASE" "$v"
	} > "$OUT/report-$v.txt" 2>&1
	echo "$v finished"
done
