#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
RUNS=$ROOT/runs
ARCH=$ROOT/runs/archive
cd "$RUNS"
for s in "$@"; do
	case "$s" in
	hunW17a | hunW17av | hunW17b | hunW17c | hunW17d | hunW18L | hunW18bL | hunW18i | hunW18s | hunW18v | hunW18v2 | hunZ16step0 | hunX17v | hunZ17v | hunW19u | hunW19v | hunW19w | hunW19x | hunW19y | hunW19z | hunW20x | hunH14 | hunH15 | hunH21 | hunW18 | hunW18a | hunW18b | hunW18c | hunW18d | hunW18e | hunW18f | hunW18g | hunW18h | hunW18j | hunW18k | hunW18m | hunW18n | hunW19 | hunW19a | hunW19b | hunW19c | hunW19d | hunW19e | hunW19f | hunW20 | hunW20S) ;;
	*) echo "not allowed: $s"; exit 1 ;;
	esac
	out="$ARCH/h8-$s.tar.zst"
	if [ -e "$out" ]; then
		echo "exists $out"
		exit 1
	fi
	n=$(find . -maxdepth 1 -type d -name "h8-$s-*" | wc -l)
	[ "$n" -gt 0 ] || continue
	find . -maxdepth 1 -type d -name "h8-$s-*" | sed 's#^\./##' | sort > "$ARCH/h8-$s.dirs"
	tar -C "$RUNS" -cf - -T "$ARCH/h8-$s.dirs" | nice -n 19 zstd -15 -T4 -q -o "$out"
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
