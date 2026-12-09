import os, sys, glob, collections
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, ROOT + '/Headless/tools/journal')
import journal
HUT, SCOUT, TRIREME = 2, 82, 22
def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y
def dist(a, b, W):
    best = 99
    for dx in (0, W, -W):
        p, q = cube(a[0] + dx, a[1]), cube(*b)
        best = min(best, max(abs(p[i] - q[i]) for i in range(3)))
    return best
def game(d):
    recs = journal.parse(journal.load(d + '/journal.hj.gz'))
    W = 0; huts = set(); pops = []; units = collections.defaultdict(dict); built = collections.Counter(); seen = set()
    kills = []
    for kind, ints, blob in recs:
        if kind == 10 and ints[2] == 3:
            W = ints[4]; t = ints[0]
            for i in range(5, len(ints), 6):
                plot, imp = ints[i], ints[i + 2]
                if imp == HUT: huts.add(plot)
                elif plot in huts:
                    huts.discard(plot); pops.append((t, plot))
        elif kind == 10 and ints[2] == 4:
            t, pl = ints[0], ints[1]
            for i in range(4, len(ints), 4):
                uid, ut, plot = ints[i], ints[i + 1], ints[i + 2]
                units[t][(pl, uid)] = (ut, plot)
                if (pl, uid) not in seen and ut in (SCOUT, TRIREME):
                    seen.add((pl, uid)); built[(pl, ut)] += 1
        elif kind == 12:
            f = dict(zip(journal.COMBAT_FIELDS, ints))
            if f['defender_unit'] in (SCOUT, TRIREME) and f['defender_final'] >= f['defender_max'] > 0:
                kills.append((f['turn'], f['defender'], f['defender_unit'], f['attacker']))
    who = []
    for t, plot in pops:
        xy = (plot % W, plot // W)
        best = None
        for (pl, uid), (ut, p) in units.get(t, {}).items():
            dd = dist((p % W, p // W), xy, W)
            if dd <= 2 and (best is None or dd < best[0]): best = (dd, pl, ut)
        who.append((t, best[1] if best else -1, best[2] if best else -1))
    return os.path.basename(d), who, kills, built
if __name__ == '__main__':
    pre = sys.argv[1]
    ds = sorted(glob.glob(ROOT + '/runs/h8-%s-*' % pre))
    with Pool(12) as p: res = p.map(game, ds)
    n = len(res)
    pops = collections.Counter(); early = collections.Counter(); byut = collections.Counter(); total = 0
    for g, who, kills, built in res:
        for t, pl, ut in who:
            total += 1
            pops['huns' if pl == 1 else 'stock' if 0 <= pl < 8 else 'unknown'] += 1
            if t <= 30: early['huns' if pl == 1 else 'stock' if 0 <= pl < 8 else 'unknown'] += 1
            if pl == 1: byut[ut] += 1
    print('%s games %d huts popped %.1f/game: huns %.1f, each stock civ %.1f, unknown %.1f; by T30 huns %.1f, each stock %.1f' % (pre, n, total / n, pops['huns'] / n, pops['stock'] / n / 3, pops['unknown'] / n, early['huns'] / n, early['stock'] / n / 3))
    print('  huns popper unit types', byut.most_common(5))
    k = collections.Counter(); built = collections.Counter(); killer = collections.Counter(); kt = collections.defaultdict(list)
    for g, who, kills, b in res:
        for (pl, ut), c in b.items(): built[('huns' if pl == 1 else 'stock', ut)] += c
        for t, dfn, ut, att in kills:
            side = 'huns' if dfn == 1 else 'stock'
            k[(side, ut)] += 1; killer[(side, ut, 'barb' if att >= 8 else 'civ')] += 1; kt[(side, ut)].append(t)
    for side in ('huns', 'stock'):
        div = n if side == 'huns' else 3 * n
        for ut, nm in ((SCOUT, 'scout'), (TRIREME, 'trireme')):
            ts = sorted(kt[(side, ut)])
            print('  %-5s %-7s built %.2f killed %.2f per civ-game (barb %d civ %d), median turn %s' % (side, nm, built[(side, ut)] / div, k[(side, ut)] / div, killer[(side, ut, 'barb')], killer[(side, ut, 'civ')], ts[len(ts) // 2] if ts else '-'))
