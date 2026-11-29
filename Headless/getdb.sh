#!/bin/sh
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
SLOT=${DBSLOT:-p1}
CACHE="$HOME/snap/steam/common/civ5-par/$SLOT/pfx/drive_c/users/steamuser/Documents/My Games/Sid Meier's Civilization 5/cache"
DBDIR=${DBDIR:-${HWORK:-$ROOT/runs/headless}/db}
for f in Civ5DebugDatabase.db Localization-Merged.db; do
	[ -f "$CACHE/$f" ] || { echo "missing $CACHE/$f, run one real game in slot $SLOT first" >&2; exit 1; }
done
mkdir -p "$DBDIR"
cp "$CACHE/Civ5DebugDatabase.db" "$CACHE/Localization-Merged.db" "$DBDIR/"
echo "database copied from $SLOT to $DBDIR"
