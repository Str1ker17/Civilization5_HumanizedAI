#!/bin/sh
set -eu
D=/home/striker/tmp/claude/civ5/work/3d
N=$1
cd "$D"
ANGLE=gl W=3840 H=2160 STEPWAIT=1 LOADWAIT=6 timeout 300 python3 cdp.py "http://127.0.0.1:8765/?v=$(date +%s)#hunW16-dueln-tcon-s22-p1-t152" "t/$N.png" "T3.on ? 'on' : $(cat t/step.js)(true)" "new Promise(r => { const poll = () => !T3.job ? r('ready') : setTimeout(poll, 50); poll(); })" "${EXTRA:-0}" "$(cat t/frame2.js)" "$(cat t/plots.js)" > "t/$N.log" 2>&1
grep eval "t/$N.log" | head -3 | cut -c1-200
grep eval "t/$N.log" | tail -1 | python3 -c "
import sys, ast
l = sys.stdin.read(); t = ast.literal_eval(l[l.index('('):].strip())
open('$D/t/$N-plots.json', 'w').write(t[0])"
python3 t/warp.py "t/$N.png" "t/$N-plots.json" "t/$N-w.png"
