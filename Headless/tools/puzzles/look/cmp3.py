import json, os, sys
import numpy as np
from PIL import Image
os.environ['SUN'] = '1'
src = open('t/lightfit.py').read().split("G, A, N, C, S = [], [], [], [], []")[0]
sys.argv = ['x', '0']
exec(src)
TAG = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1] != '0' else os.environ.get('TAG', 'g2')
for si, (n, cont, png) in enumerate(SHOTS):
    P = cams[n]
    g = np.asarray(Image.open(png).convert('RGB'), np.float32) / 255
    r = np.asarray(Image.open('t/%s-%s-w.png' % (TAG, n)).convert('RGB'), np.float32) / 255
    a = np.asarray(Image.open('t/dbg1-%s-w.png' % n).convert('RGB'), np.float32) / 255
    nm = np.asarray(Image.open('t/dbg2-%s-w.png' % n).convert('RGB'), np.float32) / 255 * 2 - 1
    F = faces(CUBE[cont])
    rows = {}
    for row in json.load(open('t/dbg1-%s-plots.json' % n)):
        x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
        if not vis or occ or imp or feat or ter in ('TERRAIN_COAST', 'TERRAIN_OCEAN'):
            continue
        X = (x + (.5 if y & 1 else 0)) * SQ3 * R3; Z = -y * 1.5 * R3
        cx, cy = proj(P, X, Z)
        if not (230 < cx < 3610 and 270 < cy < 1940):
            continue
        sl = (slice(int(cy) - 45, int(cy) + 45), slice(int(cx) - 45, int(cx) + 45))
        aa = a[sl].reshape(-1, 3); nn = nm[sl].reshape(-1, 3); nn = nn / np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-6)
        al = dec(aa); lum = al @ np.array([.3, .59, .11])
        mo = np.clip((al + (1 - lum[:, None]) * .02) * cube(F, nn), 0, None) ** (1 / 2.2)
        k = ('MTN' if mt else ter[8:]) + ('/hill' if hl else '')
        rows.setdefault(k, []).append((np.median(g[sl].reshape(-1, 3), 0), np.median(r[sl].reshape(-1, 3), 0), np.median(mo, 0)))
    print('==', n, cont)
    for k, v in sorted(rows.items()):
        v = np.array(v)
        print('  %-14s n=%2d game %s render %s model %s' % (k, len(v), (v[:, 0].mean(0) * 255).round(0), (v[:, 1].mean(0) * 255).round(0), (v[:, 2].mean(0) * 255).round(0)))
