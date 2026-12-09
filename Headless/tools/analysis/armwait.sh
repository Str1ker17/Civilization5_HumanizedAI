#!/bin/sh
set -u
if [ $# -lt 3 ]; then
	echo "usage: $0 BASE ARM GAMES [extra analysis script ...]" >&2
	exit 1
fi
BASE=$1
ARM=$2
N=$3
shift 3
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
while [ "$(find "$ROOT/runs" -maxdepth 1 -name "h8-$ARM-*" -type d | wc -l)" -lt "$N" ]; do
	sleep 60
done
sleep 30
"$ROOT/Headless/tools/analysis/armeval.sh" "$BASE" "$ARM" "$@"
