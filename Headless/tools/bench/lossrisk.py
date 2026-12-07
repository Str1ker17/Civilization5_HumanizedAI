import os, re, sys, glob, collections
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lossmap
RISK = re.compile(r'^risk accepted, (\S+) (-?\d+) at \d+:\d+ death (\d+) after ([a-z ]+), ')


def game(d):
    f, tl = d + '/HumanizedUnitLog.csv', d + '/HumanizedTacticsLog.csv'
    if not os.path.exists(f) or not os.path.exists(tl):
        return None
    last, first = {}, {}
    for l in open(f, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or 'combat=1' not in l or x[1] != 'end':
            continue
        t, uid, typ = int(x[0]), x[3], x[4]
        last[uid] = (t, typ, x[6], x[7])
        if uid not in first:
            first[uid] = (t, typ, x[6], x[7])
    born = collections.defaultdict(list)
    for uid, (t, typ, px, py) in first.items():
        born[(px, py)].append((t, typ, uid))
    lost = {uid: t for uid, (t, typ, px, py) in last.items() if t < 198 and not any(bt in (t, t + 1) and btyp != typ and buid != uid for bt, btyp, buid in born[(px, py)])}
    acts, marks = {}, {}
    for l in open(tl, encoding='utf-8', errors='replace'):
        p = l.split(', ', 3)
        if len(p) < 4 or p[1] != '1':
            continue
        m = RISK.match(p[3])
        if m:
            if lost.get(m.group(2)) == int(p[0]):
                marks[m.group(2)] = max(marks.get(m.group(2), 0), int(m.group(3)))
            continue
        am = lossmap.ACT.match(p[3].strip())
        if not am:
            continue
        u = lossmap.UID.search(am.group(2))
        if u and lost.get(u.group(1)) == int(p[0]):
            acts[u.group(1)] = am.group(1)
    c = collections.Counter()
    for uid in lost:
        k = lossmap.GROUP.get(acts.get(uid))
        if k:
            c[(k, uid in marks)] += 1
    return c


if __name__ == '__main__':
    for pre in sys.argv[1:]:
        ds = sorted(glob.glob(lossmap.R + '/h8-%s-*' % pre))
        with Pool(4) as p:
            rs = [r for r in p.map(game, ds) if r is not None]
        tot = sum(rs, collections.Counter())
        n = len(rs)
        print('%s %d games: deaths per game, predicted by the AI itself (risk >= 50%%) / not predicted' % (pre, n))
        for k in sorted({k for k, _ in tot}, key=lambda k: -(tot[(k, True)] + tot[(k, False)])):
            print('  %-24s %.2f / %.2f' % (k, tot[(k, True)] / n, tot[(k, False)] / n))
