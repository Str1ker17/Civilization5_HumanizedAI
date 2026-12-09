#!/bin/sh
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
SHOTS=$(cd "$HERE/../look/shots" && pwd)
LOGS=${LOGS:-$HOME/tmp/claude/civ5/work/3d/rd}
PRESETS=${PRESETS:-high medium}
LIST=${*:-asia-s64-t076:24,26 snow-s43-t146:9,1 desert-s50-t175:20,7 jungle-s58-t113:6,8 mixed-s56-t192:36,14 forest-s45-t025:35,11 mixed-s64-t126:14,12}
for spec in $LIST; do
	base=${spec%%:*}
	look=${spec#*:}
	for q in $PRESETS; do
		out=$SHOTS/$base-dx11-$q.png
		[ -f "$out" ] && continue
		NOTRACE=1 PRESET=$q SH=1200 MSAA=8 SETTLE=60 HOLD=5 sh "$HERE/ap-shot.sh" "$SHOTS/$base-gunny.Civ5Save" "$look" "$out" > "$LOGS/dx11-$base-$q.log" 2>&1
		echo "$base $q: $(ls -la "$out" 2>&1)"
	done
done
echo "dx11 refs finished"
