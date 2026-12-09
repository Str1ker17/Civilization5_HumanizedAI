import base64, io, json, os, shutil, sys
import numpy as np
from PIL import Image
blobs, src, dst = sys.argv[1], sys.argv[2], sys.argv[3]
t0 = np.frombuffer(open(os.path.join(blobs, 'blob_call12970.bin'), 'rb').read(), np.uint16).reshape(512, 512, 4).astype(float) / 65535
t1 = np.frombuffer(open(os.path.join(blobs, 'blob_call12972.bin'), 'rb').read(), np.uint16).reshape(512, 512).astype(float) / 65535
q = lambda a: np.clip(np.round(a * 255), 0, 255).astype(np.uint8)
ims = {
    'terrain_water_lb': Image.fromarray(np.dstack([q(t0[..., 0]), q(t0[..., 1]), q(t1)]), 'RGB'),
    'terrain_water_lm': Image.fromarray(np.dstack([q(t0[..., 2]), q(t0[..., 3]), np.zeros((512, 512), np.uint8)]), 'RGB'),
}
if len(sys.argv) > 4:
    f = np.asarray(Image.open(sys.argv[4]).convert('RGB'))[..., 0]
    ims['terrain_water_foam'] = Image.fromarray(f, 'L')
ramp = open(os.path.join(blobs, 'blob_call12982.bin'), 'rb').read()[:1024]
if os.path.exists(dst):
    sys.exit('exists: ' + dst)
shutil.copytree(src, dst)
man = json.load(open(os.path.join(dst, 'models.json')))
grp = man['groups']['terrain-common']
gpath = os.path.join(dst, grp['file'])
raw = bytearray(base64.b64decode(open(gpath).read()))
for k, im in ims.items():
    bio = io.BytesIO()
    im.save(bio, 'PNG', optimize=True)
    data = bio.getvalue()
    man['textures'][k] = {'g': 'terrain-common', 'off': len(raw), 'len': len(data), 'mime': 'image/png', 'w': im.width, 'h': im.height}
    raw += data
    man['terrain'][k.replace('terrain_', '')] = {'file': k, 'w': im.width, 'h': im.height}
text = base64.b64encode(bytes(raw)).decode()
open(gpath, 'w').write(text)
grp['b64len'] = len(text)
grp['bytes'] = len(raw)
json.dump(man, open(os.path.join(dst, 'models.json'), 'w'), separators=(',', ':'))
print('ramp b64', base64.b64encode(ramp).decode())
print('added', list(ims), 'group bytes', len(raw))
