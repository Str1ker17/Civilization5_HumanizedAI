import json, sys
import numpy as np
from PIL import Image
SQ3, R3 = 3 ** .5, 74
TAG, shots = sys.argv[1], sys.argv[2:]
cams = {l.split(' ', 1)[0]: json.loads(l.split(' ', 1)[1]) for l in open('shots/cams.txt') if l.strip()}
pngs = {l.split()[0]: l.split()[2] for l in open('t/shots.txt') if l.strip()}
def proj(P, X, Z):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; zz = d @ fwd
    return (d @ right) / zz / np.tan(f / 2) * 1080 + 1920, 1080 - (d @ up) / zz / np.tan(f / 2) * 1080
def corr_len(a):
    a = a - a.mean()
    F = np.fft.fft2(a); ac = np.real(np.fft.ifft2(F * np.conj(F))); ac /= ac[0, 0]
    ac = np.fft.fftshift(ac); cy, cx = np.array(ac.shape) // 2
    for r in range(1, 60):
        if np.mean([ac[cy + int(r * np.sin(t)), cx + int(r * np.cos(t))] for t in np.linspace(0, 2 * np.pi, 32, endpoint=False)]) < .5:
            return r
    return 60
out = {}
for n in shots:
    P = cams[n]
    g = np.asarray(Image.open(pngs[n]).convert('L'), float); o = np.asarray(Image.open('t/%s-%s-w.png' % (TAG, n)).convert('L'), float)
    for row in json.load(open('t/%s-%s-plots.json' % (TAG, n))):
        x, y, ter, feat, hl, mt, imp, occ, vis = row[:9]
        if feat not in ('FEATURE_FOREST', 'FEATURE_JUNGLE') or not vis or occ or imp:
            continue
        cx, cy = proj(P, (x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3)
        if not (300 < cx < 3540 and 250 < cy < 1950):
            continue
        sl = (slice(int(cy) - 60, int(cy) + 60), slice(int(cx) - 80, int(cx) + 80))
        out.setdefault(feat[8:], []).append((corr_len(g[sl]), corr_len(o[sl])))
for k, v in out.items():
    v = np.array(v)
    print(k, 'n', len(v), 'crown half-corr px: game %.1f ours %.1f' % tuple(np.median(v, 0)))
