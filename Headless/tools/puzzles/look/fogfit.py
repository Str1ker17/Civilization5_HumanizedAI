import json, sys
import numpy as np
from PIL import Image
exec(open('/home/striker/tmp/claude/civ5/work/3d/t/fitcam.py').read().split("for k, a, b in zip(keys, obs, proj(x, pw)):")[0].replace("print(", "(lambda *a, **k: None)("))
camx = x
P = json.load(open(sys.argv[2]))
g = np.asarray(Image.open('/home/striker/tmp/claude/civ5/work/3d/game-4k.png').convert('RGB')).astype(float) / 255
o = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(float) / 255
for want in (0, 1):
    A, B = [], []
    for row in P:
        x_, y_, ter, feat, hl, mt, imp, occ, vis = row[:9]
        if vis != want or occ or imp or 'COAST' in ter or 'OCEAN' in ter or (len(sys.argv) > 3 and ('FOREST' in feat or 'JUNGLE' in feat)):
            continue
        gx, gy = proj(camx, [W(x_, y_)])[0]
        if not (100 < gx < 3740 and 150 < gy < 1950) or (gx > 2600 and gy < 1150):
            continue
        r = 60
        a = o[int(gy) - r:int(gy) + r:4, int(gx) - r:int(gx) + r:4].reshape(-1, 3)
        b = g[int(gy) - r:int(gy) + r:4, int(gx) - r:int(gx) + r:4].reshape(-1, 3)
        k = (a.sum(1) > .03) & ((b.max(1) - b.min(1)) < .45)
        A.append(a[k]); B.append(b[k])
    if not A:
        continue
    A, B = np.concatenate(A), np.concatenate(B)
    X = np.c_[A, np.ones(len(A))]
    M = np.linalg.lstsq(X, B, rcond=None)[0]
    res = B - X @ M
    print('vis' if want else 'fog', 'n', len(A), 'rms', np.sqrt((res ** 2).mean()).round(3))
    print(' M (rows: from r,g,b,1 -> cols r,g,b)'); print(M.round(3))
    lum = A @ [.3, .59, .11]
    for s in (0, .3, .5, .7, 1):
        Y = np.c_[A * (1 - s) + lum[:, None] * s, np.ones(len(A))]
        q = np.linalg.lstsq(np.c_[np.ones(len(A)) * 0 + 1, ].T if False else Y, B, rcond=None)
    sat = lambda c: (c.max(1) - c.min(1)).mean()
    print(' mean ours', A.mean(0).round(3), 'game', B.mean(0).round(3), 'sat ours', sat(A).round(3), 'game', sat(B).round(3))
