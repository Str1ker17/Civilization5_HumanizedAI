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


groups = {}
for n in shots:
    P = cams[n]
    g = np.asarray(Image.open(pngs[n]).convert('RGB'), float); o = np.asarray(Image.open('t/%s-%s-w.png' % (TAG, n)).convert('RGB'), float)
    gl = g @ [.299, .587, .114]; ol = o @ [.299, .587, .114]
    g8 = np.asarray(Image.fromarray(gl.astype(np.uint8)).filter(ImageFilter.GaussianBlur(8)), float)
    o8 = np.asarray(Image.fromarray(np.clip(ol, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(8)), float)
    for row in json.load(open('t/%s-%s-plots.json' % (TAG, n))):
        x, y, ter, ft, hl, mt, imp, occ, vis = row[:9]
        if occ or imp:
            continue
        k = ('MOUNTAIN' if mt else ter[8:]) + ('' if not ft else '+' + ft[8:]) + ('+HILL' if hl and not mt else '') + ('' if vis else ' FOG')
        X, Z = (x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3
        for dx, dz in ((-.42, .42), (.42, .42), (-.55, -.1), (.55, -.1)):
            cx, cy = proj(P, X + dx * R3, Z + dz * R3)
            if not (300 < cx < 3540 and 250 < cy < 1950):
                continue
            sl = (slice(int(cy) - 28, int(cy) + 28), slice(int(cx) - 40, int(cx) + 40))
            gw = gl[sl]
            if (gw > 175).mean() > .08 or (gw < 12).mean() > .05:
                continue
            G = groups.setdefault(k, {'n': 0, 'gm': [], 'om': [], 'g0': [], 'o0': [], 'g8': [], 'o8': []})
            G['n'] += 1
            G['gm'].append(g[sl].reshape(-1, 3).mean(0)); G['om'].append(o[sl].reshape(-1, 3).mean(0))
            G['g0'].append(gw.std()); G['o0'].append(ol[sl].std()); G['g8'].append(g8[sl].std()); G['o8'].append(o8[sl].std())
rows = []
for k, G in groups.items():
    gm, om = np.mean(G['gm'], 0), np.mean(G['om'], 0)
    lr = np.log(np.maximum(np.array(G['gm']), 1) / np.maximum(np.array(G['om']), 1))
    rms = np.sqrt((lr ** 2).mean())
    rows.append((G['n'] * rms, k, G['n'], gm, om, rms, np.mean(G['g0']), np.mean(G['o0']), np.mean(G['g8']), np.mean(G['o8'])))
rows.sort(reverse=True)
tw = sum(r[2] for r in rows)
print('total windows', tw, 'weighted rms %.3f' % (sum(r[0] for r in rows) / tw))
for r in rows[:int(sys.argv[0] and 40)]:
    print('%-28s n=%4d game %s ours %s rms %.3f | std0 %.1f/%.1f std8 %.1f/%.1f' % (r[1], r[2], r[3].round().astype(int), r[4].round().astype(int), r[5], r[6], r[7], r[8], r[9]))
