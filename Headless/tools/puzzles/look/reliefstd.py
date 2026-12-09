import json, sys
import numpy as np
from PIL import Image, ImageFilter
SQ3, R3 = 3 ** .5, 74
TAG = sys.argv[1]
cams = {l.split(' ', 1)[0]: json.loads(l.split(' ', 1)[1]) for l in open('shots/cams.txt') if l.strip()}
SH = [('asia', 'shots/asia-s64-t076.png'), ('snow', 'shots/snow-s43-t146.png'), ('desert', 'shots/desert-s50-t175.png')]
def proj(P, X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080
res = {}
for n, png in SH:
    P = cams[n]
    BL = ImageFilter.GaussianBlur(6)
    g = np.asarray(Image.open(png).convert('L').filter(BL), np.float32)
    o = np.asarray(Image.open('t/%s-%s-w.png' % (TAG, n)).convert('L').filter(BL), np.float32)
    for row in json.load(open('t/%s-%s-plots.json' % (TAG, n))):
        x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
        if occ or imp or feat or not vis or not (hl or mt):
            continue
        cx, cy = proj(P, (x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3)
        if not (300 < cx < 3540 and 300 < cy < 1900):
            continue
        sl = (slice(int(cy) - 110, int(cy) + 110), slice(int(cx) - 150, int(cx) + 150))
        k = 'MTN' if mt else 'hill'
        res.setdefault(k, []).append((g[sl].std(), o[sl].std(), np.percentile(g[sl], 90) - np.percentile(g[sl], 10), np.percentile(o[sl], 90) - np.percentile(o[sl], 10)))
for k, v in res.items():
    v = np.array(v)
    print(k, 'n', len(v), 'luma std game %.1f ours %.1f | p90-p10 game %.1f ours %.1f' % tuple(v.mean(0)))
