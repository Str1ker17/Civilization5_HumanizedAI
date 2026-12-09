#!/bin/sh
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
NAME=${1:?usage: roundtrip.sh NAME SEED SAVETURN ENDTURN [start|end]}
SEED=${2:?} S=${3:?} E=${4:?} AT=${5:-end}
R=${HWORK:-$REPO/runs/headless}/rt
OPTS=${OPTS:-"GAMEOPTION_AI_TWEAKS=0 GAMEOPTION_NO_BARBARIANS=1 GAMEOPTION_NO_ESPIONAGE=1 GAMEOPTION_NO_LEAGUES=1 GAMEOPTION_DUEL_STUFF=1 GAMEOPTION_TOURNAMENT_MODE=1 GAMEOPTION_LIMITATION_COMBAT_EXPERIENCE=1 GAMEOPTION_LIMITATION_NON_AGGRESSION_PACTS=1 GAMEOPTION_LIMITATION_RA=1 GAMEOPTION_EXPENSIVE_SCIENTISTS_FOR_FAITH=1 GAMEOPTION_RESTRICTION_ON_LIBERATION_OF_CS=1"}
MAP=${MAP:-'Assets\Maps\Pangaea.lua'}
MISTAKES=${MISTAKES:-1=HANDICAP_DEITY,2=HANDICAP_DEITY,3=HANDICAP_DEITY,4=HANDICAP_DEITY}
CIVS=${CIVS:-CIVILIZATION_ROME,CIVILIZATION_GREECE,CIVILIZATION_EGYPT,CIVILIZATION_CHINA}
MINORS=${MINORS:-4}
mkdir -p "$R"
win() {
	printf 'Z:%s' "$1" | sed 's|/|\\|g'
}
host() {
	part=$1 turns=$2
	shift 2
	rm -rf "${R:?}/$NAME-$part"
	RUN=$R/$NAME-$part nice -n 19 ionice -c 3 timeout 3600 "$REPO/Headless/run.sh" --seed "$SEED" --turns "$turns" \
		--map "$MAP" --worldsize WORLDSIZE_TINY --speed GAMESPEED_STANDARD --handicap HANDICAP_PRINCE \
		--civs "$CIVS" --minors "$MINORS" \
		--mistakes "$MISTAKES" --options "$OPTS" --quiet "$@" > "$R/$NAME-$part.out" 2>&1 || echo "host exit $?" >> "$R/$NAME-$part.out"
}
host a "$S" --save-turn "$S" --save-at "$AT" --save "$(win "$R/$NAME-a.Civ5Save")" &
pa=$!
host c "$E" --save-turn "$S" --save-at "$AT" --save "$(win "$R/$NAME-c.Civ5Save")"
wait $pa
host b "$E" --load "$(win "$R/$NAME-a.Civ5Save")"
grep -h -E '^(save|load): (wrote|header)|done turn|host exit' "$R/$NAME-a.out" "$R/$NAME-c.out" "$R/$NAME-b.out"
python3 -I "$REPO/Headless/tools/save/rtcmp.py" "$R/$NAME-c/Logs" "$R/$NAME-a/Logs" "$R/$NAME-b/Logs"
