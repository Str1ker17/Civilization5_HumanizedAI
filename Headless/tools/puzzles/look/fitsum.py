import re, sys
import numpy as np
tot = {'vis': [], 'fog': [], 'feat': []}
for f in sys.argv[1:]:
    rows = {'vis': [], 'fog': [], 'feat': []}
    for l in open(f):
        m = re.match(r'(\S+(?: FOG)?)\s+n=\s*(\d+) game \[([^\]]+)\]\s+ours \[([^\]]+)\]', l)
        if not m:
            continue
        name, n = m.group(1), int(m.group(2))
        g = np.array(m.group(3).split(), float); o = np.array(m.group(4).split(), float)
        if 'FOREST' in name or 'JUNGLE' in name:
            k = 'feat'
        elif 'OASIS' in name or 'FOUNTAIN' in name or 'FLOOD' in name:
            continue
        else:
            k = 'fog' if name.endswith('FOG') else 'vis'
        rows[k].append((name, n, g, o))
    out = []
    for k in ('vis', 'fog', 'feat'):
        if not rows[k]:
            continue
        w = np.array([r[1] for r in rows[k]], float)
        lr = np.array([np.log(np.maximum(r[2], 1) / np.maximum(r[3], 1)) for r in rows[k]])
        m = np.exp((lr * w[:, None]).sum(0) / w.sum())
        err = np.sqrt(((lr ** 2).mean(1) * w).sum() / w.sum())
        tot[k] += [(r[0], r[1], lr[i]) for i, r in enumerate(rows[k])]
        out.append('%s game/ours %s rms %.3f' % (k, m.round(3), err))
    print(f.split('/')[-1], ' | '.join(out))
for k in ('vis', 'fog', 'feat'):
    if tot[k]:
        w = np.array([t[1] for t in tot[k]], float); lr = np.array([t[2] for t in tot[k]])
        print('ALL', k, 'game/ours', np.exp((lr * w[:, None]).sum(0) / w.sum()).round(3), 'rms %.3f' % np.sqrt(((lr ** 2).mean(1) * w).sum() / w.sum()))
