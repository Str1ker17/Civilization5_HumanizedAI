import json, sys
import numpy as np
from PIL import Image
SQ3, R3 = 3 ** .5, 74
TAG, PNG, P = sys.argv[1], sys.argv[2], json.loads(sys.argv[3])
FOGC = np.array([146, 182, 243]) / 255.0
def proj(X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080
g = np.asarray(Image.open(PNG).convert('RGB'), np.float32) / 255
r = np.asarray(Image.open('t/%s-w.png' % TAG).convert('RGB'), np.float32) / 255
pts = []
rad = int(max(12, min(45, P.get('hexw', 410) * .11)))
for row in json.load(open('t/%s-plots.json' % TAG)):
    x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
    rev = row[9] if len(row) > 9 else 1
    if occ or imp or not rev or mt or feat or ter in ('TERRAIN_COAST', 'TERRAIN_OCEAN'):
        continue
    cx, cy = proj((x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3)
    if not (230 < cx < 3610 and 60 < cy < 2050):
        continue
    sl = (slice(int(cy) - rad, int(cy) + rad), slice(int(cx) - rad, int(cx) + rad))
    gm = np.median(g[sl].reshape(-1, 3), 0); rm = np.median(r[sl].reshape(-1, 3), 0)
    d = FOGC - rm
    pts.append((cy, float(((gm - rm) * d).sum() / max((d * d).sum(), 1e-6)), vis))
for lo in range(0, 2160, 270):
    sel = [p[1] for p in pts if lo <= p[0] < lo + 270]
    if sel:
        print('  y %4d-%4d n=%2d extra haze needed median %.3f' % (lo, lo + 270, len(sel), np.median(sel)))
