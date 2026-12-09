#!/bin/sh
set -u
SAVE=${1:?usage: game-shot.sh SAVE LOOKAT OUTPNG [VIEW]}
LOOKAT=${2:?}
OUTPNG=${3:?}
GAMEVIEW=${4:-}
WT=/projects/personal/civ5_humanized_ai
SLOTDIR=$HOME/snap/steam/common/civ5-par/p99
PFX=$SLOTDIR/pfx
MYGAMES="$PFX/drive_c/users/steamuser/Documents/My Games/Sid Meier's Civilization 5"
GFX=$MYGAMES/GraphicsSettingsDX9.ini
SAVES="$MYGAMES/Saves/single"
WINESERVER="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files/bin/wineserver"
DISP=:177
SW=${SW:-1920}
SH=${SH:-1200}
NAME=shot-$(basename "$SAVE")
mkdir -p "$SAVES"
cp "$SAVE" "$SAVES/$NAME"
cp "$GFX" "$GFX.shot-backup"
gfx() {
	sed -i "s/^$1 = .*\r\$/$1 = $2\r/" "$GFX"
}
if [ "${MAXGFX:-1}" = 1 ]; then
	gfx OverlayLevel 2
	gfx ShadowLevel 3
	gfx ReflectionLevel 3
	gfx TextureQuality 1
	gfx FOWLevel 3
	gfx TerrainDetailLevel 3
	gfx TerrainTessLevel 2
	gfx TerrainShadowQuality 3
	gfx TerrainWaterQuality 2
	gfx MSAASamples 8
fi
sh "$WT/tools/game/slotgame.sh" p99 "${DLL:-/home/striker/tmp/claude/civ5/dlls/dll-gen47.dll}"
systemd-run --user --scope -q -p CPUWeight=idle Xvfb "$DISP" -screen 0 "${SW}x${SH}x24" -nolisten tcp > /dev/null 2>&1 &
xvfb=$!
i=0
while [ ! -S "/tmp/.X11-unix/X${DISP#:}" ] && [ $i -lt 40 ]; do
	sleep 0.5
	i=$((i + 1))
done
cd "$WT" || exit 1
SLOT=p99 XVFB_DISPLAY=$DISP WINDOW_X=$SW WINDOW_Y=$SH SLOT_LOWGFX=0 GAMEVIEW_SET=1 GAMEVIEW=$GAMEVIEW \
	LOAD="C:\\users\\steamuser\\Documents\\My Games\\Sid Meier's Civilization 5\\Saves\\single\\$NAME" \
	TURNS=1 VIEW=1 LOOKAT=$LOOKAT ZOOM=${ZOOM:-0} TURN_TIMEOUT=${SETTLE:-60} OUT=$HOME/tmp/claude/civ5/work/3d/game-run \
	sg render -c "nice -n 19 sh ./tools/game/autoplay.sh" 2>&1 | tail -6
sleep 5
xwd -root -display "$DISP" | convert xwd:- "$OUTPNG"
echo "shot $OUTPNG"
snap run --shell steam -c "WINEPREFIX=\"\$1\" \"\$2\" -k" sh "$PFX" "$WINESERVER" > /dev/null 2>&1
sleep 3
kill "$xvfb"
cp "$GFX.shot-backup" "$GFX"
echo "closed, graphics settings restored"
