import json, sys
import numpy as np
from PIL import Image
P = json.loads(sys.argv[1])
ours_png, plots_json, game_png, out = sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5]
SQ3 = 3 ** .5
R3 = 74
def W(x, y):
    return np.array([(x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3])
FW, FH = P.get('W', 3840), P.get('H', 2160)
FOC, CX, CY = P.get('foc', FH / 2 / np.tan(np.radians(P['fov']) / 2)), P.get('cx', FW / 2), P.get('cy', FH / 2)
def proj(pw):
    e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    out = []
    for X, Z in pw:
        d = np.array([X, 0, Z]) - cam; z = d @ fwd
        out.append(((d @ right) / z * FOC + CX, CY - (d @ up) / z * FOC))
    return np.array(out)
Pl = json.load(open(plots_json))
o = Image.open(ours_png).convert('RGB')
src, dst = [], []
for row in Pl:
    sx, sy = row[-1]
    if -500 < sx < o.width + 460 and -500 < sy < o.height + 540:
        src.append((sx, sy)); dst.append(proj([W(row[0], row[1])])[0])
src, dst = np.array(src, float), np.array(dst, float)
def homog(a, b):
    A = []
    for (x0, y0), (u, v) in zip(a, b):
        A.append([x0, y0, 1, 0, 0, 0, -u * x0, -u * y0, -u]); A.append([0, 0, 0, x0, y0, 1, -v * x0, -v * y0, -v])
    H = np.linalg.svd(np.array(A))[2][-1].reshape(3, 3)
    return H / H[2, 2]
Hinv = homog(dst, src)
w = o.transform((FW, FH), Image.PERSPECTIVE, tuple(Hinv.ravel()[:8]), Image.BICUBIC)
w.save(out)
g = Image.open(game_png).convert('RGB')
sw, sh = (FW // 2, FH // 2) if FW > 1920 else (FW, FH)
a, c = g.resize((sw, sh)), w.resize((sw, sh))
r = Image.new('RGB', (sw, sh * 2 + 10), (255, 255, 255)); r.paste(a, (0, 0)); r.paste(c, (0, sh + 10))
r.save(out.replace('.png', '-full.jpg'), quality=88)
