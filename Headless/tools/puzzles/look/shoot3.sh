#!/bin/sh
set -eu
D=/home/striker/tmp/claude/civ5/work/3d
HERE=$(cd "$(dirname "$0")" && pwd)
N=$1
HASH=$2
PJSON=$3
GAMEPNG=$4
cd "$D"
ANGLE=gl W=${W:-3840} H=${H:-2160} STEPWAIT=1 LOADWAIT=6 timeout 300 python3 "$HERE/cdp.py" "http://127.0.0.1:8765/?v=$(date +%s)&gfx=${GFX:-1}#$HASH" "t/$N.png" "new Promise(r => { const poll = () => st.pz && st.pz.id === '$HASH' ? r('ok') : setTimeout(poll, 50); poll(); })" "T3.on ? 'on' : $(cat "$HERE/step.js")(true)" "new Promise(r => { const poll = () => !T3.job ? r('ready') : setTimeout(poll, 50); poll(); })" "window.__shotParams = $PJSON; 'p'" "${EXTRA:-0}" "$(cat "$HERE/frame3.js")" "$(cat "$HERE/plots.js")" > "t/$N.log" 2>&1
grep eval "t/$N.log" | sed -n 5p | cut -c1-200
grep eval "t/$N.log" | tail -1 | python3 -c "
import sys, ast
l = sys.stdin.read(); t = ast.literal_eval(l[l.index('('):].strip())
open('$D/t/$N-plots.json', 'w').write(t[0])"
python3 "$HERE/warp2.py" "$PJSON" "t/$N.png" "t/$N-plots.json" "$GAMEPNG" "t/$N-w.png"
