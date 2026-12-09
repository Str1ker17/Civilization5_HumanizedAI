#!/bin/sh
set -eu
COMMON=$HOME/snap/steam/common
DLL="$COMMON/.local/share/Steam/steamapps/common/Sid Meier's Civilization V/Assets/DLC/Tournament Mod V12.3a + HumanizedAI/CvGameCore_Expansion2.dll"
export DISPLAY="${DISPLAY:-:0}"
if [ -z "${XAUTHORITY:-}" ]; then
	for f in /run/user/"$(id -u)"/.mutter-Xwaylandauth.*; do
		[ -f "$f" ] && XAUTHORITY=$f
	done
	export XAUTHORITY
fi
setsid -f snap run --shell steam -c "exec \"\$HOME/civ5-direct-launch.sh\" \"\$@\"" sh "$COMMON/.local/share/Steam/steamapps/compatdata/8930" "$DISPLAY" SteamEnv=1 > /dev/null 2>&1 < /dev/null
echo "Civ5 launched on $DISPLAY, dll $(md5sum < "$DLL" | cut -d' ' -f1)"
