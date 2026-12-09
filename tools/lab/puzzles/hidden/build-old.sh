#!/bin/sh
set -eu
GEN=${1:?usage: build-old.sh GEN}
REPO=$(cd "$(dirname "$0")/../../../.." && pwd)
DLLS=${CIV5_WORK:-$HOME/tmp/claude/civ5}/dlls
SRC=$DLLS/src-gen$GEN
WT=${CIV5_WORK:-$HOME/tmp/claude/civ5}/wt-g$GEN
OUT=$DLLS/dll-gen${GEN}k2.dll
base=$(cat "$SRC/base.txt")
[ -e "$WT" ] || git -C "$REPO" worktree add -q --detach "$WT" "$base"
[ -e "$WT/.toolchain" ] || ln -s "$REPO/.toolchain" "$WT/.toolchain"
cd "$WT"
git diff --quiet || { echo "worktree $WT is dirty"; exit 1; }
git apply "$SRC/tree.diff"
for f in "$SRC"/*.cpp "$SRC"/*.h; do
	cmp -s "$f" "CvGameCoreDLL_Expansion2/$(basename "$f")" || { echo "differs from src-gen$GEN: $(basename "$f")"; exit 1; }
done
python3 "$REPO/tools/lab/puzzles/hidden/kind2.py" CvGameCoreDLL_Expansion2/HumanizedTactics.cpp
python3 "$REPO/tools/lab/puzzles/hidden/kind3.py" CvGameCoreDLL_Expansion2/HumanizedTactics.cpp
tools/build/build.sh > "$DLLS/build-logs/gen${GEN}k2.log" 2>&1
cp CvGameCoreDLL_Expansion2/BuildOutput/VS2013_ModWin32/CvGameCore_Expansion2.dll "$OUT"
cp CvGameCoreDLL_Expansion2/BuildOutput/VS2013_ModWin32/CvGameCore_Expansion2.pdb "$DLLS/dll-gen${GEN}k2.pdb"
md5sum "$OUT"
