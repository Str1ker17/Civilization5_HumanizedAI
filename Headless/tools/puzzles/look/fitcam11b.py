import json, subprocess, sys
import numpy as np
from PIL import Image, ImageFilter
name, shot = sys.argv[1], sys.argv[2]
base = json.loads(subprocess.check_output(['python3', 'cam11.py', 'mixed64']))
P = json.loads(subprocess.check_output(['python3', 'cam11.py', name, 'shots/cams.txt']))
for k in ('elev', 'D', 'W', 'H', 'foc', 'cx', 'cy', 'tiltAdd'):
    P[k] = base[k]
src = open('fitcam11.py').read().split('best = max(')[0]
sys.argv = ['x', json.dumps(P), shot]
exec(src)
Rb = np.asarray(Image.fromarray(np.clip(R * 8, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))).astype(float)
def sc(cx, cy):
    q = proj(pts, P['foc'], cx, cy)
    ok = (q[:, 0] > 60) & (q[:, 0] < FW - 60) & (q[:, 1] > 60) & (q[:, 1] < FH - 160)
    q = q[ok].astype(int)
    return Rb[q[:, 1], q[:, 0]].mean()
best = max((sc(cx, cy), cx, cy) for cx in np.arange(base['cx'] - 40, base['cx'] + 41, 4) for cy in np.arange(base['cy'] - 40, base['cy'] + 41, 4))
for st in (2, 1, .5):
    for dx, dy in ((st, 0), (-st, 0), (0, st), (0, -st)) * 3:
        s = sc(best[1] + dx, best[2] + dy)
        if s > best[0]: best = (s, best[1] + dx, best[2] + dy)
print(name, 'base score %.2f' % sc(base['cx'], base['cy']), 'best %.2f cx %.1f cy %.1f' % best)
P.update(cx=round(best[1], 1), cy=round(best[2], 1)); P['hexw'] = round(3 ** .5 * 74 * P['foc'] / P['D'], 2)
print(name, json.dumps(P))
