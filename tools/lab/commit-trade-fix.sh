#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
git commit -m 'Trade: a war declared on first contact during a trade unit step no longer frees the unit inside its own setXY' -- CvGameCoreDLL_Expansion2/CvTradeClasses.cpp
git log --format='%h %G? %s' -1 | cut -c1-120
