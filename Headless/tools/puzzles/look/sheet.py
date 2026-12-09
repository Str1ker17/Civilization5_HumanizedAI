import json, os, sys
import numpy as np
from PIL import Image
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import model3d

root, out = sys.argv[1], sys.argv[2]
names = sys.argv[3:]
man = json.load(open(os.path.join(root, 'models.json')))
buf = open(os.path.join(root, 'models.bin'), 'rb').read()
tiles = []
for name in names:
    mod = man['models'][name]
    ms, tex = [], None
    for p in mod['parts']:
        pos = np.frombuffer(buf, np.float32, p['n'] * 3, p['pos']).reshape(-1, 3)
        nrm = np.frombuffer(buf, np.int8, p['n'] * 4, p['nrm']).reshape(-1, 4)[:, :3].astype(np.float32) / 127
        uv = np.frombuffer(buf, np.float32, p['n'] * 2, p['uv']).reshape(-1, 2)
        idx = np.frombuffer(buf, np.uint32 if p['i32'] else np.uint16, p['m'], p['idx']).reshape(-1, 3)
        g = np.stack([pos[:, 0], -pos[:, 2], pos[:, 1]], 1)
        gn = np.stack([nrm[:, 0], -nrm[:, 2], nrm[:, 1]], 1)
        img = np.asarray(Image.open(os.path.join(root, p['tex'])).convert('RGB'), dtype=np.float32) / 255.0 if p['tex'] else None
        ms.append({'pos': g, 'nrm': gn, 'uv': uv, 'tris': idx, 'img': img})
    fn = os.path.join('/tmp', 'sheet_%s.png' % name)
    model3d.render(ms, tex, fn, size=256, yaw=200, pitch=20)
    tiles.append(Image.open(fn))
cols = 4
rows = (len(tiles) + cols - 1) // cols
sheet = Image.new('RGB', (256 * cols, 256 * rows))
for i, t in enumerate(tiles):
    sheet.paste(t, ((i % cols) * 256, (i // cols) * 256))
sheet.save(out)
