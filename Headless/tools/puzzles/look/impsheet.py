import ast, collections, json, os, sys
import numpy as np
from PIL import Image, ImageDraw
D = '/home/striker/tmp/claude/civ5/work/3d/t/pk/'
before, after, out = sys.argv[1], sys.argv[2], sys.argv[3]
per_type = int(sys.argv[4]) if len(sys.argv) > 4 else 6
def plots(tag, pid):
    f = D + tag + '/' + pid + '.plots'
    if not os.path.exists(f) or not os.path.getsize(f):
        return None
    l = open(f).read()
    return json.loads(ast.literal_eval(l[l.index('('):].strip())[0])
groups = collections.defaultdict(list)
ids = sorted(f[:-6] for f in os.listdir(D + after) if f.endswith('.plots'))
for pid in ids:
    pa, pb = plots(after, pid), plots(before, pid)
    if not pa or not pb:
        continue
    pos = {(r[0], r[1]): r[-1] for r in pa}
    ws = [abs(pos[(x + 1, y)][0] - pos[(x, y)][0]) for (x, y) in pos if (x + 1, y) in pos and pos[(x, y)][0] is not None and pos[(x + 1, y)][0] is not None]
    hw = float(np.median(ws)) if ws else 100
    for r in pa:
        x, y, ter, feat, hl, mt, imp, occ, vis, rev, res, sxy = r
        if not rev or sxy[0] is None or (not imp and not res):
            continue
        key = imp.replace('IMPROVEMENT_', '') if imp else 'res ' + res.replace('RESOURCE_', '')
        groups[key].append((pid, x, y, sxy, hw, occ, vis))
os.makedirs(out, exist_ok=True)
for key, items in sorted(groups.items()):
    seen, pick = set(), []
    for it in sorted(items, key=lambda t: (t[5], -t[6])):
        if it[0] in seen:
            continue
        seen.add(it[0]); pick.append(it)
        if len(pick) >= per_type:
            break
    tiles = []
    for pid, x, y, (sx, sy), hw, occ, vis in pick:
        a = Image.open(D + before + '/' + pid + '.png').convert('RGB'); b = Image.open(D + after + '/' + pid + '.png').convert('RGB')
        r = int(hw * .75)
        box = (int(sx) - r, int(sy) - int(r * .8), int(sx) + r, int(sy) + int(r * .8))
        if box[0] < 0 or box[1] < 0 or box[2] > a.width or box[3] > a.height:
            continue
        sz = (300, int(300 * (box[3] - box[1]) / (box[2] - box[0])))
        t = Image.new('RGB', (610, sz[1] + 16), 'white')
        t.paste(a.crop(box).resize(sz, Image.LANCZOS), (0, 0)); t.paste(b.crop(box).resize(sz, Image.LANCZOS), (310, 0))
        ImageDraw.Draw(t).text((3, sz[1] + 2), '%s %s (%d,%d)%s  before | after' % (key, pid.replace('hunW18-', ''), x, y, '' if vis else ' fog'), fill='black')
        tiles.append(t)
    if not tiles:
        continue
    h = sum(t.height + 4 for t in tiles[::2])
    s = Image.new('RGB', (1230, h), 'white'); yy = 0
    for i in range(0, len(tiles), 2):
        s.paste(tiles[i], (0, yy))
        if i + 1 < len(tiles): s.paste(tiles[i + 1], (620, yy))
        yy += tiles[i].height + 4
    s.save(os.path.join(out, key.replace(' ', '_') + '.jpg'), quality=90)
    print(key, len(items), 'shown', len(tiles))
