#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
PRE=$1
OUT=$2
mkdir -p "$OUT"
cd "$ROOT/runs"
printf '%s\n' h8-"$PRE"-* | sed 's/^h8-//' | xargs -P 6 -I{} python3 "$ROOT/Headless/tools/puzzles/extract.py" "$OUT" "h8-{}:1" > /dev/null
find "$OUT" -mindepth 1 -maxdepth 1 ! -name '.*' | wc -l
