import collections, glob, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
from multiprocessing import Pool
import lossrecords
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
RX = re.compile(r'^(\d+), 1, tactics, heal spot, (\S+) (\d+) from (\d+):(\d+) to (\d+):(\d+) turns (-?\d+) -> (\d+)')


def one(d):
    moves = []
    p = d + '/HumanizedTacticsLog.csv'
    for l in (open(p, encoding='utf-8', errors='replace') if os.path.exists(p) else []):
        m = RX.match(l)
        if m:
            moves.append((int(m.group(1)), m.group(3), m.group(2), int(m.group(8)), int(m.group(9))))
    deaths = {}
    for r in lossrecords.game(d):
        if r.get('phase') == 'def':
            deaths[r['uid']] = r
    out = collections.Counter()
    ex = []
    for t, uid, typ, a, b in moves:
        out['moves'] += 1
        out['stay -1' if a < 0 else 'stay known'] += 1
        r = deaths.get(uid)
        if r is None:
            continue
        dt = r['death'] - t
        if 0 <= dt <= 3:
            out['died within %d' % dt] += 1
            if dt == 0:
                ex.append((os.path.basename(d), t, uid, typ, r['cat'], r['why'], r['hp'], r['x'], r['y']))
    return out, ex


if __name__ == '__main__':
    with Pool(12) as p:
        res = p.map(one, sorted(glob.glob(R + '/h8-%s-*' % sys.argv[1])))
    tot = collections.Counter()
    exs = []
    for c, e in res:
        tot.update(c)
        exs += e
    for k in sorted(tot):
        print('%-16s %d' % (k, tot[k]))
    for e in exs[:15]:
        print(e)
