import csv, sys, sqlite3, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
d, att, x, y, t0, t1 = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6])
W = 56
db = sqlite3.connect(os.path.join(ROOT, 'runs', 'headless', 'db', 'Civ5DebugDatabase.db'))
U = {i: t.replace('UNIT_', '') for i, t in db.execute('select ID, Type from Units')}
def xy(p): p = int(p); return (p % W, p // W)
def near(p, r=3):
    a, b = xy(p); return max(abs(a - x), abs(b - y)) <= r
n = {'ours': 0, 'city_hits': 0, 'unit_kills': 0, 'lost': 0}
for r in csv.DictReader(open(d + '/combat.csv')):
    t = int(r['turn'])
    if t < t0 or t > t1 or not near(r['plot']): continue
    a = U.get(int(r['attacker_unit']), 'CITY'); de = U.get(int(r['defender_unit']), 'CITY')
    side = 'US ' if r['attacker'] == att else 'THEM'
    print('%3d %s %-18s %3s->%3s hp | %-18s %3s->%3s/%s' % (t, side, a, int(r['attacker_max']) - int(r['attacker_damage']) if a!='CITY' else '', int(r['attacker_max']) - int(r['attacker_final']) if a!='CITY' else '', de, int(r['defender_max']) - int(r['defender_damage']), int(r['defender_max']) - int(r['defender_final']), r['defender_max']))
