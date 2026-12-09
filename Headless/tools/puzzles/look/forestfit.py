import json, sys, os
import numpy as np
from PIL import Image, ImageFilter
SQ3, R3 = 3 ** .5, 74
TAG = sys.argv[1]
names = sys.argv[2:]
cams = {l.split(' ', 1)[0]: json.loads(l.split(' ', 1)[1]) for l in open('shots/cams.txt') if l.strip()}
shots = {l.split()[0]: l.split()[2] for l in open('t/shots.txt') if l.strip()}
def proj(P, X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080
res = {}
for n in names:
    wp = 't/%s-%s-w.png' % (TAG, n)
    if not os.path.exists(wp):
        continue
    P = cams[n]
    gi = Image.open(shots[n]).convert('RGB'); oi = Image.open(wp).convert('RGB')
    g = np.asarray(gi, np.float32); o = np.asarray(oi, np.float32)
    gb = np.asarray(gi.convert('L').filter(ImageFilter.GaussianBlur(3)), np.float32); ob = np.asarray(oi.convert('L').filter(ImageFilter.GaussianBlur(3)), np.float32)
    for row in json.load(open('t/%s-%s-plots.json' % (TAG, n))):
        x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
        if feat not in ('FEATURE_FOREST', 'FEATURE_JUNGLE') or occ or imp:
            continue
        cx, cy = proj(P, (x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3)
        if not (300 < cx < 3540 and 250 < cy < 1950):
            continue
        sl = (slice(int(cy) - 70, int(cy) + 70), slice(int(cx) - 90, int(cx) + 90))
        k = ('jungle' if feat == 'FEATURE_JUNGLE' else 'forest') + ('' if vis else ' fog')
        gm, om = np.median(g[sl].reshape(-1, 3), 0), np.median(o[sl].reshape(-1, 3), 0)
        if any(c.mean() > 160 and c.max() - c.min() < 18 for c in (gm, om)):
            continue
        gl, ol = gb[sl], ob[sl]
        res.setdefault(k, []).append((n, gm, om, gl.std(), ol.std(), (gl < np.median(gl) * .8).mean(), (ol < np.median(ol) * .8).mean()))
for k, v in sorted(res.items()):
    gm = np.array([t[1] for t in v]); om = np.array([t[2] for t in v])
    lr = np.log(np.maximum(gm, 1) / np.maximum(om, 1))
    shots_n = {}
    for t in v: shots_n[t[0]] = shots_n.get(t[0], 0) + 1
    print('%-11s n=%3d game/ours %s rms %.3f | luma std game %.1f ours %.1f | game %s ours %s | %s' % (k, len(v), np.exp(lr.mean(0)).round(3), np.sqrt((lr ** 2).mean()), np.mean([t[3] for t in v]), np.mean([t[4] for t in v]), gm.mean(0).round(0), om.mean(0).round(0), ' '.join('%s:%d' % kv for kv in shots_n.items())))
