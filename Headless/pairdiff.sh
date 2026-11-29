#!/bin/sh
set -u
NAME=${1:?usage: pairdiff.sh NAME [MAXTURN]}
T=${2:-199}
D=$(cd "$(dirname "$0")" && pwd)
R=${RUNS:-$D/../runs}
same=0
diff=0
miss=0
for mode in dueln duelr; do
	for m in tpan tfra; do
		for s in 1 2 3 4 5 6 7 8; do
			a=$R/b8-$NAME-$mode-$m-s$s
			b=$R/h8-$NAME-$mode-$m-s$s
			if [ ! -e "$a/EconomicMonitorLog.csv" ] || [ ! -e "$b/EconomicMonitorLog.csv" ]; then
				miss=$((miss + 1))
				continue
			fi
			if res=$(python3 -I "$D/tools/hostdiff.py" "$a" "$b" "$T"); then
				same=$((same + 1))
				echo "$mode $m s$s $res"
			else
				diff=$((diff + 1))
				echo "$mode $m s$s DIFF"
				echo "$res" | sed 's/^/    /'
			fi
		done
	done
done
echo "identical $same, different $diff, missing $miss"
