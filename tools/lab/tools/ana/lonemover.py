import os, re, glob, json, collections, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
os.environ['ZONE'] = 'units'
import siegezone as sz
from multiprocessing import Pool
pre, snaps = sys.argv[1], os.path.expanduser(sys.argv[2])
if __name__ == '__main__':
    files = sorted(glob.glob(snaps + '/*.json'))
    with Pool(12) as p:
        rows = p.map(sz.snap_ranges, files, chunksize=50)
    raw = collections.defaultdict(list)
    for g, t, cities in rows:
        for x, y, owner, rng in cities:
            raw[(g, x, y)].append((t, rng, owner))
    movers = collections.Counter()
    examples = []
    for d in sorted(glob.glob(sz.R + '/h8-%s-*' % pre)):
        g = os.path.basename(d)[3:]
        one = next((f for f in files if os.path.basename(f).startswith(g + '-')), None)
        if not one:
            continue
        s = json.load(open(one))['snapshot']; W, wrap = s['width'], s.get('wrapx', 0)
        ranges = {}
        for (gg, x, y), lst in raw.items():
            if gg != g:
                continue
            for t in range(201):
                b = min(lst, key=lambda e: abs(e[0] - t))
                if abs(b[0] - t) <= 15:
                    ranges[(x, y, t)] = (b[1], b[2])
        acts = collections.defaultdict(list)
        tl = d + '/HumanizedTacticsLog.csv'
        if os.path.exists(tl):
            for l in open(tl, encoding='utf-8', errors='replace'):
                m = re.match(r'^(\d+), 1, tactics, ([a-z ]+), (\S+) (\d+) (?:from|at) ', l)
                if m:
                    acts[(int(m.group(4)), int(m.group(1)))].append(m.group(2))
        cs = sz.campaigns(d); pos, hp_end, hp_barb, typ = sz.units(d)
        last = max((t for u in pos.values() for t in u), default=0)
        for c in cs:
            tl_ = sz.timeline(c, last); prev_in = set(); prev_target = None
            for t in sorted(tl_):
                stage, target = tl_[t]
                if target is None or stage < 2:
                    prev_in = set(); continue
                rr = ranges.get((target[0], target[1], t))
                if rr is None or rr[1] == 1:
                    prev_in = set(); continue
                if target != prev_target:
                    prev_in = set()
                prev_target = target
                inside = set(u for u in pos if t in pos[u] and sz.hexdist(pos[u][t], target, W, wrap) <= rr[0])
                enter = inside - prev_in
                if len(inside) == 1 and enter:
                    u = next(iter(enter))
                    k = acts.get((u, t), ['(none)'])[-1]
                    movers[(k, stage)] += 1
                    if len(examples) < 8 and k in ('place melee', 'place ranged', 'ranged'):
                        examples.append((g, t, u, typ[u], k, target, rr[0]))
                prev_in = inside
    print(sorted(movers.items(), key=lambda x: -x[1]))
    for e in examples:
        print(e)
