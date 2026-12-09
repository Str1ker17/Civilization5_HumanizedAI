#!/bin/sh
set -u
SAVE=${1:?usage: rd-shot.sh SAVE LOOKAT OUTPNG}
LOOKAT=${2:?}
OUTPNG=$(readlink -f "${3:?}")
WT=/projects/personal/civ5_humanized_ai
RD=$HOME/snap/steam/common/civ5-rd
HERE=$(cd "$(dirname "$0")" && pwd)
SLOTDIR=$HOME/snap/steam/common/civ5-par/p99
PFX=$SLOTDIR/pfx
MYGAMES="$PFX/drive_c/users/steamuser/Documents/My Games/Sid Meier's Civilization 5"
GFX=$MYGAMES/GraphicsSettingsDX11.ini
SAVES="$MYGAMES/Saves/single"
WINESERVER="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files/bin/wineserver"
DISP=:178
SW=${SW:-1920}
SH=${SH:-1080}
NAME=rd-$(basename "$SAVE")
mkdir -p "$SAVES" "$RD/cap"
cp "$SAVE" "$SAVES/$NAME"
cp "$GFX" "$GFX.rd-backup"
gfx() {
	sed -i "s/^$1 = .*\r\$/$1 = $2\r/" "$GFX"
}
gfx FullScreen 0
gfx WindowResX "$SW"
gfx WindowResY "$SH"
gfx AllowSM41 1
gfx AllowSM50 1
gfx EnableShadows 1
gfx EnableSoftShadows 1
gfx OverlayLevel 2
gfx ShadowLevel 3
gfx ReflectionLevel 3
gfx TextureQuality 1
gfx FOWLevel 3
gfx TerrainDetailLevel 3
gfx TerrainTessLevel 2
gfx TerrainShadowQuality 3
gfx TerrainWaterQuality 2
gfx MSAASamples ${MSAA:-4}
touch "$RD/cap/.start"
sh "$WT/tools/game/slotgame.sh" p99 "${DLL:-/home/striker/tmp/claude/civ5/dlls/dll-gen61.dll}"
if [ -z "${NOTRACE:-}" ]; then
	AP=$RD/apitrace/apitrace-14.0-win32/lib/wrappers
	cp "$AP/dxgitrace.dll" "$AP/dxgi.dll" "$AP/d3d11.dll" "$SLOTDIR/game/"
	rm -f "$RD/cap/civ5.trace"
fi
systemd-run --user --scope -q -p CPUWeight=idle Xvfb "$DISP" -screen 0 "${SW}x${SH}x24" -nolisten tcp -extension RANDR > /dev/null 2>&1 &
xvfb=$!
i=0
while [ ! -S "/tmp/.X11-unix/X${DISP#:}" ] && [ $i -lt 40 ]; do
	sleep 0.5
	i=$((i + 1))
done
cd "$WT" || exit 1
if [ -z "${NOTRACE:-}" ]; then
	XENV="PROTON_USE_WINED3D=1 WINEDLLOVERRIDES=d3d11,dxgi=n,b;winepulse.drv=d;winealsa.drv=d TRACE_FILE=Z:\\home\\striker\\snap\\steam\\common\\civ5-rd\\cap\\civ5.trace"
else
	XENV="WINEDLLOVERRIDES=winepulse.drv=d;winealsa.drv=d"
fi
START_TIMEOUT=${START_TIMEOUT:-2400} WINDOW_TIMEOUT=${WINDOW_TIMEOUT:-600} SLOT=p99 XVFB_DISPLAY=$DISP XVFB_ENV=$XENV WINDOW_X=$SW WINDOW_Y=$SH SLOT_LOWGFX=0 GAMEVIEW_SET=1 GAMEVIEW='' \
	LOAD="C:\\users\\steamuser\\Documents\\My Games\\Sid Meier's Civilization 5\\Saves\\single\\$NAME" \
	TURNS=1 VIEW=1 LOOKAT=$LOOKAT ZOOM=${ZOOM:-0} TURN_TIMEOUT=${SETTLE:-90} OUT=${RUNOUT:-$HOME/tmp/claude/civ5/work/3d/rd/game-run} \
	sg render -c "nice -n 19 sh $HERE/autoplay-ap.sh" 2>&1 | tail -6
sleep 5
xwd -root -display "$DISP" | convert xwd:- "$OUTPNG"
echo "shot $OUTPNG"
sleep ${HOLD:-15}
i=0
while false; do
	sleep 5
	i=$((i + 1))
done
sleep 10
find "$RD/cap" /tmp/RenderDoc -newer "$RD/cap/.start" -type f 2>/dev/null | head
snap run --shell steam -c "WINEPREFIX=\"\$1\" \"\$2\" -k" sh "$PFX" "$WINESERVER" > /dev/null 2>&1
sleep 3
kill "$xvfb"
cp "$GFX.rd-backup" "$GFX"
rm -f "$SLOTDIR/game/dxgitrace.dll" "$SLOTDIR/game/dxgi.dll" "$SLOTDIR/game/d3d11.dll"
ls -la "$RD/cap/civ5.trace" 2>&1
echo "closed, graphics settings restored"
