#!/bin/sh
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
D=/home/striker/tmp/claude/civ5/work/3d
TAG=$1
INDEX=$2
OUT=$D/t/pk/$TAG
mkdir -p "$OUT"
for id in $(python3 -c "import json, sys; print(' '.join(it['id'] for it in json.load(open(sys.argv[1]))))" "$INDEX"); do
	[ -s "$OUT/$id.plots" ] && continue
	ANGLE=gl W=${W:-2400} H=${H:-1500} STEPWAIT=1 LOADWAIT=6 timeout 300 python3 "$HERE/cdp.py" "http://127.0.0.1:8765/?v=$(date +%s)&gfx=${GFX:-2}#$id" "$OUT/$id.png" \
		"new Promise(r => { let n = 0; const poll = () => window.st && st.pz && st.pz.id === '$id' ? r('ok') : ++n > 300 ? r('timeout') : setTimeout(poll, 100); poll(); })" \
		"T3.on ? 'on' : $(cat "$HERE/step.js")(true)" \
		"new Promise(r => { let n = 0; const poll = () => !T3.job || ++n > 900 ? r('ready') : setTimeout(poll, 100); poll(); })" \
		"new Promise(r => setTimeout(() => r(1), 2500))" "$(cat "$HERE/plots.js")" > "$OUT/$id.log" 2>&1
	grep "^eval ('\[\[" "$OUT/$id.log" | tail -1 > "$OUT/$id.plots"
	echo "$id $(wc -c < "$OUT/$id.plots")"
done
