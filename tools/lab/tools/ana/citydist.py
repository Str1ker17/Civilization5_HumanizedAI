import os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.path.join(ROOT, 'runs')
def hd(x1, y1, x2, y2, w):
    best = 99
    for dx in (0, w, -w):
        a = x1 - (y1 >> 1); b = (x2 + dx) - (y2 >> 1)
        ddx = b - a; ddy = y2 - y1; ddz = -ddx - ddy
        best = min(best, max(abs(ddx), abs(ddy), abs(ddz)))
    return best
run = sys.argv[1]; turns = [int(t) for t in sys.argv[2:]]
recs = list(journal.parse(journal.load(os.path.join(RUNS, run, 'journal.hj.gz'))))
w = next((ints[4] for k, ints, _ in recs if k == 10 and ints[2] == 3), 0)
for t in turns:
    cities = {}
    for k, ints, blob in recs:
        if k == 10 and ints[2] == 1 and ints[0] == t:
            f = dict(zip(journal.CITY_FIELDS, ints[4:]))
            cities.setdefault(ints[1], []).append((f['x'], f['y']))
    mine = cities.get(1, [])
    out = []
    for p in (2, 3, 4):
        if p in cities and mine:
            out.append('p%d %d' % (p, min(hd(a[0], a[1], b[0], b[1], w) for a in mine for b in cities[p])))
    print('T%d huns cities %d nearest enemy city: %s' % (t, len(mine), ', '.join(out)))
