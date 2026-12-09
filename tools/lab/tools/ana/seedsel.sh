#!/bin/sh
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
cd "$ROOT" || exit 1
S=${CIV5_WORK:-$HOME/tmp/claude/civ5}
mkdir -p "$S/runs-sel"
for p in "$@"; do
	pre=${p%%:*}; seeds=${p#*:}
	for d in runs/h8-"$pre"-*; do
		s=${d##*-s}
		case " $seeds " in *" $s "*) ln -sfn "$PWD/$d" "$S/runs-sel/$(basename "$d" | sed "s/h8-$pre-/h8-$pre$(echo "$seeds" | tr -d ' ')-/")" ;; esac
	done
done
