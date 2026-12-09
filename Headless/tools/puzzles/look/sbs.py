import sys
from PIL import Image
g = Image.open('/home/striker/tmp/claude/civ5/work/3d/game-4k.png').convert('RGB')
o = Image.open(sys.argv[1]).convert('RGB')
dx, dy = 229, 0
out = sys.argv[2]
boxes = [(1500, 1450, 3000, 2060), (300, 600, 1500, 1300), (1900, 1100, 3000, 1600)]
rows = []
for (x0, y0, x1, y1) in boxes:
    a = g.crop((x0, y0, x1, y1))
    b = o.crop((x0 - dx, y0 - dy, x1 - dx, y1 - dy))
    r = Image.new('RGB', (a.width * 2 + 10, a.height), (255, 255, 255))
    r.paste(a, (0, 0)); r.paste(b, (a.width + 10, 0))
    rows.append(r)
W = max(r.width for r in rows)
H = sum(r.height for r in rows) + 10 * len(rows)
S = Image.new('RGB', (W, H), (255, 255, 255))
y = 0
for r in rows:
    S.paste(r, (0, y)); y += r.height + 10
S.save(out, quality=92)
for i, r in enumerate(rows):
    r.save(out.replace('.jpg', '-%d.jpg' % i), quality=92)
