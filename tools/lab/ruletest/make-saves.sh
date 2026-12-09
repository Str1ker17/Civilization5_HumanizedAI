#!/bin/sh
set -u
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
R=$ROOT/runs
S=${CIV5_WORK:-$HOME/tmp/claude/civ5}/ruletest/saves
while read -r tag game turn; do
	out=$S/$tag-$game-t$turn.Civ5Save
	[ -s "$out" ] && continue
	echo "== $tag $game $turn"
	"$HOME"/tmp/claude/civ5/scripts/saves/pos-save.sh "$R/h8-$game" "$turn" "$out"
done <<LIST
13.5 hunW16-dueln-tcon-s24 100
13.7 hunW16-dueln-tcon-s19 71
13.20 hunW16-dueln-tpan-s23 136
13.15 hunW16-dueln-tfc-s29 145
13.1 hunW16-dueln-tcon-s22 151
13.16 hunW16-duelr-tcon-s25 92
13.18 hunW16-dueln-tpan-s19 183
13.19 hunW16-dueln-tpan-s21 164
13.14 hunW16-dueln-tcon-s25 164
13.17 hunW16-dueln-tfc-s24 137
LIST
echo all-saves-done
