import os
import json, sys, collections
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.environ.get('OUT', os.path.join(ROOT, 'runs', 'analysis'))
os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'puzzles'))
from extract import puzzles

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(item):
    game, cases = item
    try:
        snaps = {s['turn']: s for s in puzzles(RUNS + '/h8-' + game, 1)}
    except Exception as e:
        return [(c, 'noload') for c in cases]
    out = []
    for r in cases:
        s = snaps.get(r['turn'])
        if s is None:
            out.append((r, 'nosnap'))
            continue
        snap = s['snapshot']
        opt = next((o for o in snap['options'] if str(o['id']) == str(r['uid'])), None)
        if opt is None:
            out.append((r, 'noopt'))
            continue
        danger = {(d[0], d[1]): d[2] for d in opt.get('danger', [])}
        spots = [(sp[0], sp[1]) for sp in opt.get('spots', [])]
        unit = next((u for u in snap['units'] if str(u['id']) == str(r['uid']) and u['owner'] == snap['player']), None)
        here = (unit['x'], unit['y']) if unit else None
        if here and here not in spots:
            spots.append(here)
        best = None
        for p in spots:
            ents = danger.get(p, [])
            city = sum(e[3] for e in ents if e[0] == 0)
            units = sum(e[3] for e in ents if e[0] == 1)
            key = (city + units, city)
            if best is None or key < best[0]:
                best = (key, p)
        chosen = danger.get((r['x'], r['y']), [])
        ccity = sum(e[3] for e in chosen if e[0] == 0)
        cunits = sum(e[3] for e in chosen if e[0] == 1)
        out.append((r, {'start': here, 'hp0': unit['hp'] if unit else None, 'nspots': len(spots), 'chosen': (ccity, cunits), 'best': best[0] if best else None, 'bestp': best[1] if best else None}))
    return out


rows = json.load(open(os.path.join(OUT, 'losses-W21.json')))
sel = [r for r in rows if r['cat'] == 'отход' and r.get('hp') is not None and r['hp'] < 40 and r.get('kby') == 'выстрел города' and r.get('kown') == 'крупная держава']
by = collections.defaultdict(list)
for r in sel:
    by[r['game']].append(r)
with Pool(12) as p:
    res = [x for part in p.map(one, sorted(by.items())) for x in part]
json.dump([(r, i) for r, i in res], open(os.path.join(OUT, 'retreatcheck.json'), 'w'))
kinds = collections.Counter()
for r, i in res:
    if isinstance(i, str):
        kinds[i] += 1
        continue
    tot, city = i['best']
    if city == 0 and tot == 0:
        kinds['safe plot existed (no danger)'] += 1
    elif city == 0:
        kinds['plot out of city range existed (units only)'] += 1
    elif tot < i['chosen'][0] + i['chosen'][1]:
        kinds['less dangerous plot existed, all in city range'] += 1
    else:
        kinds['no better plot (chosen is the least dangerous)'] += 1
for k, v in kinds.most_common():
    print('%4d %s' % (v, k))
