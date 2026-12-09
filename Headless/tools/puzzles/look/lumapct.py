import json, sys, numpy as np
from PIL import Image
SQ3, R3 = 3 ** .5, 74
TAG, FEAT = sys.argv[1], sys.argv[2]; shots = sys.argv[3:]
cams = {l.split(' ', 1)[0]: json.loads(l.split(' ', 1)[1]) for l in open('shots/cams.txt') if l.strip()}
pngs = {l.split()[0]: l.split()[2] for l in open('t/shots.txt') if l.strip()}
def proj(P, X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080
G, O = [], []
for n in shots:
    P = cams[n]; gi = np.asarray(Image.open(pngs[n]).convert('L'), float); oi = np.asarray(Image.open('t/%s-%s-w.png' % (TAG, n)).convert('L'), float)
    for row in json.load(open('t/%s-%s-plots.json' % (TAG, n))):
        x, y, ter, ft, hl, mt, imp, occ, vis = row[:9]
        if ft != FEAT or not vis or occ or imp: continue
        cx, cy = proj(P, (x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3)
        if not (300 < cx < 3540 and 250 < cy < 1950): continue
        sl = (slice(int(cy) - 60, int(cy) + 60), slice(int(cx) - 80, int(cx) + 80))
        G.append(gi[sl].ravel()); O.append(oi[sl].ravel())
G = np.concatenate(G); O = np.concatenate(O)
q = [5, 10, 25, 50, 75, 90, 95]
print(FEAT[8:], 'pct', q)
print(' game', np.percentile(G, q).round().astype(int), 'mean %.0f' % G.mean())
print(' ours', np.percentile(O, q).round().astype(int), 'mean %.0f' % O.mean())
h1, e = np.histogram(G, bins=16, range=(0, 256)); h2, _ = np.histogram(O, bins=16, range=(0, 256))
print(' hist game', (h1 / h1.sum() * 100).round().astype(int))
print(' hist ours', (h2 / h2.sum() * 100).round().astype(int))
