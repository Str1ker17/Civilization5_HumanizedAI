import json, sys
import numpy as np
from PIL import Image
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import export3d, struct

SQ3, R3 = 3 ** .5, 74
BLUR = float(sys.argv[1]) if len(sys.argv) > 1 else 0
SHOTS = [('asia', 'asia', 'shots/asia-s64-t076.png'), ('snow', 'afri', 'shots/snow-s43-t146.png'), ('desert', 'amer', 'shots/desert-s50-t175.png')]
import os
CUBE = {'euro': 'europe_cubelight.dds', 'asia': 'asia_cubelight.dds', 'afri': 'africa_cubelight.dds', 'amer': 'americas_cubelight.dds'}
if os.environ.get('SUN'):
    CUBE = {'euro': 'sunlight_europe_terrain.dds', 'asia': 'sunlight_asia_terrain.dds', 'afri': 'sunlight_africa_terrain.dds', 'amer': 'sunlight_america_terrain.dds'}
packs = export3d.Packs()


def faces(name):
    d = packs.get(name)
    h, w = struct.unpack_from('<II', d, 12)
    mips = max(1, struct.unpack_from('<I', d, 28)[0])
    face = sum(max(1, (w >> m) // 4) * max(1, (h >> m) // 4) * 8 for m in range(mips))
    return np.stack([export3d.dxt1(d[128 + f * face:], w, h) for f in range(6)]) / 255.0


def cube(F, d):
    a = np.abs(d)
    x, y, z = d[:, 0], d[:, 1], d[:, 2]
    fx = (a[:, 0] >= a[:, 1]) & (a[:, 0] >= a[:, 2])
    fy = ~fx & (a[:, 1] >= a[:, 2])
    fz = ~fx & ~fy
    face = np.where(fx, np.where(x > 0, 0, 1), np.where(fy, np.where(y > 0, 2, 3), np.where(z > 0, 4, 5)))
    u = np.where(fx, np.where(x > 0, -z, z) / a[:, 0], np.where(fy, x / np.maximum(a[:, 1], 1e-6), np.where(z > 0, x, -x) / np.maximum(a[:, 2], 1e-6)))
    v = np.where(fx, -y / a[:, 0], np.where(fy, np.where(y > 0, z, -z) / np.maximum(a[:, 1], 1e-6), -y / np.maximum(a[:, 2], 1e-6)))
    n = F.shape[1]
    iu = np.clip(((u * .5 + .5) * n).astype(int), 0, n - 1)
    iv = np.clip(((v * .5 + .5) * n).astype(int), 0, n - 1)
    return F[face, iv, iu]


def proj(P, X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080


def dec(c):
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)


cams = {l.split(' ', 1)[0]: json.loads(l.split(' ', 1)[1]) for l in open('shots/cams.txt') if l.strip()}
G, A, N, C, S = [], [], [], [], []
rng = np.random.default_rng(1)
for si, (n, cont, png) in enumerate(SHOTS):
    P = cams[n]
    from PIL import ImageFilter
    BL = ImageFilter.GaussianBlur(BLUR)
    g = np.asarray(Image.open(png).convert('RGB').filter(BL), np.float32) / 255
    a = np.asarray(Image.open('t/dbg1-%s-w.png' % n).convert('RGB').filter(BL), np.float32) / 255
    nm = np.asarray(Image.open('t/dbg2-%s-w.png' % n).convert('RGB').filter(BL), np.float32) / 255 * 2 - 1
    F = faces(CUBE[cont])
    cnt = 0
    for row in json.load(open('t/dbg1-%s-plots.json' % n)):
        x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
        if not vis or occ or imp or feat or ter in ('TERRAIN_COAST', 'TERRAIN_OCEAN'):
            continue
        X = (x + (.5 if y & 1 else 0)) * SQ3 * R3; Z = -y * 1.5 * R3
        cx, cy = proj(P, X, Z)
        r = 70
        if not (r + 160 < cx < 3840 - r - 160 and r + 200 < cy < 2160 - r - 150):
            continue
        ys, xs = np.mgrid[int(cy) - r:int(cy) + r:3, int(cx) - r:int(cx) + r:3]
        ys, xs = ys.ravel(), xs.ravel()
        far = np.hypot(xs - cx, ys - cy) > 30
        ys, xs = ys[far], xs[far]
        aa = a[ys, xs]; nn = nm[ys, xs]; gg = g[ys, xs]
        ok = (aa.sum(1) > .05) & (np.linalg.norm(nn, axis=1) > .8)
        G.append(gg[ok]); A.append(aa[ok]); N.append(nn[ok] / np.linalg.norm(nn[ok], axis=1, keepdims=True)); C.append(F); S.append(np.full(ok.sum(), si))
        cnt += 1
    print(n, cont, 'plots', cnt, file=sys.stderr)
G, A, Nn, S = np.concatenate(G), np.concatenate(A), np.concatenate(N), np.concatenate(S)
Fs = [faces(CUBE[c]) for _, c, _ in SHOTS]
cb = np.zeros_like(A)
for si in range(len(SHOTS)):
    m = S == si
    cb[m] = cube(Fs[si], Nn[m])
alb = dec(A)
lum = alb @ np.array([.3, .59, .11])
print('pixels', len(G), file=sys.stderr)


def model(az, el, k, mode, fill, gain):
    L = np.array([np.cos(np.radians(el)) * np.sin(np.radians(az)), np.cos(np.radians(el)) * np.cos(np.radians(az)), np.sin(np.radians(el))])
    nl = np.clip(Nn @ L, 0, None)[:, None]
    amb = dec(cb) if mode else cb
    lit = (alb * gain + (1 - lum[:, None]) * fill) * (amb + k * nl)
    return np.clip(lit, 0, None) ** (1 / 2.2)


def loss(o):
    return np.abs(o - G).mean()


best = []
for mode in (0, 1):
    for az in range(0, 360, 15):
        for el in range(10, 85, 5):
            for k in (0, .2, .4, .6, .8, 1.0):
                for gain in (.8, .9, 1.0, 1.1, 1.2):
                    l = loss(model(az, el, k, mode, 0, gain))
                    best.append((l, mode, az, el, k, gain))
best.sort()
for b in best[:8]:
    print('loss %.4f mode %d az %d el %d k %.1f gain %.1f' % b)
l, mode, az, el, k, gain = best[0]
fine = []
for az2 in range(az - 14, az + 15, 2):
    for el2 in range(max(5, el - 6), min(89, el + 7), 1):
        for k2 in np.arange(max(0, k - .2), k + .21, .05):
            for g2 in np.arange(gain - .1, gain + .11, .025):
                fine.append((loss(model(az2, el2, k2, mode, 0, g2)), az2, el2, round(k2, 2), round(g2, 3)))
fine.sort()
print('fine', fine[:3])
l, az, el, k, gain = fine[0]
for fill in (0, .02, .05, .1):
    print('fill %.2f loss %.4f' % (fill, loss(model(az, el, k, mode, fill, gain))))
print('reference game formula az/el best, k=1 gain=1:', min((loss(model(a2, e2, 1.0, mode, 0, 1.0)), a2, e2) for a2 in range(0, 360, 5) for e2 in range(10, 85, 2)))
o = model(az, el, k, mode, 0, gain)
for si, (n, _, _) in enumerate(SHOTS):
    m = S == si
    print(n, 'game mean', G[m].mean(0).round(3), 'model', o[m].mean(0).round(3))
YS = []
for si, (n, cont, png) in enumerate(SHOTS):
    pass
FOGC = np.array([146, 182, 243]) / 255.0


def model2(az, el, k, mode, fill, gain, h):
    return model(az, el, k, mode, fill, gain) * (1 - h) + FOGC * h


print('--- with haze')
res = []
for mode in (0, 1):
    for az in range(0, 360, 20):
        for el in (10, 20, 30, 40, 50, 60):
            for gain in (.8, .9, 1.0):
                for h in (0, .05, .1, .15, .2):
                    res.append((loss(model2(az, el, 1.0, mode, .02, gain, h)), mode, az, el, gain, h))
res.sort()
for r in res[:6]:
    print('loss %.4f mode %d az %d el %d gain %.1f haze %.2f' % r)
rel = np.abs(Nn[:, 2]) < .93
print('relief pixels', rel.sum())
for el in (15, 30, 45, 60):
    row = []
    for az in range(0, 360, 30):
        o = model(az, el, 1.0, 1, .02, .9)
        row.append('%d:%.4f' % (az, np.abs(o[rel] - G[rel]).mean()))
    print('el', el, ' '.join(row))
gl = G[rel].mean(1); nz = Nn[rel]
for name, v in (('east', nz[:, 0]), ('north', nz[:, 1])):
    print('corr game luma vs normal', name, np.corrcoef(gl, v)[0, 1].round(3))
ml = alb[rel].mean(1)
print('corr albedo vs east', np.corrcoef(ml, nz[:, 0])[0, 1].round(3), 'north', np.corrcoef(ml, nz[:, 1])[0, 1].round(3))
