import os
import json, sys, collections
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.environ.get('OUT', os.path.join(ROOT, 'runs', 'analysis'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(item):
    game, cases = item
    want = {(int(r['uid']), r['death']) for r in cases}
    hits = collections.defaultdict(set)
    for kind, ints, blob in journal.parse(journal.load(RUNS + '/h8-' + game + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] == 1 and c['attacker_unit'] == -1 and (c['defender_id'], c['turn']) in want:
            hits[(c['defender_id'], c['turn'])].add(c['attacker_plot'])
    return [len(hits.get((int(r['uid']), r['death']), ())) for r in cases]


rows = json.load(open(os.path.join(OUT, 'losses-W21.json')))
sel = [r for r in rows if r.get('kby') == 'выстрел города']
by = collections.defaultdict(list)
for r in sel:
    by[r['game']].append(r)
with Pool(4) as p:
    parts = p.map(one, sorted(by.items()))
allc = collections.Counter(n for part in parts for n in part)
print('all deaths by city strike:', len(sel), dict(allc))
ret = [r for r in sel if r['cat'] == 'отход' and r['hp'] < 40 and r['kown'] == 'крупная держава']
idx = {id(r): None for r in ret}
flat = [(r, n) for (g, cs), part in zip(sorted(by.items()), parts) for r, n in zip(cs, part)]
print('retreat hp<40 major:', collections.Counter(n for r, n in flat if r['cat'] == 'отход' and r['hp'] < 40 and r['kown'] == 'крупная держава'))
