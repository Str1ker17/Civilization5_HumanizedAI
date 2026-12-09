import json, sys
import numpy as np
from PIL import Image, ImageFilter
P = json.loads(sys.argv[1]); shot = sys.argv[2]
SQ3 = 3 ** .5; R3 = 74
im = Image.open(shot).convert('L')
L = np.asarray(im).astype(float)
B = np.asarray(im.filter(ImageFilter.GaussianBlur(4))).astype(float)
R = np.clip(L - B, 0, 30)
FW, FH = P['W'], P['H']
def proj(pts, foc, cx, cy):
    e, D, tx, tz = np.radians(P['elev']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = pts - cam; z = d @ fwd
    return np.stack([(d @ right) / z * foc + cx, cy - (d @ up) / z * foc], 1)
pts = []
for y in range(-40, 80):
    for x in range(-10, 60):
        X = (x + (.5 if y & 1 else 0)) * SQ3 * R3; Z = -y * 1.5 * R3
        if abs(X - P['tx']) > 2600 or abs(Z - P['tz']) > 2600: continue
        for k in range(3):
            a0, a1 = np.radians(60 * k), np.radians(60 * (k + 1))
            for t in np.linspace(.15, .85, 8):
                s0 = np.array([np.sin(a0), np.cos(a0)]) * (1 - t) + np.array([np.sin(a1), np.cos(a1)]) * t
                pts.append((X + R3 * s0[0], 0, Z + R3 * s0[1]))
pts = np.array(pts)
def score(foc, cx, cy):
    q = proj(pts, foc, cx, cy)
    ok = (q[:, 0] > 60) & (q[:, 0] < FW - 60) & (q[:, 1] > 60) & (q[:, 1] < FH - 160)
    q = q[ok].astype(int)
    return R[q[:, 1], q[:, 0]].mean()
best = max((score(P['foc'] * f, P['cx'] + dx, P['cy'] + dy), P['foc'] * f, P['cx'] + dx, P['cy'] + dy) for f in np.arange(.97, 1.031, .01) for dx in range(-12, 13, 4) for dy in range(-48, 49, 4))
print('coarse', best)
for step in (2, 1, .5):
    improved = True
    while improved:
        improved = False
        for df, dx, dy in [(s * step * 3, 0, 0) for s in (-1, 1)] + [(0, s * step, 0) for s in (-1, 1)] + [(0, 0, s * step) for s in (-1, 1)]:
            c = (best[1] + df, best[2] + dx, best[3] + dy)
            sc = score(*c)
            if sc > best[0] + 1e-6: best = (sc,) + c; improved = True
print('best', best)
P.update(foc=round(best[1], 2), cx=round(best[2], 2), cy=round(best[3], 2))
P['hexw'] = round(SQ3 * R3 * P['foc'] / P['D'], 2)
print(json.dumps(P))
