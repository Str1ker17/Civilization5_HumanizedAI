#!/bin/sh
set -u
SITE=${1:?usage: pagetests.sh SITE_DIR OUT_DIR}
OUT=${2:?}
ROOT=/projects/personal/civ5_humanized_ai/Headless/tools/puzzles
PZ=/home/striker/tmp/claude/civ5/work/3d/site/puzzles
mkdir -p "$OUT"
for t in "$ROOT"/test/*.js; do
	n=$(basename "$t" .js)
	timeout 900 node "$t" "$SITE" "$PZ"/*.json > "$OUT/$n.txt" 2>&1
	echo "$n $? $(wc -l < "$OUT/$n.txt")"
done
