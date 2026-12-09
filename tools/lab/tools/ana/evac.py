import os, re, sys, glob, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import hun
R = os.path.join(ROOT, 'runs')
def game(d):
    falls = evac = 0
    tl = d + '/HumanizedTacticsLog.csv'
    if os.path.exists(tl):
        for l in open(tl, encoding='utf-8', errors='replace'):
            if ', tactics, city falls, ' in l: falls += 1
            elif ', tactics, evacuate, ' in l: evac += 1
    rows = collections.defaultdict(dict)
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or x[1] != 'end':
            continue
        rows[x[3]][int(x[0])] = ('city=1' in l and 'own=1' in l, x[4], 'combat=1' in l, x[6], x[7])
    born = collections.defaultdict(list)
    for uid, r in rows.items():
        t0 = min(r)
        born[(r[t0][3], r[t0][4])].append((t0, r[t0][1], uid))
    incity = 0
    last = max((t for r in rows.values() for t in r), default=0)
    for uid, r in rows.items():
        t = max(r)
        if t >= min(198, last) or not (r[t][0] and r[t][2]):
            continue
        if any(bt in (t, t + 1) and btyp != r[t][1] and buid != uid for bt, btyp, buid in born[(r[t][3], r[t][4])]):
            continue
        incity += 1
    stats, cp = hun.one(d)
    s1 = stats.get(1, {})
    ts = sorted(s1)
    lostcities = sum(max(0, s1[a].get('cities', 0) - s1[b].get('cities', 0)) for a, b in zip(ts, ts[1:]))
    return falls, evac, incity, lostcities
if __name__ == '__main__':
    for pre in sys.argv[1:]:
        ds = sorted(glob.glob(R + '/h8-%s-*' % pre))
        res = [game(d) for d in ds]
        n = len(res)
        print('%s games %d: city-falls lines %.1f, evacuate moves %.2f, combat units lost while in own city %.2f, own cities lost %.2f per game' % (pre, n, sum(r[0] for r in res) / n, sum(r[1] for r in res) / n, sum(r[2] for r in res) / n, sum(r[3] for r in res) / n))
