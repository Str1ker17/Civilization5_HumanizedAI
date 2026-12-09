import sys
import numpy as np
from PIL import Image
g = np.asarray(Image.open('/home/striker/tmp/claude/civ5/work/3d/game-4k.png').convert('RGB')).astype(float)
o = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(float)
R = {'jungle': (1700, 1950, 2250, 2700), 'jungle2': (1550, 1700, 2100, 2500), 'grass-se': (1950, 2050, 2350, 2700), 'forest-nw': (700, 860, 700, 1000), 'hills-w': (560, 700, 400, 700), 'plains-farm': (900, 1050, 1300, 1700)}
for k, (y0, y1, x0, x1) in R.items():
    for nm, a in (('game', g), ('ours', o)):
        a = a[y0:y1, x0:x1].reshape(-1, 3)
        a = a[a.sum(1) > 5]
        if not len(a):
            continue
        l = a.mean(1)
        print('%-12s %s mean %s p10 %5.1f p50 %5.1f p90 %5.1f sat %4.1f' % (k, nm, a.mean(0).round(0), np.percentile(l, 10), np.percentile(l, 50), np.percentile(l, 90), (a.max(1) - a.min(1)).mean()))
