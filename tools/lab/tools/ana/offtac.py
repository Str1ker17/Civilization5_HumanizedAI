import os, sys, re, glob, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossmap
from multiprocessing import Pool
R = os.path.join(ROOT, 'runs')
KV = re.compile(r'(\w+)=(-?\d+)')

def game(d):
    res = lossmap.game(d)
    if res is None:
        return []
    rows = collections.defaultdict(dict)
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or 'combat=1' not in l:
            continue
        rows[x[3]][(int(x[0]), x[1])] = (x[4], int(x[5]), int(x[6]), int(x[7]), dict(KV.findall(l)))
    joins = set()
    wl = d + '/HumanizedWarLog.csv'
    if os.path.exists(wl):
        for l in open(wl, encoding='utf-8', errors='replace'):
            m = re.match(r'^(\d+), 1, war, campaign join, (\S+) at (\d+):(\d+)', l)
            if m:
                joins.add((int(m.group(1)), m.group(2), int(m.group(3)), int(m.group(4))))
    tacts = collections.defaultdict(set)
    tl = d + '/HumanizedTacticsLog.csv'
    if os.path.exists(tl):
        for l in open(tl, encoding='utf-8', errors='replace'):
            p = l.split(', ', 3)
            if len(p) < 4 or p[1] != '1':
                continue
            m = lossmap.ACT.match(p[3].strip())
            if m:
                u = lossmap.UID.search(m.group(2))
                if u:
                    tacts[u.group(1)].add((int(p[0]), m.group(1)))
    out = []
    lost = {}
    for uid, r in rows.items():
        ends = sorted(t for (t, ph) in r if ph == 'end')
        if ends:
            lost[uid] = ends[-1]
    cats = collections.Counter()
    for cat, typ, t, hp in res:
        if cat != 'вне тактики':
            continue
        uid = next((u for u, tt in lost.items() if tt == t and rows[u][(t, 'end')][0] == 'UNIT_' + typ), None)
        if uid is None:
            continue
        r = rows[uid]
        typ_, ai, x, y, kv = r[(t, 'end')]
        member = any((jt <= t and jtyp == typ_ and jx == rows[uid].get((jt, 'end'), (0, 0, -1, -1))[2] and jy == rows[uid].get((jt, 'end'), (0, 0, -1, -1))[3]) for jt, jtyp, jx, jy in joins) or any(jtyp == typ_ and (jt, 'start') in r and r[(jt, 'start')][2:4] == (jx, jy) for jt, jtyp, jx, jy in joins)
        prev = sorted(k for k in tacts.get(uid, ()) if k[0] < t)
        lastkind = prev[-1][1] if prev else '-'
        gap = t - prev[-1][0] if prev else 999
        st = r.get((t, 'start'), (None, None, x, y, {}))
        moved = (st[2], st[3]) != (x, y)
        out.append({'typ': typ_, 'ai': lossmap.AI[ai] if ai < len(lossmap.AI) else ai, 'member': member, 'nearestvis': int(kv.get('nearestvis', 99)), 'enemy2': int(kv.get('enemy2', 0)), 'city': int(kv.get('city', 0)), 'own': int(kv.get('own', 0)), 'hp': hp, 'lastkind': lastkind, 'gap': gap, 'moved': moved, 'act': int(kv.get('act', -1)), 'paths': int(kv.get('paths', 0))})
    return out

if __name__ == '__main__':
    ds = sorted(glob.glob(R + '/h8-%s-*' % (sys.argv[1] if len(sys.argv) > 1 else 'hunU8')))
    with Pool(12) as p:
        rs = [x for r in p.map(game, ds) for x in r]
    n = len(ds)
    print('games', n, 'off-tactics losses', len(rs), '%.2f per game' % (len(rs) / n))
    c = collections.Counter
    print('role', c(r['ai'] for r in rs).most_common())
    print('campaign member (join logged)', sum(r['member'] for r in rs))
    print('moved on death turn', sum(r['moved'] for r in rs), 'in own territory', sum(r['own'] for r in rs), 'in city', sum(r['city'] for r in rs))
    vis = c('fog (none visible)' if r['nearestvis'] >= 99 else 'visible <=2' if r['nearestvis'] <= 2 else 'visible 3-5' if r['nearestvis'] <= 5 else 'visible 6+' for r in rs)
    print('nearest visible enemy at end of our turn', vis.most_common())
    print('last tactics action before death', c(r['lastkind'] for r in rs).most_common(8))
    print('turns since last tactics action', c('none' if r['gap'] == 999 else '1' if r['gap'] == 1 else '2-3' if r['gap'] <= 3 else '4-10' if r['gap'] <= 10 else '11+' for r in rs).most_common())
    print('type', c(r['typ'] for r in rs).most_common(8))
    print('activity', c(r['act'] for r in rs).most_common(6))
