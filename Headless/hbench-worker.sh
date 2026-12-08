#!/bin/sh
set -u
N=${1:?usage: hbench-worker.sh WORKER}
REPO=$(cd "$(dirname "$0")/.." && pwd)
H=${HWORK:-$REPO/runs/headless}
RUNS=${RUNS:-$REPO/runs}
Q=${HQUEUE:-$H/queue.txt}
PROTON="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files"
WINE=$PROTON/bin/wine
GAME="$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"
W=$H/work/w$N
WINEPREFIX=$H/pfx/w$N
WINEDEBUG=-all
WINEDLLOVERRIDES='mscoree,mshtml=;winedbg.exe=d'
export WINEPREFIX WINEDEBUG WINEDLLOVERRIDES
mkdir -p "$H/pfx" "$H/work"
[ -d "$WINEPREFIX" ] || "$WINE" wineboot -i > /dev/null 2>&1
win() {
	printf 'Z:%s' "$1" | sed 's|/|\\|g'
}
clean() {
	case $1 in
	"$H"/work/w[0-9]*|"$RUNS"/h8-*) rm -rf -- "$1" ;;
	*) echo "refusing to remove $1"; exit 1 ;;
	esac
}
prep() {
	clean "$1"
	mkdir -p "$1"
	cp "$H/db/Civ5DebugDatabase.db" "$1/"
	ln -s "$H/db/Localization-Merged.db" "$1/Localization-Merged.db"
}
host() {
	dir=$1
	shift
	(cd "$dir" && nice -n 19 ionice -c 3 "$WINE" "$(win "$H/bin/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$dll")" \
		--db "$(win "$dir/Civ5DebugDatabase.db")" --locdb "$(win "$dir/Localization-Merged.db")" --cache "$(win "$dir")" \
		--mistakes "$mistakes" "$@" --journal-out journal.hj --quiet) > "$dir/host.out" 2>&1
}
mapscript() {
	case $1 in
	tpan) echo 'Assets\Maps\Pangaea.lua' ;;
	tfra) echo 'Assets\Maps\Fractal.lua' ;;
	tarc) echo 'Assets\Maps\Archipelago.lua' ;;
	tcon) echo 'Assets\Maps\Continents.lua' ;;
	tfc) echo 'Assets\Maps\Four_Corners.lua' ;;
	tring) echo 'Assets\Maps\Ring.lua' ;;
	esac
}
civset() {
	case ${1:--} in
	-|std) echo CIVILIZATION_ROME,CIVILIZATION_GREECE,CIVILIZATION_EGYPT,CIVILIZATION_CHINA ;;
	war) echo CIVILIZATION_HUNS,CIVILIZATION_MONGOL,CIVILIZATION_ASSYRIA,CIVILIZATION_ZULU ;;
	mix) echo CIVILIZATION_HUNS,CIVILIZATION_ENGLAND,CIVILIZATION_EGYPT,CIVILIZATION_CHINA ;;
	*) echo "$1" ;;
	esac
}
WINEPATH=$(win "$GAME")
export WINEPATH
mistakes="1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY"
touch "$Q"
while :; do
	job=$(flock "$Q.lock" sh -c "sed -i '/^[[:space:]]*\$/d' \"\$1\"; head -n 1 \"\$1\"; sed -i 1d \"\$1\"" sh "$Q")
	if [ -z "$job" ]; then
		[ -e "$Q.stop" ] && break
		sleep 10
		continue
	fi
	read -r name mode map seed dll turns minors civs extra <<JOB
$job
JOB
	case $mode in
	duelr|scenr) opts="GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_RAGING_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1" ;;
	dueln|scen) opts="GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_NO_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1" ;;
	peacen) opts="GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_ALWAYS_PEACE=1 GAMEOPTION_NO_MAJOR_COOPERATION=1 GAMEOPTION_NO_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1" ;;
	peacer) opts="GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_ALWAYS_PEACE=1 GAMEOPTION_NO_MAJOR_COOPERATION=1 GAMEOPTION_RAGING_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1" ;;
	*) echo "$name $mode $map seed $seed bad mode" | flock "$H/log.lock" tee -a "$H/h.log"; continue ;;
	esac
	[ -n "${extra:-}" ] && [ "$extra" != - ] && opts="$opts $(printf '%s' "$extra" | tr ',' ' ')"
	out=$RUNS/h8-$name-$mode-$map-s$seed
	start=$(date +%s)
	case $mode in
	scen|scenr)
		IFS=- read -r bmap bseed bturn bcivs <<BASE
