#!/bin/sh
set -eu

ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
BASE=$ROOT/runs
CUTOFF=2026-12-03
APPLY=0

for arg in "$@"; do
	case "$arg" in
	--apply) APPLY=1 ;;
	--before=????-??-??*) CUTOFF=${arg#--before=} ;;
	--base=*/runs) BASE=${arg#--base=} ;;
	*) echo "usage: civ5-pack-runs.sh [--base=DIR/runs] [--before=YYYY-MM-DD[ HH:MM]] [--apply]" >&2; exit 2 ;;
	esac
done

[ -d "$BASE" ] || { echo "no $BASE" >&2; exit 1; }
exec 9>"$BASE/.pack.lock"
flock -n 9 || { echo "another pack run holds $BASE/.pack.lock" >&2; exit 1; }

TMP=$(mktemp -d "${TMPDIR:-/tmp}/civ5-pack.XXXXXX")
LIST=$TMP/dirs
FILES=$TMP/files
cleanup() {
	[ -f "$LIST" ] && rm -- "$LIST"
	[ -f "$FILES" ] && rm -- "$FILES"
	rmdir -- "$TMP"
}
trap cleanup EXIT

find "$BASE" -mindepth 1 -maxdepth 1 -type d \( -name 'h8-*' -o -name 'b8-*' \) ! -newermt "$CUTOFF" -print | sort > "$LIST"

dirs=0
packed=0
before=0
after=0
while read -r dir; do
	case "$dir" in
	"$BASE"/h8-?*|"$BASE"/b8-?*) ;;
	*) echo "refusing $dir" >&2; exit 1 ;;
	esac
	[ -e "$dir/logs.tar.zst" ] && continue
	find "$dir" -mindepth 1 -maxdepth 1 -type f ! -name journal.hj.gz ! -name run.txt ! -name host.out \
		! -name dll.md5 ! -name host.md5 ! -name 'logs.tar.zst*' -printf '%f\n' | sort > "$FILES"
	[ -s "$FILES" ] || continue
	dirs=$((dirs + 1))
	size=$(cd "$dir" && xargs -d '\n' -a "$FILES" stat -c %s -- | awk '{s += $1} END {print s + 0}')
	before=$((before + size))
	if [ "$APPLY" -eq 0 ]; then
		continue
	fi
	tar -C "$dir" -cf - -T "$FILES" | zstd -q -10 -T2 -o "$dir/logs.tar.zst.part"
	count=$(zstd -dc "$dir/logs.tar.zst.part" | tar -tf - | wc -l)
	if [ "$count" -ne "$(wc -l < "$FILES")" ]; then
		echo "verify failed in $dir: $count entries" >&2
		exit 1
	fi
	mv -- "$dir/logs.tar.zst.part" "$dir/logs.tar.zst"
	while read -r name; do
		case "$name" in
		''|.|..|*/*) echo "bad name '$name' in $dir" >&2; exit 1 ;;
		esac
		rm -- "$dir/$name"
	done < "$FILES"
	after=$((after + $(stat -c %s "$dir/logs.tar.zst")))
	packed=$((packed + 1))
done < "$LIST"

echo "runs before $CUTOFF with loose logs: $dirs, logs $((before / 1000000)) MB"
if [ "$APPLY" -eq 1 ]; then
	echo "packed $packed runs into logs.tar.zst: $((after / 1000000)) MB"
else
	echo "dry run, nothing changed; add --apply to pack"
fi
