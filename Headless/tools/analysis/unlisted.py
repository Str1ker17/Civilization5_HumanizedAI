import collections, glob, os, re, sqlite3, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'analysis'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import forecastcal, journal, growthwhy
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
DB = os.path.join(ROOT, 'runs', 'headless', 'db', 'Civ5DebugDatabase.db')
UT = {i: (t, rc, mv, rg) for i, t, rc, mv, rg in sqlite3.connect(DB).execute('select ID, Type, RangedCombat, Moves, Range from Units')}
SEEN = re.compile(r'^(\d+), 1, seen,((?: \d+:\d+:\d+)*)')
HUMANIZED = set(int(x) for x in os.environ.get('HUMANIZED', '2').split(',') if x)


def one(run):
    path = run + '/HumanizedForecastLog.csv'
    if not os.path.exists(path):
        return []
    seen = {}
    for l in open(path, encoding='utf-8', errors='replace'):
        m = SEEN.match(l)
        if m:
            seen[int(m.group(1))] = {(int(o), int(u)): int(p) for o, u, p in re.findall(r'(\d+):(\d+):(\d+)', m.group(2))}
    if not seen:
        return []
    lines = {x['key']: x for x in forecastcal.one(run) if not x.get('missing')}
    width = 0
    out = []
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind == 10 and ints[2] == 3:
            width = ints[4]
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] != 1 or c['attacker'] == 1 or c['attacker_unit'] < 0 or c['defender_unit'] < 0:
            continue
        w = forecastcal.window(c)
        x = lines.get((w, c['defender_id']))
        key = (c['attacker'], c['attacker_id'])
        if x is None or ('u',) + key in x['strikers']:
            continue
        t, rc, mv, rg = UT.get(c['attacker_unit'], ('?', 0, 0, 0))
        owner = 'humanized' if c['attacker'] in HUMANIZED else ('barb' if c['attacker'] == 63 else ('cs' if c['attacker'] >= 22 else 'stock'))
        kind_ = 'ranged' if rc else 'melee'
        killed = c['defender_final'] >= c['defender_max']
        if key in seen.get(w, {}):
            p = seen[w][key]
            d = growthwhy.journal_dist(p % width, p // width, c['plot'] % width, c['plot'] // width) if width else -1
            reach = (rg + max(0, mv - 1)) if rc else (mv + 1)
            how = 'visible, dist %s reach %d' % ('<=reach' if d <= reach else '>reach', reach)
        else:
            ago = next((k for k in range(1, 6) if key in seen.get(w - k, {})), None)
            how = 'fog, seen %d turns before' % ago if ago else 'fog, not seen 5 turns'
        out.append((owner, kind_, how, killed))
    return out


if __name__ == '__main__':
    runs = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        res = p.map(one, runs)
    n = max(1, sum(1 for r in res if r is not None))
    rows = [x for r in res for x in r]
    print('%d games, attacks by units missing from the striker list of their victim: %.2f/game' % (n, len(rows) / n))
    for k, v in collections.Counter(x[:3] for x in rows).most_common(20):
        kills = sum(1 for x in rows if x[:3] == k and x[3])
        print('  %-9s %-6s %-36s %5.2f/game, kills %.2f' % (k[0], k[1], k[2], v / n, kills / n))
