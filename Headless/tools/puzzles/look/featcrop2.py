import json, sys, numpy as np
from PIL import Image
SQ3, R3 = 3 ** .5, 74
TAG, FEAT, LIMIT = sys.argv[1], sys.argv[2], int(sys.argv[3])
shots = sys.argv[4:]
cams = {l.split(' ', 1)[0]: json.loads(l.split(' ', 1)[1]) for l in open('shots/cams.txt') if l.strip()}
pngs = {l.split()[0]: l.split()[2] for l in open('t/shots.txt') if l.strip()}
def proj(P, X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080
tiles = []
for n in shots:
    P = cams[n]; g = Image.open(pngs[n]).convert('RGB'); o = Image.open('t/%s-%s-w.png' % (TAG, n)).convert('RGB')
    for row in json.load(open('t/%s-%s-plots.json' % (TAG, n))):
        x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
        if feat != FEAT or not vis or occ or imp: continue
        cx, cy = proj(P, (x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3)
        if 300 < cx < 3540 and 250 < cy < 1950:
            b = (int(cx) - 230, int(cy) - 170, int(cx) + 230, int(cy) + 170)
            t = Image.new('RGB', (460, 690), 'white'); t.paste(g.crop(b), (0, 0)); t.paste(o.crop(b), (0, 350)); tiles.append(t)
tiles = tiles[:LIMIT]
W = Image.new('RGB', (470 * len(tiles), 690), 'white')
for i, t in enumerate(tiles): W.paste(t, (470 * i, 0))
W.save('t/%s-%s.jpg' % (TAG, FEAT[8:].lower()), quality=88); print(len(tiles))
