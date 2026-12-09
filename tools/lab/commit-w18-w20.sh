#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
git commit -m 'WIP rules W18-W20: gift to friendly city-states and mixed armies (W18), focus threat model, avoid hostile city-states, city-state blocker, city-state luxury pillage, safe pillage and scout safety on by default (W19, W20), keep army, hidden garrison, heal spot, regroup pull, worst roll and two turn city as off options, a land campaign from a coastal rally is no longer judged naval, snapshots carry heal, walls, castle, era, pillaged plots and every enemy that can strike our units, no pillage flag on plots of a team at peace' -- \
	CvGameCoreDLL_Expansion2/HumanizedEconomy.cpp CvGameCoreDLL_Expansion2/HumanizedPlan.cpp CvGameCoreDLL_Expansion2/HumanizedTactics.cpp \
	CvGameCoreDLL_Expansion2/HumanizedWar.cpp CvGameCoreDLL_Expansion2/HumanizedWar.h
git commit -m 'Headless host: --options also apply after --load, build.sh writes to OUT when it is set' -- \
	Headless/HostMain.cpp Headless/build.sh
git commit -m 'WIP bench tools: losses come from journal combat deaths, disbands from the economy log, loss records keep the phase and the killer' -- \
	Headless/tools/bench/lossmap.py Headless/tools/bench/lossrecords.py
git commit -m 'WIP puzzle tools: lost units come from journal deaths, economy disbands are labelled, pickloss covers every loss type per attack or defense and takes the most typical loss of a cell' -- \
	Headless/tools/puzzles/addafter.py Headless/tools/puzzles/losses.py Headless/tools/puzzles/pack.py Headless/tools/puzzles/pickloss.py
git log --format='%h %G? %s' -4 | cut -c1-120
