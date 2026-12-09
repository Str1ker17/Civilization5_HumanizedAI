import json, sys
f, ux, uy = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
cells = [tuple(int(v) for v in c.split(',')) for c in sys.argv[4:]]
p = json.load(open(f)); s = p['snapshot']
pl = {(q[0], q[1]): q for q in s['plots']}
u = next(u for u in s['units'] if (u['x'], u['y']) == (ux, uy) and u['owner'] == s['player'] and not u['civilian'])
o = next(o for o in s['options'] if o['id'] == u['id'])
print('unit', u['type'], 'moves', u['moves'], 'izoc', u.get('izoc'), 'flat', u.get('flat'), 'embarked', u.get('embarked'))
sp = {(a, b): c for a, b, c in o['spots']}
print('engine spots', sorted(sp.items()))
for xy in cells:
    q = pl.get(xy)
    print(xy, 'engine', sp.get(xy), q[2:13] if q else None, [(x['type'], x['owner'], x.get('seen')) for x in s['units'] if (x['x'], x['y']) == xy], [c['name'] + ':' + str(c['owner']) for c in s['cities'] if (c['x'], c['y']) == xy])
