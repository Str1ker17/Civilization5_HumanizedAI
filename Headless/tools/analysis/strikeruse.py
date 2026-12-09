import collections, glob, os, sqlite3, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'analysis'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import forecastcal, journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
DB = os.path.join(ROOT, 'runs', 'headless', 'db', 'Civ5DebugDatabase.db')
UT = {i: (t, rc, d) for i, t, rc, d in sqlite3.connect(DB).execute('select ID, Type, RangedCombat, Domain from Units')}
HUMANIZED = set(int(x) for x in os.environ.get('HUMANIZED', '').split(',') if x)


def owner_kind(p):
    if p == 63:
        return 'barb'
    if p >= 22:
        return 'cs'
    return 'humanized' if p in HUMANIZED else 'stock'


def unit_kind(tid):
    t, rc, d = UT.get(tid, ('?', 0, '?'))
    if d == 'DOMAIN_SEA':
        return 'sea'
    return 'ranged' if rc else 'melee'


def one(run):
    fc = forecastcal.one(run)
    if fc is None:
        return []
    acts = collections.defaultdict(list)
    types = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind == 10 and ints[2] == 4:
            for i in range(4, len(ints), 4):
                types[(ints[1], ints[i])] = ints[i + 1]
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['attacker'] == 1:
            continue
        k = ('u' if c['attacker_unit'] >= 0 else 'c', c['attacker'], c['attacker_id'])
        acts[(forecastcal.window(c), k)].append((c['defender'], c['defender_id']))
    lines = collections.defaultdict(list)
    for x in fc:
        if x.get('missing'):
            continue
        for s, hit in x['strikers'].items():
            lines[(x['key'][0], s)].append((x['key'][1], hit, x['hp']))
    out = []
    for (t, s), victims in lines.items():
        k = (s[0] if s[0] != 'g' else 'c', s[1], s[2])
        a = acts.get((t, k), [])
        if s[0] == 'u':
            cls = unit_kind(types.get((s[1], s[2]), -1))
        else:
            cls = 'city' if s[0] == 'c' else 'garrison'
        kill = any(hit >= hp for _, hit, hp in victims)
        best = max(hit * 100 // max(1, hp) for _, hit, hp in victims)
        stake = 'kill' if kill else ('hit>=40%' if best >= 40 else 'hit<40%')
        out.append((owner_kind(s[1]), cls, stake, any(v[0] == 1 for v in a)))
    return out


if __name__ == '__main__':
    runs = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        res = [x for r in p.map(one, runs) for x in r]
    n = max(1, len(runs))
    tot = collections.Counter(x[:3] for x in res)
    print('%d games; listed strikers per game and share that attacked one of our units' % len(runs))
    for k in sorted(tot):
        a = sum(1 for x in res if x[:3] == k and x[3])
        print('  %-10s %-9s %-9s listed %6.2f/game attacked %4.0f%%' % (k[0], k[1], k[2], tot[k] / n, 100 * a / tot[k]))
