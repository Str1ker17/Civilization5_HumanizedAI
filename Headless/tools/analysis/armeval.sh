#!/bin/sh
set -u
if [ $# -lt 2 ]; then
	echo "usage: $0 BASE ARM [extra analysis script ...]" >&2
	exit 1
fi
BASE=$1
ARM=$2
shift 2
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
OUT=${OUT:-$ROOT/runs/reports}
A=$ROOT/Headless/tools/analysis
mkdir -p "$OUT"
{
	echo "=== $BASE vs $ARM"
	nice -n 5 python3 "$A/divergence.py" "$BASE" "$ARM" | tail -2
	nice -n 5 python3 "$A/pairmetrics.py" "$BASE:$ARM"
	for s in "$@"; do
		case $s in
		pair:*)
			echo "--- ${s#pair:}"
			nice -n 5 python3 "$A/${s#pair:}" "$BASE" "$ARM"
			;;
		*)
			echo "--- $s $BASE"
			nice -n 5 python3 "$A/$s" "$BASE"
			echo "--- $s $ARM"
			nice -n 5 python3 "$A/$s" "$ARM"
			;;
		esac
	done
} > "$OUT/eval-$ARM.txt" 2>&1
BASE=$BASE OUT=$OUT "$ROOT/Headless/tools/bench/pairreport.sh" "$ARM" > /dev/null
echo "$ARM evaluated"
