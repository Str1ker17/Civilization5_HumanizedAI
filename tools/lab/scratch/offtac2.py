import os, re, glob, collections, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossmap
R = os.path.join(ROOT, 'runs')
IDS = re.compile(r'UNIT_\w+ (\d+)')
SKIP = ('risk accepted', 'move failed', 'no effect', 'zone closed', 'city strike', 'place general')


def one(d):
    out = lossmap.game(d)
    if out is None:
        return None
    f = d + '/HumanizedUnitLog.csv'
    last, first, info = {}, {}, {}
    for l in open(f, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or 'combat=1' not in l or x[1] != 'end':
            continue
        t, uid, typ = int(x[0]), x[3], x[4]
        last[uid] = (t, typ, x[6], x[7])
        info[uid] = int(x[5])
        if uid not in first:
            first[uid] = (t, typ, x[6], x[7])
    born = collections.defaultdict(list)
    for uid, (t, typ, px, py) in first.items():
        born[(px, py)].append((t, typ, uid))
    tend = max((v[0] for v in last.values()), default=0)
    lost = {}
    for uid, (t, typ, px, py) in last.items():
        if t >= 198 or t >= tend or any(bt in (t, t + 1) and btyp != typ and buid != uid for bt, btyp, buid in born[(px, py)]):
            continue
        lost[uid] = t
    old, new = {}, {}
    if not os.path.exists(d + '/HumanizedTacticsLog.csv'):
        return None
    for l in open(d + '/HumanizedTacticsLog.csv', encoding='utf-8', errors='replace'):
        p = l.split(', ', 3)
        if len(p) < 4 or p[1] != '1' or p[2] != 'tactics':
            continue
        body = p[3].strip()
        k = body.split(', ')[0]
        m = lossmap.ACT.match(body)
        if m:
            u = lossmap.UID.search(m.group(2))
            if u and lost.get(u.group(1)) == int(p[0]):
                old[u.group(1)] = k
        if k in SKIP:
            continue
        for uid in IDS.findall(body):
            if lost.get(uid) == int(p[0]):
                new[uid] = k
    res = []
    for uid, t in lost.items():
        role = lossmap.AI[info[uid]] if info[uid] < len(lossmap.AI) else ''
        if uid in old or role in ('EXPLORE', 'EXPLORE_SEA'):
            continue
        res.append((os.path.basename(d), t, uid, last[uid][1], new.get(uid, 'none')))
    return res


if __name__ == '__main__':
    ds = []
    for pre in sys.argv[1:]:
        ds += sorted(glob.glob(R + '/h8-' + pre + '-*'))
    with Pool(12) as pool:
        rs = [r for r in pool.map(one, ds) if r is not None]
    n = len(rs)
    allr = [x for r in rs for x in r]
    c = collections.Counter(x[4] for x in allr)
    print('games', n, 'off-tactics', len(allr), 'per game %.2f' % (len(allr) / n))
    for k, v in c.most_common():
        print('  %-20s %5d  %.2f/game  %4.1f%%' % (k, v, v / n, 100 * v / len(allr)))
    for x in allr:
        if x[0] == 'h8-hunW16-dueln-tcon-s22' and x[1] == 152:
            print(x)
