#!/bin/sh
set -eu
C=$HOME/snap/steam/common
R=$C/civ5-rd
P="$C/.local/share/Steam/steamapps/common/Proton 11.0"
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$R/cap" "$R/layer"
if [ ! -d "$R/proton11-wow64" ]; then
	cp -al "$P" "$R/proton11-wow64.tmp"
	for f in "$R/proton11-wow64.tmp"/*; do
		[ -f "$f" ] && cp --remove-destination "$P/$(basename "$f")" "$f"
	done
	rm -f "$R/proton11-wow64.tmp/files/lib/wine/i386-unix/wine" "$R/proton11-wow64.tmp/files/lib/wine/i386-unix/wine-preloader"
	python3 - "$R/proton11-wow64.tmp/steampipe_fixups.json" <<'EOF'
import json, sys
p = sys.argv[1]
d = json.load(open(p))
d['no_write_paths'] = [x for x in d['no_write_paths'] if x not in ('files/lib/wine/i386-unix/wine', 'files/lib/wine/i386-unix/wine-preloader')]
json.dump(d, open(p, 'w'))
EOF
	mv "$R/proton11-wow64.tmp" "$R/proton11-wow64"
fi
cp "$HERE"/launch.sh "$HERE"/launch-old.sh "$HERE"/launch-rdwin.sh "$R/"
chmod +x "$R"/launch*.sh
echo "proton copy and launchers in $R"
