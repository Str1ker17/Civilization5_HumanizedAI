#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
BASE=$ROOT/runs
MODE=${1:-dry}
[ -d "$BASE/headless" ] || { echo "no $BASE/headless, wrong base" >&2; exit 1; }
cd "$BASE"
keep=0
del=0
other=0
for d in */; do
	d=${d%/}
	case $d in
	headless|dlls|mp-*|h8-hun26-*|h8-hunE3-*|h8-p38A-*|h8-pE2-*)
		keep=$((keep + 1))
		continue
		;;
	h8-*|b8-*|[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9]-*|p[0-9]*|failed-*|diag-*|d8-*)
		;;
	*)
		other=$((other + 1))
		echo "kept, not in any list: $d"
		continue
		;;
	esac
	case $BASE/$d in
	"$BASE"/?*) ;;
	*) echo "unexpected path $BASE/$d" >&2; exit 1 ;;
	esac
	del=$((del + 1))
	if [ "$MODE" = delete ]; then
		rm -r -- "${BASE:?}/$d"
	fi
done
echo "mode $MODE: keep $keep, delete $del, kept unknown $other"
