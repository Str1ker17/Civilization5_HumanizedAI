import json, sys
import numpy as np
from PIL import Image, ImageDraw
exec(open('/home/striker/tmp/claude/civ5/work/3d/t/fitcam.py').read().split("for k, a, b in zip(keys, obs, proj(x, pw)):")[0].replace("print(", "(lambda *a, **k: None)("))
camx = x
w_png, plots_json, out = sys.argv[1], sys.argv[2], sys.argv[3]
want = sys.argv[4].split(',')
P = json.load(open(plots_json))
g = Image.open('/home/striker/tmp/claude/civ5/work/3d/game-4k.png').convert('RGB')
o = Image.open(w_png).convert('RGB')
tiles = []
for row in P:
    x_, y_, ter, feat, hl, mt, imp, occ = row[:8]
    vis = row[8] if len(row) > 10 else 1
    k = ('MTN' if mt else ter.replace('TERRAIN_', '')) + ('/' + feat.replace('FEATURE_', '') if feat else '') + ('/hill' if hl else '')
    if k not in want:
        continue
    gx, gy = proj(camx, [W(x_, y_)])[0]
    if not (200 < gx < 3640 and 200 < gy < 1960):
        continue
    if gx > 2600 and gy < 1150:
        continue
    b = (int(gx) - 200, int(gy) - 150, int(gx) + 200, int(gy) + 150)
    t = Image.new('RGB', (810, 330), (255, 255, 255))
    t.paste(g.crop(b), (0, 0)); t.paste(o.crop(b), (410, 0))
    ImageDraw.Draw(t).text((4, 304), '%d,%d %s %s occ=%d vis=%d' % (x_, y_, k, imp, occ, vis), fill=(0, 0, 0))
    tiles.append(t)
cols = 3
rows = (len(tiles) + cols - 1) // cols
S = Image.new('RGB', (cols * 820, rows * 340), (255, 255, 255))
for i, t in enumerate(tiles):
    S.paste(t, ((i % cols) * 820, (i // cols) * 340))
S.save(out, quality=90)
print(len(tiles))
