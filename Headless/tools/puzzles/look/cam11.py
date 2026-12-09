import json, sys
import numpy as np
SQ3 = 3 ** .5
R3 = 74
S9, OX9, OY9 = 1.965, 34, 111
name = sys.argv[1]
here = __file__.rsplit('/', 1)[0]
fit = dict(l.split(' ', 1) for l in open(here + '/shots/cams11.txt').read().splitlines() if l.strip())
if name in fit:
    print(fit[name].strip())
    sys.exit()
cams = dict(l.split(' ', 1) for l in open(sys.argv[2] if len(sys.argv) > 2 else __file__.rsplit('/', 1)[0] + '/shots/cams.txt').read().splitlines() if l.strip())
P = json.loads(cams[name])
foc9 = 1080 / np.tan(np.radians(P['fov']) / 2)
P.update(W=1920, H=1200, foc=round(foc9 / S9, 2), cx=round((1920 - OX9) / S9, 2), cy=round((1080 + OY9) / S9, 2))
P['hexw'] = round(SQ3 * R3 * P['foc'] / P['D'], 2)
print(json.dumps(P))
