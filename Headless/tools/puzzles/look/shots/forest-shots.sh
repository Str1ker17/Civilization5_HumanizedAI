#!/bin/sh
set -u
S=/home/striker/tmp/claude/civ5/scripts/saves
R=/projects/personal/civ5_humanized_ai/runs
D=/home/striker/tmp/claude/civ5/work/3d
O=$D/shots
one() {
	name=$1
	run=$2
	turn=$3
	dll=$(sed -n 's/^dll //p' "$R/$run/run.txt")
	systemd-run --user --scope -q -p CPUWeight=idle nice -n 19 sh "$S/pos-save.sh" "$R/$run" "$turn" "$O/$name-raw.Civ5Save" > "$O/$name-possave.log" 2>&1
	systemd-run --user --scope -q -p CPUWeight=idle nice -n 19 sh "$S/seat2.sh" "$O/$name-raw.Civ5Save" 1 "$O/$name-gunny.Civ5Save" 0 "$dll" > "$O/$name-seat.log" 2>&1
	echo "$name save: $(ls -la "$O/$name-gunny.Civ5Save" 2>&1)"
}
one jungle-s58-t113 h8-hunW18-duelr-tring-s58 112 &
one mixed-s56-t192 h8-hunW18-duelr-tpan-s56 191 &
one mixed-s64-t126 h8-hunW18-duelr-tpan-s64 125 &
one forest-s45-t025 h8-hunW18-dueln-tring-s45 24 &
wait
for spec in jungle-s58-t113:6,8 mixed-s56-t192:36,14 mixed-s64-t126:14,12 forest-s45-t025:35,11; do
	name=${spec%%:*}
	look=${spec#*:}
	[ -f "$O/$name-gunny.Civ5Save" ] || { echo "$name: no save"; continue; }
	DLL=/home/striker/tmp/claude/civ5/dlls/dll-gen61.dll SW=3840 SH=2160 SETTLE=90 sh "$D/game-shot.sh" "$O/$name-gunny.Civ5Save" "$look" "$O/$name.png" 2>&1 | tail -2
	echo "$name shot: $(ls -la "$O/$name.png" 2>&1)"
done
echo "forest shots finished"
