import collections, glob, os, re, sqlite3, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'analysis'))
import forecastcal, decidecal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
DB = os.path.join(ROOT, 'runs', 'headless', 'db', 'Civ5DebugDatabase.db')
UT = {t: (rc, mv) for t, rc, mv in sqlite3.connect(DB).execute('select Type, RangedCombat, Moves from Units')}
SIEGE = ('CATAPULT', 'TREBUCHET', 'BALLISTA', 'CANNON', 'ARTILLERY', 'BATTERING_RAM')


def kind(typ):
    if any(s in typ for s in SIEGE):
        return 'siege'
    if UT.get(typ, (0, 0))[0] > 0:
        return 'ranged'
    return 'melee'


def one(run):
    path = run + '/HumanizedForecastLog.csv'
    if not os.path.exists(path) or not os.path.exists(run + '/journal.hj.gz'):
        return None
    decide = {}
    kinds = collections.defaultdict(list)
    for l in open(path, encoding='utf-8', errors='replace'):
        m = decidecal.DECIDE.match(l.rstrip('\n'))
        if m:
            kinds[(int(m.group(1)), int(m.group(3)))].append(m.group(2))
            decide[(int(m.group(1)), int(m.group(3)))] = dict(kind=m.group(2), typ=m.group(4), x=int(m.group(5)), y=int(m.group(6)), hp=int(m.group(7)), worst=int(m.group(8)), killed=int(m.group(10)), strikers=decidecal.strikers(m.group(13)))
    start = {}
    for l in open(run + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[1] != 'start' or x[2] != '1':
            continue
        kv = dict(p.split('=', 1) for p in x[8].split() if '=' in p)
        start[(int(x[0]), int(x[3]))] = dict(x=int(x[6]), y=int(x[7]), kv=kv)
    end = {f['key']: f for f in forecastcal.one(run) if not f.get('missing')}
    out = []
    for (t, uid), d in decide.items():
        if d['kind'] != 'retreat' or not d['killed']:
            continue
        e = end.get((t, uid))
        s = start.get((t, uid), {})
        kv = s.get('kv', {})
        prev = end.get((t - 1, uid))
        pd = decide.get((t - 1, uid))
        sk = collections.Counter(k[0] for k in d['strikers'])
        certain = sum(h for k, h in d['strikers'].items() if k[0] in 'cg')
        hit_by = collections.Counter(a[0] for a in e['att']) if e else collections.Counter()
        out.append(dict(
            died=bool(e and e['died']),
            cls=kind(d['typ']),
            hp=d['hp'] // 20 * 20,
            moved=(s.get('x'), s.get('y')) != (d['x'], d['y']) if s else None,
            city_start=kv.get('city') == '1',
            prev='prev none' if prev is None else ('prev killed' if prev['killed'] else 'prev lives'),
            prev_kind=pd['kind'] if pd else 'none',
            strikers=min(9, len(d['strikers'])),
            kinds=''.join(sorted(sk)),
            city_alone=certain >= d['hp'],
            over=min(4, d['worst'] * 2 // max(1, d['hp'])),
            hits=''.join(sorted(hit_by.elements())) if e else '-',
            moves=kv.get('moves', '?/?').split('/')[0],
            before='+'.join(k for k in kinds[(t, uid)] if k != 'retreat') or 'only retreat',
            friends=min(3, int(kv.get('friends1', 0))),
            enemy1=min(3, int(kv.get('enemy1', 0))),
        ))
    return out


if __name__ == '__main__':
    runs = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        res = [r for r in p.map(one, runs) if r is not None]
    n = len(res)
    rows = [x for r in res for x in r]
    dead = [x for x in rows if x['died']]
    print('%d games, retreat decisions forecast killed %.2f per game, died %.2f (%.0f%%)' % (n, len(rows) / n, len(dead) / n, 100.0 * len(dead) / max(1, len(rows))))
    for key in ('cls', 'hp', 'moved', 'city_start', 'prev', 'prev_kind', 'strikers', 'kinds', 'city_alone', 'over', 'friends', 'enemy1', 'hits', 'moves', 'before'):
        all_c = collections.Counter(x[key] for x in rows)
        dead_c = collections.Counter(x[key] for x in dead)
        print('  by %s:' % key)
        for k, v in sorted(all_c.items(), key=lambda kv: -kv[1])[:10]:
            print('    %-16s decisions %.2f died %.2f (%.0f%%)' % (k, v / n, dead_c[k] / n, 100.0 * dead_c[k] / v))
