#!/bin/sh
set -u
RUN=${1:?usage: perf.sh RUNDIR TURNS}
TURNS=${2:?usage: perf.sh RUNDIR TURNS}
DIR=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$DIR/../../.." && pwd)
OUT=$(RUNNER="perf record -F 499 -o perf.data --" FLUSH=0 "$REPO/Headless/tools/replay/replay.sh" "$RUN" "$TURNS")
echo "$OUT"
WORK=$(echo "$OUT" | sed -n 's/^rc=[0-9]* work //p')
DLL=$(sed -n 's/^dll //p' "$RUN/run.txt")
PDB=$(echo "$DLL" | sed 's/\.dll$/.pdb/')
perf script -i "$WORK/perf.data" -F ip,dso 2>/dev/null | python3 "$DIR/perfagg.py" "$PDB" "$DLL" 10000000 > "$WORK/perf-report.txt"
head -60 "$WORK/perf-report.txt"
