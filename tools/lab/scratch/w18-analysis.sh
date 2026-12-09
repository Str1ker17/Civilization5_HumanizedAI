#!/bin/sh
set -u
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
SP=${CIV5_WORK:-$HOME/tmp/claude/civ5}
cd "$ROOT" || exit 1
nice -n 5 python3 Headless/tools/bench/lossrecords.py hunW18 > "$SP/recW18.json" 2> "$SP/recW18.err"
echo "lossrecords finished"
nice -n 5 python3 Headless/tools/bench/fates.py hunW17a hunW18 > "$SP/fates-a18.txt" 2>&1
echo "fates finished"
nice -n 5 python3 Headless/tools/bench/killdetail.py hunW17a hunW18 > "$SP/kill-a18.txt" 2>&1
echo "killdetail finished"
nice -n 5 python3 Headless/tools/bench/warstat.py hunW17a hunW18 > "$SP/war-a18.txt" 2>&1
python3 Headless/tools/bench/warpair.py "$SP/war-a18.txt" hunW17a hunW18 > "$SP/warpair-a18.txt" 2>&1
echo "warstat finished"
nice -n 10 python3 tools/lab/scratch/extract_needed.py "$SP/recW18.json" "$SP/bench/cand/cand-W18" > "$SP/extract-W18.txt" 2>&1
echo "extract finished"
