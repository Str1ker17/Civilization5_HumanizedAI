import json, sys, numpy as np
from PIL import Image, ImageFilter
SQ3, R3 = 3 ** .5, 74
TAG = sys.argv[1]; shots = sys.argv[2:]
cams = {l.split(' ', 1)[0]: json.loads(l.split(' ', 1)[1]) for l in open('shots/cams.txt') if l.strip()}
pngs = {l.split()[0]: l.split()[2] for l in open('t/shots.txt') if l.strip()}


def proj(P, X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080


BL = (0,)
for feat in ('FEATURE_FOREST', 'FEATURE_JUNGLE'):
    res = {b: ([], []) for b in BL}
    lum = ([], [])
    nwin = 0
    PG, PO = [], []
    for n in shots:
        P = cams[n]
        gi = Image.open(pngs[n]).convert('L'); oi = Image.open('t/%s-%s-w.png' % (TAG, n)).convert('L')
        imgs = {b: (np.asarray(gi.filter(ImageFilter.GaussianBlur(b)) if b else gi, float), np.asarray(oi.filter(ImageFilter.GaussianBlur(b)) if b else oi, float)) for b in BL}
        for row in json.load(open('t/%s-%s-plots.json' % (TAG, n))):
            x, y, ter, ft, hl, mt, imp, occ, vis = row[:9]
            if ft != feat or not vis or occ or imp:
                continue
            X, Z = (x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3
            for dx, dz in ((-.42, .42), (.42, .42), (-.55, -.1), (.55, -.1)):
                cx, cy = proj(P, X + dx * R3, Z + dz * R3)
                if not (300 < cx < 3540 and 250 < cy < 1950):
                    continue
                sl = (slice(int(cy) - 28, int(cy) + 28), slice(int(cx) - 40, int(cx) + 40))
                g0 = imgs[0][0][sl]
                if (g0 > 175).mean() > .08 or (g0 < 12).mean() > .05:
                    continue
                nwin += 1
                for b, (g, o) in imgs.items():
                    res[b][0].append(g[sl].std()); res[b][1].append(o[sl].std())
                lum[0].append(g0.mean()); lum[1].append(imgs[0][1][sl].mean()); PG.append(g0.ravel()); PO.append(imgs[0][1][sl].ravel())
    if nwin:
        q = [5, 10, 25, 50, 75, 90, 95]
        print(feat[8:], 'win', nwin)
        print(' game', np.percentile(np.concatenate(PG), q).round().astype(int))
        print(' ours', np.percentile(np.concatenate(PO), q).round().astype(int))
