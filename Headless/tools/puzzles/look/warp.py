import json, sys
import numpy as np
from PIL import Image
sys.argv += [] 
exec(open('/home/striker/tmp/claude/civ5/work/3d/t/fitcam.py').read().split("for k, a, b in zip(keys, obs, proj(x, pw)):")[0].replace("print(", "(lambda *a, **k: None)("))
ours_png, plots_json, out = sys.argv[1], sys.argv[2], sys.argv[3]
P = json.load(open(plots_json))
src, dst = [], []
for row in P:
    x_, y_, sx, sy = row[0], row[1], row[-1][0], row[-1][1]
    if -500 < sx < 4300 and -500 < sy < 2700:
        src.append((sx, sy)); dst.append(proj(x, [W(x_, y_)])[0])
src, dst = np.array(src, float), np.array(dst, float)
def homog(a, b):
    A = []
    for (x0, y0), (u, v) in zip(a, b):
        A.append([x0, y0, 1, 0, 0, 0, -u * x0, -u * y0, -u])
        A.append([0, 0, 0, x0, y0, 1, -v * x0, -v * y0, -v])
    H = np.linalg.svd(np.array(A))[2][-1].reshape(3, 3)
    return H / H[2, 2]
Hinv = homog(dst, src)
o = Image.open(ours_png).convert('RGB')
w = o.transform((3840, 2160), Image.PERSPECTIVE, tuple(Hinv.ravel()[:8]), Image.BICUBIC)
w.save(out)
g = Image.open('/home/striker/tmp/claude/civ5/work/3d/game-4k.png').convert('RGB')
boxes = [(1300, 1450, 3000, 2060), (300, 550, 1700, 1250), (1700, 1100, 2950, 1650), (0, 1400, 1300, 2060)]
for i, b in enumerate(boxes):
    a, c = g.crop(b), w.crop(b)
    r = Image.new('RGB', (a.width * 2 + 10, a.height), (255, 255, 255))
    r.paste(a, (0, 0)); r.paste(c, (a.width + 10, 0))
    r.save(out.replace('.png', '-%d.jpg' % i), quality=92)
