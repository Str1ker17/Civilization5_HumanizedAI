import json, sys
import numpy as np
from PIL import Image, ImageDraw
P = json.loads(sys.argv[1]); plots, game, page, out = sys.argv[2:6]
want = set(sys.argv[6].split(',')) if len(sys.argv) > 6 else None
SQ3 = 3 ** .5; R3 = 74
FW, FH = P.get('W', 3840), P.get('H', 2160)
FOC, CX, CY = P.get('foc', FH / 2 / np.tan(np.radians(P['fov']) / 2)), P.get('cx', FW / 2), P.get('cy', FH / 2)
def W(x, y): return np.array([(x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3])
def proj(X, Z):
    e, D, tx, tz = np.radians(P['elev']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; z = d @ fwd
    return (d @ right) / z * FOC + CX, CY - (d @ up) / z * FOC
g = Image.open(game).convert('RGB'); o = Image.open(page).convert('RGB')
hw = P.get('hexw', 200); bw, bh = int(.8 * hw), int(.65 * hw)
tiles = []
for row in json.load(open(plots)):
    x_, y_, ter, feat, hl, mt, imp, occ, vis = row[:9]
    if not vis: continue
    k = ('MTN' if mt else ter.replace('TERRAIN_', '')) + ('/' + feat.replace('FEATURE_', '') if feat else '') + ('/hill' if hl else '')
    if want and k not in want: continue
    gx, gy = proj(*W(x_, y_))
    if not (bw < gx < FW - bw and bh < gy < FH - bh): continue
    b = (int(gx) - bw, int(gy) - bh, int(gx) + bw, int(gy) + bh)
    t = Image.new('RGB', (4 * bw + 10, 2 * bh + 18), 'white'); t.paste(g.crop(b), (0, 0)); t.paste(o.crop(b), (2 * bw + 10, 0))
    ImageDraw.Draw(t).text((4, 2 * bh + 3), '%s (%d,%d)%s%s  game | page' % (k, x_, y_, ' imp' if imp else '', ' unit' if occ else ''), fill='black')
    tiles.append(t)
cols = 2
tw, th = tiles[0].size if tiles else (1, 1)
s = Image.new('RGB', (tw * cols + 10 * (cols - 1), (th + 6) * ((len(tiles) + cols - 1) // cols)), 'white')
for i, t in enumerate(tiles): s.paste(t, ((tw + 10) * (i % cols), (th + 6) * (i // cols)))
s.save(out, quality=98, subsampling=0)
print(len(tiles), 'cells')
