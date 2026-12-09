#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
COMMON=$HOME/snap/steam/common
GAMEDIR=$COMMON/civ5-play/best
DLL="$GAMEDIR/Assets/DLC/Tournament Mod V12.3a + HumanizedAI/CvGameCore_Expansion2.dll"
export DISPLAY="${DISPLAY:-:0}"
if [ -z "${XAUTHORITY:-}" ]; then
	for f in /run/user/"$(id -u)"/.mutter-Xwaylandauth.*; do
		[ -f "$f" ] && XAUTHORITY=$f
	done
	export XAUTHORITY
fi
if ! grep -q 'CIV5_GAME' "$COMMON/civ5-direct-launch.sh"; then
	echo "civ5-direct-launch.sh does not take CIV5_GAME, the game would load the main install DLL" >&2
	exit 1
fi
setsid -f "$ROOT/tools/lab/scripts/play/play-run.sh" "$GAMEDIR" > /dev/null 2>&1 < /dev/null
echo "Civ5 launched on $DISPLAY from $GAMEDIR, dll $(md5sum < "$DLL" | cut -d' ' -f1)"
