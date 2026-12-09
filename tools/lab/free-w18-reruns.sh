#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BASE=$ROOT/runs
cd "$BASE"
df -h /
for d in h8-hunW18L-* h8-hunW18bL-* h8-hunW18i-* h8-hunW18m-* h8-hunW18n-* \
	h8-hunW18k-dueln-tcon-s65 h8-hunW18k-dueln-tcon-s66 h8-hunW18k-dueln-tfc-s65 h8-hunW18k-dueln-tfc-s66 \
	h8-hunW18k-dueln-tpan-s63 h8-hunW18k-dueln-tpan-s64 h8-hunW18k-dueln-tpan-s65 h8-hunW18k-dueln-tpan-s66 \
	h8-hunW18k-dueln-tring-s65 h8-hunW18k-dueln-tring-s66 h8-hunW18k-duelr-tcon-s61 h8-hunW18k-duelr-tcon-s65 \
	h8-hunW18k-duelr-tcon-s66 h8-hunW18k-duelr-tfc-s62 h8-hunW18k-duelr-tfc-s65 h8-hunW18k-duelr-tfc-s66 \
	h8-hunW18k-duelr-tpan-s65 h8-hunW18k-duelr-tpan-s66 h8-hunW18k-duelr-tring-s61 h8-hunW18k-duelr-tring-s65 \
	h8-hunW18k-duelr-tring-s66; do
	[ -d "$d" ] || continue
	case "$d" in
	h8-hunW18L-duel* | h8-hunW18bL-duel* | h8-hunW18i-duel* | h8-hunW18m-duel* | h8-hunW18n-duel* | h8-hunW18k-duel*)
		rm -r -- "${BASE:?}/$d"
		;;
	*)
		echo "skip $d"
		;;
	esac
done
df -h /
