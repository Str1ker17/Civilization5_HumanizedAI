import os, sys, re, glob, collections
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
AI = ['UNKNOWN', 'SETTLE', 'WORKER', 'ATTACK', 'CITY_BOMBARD', 'FAST_ATTACK', 'DEFENSE', 'COUNTER', 'RANGED', 'CITY_SPECIAL', 'EXPLORE', 'ARTIST', 'SCIENTIST', 'GENERAL', 'MERCHANT', 'ENGINEER', 'ICBM', 'WORKER_SEA', 'ATTACK_SEA', 'RESERVE_SEA', 'ESCORT_SEA', 'EXPLORE_SEA', 'ASSAULT_SEA']
UID = re.compile(r'(?:UNIT_\w+|\S+) (-?\d+) (?:from|at) ')


def kv(s):
    return dict(x.split('=', 1) for x in s.split() if '=' in x)


def game(d):
    f = d + '/HumanizedUnitLog.csv'
    if not os.path.exists(f):
        return None
    last, first, info = {}, {}, {}
    for l in open(f, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or 'combat=1' not in l or x[1] != 'end':
            continue
        t, uid, typ, ai = int(x[0]), x[3], x[4], int(x[5])
        last[uid] = (t, typ, x[6], x[7])
        info[uid] = (ai, kv(x[8]))
        if uid not in first:
            first[uid] = (t, typ, x[6], x[7])
    born = collections.defaultdict(list)
    for uid, (t, typ, px, py) in first.items():
        born[(px, py)].append((t, typ, uid))
    lost = {}
    for uid, (t, typ, px, py) in last.items():
        if t >= 198 or any(bt in (t, t + 1) and btyp != typ and buid != uid for bt, btyp, buid in born[(px, py)]):
            continue
        lost[uid] = (t, typ)
    acted = set()
    tl = d + '/HumanizedTacticsLog.csv'
    if os.path.exists(tl):
        for l in open(tl, encoding='utf-8', errors='replace'):
            p = l.split(', ', 3)
            if len(p) < 4 or p[1] != '1':
                continue
            m = UID.search(p[3])
            if m and lost.get(m.group(1), (None,))[0] == int(p[0]):
                acted.add(m.group(1))
    res = []
    for uid, (t, typ) in lost.items():
        if uid in acted:
            continue
        ai, k = info[uid]
        res.append((AI[ai] if ai < len(AI) else str(ai), typ.replace('UNIT_', ''), t, k.get('own') == '1', k.get('city') == '1', int(k.get('enemy1', 0)) > 0, int(k.get('danger', 0)), k.get('act')))
    return res


if __name__ == '__main__':
    for pre in sys.argv[1:]:
        ds = sorted(glob.glob(R + '/h8-%s-*' % pre))
        with Pool(4) as p:
            rs = [r for r in p.map(game, ds) if r is not None]
        allr = [x for r in rs for x in r]
        n = len(rs)
        print('%s games %d, real losses with no tactical action that turn: %d (%.1f/game)' % (pre, n, len(allr), len(allr) / n))
        print('  by unit AI role:', collections.Counter(x[0] for x in allr).most_common(8))
        print('  by type:', collections.Counter(x[1] for x in allr).most_common(10))
        print('  own territory %d, in city %d, enemy adjacent at end of our turn %d, danger>0 %d' % (sum(x[3] for x in allr), sum(x[4] for x in allr), sum(x[5] for x in allr), sum(x[6] > 0 for x in allr)))
        print('  by turn bucket:', sorted(collections.Counter(x[2] // 25 * 25 for x in allr).items()))
        print('  activity at end:', collections.Counter(x[7] for x in allr).most_common(6))