${minors:?}
BASE
		mkdir -p "$H/scen"
		base=$H/scen/$mode-$minors-$(md5sum < "$dll" | cut -c1-8)$(printf '%s' "${extra:+-$extra}" | tr -c 'A-Za-z0-9_-' '_')
		civlist=$(civset "$bcivs")
		script=$(mapscript "$bmap")
		(
			flock 9
			if [ ! -s "$base.Civ5Save" ]; then
				prep "$W"b
				host "$W"b --seed "$bseed" --turns "$bturn" --map "$script" --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
					--civs "$civlist" --minors 4 --options "$opts" --save "$(win "$base.tmp")" --save-at end
				[ -s "$base.tmp" ] && mv "$base.tmp" "$base.Civ5Save"
				clean "$W"b
			fi
		) 9> "$base.lock"
		prep "$W"
		printf 'SCEN_RESEED = %s\nSCEN_NAME = "%s"\ndofile([[%s]])\ndofile([[%s]])\n' "$seed" "$map" "$(win "$REPO/Headless/scen/arena.lua")" "$(win "$REPO/Headless/scen/$map.lua")" > "$W/scen.lua"
		turns=$((bturn + ${turns:-10}))
		if [ -s "$base.Civ5Save" ]; then
			host "$W" --load "$(win "$base.Civ5Save")" --lua "$(win "$W/scen.lua")" --turns "$turns"
			rc=$?
		else
			echo "no base save $base" > "$W/host.out"
			rc=1
		fi
		;;
	*)
		civlist=$(civset "${civs:--}")
		script=$(mapscript "$map")
		[ -z "$script" ] && { echo "$name $mode $map seed $seed bad map" | flock "$H/log.lock" tee -a "$H/h.log"; continue; }
		prep "$W"
		host "$W" --seed "$seed" --turns "${turns:-200}" --map "$script" --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
			--civs "$civlist" --minors "${minors:-4}" --options "$opts"
		rc=$?
		;;
	esac
	end=$(date +%s)
	clean "$out"
	mkdir -p "$out"
	for f in "$W"/Logs/Humanized*.csv "$W"/Logs/EconomicMonitorLog.csv "$W"/Logs/EconomicCityMonitorLog.csv "$W"/Logs/CityStrategyAILog.csv \
		"$W"/Logs/ReligionLog.csv "$W"/Logs/TechAILog.csv "$W"/Logs/PlayerTacticalAILog.csv "$W"/Logs/PlayerHomelandAILog.csv \
		"$W"/Logs/OperationalAILog.csv "$W"/Logs/DiplomacyAI_War_Log.csv "$W"/Logs/DiplomacyAI_Messages_Log.csv; do
		[ -e "$f" ] && mv "$f" "$out/"
	done
	for f in Lua.log host.out; do
		[ -e "$W/$f" ] && mv "$W/$f" "$out/"
	done
	[ -e "$W/journal.hj" ] && gzip -1 -c "$W/journal.hj" > "$out/journal.hj.gz"
	md5sum < "$dll" | cut -d' ' -f1 > "$out/dll.md5"
	printf 'name %s\nmode %s\nmap %s\nseed %s\nturns %s\nminors %s\ncivs %s\noptions %s\ndll %s\n' "$name" "$mode" "$map" "$seed" "${turns:-200}" "${minors:-4}" "$civlist" "$opts" "$dll" > "$out/run.txt"
	md5sum < "$H/bin/Headless.exe" | cut -d' ' -f1 > "$out/host.md5"
	st=failed
	[ $rc -eq 0 ] && { grep -q "done turn ${turns:-200}" "$out/host.out" || grep -q '^game over' "$out/host.out"; } && st="done"
	echo "$name $mode $map seed $seed $st (w$N) $((end - start))s" | flock "$H/log.lock" tee -a "$H/h.log"
	clean "$W"
done
echo "worker w$N done"
