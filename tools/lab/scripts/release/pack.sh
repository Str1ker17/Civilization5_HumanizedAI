#!/bin/sh
set -eu
SCRATCH=${CIV5_WORK:-$HOME/tmp/claude/civ5}/dlls
DLL=${1:?usage: civ5-pack.sh DLL ZIPNAME}
ZIPNAME=${2:?usage: civ5-pack.sh DLL ZIPNAME}
MODNAME="Tournament Mod V12.3a + HumanizedAI"
SRC="$HOME/snap/steam/common/civ5-play/best/Assets/DLC/$MODNAME"
WORKTREE=$(cd "$(dirname "$0")/../../../.." && pwd)
if [ ! -d "$WORKTREE/Override" ] || [ ! -d "$WORKTREE/Mods" ]; then
	echo "no Override or Mods in $WORKTREE" >&2
	exit 1
fi
case $ZIPNAME in
*/*|.*|'') echo "zip name must be a plain file name" >&2; exit 1 ;;
esac
OUT="$SCRATCH/$ZIPNAME"
[ -f "$DLL" ] || { echo "no dll $DLL" >&2; exit 1; }
[ -d "$SRC" ] || { echo "no mod folder $SRC" >&2; exit 1; }
[ ! -e "$OUT" ] || { echo "$OUT already exists, not overwriting" >&2; exit 1; }
STAGE=$(mktemp -d "$SCRATCH/pack.XXXXXX")
case $STAGE in
"$SCRATCH"/pack.*) ;;
*) echo "unexpected stage dir $STAGE" >&2; exit 1 ;;
esac
cleanup() {
	case $STAGE in
	"$SCRATCH"/pack.*) rm -r -- "$STAGE" ;;
	esac
}
trap cleanup EXIT
mkdir "$STAGE/$MODNAME"
rsync -a --exclude='*.dll.*' --exclude='*.pdb' --exclude='/tmp/' --exclude='/ui_check.bat' "$SRC/" "$STAGE/$MODNAME/"
for d in Override Mods; do
	rsync -a "$WORKTREE/$d/" "$STAGE/$MODNAME/$d/"
done
[ -f "$STAGE/$MODNAME/UI/ReplayViewer.lua" ] || { echo "no UI/ReplayViewer.lua in $SRC" >&2; exit 1; }
cp -- "$WORKTREE/tmp/ui/ReplayViewer.lua" "$STAGE/$MODNAME/UI/ReplayViewer.lua"
cp -- "$DLL" "$STAGE/$MODNAME/CvGameCore_Expansion2.dll"
echo "dll $(md5sum < "$STAGE/$MODNAME/CvGameCore_Expansion2.dll" | cut -c1-8)"
(cd "$STAGE" && zip -q -r -9 "$OUT" "$MODNAME")
echo "zip $OUT $(wc -c < "$OUT") bytes md5 $(md5sum < "$OUT" | cut -c1-32)"
unzip -Z1 "$OUT" | cut -d/ -f2 | sort | uniq -c | tr '\n' ' '
echo
