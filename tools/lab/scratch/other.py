import collections, glob, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
from multiprocessing import Pool
import fates, lossmap, journal


def one(d):
    rows = collections.defaultdict(list); military = set(); end = 0
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or x[1] not in ('start', 'end', 'barb'):
            continue
        t = int(x[0]); end = max(end, t)
        rows[x[3]].append((t, x[1], x[4], (int(x[6]), int(x[7])), l))
        if 'combat=1' in l:
            military.add(x[3])
    dead = lossmap.deaths(d) or {}
    W = None
    cityfall = []
    for kind, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
        if kind == 12:
            c = dict(zip(journal.COMBAT_FIELDS, ints))
            if c['defender'] == 1 and c['defender_unit'] < 0 and c['defender_final'] >= c['defender_max']:
                cityfall.append((c['turn'], c['plot']))
    disb = collections.Counter(); disb_lines = []
    f = d + '/HumanizedEconomyLog.csv'
    if os.path.exists(f):
        for l in open(f, encoding='utf-8', errors='replace'):
            p = l.split(', ')
            if len(p) > 3 and p[1] == '1' and p[2] == 'disband' and p[0].isdigit():
                disb[(int(p[0]), p[3])] += 1
    first = {u: (r[0][0], r[0][2], r[0][3]) for u, r in rows.items()}
    import json
    width = None
    out = collections.Counter(); ex = []
    used_new = set()
    for uid in military:
        r = rows[uid]; lt, lk, typ, lp, line = r[-1]
        if uid in dead or lt >= end - 1:
            continue
        when = lt if lk == 'start' else lt + 1
        if disb[(when, typ)] > 0:
            disb[(when, typ)] -= 1; continue
        new = next((u for u, (ft, ftyp, fp) in first.items() if u not in used_new and u != uid and u in military and ft in (lt, lt + 1) and ftyp != typ and fates.dist(fp, lp) <= 3), None)
        if new:
            used_new.add(new); continue
        city = 'city=1' in line
        fell = any(t in (lt, lt + 1) for t, pl in cityfall)
        if city and fell:
            k = 'в своём городе, город взят врагом в этот ход'
        elif disb[(lt, typ)] > 0 or disb[(lt + 2, typ)] > 0:
            k = 'роспуск того же типа на соседнем ходу'
        elif any(ft in (lt, lt + 1) and ftyp != typ and u != uid for u, (ft, ftyp, fp) in first.items() if u in military):
            k = 'новый отряд другого типа в этот ход дальше 3 клеток'
        elif lk == 'start':
            k = 'исчез во время нашего хода, без боя'
        else:
            k = 'исчез между ходами, без боя'
        k += ' [' + ('разведчик' if 'SCOUT' in typ or 'EXPLORER' in typ else typ.replace('UNIT_', '').lower()) + ']' if 'исчез' in k else ''
        out[k] += 1
        if len(ex) < 3 and 'исчез' in k:
            ex.append((os.path.basename(d), uid, typ, lt, lk, lp))
    return out, ex


if __name__ == '__main__':
    ds = sorted(glob.glob(os.path.join(ROOT, 'runs', 'h8-%s-*') % sys.argv[1]))
    tot = collections.Counter(); exs = []
    with Pool(12) as p:
        for o, e in p.map(one, ds):
            tot.update(o); exs += e
    for k, v in tot.most_common():
        print('%-70s %.3f per game (%d)' % (k, v / len(ds), v))
    for e in exs[:6]:
        print('  example', e)
