import json, sys
import numpy as np
from PIL import Image
P = json.loads(sys.argv[1])
w_png, plots_json, game_png = sys.argv[2], sys.argv[3], sys.argv[4]
SQ3 = 3 ** .5
R3 = 74
def W(x, y):
    return np.array([(x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3])
FW, FH = P.get('W', 3840), P.get('H', 2160)
FOC, CX, CY = P.get('foc', FH / 2 / np.tan(np.radians(P['fov']) / 2)), P.get('cx', FW / 2), P.get('cy', FH / 2)
K = FW / 3840
def proj(X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; z = d @ fwd
    return (d @ right) / z * FOC + CX, CY - (d @ up) / z * FOC
Pl = json.load(open(plots_json))
g = np.asarray(Image.open(game_png).convert('RGB')).astype(float)
o = np.asarray(Image.open(w_png).convert('RGB')).astype(float)
groups = {}
for row in Pl:
    x_, y_, ter, feat, hl, mt, imp, occ, vis = row[:9]
    if occ or imp:
        continue
    gx, gy = proj(*W(x_, y_))
    if not (150 * K < gx < FW - 150 * K and 200 * K < gy < FH - 310 * K):
        continue
    k = ('MTN' if mt else ter.replace('TERRAIN_', '')) + ('/' + feat.replace('FEATURE_', '') if feat else '') + ('/hill' if hl else '') + ('' if vis else ' FOG')
    r = round(45 * K)
    a = g[int(gy) - r:int(gy) + r, int(gx) - r:int(gx) + r].reshape(-1, 3)
    b = o[int(gy) - r:int(gy) + r, int(gx) - r:int(gx) + r].reshape(-1, 3)
    if (b.sum(1) < 3).mean() > .2:
        continue
    groups.setdefault(k, []).append((np.median(a, 0), np.median(b, 0)))
for k, v in sorted(groups.items()):
    a = np.mean([t[0] for t in v], 0); b = np.mean([t[1] for t in v], 0)
    print('%-24s n=%2d game %-16s ours %-16s ratio %s' % (k, len(v), a.round(0), b.round(0), (a / np.maximum(b, 1)).round(2)))
