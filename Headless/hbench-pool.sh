#!/bin/sh
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
H=${HWORK:-$REPO/runs/headless}
HOST=${HOST:-$HERE/out/Headless.exe}
Q=${HQUEUE:-$H/queue.txt}
[ $# -gt 0 ] || { echo "usage: hbench-pool.sh WORKER... (queue lines NAME MODE MAP SEED DLL in $Q, touch $Q.stop to end)" >&2; exit 2; }
mkdir -p "$H/bin"
cp "$HOST" "$H/bin/Headless.exe"
[ -n "${KEEPDB:-}" ] && [ -f "$H/db/Civ5DebugDatabase.db" ] || DBDIR=$H/db "$HERE/getdb.sh" || exit 1
rm -f "$Q.stop"
for n in "$@"; do
	"$HERE/hbench-worker.sh" "$n" > "$H/w$n.log" 2>&1 &
done
wait
