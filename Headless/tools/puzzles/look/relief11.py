import json, sys
import numpy as np
from PIL import Image, ImageFilter
P = json.loads(sys.argv[1]); w_png, plots_json, game_png = sys.argv[2:5]
SQ3 = 3 ** .5; R3 = 74
FW, FH = P['W'], P['H']
def W(x, y): return np.array([(x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3])
def proj(X, Z):
    e, D, tx, tz = np.radians(P['elev']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; z = d @ fwd
    return (d @ right) / z * P['foc'] + P['cx'], P['cy'] - (d @ up) / z * P['foc']
def lum(f):
    a = np.asarray(Image.open(f).convert('RGB')).astype(float) @ [.3, .59, .11]
    b = np.asarray(Image.fromarray(a.astype(np.uint8)).filter(ImageFilter.GaussianBlur(6))).astype(float)
    return a, a - b
G, Gh = lum(game_png); O, Oh = lum(w_png)
out = {}
for row in json.load(open(plots_json)):
    x_, y_, ter, feat, hl, mt, imp, occ, vis = row[:9]
    if occ or imp or not vis or feat or mt: continue
    k = ter.replace('TERRAIN_', '') + ('/hill' if hl else '')
    gx, gy = proj(*W(x_, y_))
    r = 22
    if not (r * 3 < gx < FW - r * 3 and r * 3 < gy < FH - 160): continue
    sl = (slice(int(gy) - r, int(gy) + r), slice(int(gx) - r, int(gx) + r))
    if (O[sl] < 3).mean() > .2: continue
    out.setdefault(k, []).append((G[sl].std(), O[sl].std(), Gh[sl].std(), Oh[sl].std()))
for k, v in sorted(out.items()):
    v = np.array(v)
    print('%-14s n=%2d std game %.1f page %.1f | fine game %.1f page %.1f' % (k, len(v), *v.mean(0)))
