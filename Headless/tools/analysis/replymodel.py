import collections, glob, os, sqlite3, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'analysis'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import forecastcal, journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
DB = os.path.join(ROOT, 'runs', 'headless', 'db', 'Civ5DebugDatabase.db')
RANGED = {i for i, rc in sqlite3.connect(DB).execute('select ID, RangedCombat from Units') if rc}


def kinds(run):
    types = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind == 10 and ints[2] == 4:
            for i in range(4, len(ints), 4):
                types[(ints[1], ints[i])] = ints[i + 1]
    return types


def certain(s, types):
    return s[0] in 'cg' or types.get((s[1], s[2])) in RANGED


def allocate(units, types, melee_kill=True):
    hp = {u: x['hp'] for u, x in units.items()}
    dmg = collections.Counter()
    dead = set()
    used = set()
    while True:
        best = None
        for u, x in units.items():
            if u in dead:
                continue
            avail = sorted(((h, s) for s, h in x['strikers'].items() if s not in used and (melee_kill or certain(s, types))), reverse=True)
            need, total = [], 0
            for h, s in avail:
                if total >= hp[u]:
                    break
                need.append(s)
                total += h
            if total >= hp[u] and (best is None or len(need) < len(best[1]) or (len(need) == len(best[1]) and hp[u] < hp[best[0]])):
                best = (u, need)
        if best is None:
            break
        u, need = best
        for s in need:
            used.add(s)
            dmg[u] += units[u]['strikers'][s]
        dead.add(u)
    left = {u: hp[u] for u in units if u not in dead}
    shots = collections.defaultdict(list)
    for u, x in units.items():
        if u in dead:
            continue
        for s, h in x['strikers'].items():
            if s not in used and certain(s, types):
                shots[s].append((h, u))
    for s in sorted(shots, key=lambda k: (-max(h for h, u in shots[k]), k)):
        opts = [(left[u], -h, u) for h, u in shots[s] if u not in dead]
        if not opts:
            continue
        _, nh, u = min(opts)
        dmg[u] -= nh
        left[u] += nh
        if left[u] <= 0:
            dead.add(u)
    return dmg, dead


def one(run):
    fc = forecastcal.one(run)
    if fc is None:
        return []
    types = kinds(run)
    by_turn = collections.defaultdict(dict)
    for x in fc:
        if not x.get('missing'):
            by_turn[x['key'][0]][x['key'][1]] = x
    out = []
    for t, units in by_turn.items():
        dmg, dead = allocate(units, types)
        for u, x in units.items():
            if not x['strikers']:
                continue
            out.append(dict(hp=x['hp'], real=x['dmg'], died=x['died'], focus_killed=x['killed'], worst_dead=x['worst'] >= x['hp'],
                            pred=min(dmg[u], x['hp']), pred_dead=u in dead))
    return out


def report(rows, n):
    print('lines with strikers %.1f/game, real deaths %.2f/game' % (len(rows) / n, sum(r['died'] for r in rows) / n))
    for key, name in (('worst_dead', 'worst sum >= hp'), ('focus_killed', 'FocusDamage killed (current)'), ('pred_dead', 'reply allocation killed')):
        flag = sum(1 for r in rows if r[key])
        hit = sum(1 for r in rows if r[key] and r['died'])
        print('  %-30s flagged %.2f/game, died %3.0f%%, recall %3.0f%%' % (name, flag / n, 100 * hit / max(1, flag), 100 * hit / max(1, sum(r['died'] for r in rows))))
    err = sum(abs(r['pred'] - min(r['real'], r['hp'])) for r in rows) / len(rows)
    print('  reply allocation damage: mean forecast %.1f real %.1f, mean abs error %.1f' % (sum(r['pred'] for r in rows) / len(rows), sum(min(r['real'], r['hp']) for r in rows) / len(rows), err))
    big = [r for r in rows if not r['died']]
    for lo, hi in ((0, 1), (1, 25), (25, 50), (50, 101)):
        sel = [r for r in big if lo <= r['pred'] * 100 // max(1, r['hp']) < hi]
        if sel:
            print('  survivors forecast %3d-%3d%% of hp: %6.1f/game, real damage %3.0f%% of hp' % (lo, hi - 1, len(sel) / n, 100 * sum(min(r['real'], r['hp']) for r in sel) / max(1, sum(r['hp'] for r in sel))))


if __name__ == '__main__':
    runs = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        res = p.map(one, runs)
    report([x for r in res for x in r], len(runs))
