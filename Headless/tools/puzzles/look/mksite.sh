#!/bin/sh
set -eu
SRC=${SRC:-/projects/personal/civ5_humanized_ai/Headless/tools/puzzles/site/index.html}
SITE=/home/striker/tmp/claude/civ5/work/3d/site
M3D=${1:-/home/striker/tmp/claude/civ5/work/3d/m3d24}
python3 - "$SRC" "$SITE/index.html" <<'EOF'
import sys
pre = '<!doctype html><html><head><meta charset=utf8><meta name=viewport content="width=device-width,initial-scale=1,viewport-fit=cover"><style>:root{color-scheme:light;box-sizing:border-box;padding-top:env(safe-area-inset-top,0px);padding-bottom:env(safe-area-inset-bottom,0px)}html{scroll-padding-top:env(safe-area-inset-top,0px)}body{margin:0;padding:0;font:14px -apple-system,BlinkMacSystemFont,sans-serif;background:#fff;color:#000}img{max-width:100%}[hidden]:not([hidden=until-found i]){display:none!important}</style></head><body>\n'
b = open(sys.argv[1], encoding='utf-8').read()
open(sys.argv[2], 'w', encoding='utf-8').write(pre + b + '\n</body></html>')
EOF
mkdir -p "$SITE/m3d"
cp -r "$M3D"/. "$SITE/m3d/"
echo "site ready: $(wc -c < "$SITE/index.html") bytes, m3d from $M3D"
