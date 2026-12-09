import json, sys, os
import numpy as np
from PIL import Image
os.environ['SUN'] = '1'
sys.argv = ['x', '0']
exec(open('t/lightfit.py').read().split("best = []")[0])
TAG = os.environ.get('TAG', 'g2')
R = []
for si, (n, cont, png) in enumerate(SHOTS):
    P = cams[n]
    rr = np.asarray(Image.open('t/%s-%s-w.png' % (TAG, n)).convert('RGB'), np.float32) / 255
    R.append(rr)
o = model(0, 90, 0.0, 0, .02, 1.0)
idx = 0
for si, (n, cont, png) in enumerate(SHOTS):
    m = S == si
    print(n, 'model', o[m].mean(0).round(3), 'game', G[m].mean(0).round(3))
