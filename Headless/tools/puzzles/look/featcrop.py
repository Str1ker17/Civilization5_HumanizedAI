import json, sys, numpy as np
from PIL import Image
SQ3, R3 = 3 ** .5, 74
TAG, SHOT, PNG, FEAT = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
def proj(P, X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080
cams = {l.split(' ', 1)[0]: json.loads(l.split(' ', 1)[1]) for l in open('shots/cams.txt') if l.strip()}
P = cams[SHOT]
g = Image.open(PNG).convert('RGB'); o = Image.open('t/%s-%s-w.png' % (TAG, SHOT)).convert('RGB')
tiles = []
for row in json.load(open('t/%s-%s-plots.json' % (TAG, SHOT))):
    x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
    ok = (FEAT == 'MTN' and mt) or (FEAT != 'MTN' and feat == FEAT)
    if ok and not occ:
        cx, cy = proj(P, (x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3)
        if 230 < cx < 3610 and 150 < cy < 2000:
            b = (int(cx) - 220, int(cy) - 170, int(cx) + 220, int(cy) + 170)
            t = Image.new('RGB', (440, 690), 'white'); t.paste(g.crop(b), (0, 0)); t.paste(o.crop(b), (0, 350))
            tiles.append(t)
tiles = tiles[:6]
W = Image.new('RGB', (450 * len(tiles), 690), 'white')
for i, t in enumerate(tiles): W.paste(t, (450 * i, 0))
W.save('t/%s-%s-%s.jpg' % (TAG, SHOT, FEAT.lower().replace('feature_', '')), quality=90)
print(len(tiles))
