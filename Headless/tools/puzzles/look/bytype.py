import json, sys
import numpy as np
from PIL import Image
exec(open('/home/striker/tmp/claude/civ5/work/3d/t/fitcam.py').read().split("for k, a, b in zip(keys, obs, proj(x, pw)):")[0].replace("print(", "(lambda *a, **k: None)("))
camx = x
w_png, plots_json = sys.argv[1], sys.argv[2]
P = json.load(open(plots_json))
g = np.asarray(Image.open('/home/striker/tmp/claude/civ5/work/3d/game-4k.png').convert('RGB')).astype(float)
o = np.asarray(Image.open(w_png).convert('RGB')).astype(float)
groups = {}
for row in P:
    x_, y_, ter, feat, hl, mt, imp, occ = row[:8]
    vis = row[8] if len(row) > 10 else 1
    if occ or imp:
        continue
    gx, gy = proj(camx, [W(x_, y_)])[0]
    if not (100 < gx < 3740 and 150 < gy < 1950):
        continue
    if gx > 2600 and gy < 1150:
        continue
    k = ('MTN' if mt else ter.replace('TERRAIN_', '')) + ('/' + feat.replace('FEATURE_', '') if feat else '') + ('/hill' if hl else '') + ('' if vis else ' FOG')
    r = 45
    a = g[int(gy) - r:int(gy) + r, int(gx) - r:int(gx) + r].reshape(-1, 3)
    b = o[int(gy) - r:int(gy) + r, int(gx) - r:int(gx) + r].reshape(-1, 3)
    if (b.sum(1) < 3).mean() > .2:
        continue
    groups.setdefault(k, []).append((np.median(a, 0), np.median(b, 0)))
for k, v in sorted(groups.items()):
    a = np.mean([t[0] for t in v], 0); b = np.mean([t[1] for t in v], 0)
    print('%-22s n=%2d game %-16s ours %-16s ratio %s' % (k, len(v), a.round(0), b.round(0), (a / np.maximum(b, 1)).round(2)))
