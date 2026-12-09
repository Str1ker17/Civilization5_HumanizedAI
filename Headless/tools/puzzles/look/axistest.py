import os, sys
import numpy as np
os.environ['SUN'] = '1'
sys.argv = ['x', '10']
src = open('t/lightfit.py').read().split("def model(")[0]
exec(src)
rel = np.abs(Nn[:, 2]) < .93
print('relief pixels', rel.sum(), 'of', len(Nn))
for name, flip in (('as is', (1, 1, 1)), ('-x', (-1, 1, 1)), ('-y', (1, -1, 1)), ('-x -y', (-1, -1, 1)), ('swap xy', None)):
    if flip is None:
        Nf = Nn[:, [1, 0, 2]]
    else:
        Nf = Nn * np.array(flip)
    cbf = np.zeros_like(A)
    for si in range(len(SHOTS)):
        m = S == si
        cbf[m] = cube(Fs[si], Nf[m])
    o = np.clip((alb + (1 - lum[:, None]) * .02) * cbf, 0, None) ** (1 / 2.2)
    e_all = np.abs(o - G).mean(); e_rel = np.abs(o[rel] - G[rel]).mean()
    gl = G[rel].mean(1); ol = o[rel].mean(1)
    print('%-8s loss all %.4f relief %.4f  corr(game luma, model luma) on relief %.3f' % (name, e_all, e_rel, np.corrcoef(gl, ol)[0, 1]))
