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
WINEPATH=$(win "$GAME")
export WINEPATH
touch "$Q"
while :; do
	job=$(flock "$Q.lock" sh -c "sed -i '/^[[:space:]]*\$/d' \"\$1\"; head -n 1 \"\$1\"; sed -i 1d \"\$1\"" sh "$Q")
	if [ -z "$job" ]; then
		[ -e "$Q.stop" ] && break
		sleep 10
		continue
	fi
	read -r name mode map seed dll turns minors <<JOB
$job
JOB
	case $mode in
	duelr) opts="GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_RAGING_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1" ;;
	dueln) opts="GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_NO_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1" ;;
	peacen) opts="GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_ALWAYS_PEACE=1 GAMEOPTION_NO_MAJOR_COOPERATION=1 GAMEOPTION_NO_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1" ;;
	peacer) opts="GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_ALWAYS_PEACE=1 GAMEOPTION_NO_MAJOR_COOPERATION=1 GAMEOPTION_RAGING_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1" ;;
	*) echo "$name $mode $map seed $seed bad mode" | flock "$H/log.lock" tee -a "$H/h.log"; continue ;;
	esac
	case $map in
	tpan) script='Assets\Maps\Pangaea.lua' ;;
	tfra) script='Assets\Maps\Fractal.lua' ;;
	tarc) script='Assets\Maps\Archipelago.lua' ;;
	tcon) script='Assets\Maps\Continents.lua' ;;
	tfc) script='Assets\Maps\Four_Corners.lua' ;;
	tring) script='Assets\Maps\Ring.lua' ;;
	*) echo "$name $mode $map seed $seed bad map" | flock "$H/log.lock" tee -a "$H/h.log"; continue ;;
	esac
	mistakes="1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY"
	out=$RUNS/h8-$name-$mode-$map-s$seed
	clean "$W"
	mkdir -p "$W"
	cp "$H/db/Civ5DebugDatabase.db" "$W/"
	ln -s "$H/db/Localization-Merged.db" "$W/Localization-Merged.db"
	start=$(date +%s)
	(cd "$W" && nice -n 19 ionice -c 3 "$WINE" "$(win "$H/bin/Headless.exe")" --game "$(win "$GAME")" --dll "$(win "$dll")" \
		--db "$(win "$W/Civ5DebugDatabase.db")" --locdb "$(win "$W/Localization-Merged.db")" --cache "$(win "$W")" \
		--seed "$seed" --turns "${turns:-200}" --map "$script" --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
		--civs CIVILIZATION_ROME,CIVILIZATION_GREECE,CIVILIZATION_EGYPT,CIVILIZATION_CHINA --minors "${minors:-4}" \
		--mistakes "$mistakes" --options "$opts" --journal-out journal.hj --quiet) > "$W/host.out" 2>&1
	rc=$?
	end=$(date +%s)
	clean "$out"
	mkdir -p "$out"
	mv "$W"/Logs/* "$out"/ 2>/dev/null
	for f in Lua.log host.out; do
		[ -e "$W/$f" ] && mv "$W/$f" "$out/"
	done
	[ -e "$W/journal.hj" ] && gzip -1 -c "$W/journal.hj" > "$out/journal.hj.gz"
	md5sum < "$dll" | cut -d' ' -f1 > "$out/dll.md5"
	md5sum < "$H/bin/Headless.exe" | cut -d' ' -f1 > "$out/host.md5"
	st=failed
	[ $rc -eq 0 ] && { grep -q "done turn ${turns:-200}" "$out/host.out" || grep -q '^game over' "$out/host.out"; } && st="done"
	echo "$name $mode $map seed $seed $st (w$N) $((end - start))s" | flock "$H/log.lock" tee -a "$H/h.log"
	clean "$W"
done
echo "worker w$N done"
