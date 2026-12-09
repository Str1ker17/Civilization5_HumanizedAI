import json, os, sys
import numpy as np
from PIL import Image
os.environ['SUN'] = '1'
src = open('t/lightfit.py').read().split("G, A, N, C, S = [], [], [], [], []")[0]
TAG = sys.argv[1]
sys.argv = ['x', '0']
exec(src)
FOGC = np.array([146, 182, 243]) / 255.0
pts = []
for si, (n, cont, png) in enumerate(SHOTS):
    P = cams[n]
    g = np.asarray(Image.open(png).convert('RGB'), np.float32) / 255
    r = np.asarray(Image.open('t/%s-%s-w.png' % (TAG, n)).convert('RGB'), np.float32) / 255
    for row in json.load(open('t/dbg1-%s-plots.json' % n)):
        x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
        rev = row[9] if len(row) > 9 else 1
        if occ or imp or not rev or ter in ('TERRAIN_COAST', 'TERRAIN_OCEAN') or feat or mt or ter in ('TERRAIN_SNOW',):
            continue
        X = (x + (.5 if y & 1 else 0)) * SQ3 * R3; Z = -y * 1.5 * R3
        cx, cy = proj(P, X, Z)
        if not (230 < cx < 3610 and 150 < cy < 2000):
            continue
        sl = (slice(int(cy) - 45, int(cy) + 45), slice(int(cx) - 45, int(cx) + 45))
        gm = np.median(g[sl].reshape(-1, 3), 0); rm = np.median(r[sl].reshape(-1, 3), 0)
        d = FOGC - rm
        h = float(((gm - rm) * d).sum() / max((d * d).sum(), 1e-6))
        res = gm - (rm + h * d)
        pts.append((n, vis, cy, h, np.abs(res).mean(), ter[8:] + ('/h' if hl else ''), gm, rm))
for vis in (1, 0):
    print('== visible' if vis else '== fogged')
    for lo in range(0, 2160, 270):
        sel = [p for p in pts if p[1] == vis and lo <= p[2] < lo + 270]
        if sel:
            hs = np.array([p[3] for p in sel]); rs = np.array([p[4] for p in sel])
            print('  y %4d-%4d n=%2d haze median %.3f mean %.3f  resid %.3f' % (lo, lo + 270, len(sel), np.median(hs), hs.mean(), rs.mean()))
for p in pts:
    if p[1] == 0:
        print('   fog', p[0], p[5], 'y %d' % p[2], 'h %.2f' % p[3], 'game', (p[6] * 255).round(0), 'ours', (p[7] * 255).round(0))
