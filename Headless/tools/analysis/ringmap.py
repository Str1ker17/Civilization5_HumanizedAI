import json, sys

bundle, pid = sys.argv[1], sys.argv[2]
p = json.load(open(bundle))[pid]
s = p['snapshot']
print('title', p['title'])
for w in p['war'][:2]:
    print('war', w[:420])
tx, ty = s['target']
P = {(pl[0], pl[1]): pl for pl in s['plots']}
U = {}
for u in s['units']:
    U.setdefault((u['x'], u['y']), []).append(('o' if u['owner'] == s['player'] else 'E') + u['type'].replace('UNIT_', '')[:6])
C = {(c['x'], c['y']): c for c in s['cities']}
c = C.get((tx, ty))
if c:
    print('city', {k: c[k] for k in ('name', 'owner', 'hp', 'maxhp', 'str', 'range', 'walls', 'castle') if k in c})
for y in range(ty + 4, ty - 5, -1):
    row = ('   ' if y & 1 else '') + '%2d ' % y
    for x in range(tx - 5, tx + 6):
        pl = P.get((x % s['width'], y))
        if not pl:
            row += ' ......'
            continue
        t = '~~' if 'COAST' in pl[2] or 'OCEAN' in pl[2] else ('MM' if pl[5] else ('h' if pl[4] else '') + pl[2][8:10].lower())
        f = 'j' if 'JUNGLE' in pl[3] else ('f' if 'FOREST' in pl[3] else ('m' if 'MARSH' in pl[3] else ''))
        r = 'r' if pl[6] else ''
        key = (x % s['width'], y)
        mark = 'CITY' if key in C else ','.join(U.get(key, []))
        row += ' %-6s' % ((t + f + r)[:3] + mark[:3])
    print(row)
print('cols', tx - 5, '..', tx + 5)
