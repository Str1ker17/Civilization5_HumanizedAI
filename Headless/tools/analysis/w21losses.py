import collections, glob, json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
from multiprocessing import Pool
import journal, lossrecords
from killdetail import UNITS, F_RANGED, owner, arm
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def who(unit, flags, player):
    if unit < 0:
        return 'выстрел города', owner(player)
    typ, dom = UNITS.get(unit, ('?', ''))
    kind = 'корабль' if dom == 'DOMAIN_SEA' else 'стрелок' if flags & F_RANGED else 'ближник'
    return kind, owner(player), typ


def one(d):
    hits = collections.Counter()
    dead = {}
    for kind, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] == 1 and c['defender_unit'] >= 0:
            uid = str(c['defender_id'])
            hits[(c['turn'], uid)] += 1
            if c['defender_final'] >= c['defender_max']:
                dead[uid] = (c['turn'], 'def') + who(c['attacker_unit'], c['flags'], c['attacker'])
        if c['attacker'] == 1 and c['attacker_unit'] >= 0 and c['attacker_final'] >= c['attacker_max']:
            uid = str(c['attacker_id'])
            dead[uid] = (c['turn'], 'att') + who(c['defender_unit'], 0, c['defender'])
    out = []
    for r in lossrecords.game(d):
        k = dead.get(r['uid'])
        r = dict(r)
        r['arm'] = arm(r['typ'])
        if k:
            r['kturn'], r['kphase'], r['kby'], r['kown'] = k[0], k[1], k[2], k[3]
            r['ktyp'] = k[4] if len(k) > 4 else ''
            r['hits'] = hits[(k[0], r['uid'])]
        out.append(r)
    return out


if __name__ == '__main__':
    ds = sorted(glob.glob(R + '/h8-%s-*' % sys.argv[1]))
    with Pool(12) as p:
        recs = [x for g in p.map(one, ds) for x in g]
    json.dump(recs, open(sys.argv[2], 'w'), ensure_ascii=False)
    print(len(ds), 'games', len(recs), 'records')
    print(collections.Counter((r.get('phase'), r.get('kphase')) for r in recs))
    print(collections.Counter(r.get('death') for r in recs).most_common(8))
