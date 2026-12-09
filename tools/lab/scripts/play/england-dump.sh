#!/bin/sh
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
cd "$HOME/tmp/claude/civ5-wt-assy" || exit 1
export SLOT=p99 XVFB_DISPLAY=:199 TURNS=9999 DUMP_FROM=1 DUMP_TO=207
export LOAD="C:\\users\\steamuser\\Documents\\My Games\\Sid Meier's Civilization 5\\Saves\\single\\eng-T001.Civ5Save"
export DUMP="eng-T%03d"
export XVFB_ENV="MESA_VK_WSI_DEBUG=sw DXVK_CONFIG=d3d9.presentInterval=0 WINEDLLOVERRIDES=winepulse.drv=d;winealsa.drv=d"
export OUT="$ROOT/runs/mp-england-1/dump"
exec nice -n 19 ionice -c 3 ./autoplay.sh
