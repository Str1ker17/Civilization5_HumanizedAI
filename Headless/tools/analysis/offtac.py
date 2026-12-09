import os
import collections, glob, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossrecords
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
JOIN = re.compile(r'^(\d+), 1, war, campaign join, (\S+) at')


def one(run):
    recs = [r for r in lossrecords.game(run) if r['cat'] == 'вне тактики']
    if not recs:
        return []
    camp = []
    import os
    wl = run + '/HumanizedWarLog.csv'
    for l in (open(wl, encoding='utf-8', errors='replace') if os.path.exists(wl) else []):
        if ', 1, war, campaign ' in l:
            t = int(l.split(',')[0])
            kind = l.split(', ')[3].split(',')[0]
            camp.append((t, kind))
    def active(t):
        st = None
        for tt, k in camp:
            if tt > t:
                break
            if k.startswith('campaign launched'):
                st = 'on'
            elif k.startswith('campaign ended') or k.startswith('campaign won') or k.startswith('campaign captured'):
                st = None
        return st
    return [(r['why'], r['typ'], r['own'], r['alone'], active(r['turn']) or 'off', r['phase'], r['vis']) for r in recs]


RUNSET = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
with Pool(12) as p:
    res = [x for g in p.map(one, RUNSET) for x in g]
n = max(1, len(RUNSET))
print('off tactics %.3f per game' % (len(res) / n))
for i, name in ((0, 'why'), (2, 'own land'), (3, 'alone'), (4, 'campaign'), (5, 'phase')):
    print(name, [(k, round(v / n, 3)) for k, v in collections.Counter(r[i] for r in res).most_common(6)])
print('types', collections.Counter(r[1] for r in res).most_common(8))
print('vis', collections.Counter(min(r[6], 9) for r in res).most_common())
