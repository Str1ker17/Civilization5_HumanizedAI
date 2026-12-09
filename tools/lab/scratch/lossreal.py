import collections, glob, json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
from multiprocessing import Pool
import journal, lossmap


def deaths(d):
    out = {}
    for kind, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['attacker'] == 1 and c['attacker_unit'] >= 0 and c['attacker_final'] >= c['attacker_max']:
            out[str(c['attacker_id'])] = (c['turn'], 'att')
        if c['defender'] == 1 and c['defender_unit'] >= 0 and c['defender_final'] >= c['defender_max']:
            out[str(c['defender_id'])] = (c['turn'], 'def')
    return out


def one(d):
    lm = lossmap.game(d) or []
    dead = deaths(d)
    last = {}
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) >= 9 and x[2] == '1' and 'combat=1' in l and x[1] == 'end':
            last[x[3]] = (int(x[0]), x[4])
    lostids = {}
    for uid, (t, typ) in last.items():
        lostids.setdefault((t, typ), []).append(uid)
    res = collections.Counter()
    used = set()
    for cat, typ, t, hp in lm:
        cands = [u for u in lostids.get((t, 'UNIT_' + typ), []) if u not in used]
        if not cands:
            res[(cat, 'unmatched')] += 1
            continue
        u = cands[0]; used.add(u)
        if u in dead:
            dt, ph = dead[u]
            res[(cat, 'combat same turn' if dt == t else 'combat next turn' if dt == t + 1 else 'combat other')] += 1
        else:
            res[(cat, 'no combat death')] += 1
    res[('journal deaths', 'all')] += len(dead)
    return res


if __name__ == '__main__':
    ds = sorted(glob.glob(os.path.join(ROOT, 'runs', 'h8-%s-*') % sys.argv[1]))
    tot = collections.Counter()
    with Pool(12) as p:
        for r in p.map(one, ds):
            tot.update(r)
    n = len(ds)
    cats = sorted({k[0] for k in tot}, key=lambda c: -sum(v for k, v in tot.items() if k[0] == c))
    for c in cats:
        row = {k[1]: v for k, v in tot.items() if k[0] == c}
        print('%-24s %s' % (c, '  '.join('%s %.2f' % (k, v / n) for k, v in sorted(row.items()))))
