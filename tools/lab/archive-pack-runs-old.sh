#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
RUNS=$ROOT/runs
ARCH=$ROOT/runs/archive
cd "$RUNS"
for s in hunPT hunRN hunCP hunB6 hunT7 hunT8 hunU8; do
	case "$s" in
	hunPT | hunRN | hunCP | hunB6 | hunT7 | hunT8 | hunU8) ;;
	*) exit 1 ;;
	esac
	out="$ARCH/h8-$s.tar.zst"
	if [ -e "$out" ]; then
		echo "exists $out"
		exit 1
	fi
	n=$(find . -maxdepth 1 -type d -name "h8-$s-*" | wc -l)
	[ "$n" -gt 0 ] || continue
	find . -maxdepth 1 -type d -name "h8-$s-*" | sed 's#^\./##' | sort > "$ARCH/h8-$s.dirs"
	tar -C "$RUNS" -cf - -T "$ARCH/h8-$s.dirs" | nice -n 19 zstd -19 -T8 -q -o "$out"
	zstd -tq "$out"
	want=$(find . -mindepth 2 -maxdepth 2 -path "./h8-$s-*" -type f -printf '%s %P\n' | sort -k2 | md5sum)
	got=$(zstd -dcq "$out" | tar -tvf - | awk '$1 !~ /^d/ {print $3, $6}' | sort -k2 | md5sum)
	if [ "$want" != "$got" ]; then
		echo "mismatch $s"
		exit 1
	fi
	echo "$s: $n dirs -> $(du -h "$out" | cut -f1)"
	while read -r d; do
		case "$d" in
		h8-"$s"-duel*) rm -r -- "${RUNS:?}/$d" ;;
		*) echo "skip $d" ;;
		esac
	done < "$ARCH/h8-$s.dirs"
done
df -h /
