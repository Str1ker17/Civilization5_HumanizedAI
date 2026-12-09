import json, sys
import numpy as np
from PIL import Image
ours = sys.argv[1] if len(sys.argv) > 1 else '/home/striker/tmp/claude/civ5/work/3d/t/f1.png'
P = json.load(open('/home/striker/tmp/claude/civ5/work/3d/t/plots.json'))
src = np.array([[634, 296], [1000, 296], [1732, 603], [1732, 1059], [1972, 851]], float)
dst = np.array([[840, 200], [1200, 190], [1900, 590], [1960, 1040], [2100, 830]], float)
A = []
for (x, y), (u, v) in zip(src, dst):
    A.append([x, y, 1, 0, 0, 0, -u * x, -u * y, -u])
    A.append([0, 0, 0, x, y, 1, -v * x, -v * y, -v])
H = np.linalg.svd(np.array(A))[2][-1].reshape(3, 3)
H /= H[2, 2]
def hm(x, y):
    w = H @ [x, y, 1]
    return w[0] / w[2], w[1] / w[2]
for (x, y), (u, v) in zip(src, dst):
    print('fit', (x, y), (u, v), np.round(hm(x, y)))
g = np.asarray(Image.open('/home/striker/tmp/claude/civ5/work/3d/game-4k.png').convert('RGB')).astype(float)
o = np.asarray(Image.open(ours).convert('RGB')).astype(float)
groups = {}
for x, y, ter, feat, hl, mt, imp, occ, (sx, sy) in P:
    if occ or imp or mt:
        continue
    gx, gy = hm(sx, sy)
    if not (60 < sx < 3780 and 120 < sy < 2040 and 60 < gx < 3780 and 120 < gy < 1900):
        continue
    if gx > 2900 and gy < 1000:
        continue
    k = ter.replace('TERRAIN_', '') + ('/' + feat.replace('FEATURE_', '') if feat else '') + ('/hill' if hl else '')
    r = 40
    a = g[int(gy) - r:int(gy) + r, int(gx) - r:int(gx) + r].reshape(-1, 3).mean(0)
    b = o[int(sy) - r:int(sy) + r, int(sx) - r:int(sx) + r].reshape(-1, 3).mean(0)
    groups.setdefault(k, []).append((a, b))
for k, v in sorted(groups.items()):
    a = np.mean([t[0] for t in v], 0); b = np.mean([t[1] for t in v], 0)
    print('%-22s n=%2d game %s ours %s ratio %s' % (k, len(v), a.round(0), b.round(0), (a / np.maximum(b, 1)).round(2)))
