#!/bin/sh
set -u
R=$1
shift
for pre in "$@"; do
	for d in "$R"/h8-"$pre"-dueln-*; do
		m=$(sed -n 's/.*WAR_STOCK=\([0-9]*\).*/\1/p' "$d/run.txt")
		if [ -f "$d/HumanizedUnitLog.csv" ]; then
			cat "$d/HumanizedUnitLog.csv"
		else
			zstd -dc "$d/logs.tar.zst" | tar -xOf - HumanizedUnitLog.csv
		fi | awk -F', ' -v m="$m" '$1 == "199" && $2 == "end" && $6 >= 18 && $6 <= 22 { p = $3 + 0; if (int(m / 2 ^ p) % 2 == 0) print $6, $5 }'
	done
done | sort | uniq -c | sort -rn
