#!/bin/sh
set -u
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
COMMON=$HOME/snap/steam/common
GAMEDIR=${1:?usage: civ5-play-run.sh GAMEDIR}
PFX=$COMMON/.local/share/Steam/steamapps/compatdata/8930
MYGAMES="$PFX/pfx/drive_c/users/steamuser/Documents/My Games/Sid Meier's Civilization 5"
DLL="$GAMEDIR/Assets/DLC/Tournament Mod V12.3a + HumanizedAI/CvGameCore_Expansion2.dll"
OUT=$ROOT/runs/live/$(date +%Y%m%d-%H%M%S)
mkdir -p "$OUT"
touch "$OUT/.start"
md5sum < "$DLL" | cut -d' ' -f1 > "$OUT/dll.md5"
snap run --shell steam -c "exec \"\$HOME/civ5-direct-launch.sh\" \"\$@\"" sh "$PFX" "$DISPLAY" "CIV5_GAME=$GAMEDIR" SteamEnv=1
echo "exit $?" > "$OUT/game.exit"
if [ -n "$(find "$MYGAMES/Logs/Lua.log" -newer "$OUT/.start" 2>/dev/null)" ]; then
	cp -p "$MYGAMES"/Logs/*.log "$MYGAMES"/Logs/*.csv "$OUT"/ 2>/dev/null
	cp -p "$MYGAMES/ModUserData/HumanizedAI-1.db" "$OUT"/ 2>/dev/null
else
	echo "no new Lua.log" >> "$OUT/game.exit"
fi
rm -f "$OUT/.start"
