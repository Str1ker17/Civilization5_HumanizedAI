import collections, glob, math, os, sqlite3, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
from multiprocessing import Pool
import journal, lossrecords
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
DB = os.path.join(ROOT, 'runs', 'headless', 'db', 'Civ5DebugDatabase.db')
F_RANGED = 1
UNITS = {}
for uid, typ, dom in sqlite3.connect('file:%s?mode=ro' % DB, uri=True).execute('select ID, Type, Domain from Units'):
    UNITS[uid] = (typ, dom)


def arm(t):
    if any(k in t for k in ('CATAPULT', 'TREBUCHET', 'CANNON', 'ARTILLERY', 'BATTERING_RAM')):
        return 'осадный'
    if any(k in t for k in ('ARCHER', 'BOWMAN', 'CROSSBOW', 'HWACHA')):
        return 'стрелок'
    if any(k in t for k in ('HORSE', 'KNIGHT', 'LANCER', 'CAVALRY', 'CHARIOT', 'HUSSAR')):
        return 'конный ближний'
    if any(k in t for k in ('TRIREME', 'GALLEY', 'CARAVEL', 'FRIGATE', 'GALLEASS')):
        return 'корабль'
    if 'SCOUT' in t or 'EXPLORER' in t:
        return 'разведчик'
    return 'пеший ближний'


def owner(p):
    return 'варвары' if p == 63 else 'город-государство' if p >= 22 else 'крупная держава'


def one(d):
    hits = collections.Counter()
    killer = {}
    for kind, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] != 1 or c['defender_unit'] < 0:
            continue
        uid = str(c['defender_id'])
        hits[(c['turn'], uid)] += 1
        if c['defender_final'] >= c['defender_max']:
            if c['attacker_unit'] < 0:
                who = 'выстрел города'
            else:
                typ, dom = UNITS.get(c['attacker_unit'], ('?', ''))
                who = 'корабль' if dom == 'DOMAIN_SEA' else 'стрелок' if c['flags'] & F_RANGED else 'ближник'
            killer[uid] = (c['turn'], who, owner(c['attacker']))
    out = collections.Counter()
    for r in lossrecords.game(d):
        if r.get('phase') != 'def' or r['uid'] not in killer:
            continue
        t, who, own = killer[r['uid']]
        n = hits[(t, r['uid'])]
        out[('кто убил', '%s, %s' % (who, own))] += 1
        out[('ударов по отряду в тот ход', '1' if n == 1 else '2' if n == 2 else '3 и больше')] += 1
        out[('что делал в свой ход', r['cat'])] += 1
        out[('почему не ушёл', r['why'])] += 1
        out[('род войск', arm(r['typ']))] += 1
        out[('HP в конце своего хода', 'до 40' if r['hp'] < 40 else '40-69' if r['hp'] < 70 else '70 и больше')] += 1
        out[('всего', 'убит атакой врага')] += 1
    return os.path.basename(d).split('-', 2)[2], out


def load(pre):
    with Pool(12) as p:
        return dict(p.map(one, sorted(glob.glob(R + '/h8-%s-*' % pre))))


if __name__ == '__main__':
    A, B = load(sys.argv[1]), load(sys.argv[2])
    ks = sorted(set(A) & set(B))
    print('paired games', len(ks))
    groups = collections.OrderedDict()
    for k in sorted({k for v in list(A.values()) + list(B.values()) for k in v}, key=lambda k: k[0]):
        groups.setdefault(k[0], []).append(k)
    order = ['всего', 'кто убил', 'ударов по отряду в тот ход', 'что делал в свой ход', 'почему не ушёл', 'род войск', 'HP в конце своего хода']
    for g in order:
        rows = sorted(groups.get(g, []), key=lambda k: -sum(A[x][k] for x in ks))
        print('\n%s' % g)
        for k in rows:
            a = [A[x][k] for x in ks]
            b = [B[x][k] for x in ks]
            d = [y - x for x, y in zip(a, b)]
            m = sum(d) / len(d)
            sd = math.sqrt(sum((v - m) ** 2 for v in d) / (len(d) - 1))
            print('  %-44s %6.2f %6.2f %+6.2f ± %.2f' % (k[1], sum(a) / len(ks), sum(b) / len(ks), m, sd / math.sqrt(len(d))))
