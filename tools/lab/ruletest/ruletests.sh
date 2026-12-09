#!/bin/sh
set -u
R=${CIV5_WORK:-$HOME/tmp/claude/civ5}/ruletest
D=${DLL:-${CIV5_WORK:-$HOME/tmp/claude/civ5}/dlls/dll-gen62.dll}
P=GAMEOPTION_HUMANIZED_
TAG=${1:?usage: ruletests.sh RUNTAG}
run() {
	rname=$1 rsave=$2 rturn=$3 ropts=$4
	out=$R/runs/$TAG-$rname
	[ -d "$out" ] && return
	"$R"/load-opt.sh "$R/saves/$rsave" $((rturn + 1)) "$D" "$out" "$ropts" > /dev/null
}
while read -r test save turn rule; do
	case $rule in
	focus) opts="${P}FOCUS_THREAT=2 ${P}HIDDEN_GARRISON=2" ;;
	heal) opts="${P}HEAL_SPOT=2" ;;
	blocker) opts="${P}CS_BLOCKER=2" ;;
	avoid) opts="${P}AVOID_HOSTILE_CS=2" ;;
	pull) opts="${P}REGROUP_PULL=2" ;;
	lux) opts="${P}PILLAGE_CS_LUX=2" ;;
	*) continue ;;
	esac
	[ -s "$R/saves/$save" ] || { echo "no save $save"; continue; }
	run "$test-base" "$save" "$turn" ""
	run "$test-$rule" "$save" "$turn" "$opts"
	echo "done $test $rule"
done <<LIST
13.5 13.5-hunW16-dueln-tcon-s24-t100.Civ5Save 101 focus
13.7 13.7-hunW16-dueln-tcon-s19-t71.Civ5Save 72 focus
13.20 13.20-hunW16-dueln-tpan-s23-t136.Civ5Save 137 focus
13.15 13.15-hunW16-dueln-tfc-s29-t145.Civ5Save 146 focus
13.15 13.15-hunW16-dueln-tfc-s29-t145.Civ5Save 146 blocker
13.1 13.1-hunW16-dueln-tcon-s22-t151.Civ5Save 152 heal
13.16 13.16-hunW16-duelr-tcon-s25-t92.Civ5Save 93 heal
13.5 13.5-hunW16-dueln-tcon-s24-t100.Civ5Save 101 heal
13.18 13.18-hunW16-dueln-tpan-s19-t183.Civ5Save 184 avoid
13.19 13.19-hunW16-dueln-tpan-s21-t164.Civ5Save 165 avoid
13.14 13.14-hunW16-dueln-tcon-s25-t164.Civ5Save 165 pull
13.17 13.17-hunW16-dueln-tfc-s24-t137.Civ5Save 138 lux
LIST
