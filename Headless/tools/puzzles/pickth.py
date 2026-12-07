import json, glob, os, sys, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from losses import game_lost_ids
from addafter import after_for
src, out, mode, count = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
skip = set(open(sys.argv[5]).read().split()) if len(sys.argv) > 5 else set()
near = collections.defaultdict(list)
for x in skip:
    g, _, tt = x.rpartition('-p1-t')
    if tt.isdigit():
        near[g].append(int(tt))


def hexdist(a, b, W, wrap):
    x1, y1 = a
    x2, y2 = b
    if wrap:
        d = x2 - x1
        if d > W / 2:
            x2 -= W
        elif d < -W / 2:
            x2 += W
    hx1, hx2 = x1 - (y1 >> 1), x2 - (y2 >> 1)
    dx, dy = hx2 - hx1, y2 - y1
    return abs(dx) + abs(dy) if (dx >= 0) == (dy >= 0) else max(abs(dx), abs(dy))


rows = []
lost_ids = {}
for f in sorted(glob.glob(os.path.join(src, '*.json'))):
    p = json.load(open(f))
    s = p['snapshot']
    if p['id'] in skip or p['turn'] >= 196 or any(abs(p['turn'] - tt) < 4 for tt in near[p['game']]):
        continue
    W, wrap, me = s['width'], s.get('wrapx', 0), s['player']
    t = tuple(s['target'])
    city = next((c for c in s['cities'] if (c['x'], c['y']) == t), None)
    wars = {pl['id'] for pl in s['players'] if pl['war']}
    if mode == 'defense':
        if s.get('kind') != 'defense' or not city or city['owner'] != me:
            continue
    elif not city or city['owner'] not in wars:
        continue
    d = lambda q: hexdist(tuple(q), t, W, wrap)
    cityplots = {(c['x'], c['y']) for c in s['cities']}
    ours = [u for u in s['units'] if u['owner'] == me and not u['civilian'] and not u.get('sea') and 'SCOUT' not in u['type']]
    pos = {u['id']: (u['x'], u['y']) for u in ours}
    opts = {o['id']: o for o in s['options']}
    game = p['game']
    if game not in lost_ids:
        lost_ids[game] = game_lost_ids(game)
    lost = [typ for uid, typ in lost_ids[game].get(p['turn'], []) if uid in pos]
    if mode == 'defense':
        foes = [u for u in s['units'] if u['owner'] in wars and not u['civilian'] and u.get('seen') and d((u['x'], u['y'])) <= 4]
        if len(foes) < 2:
            continue
        rows.append(dict(id=p['id'], file=f, game=game, turn=p['turn'], kind='defense', cat='defense', city=city['name'], hp=city['hp'], maxhp=city['maxhp'], score=len(lost) * 5 + len(foes) + (city['maxhp'] - city['hp']) // 20, foes=len(foes), lost=lost, dumb=lost or [ours[0]['type'] if ours else 'UNIT_WARRIOR']))
        continue
    if mode == 'rule4':
        if s.get('stage') != 3 or city['hp'] * 10 > city['maxhp'] * 6:
            continue
        pairs = []
        for m in ours:
            if m['ranged'] or not m['canatk'] or m['defonly'] or m.get('nocap') or m['id'] not in opts:
                continue
            dm = d(pos[m['id']])
            if dm < 2 or dm > 4:
                continue
            if any(d(sp[:2]) == 1 for sp in opts[m['id']].get('spots', [])):
                continue
            radius = max(1, m['maxmoves'] // 60)
            for r in ours:
                if r['id'] == m['id'] or not (r['ranged'] or r.get('nocap')):
                    continue
                q = pos[r['id']]
                if q in cityplots or d(q) >= dm or hexdist(q, pos[m['id']], W, wrap) > radius:
                    continue
                pairs.append((m['type'], r['type'], d(q)))
        if not pairs or after_for(p).get('capture') == p['turn']:
            continue
        rows.append(dict(id=p['id'], file=f, game=game, turn=p['turn'], kind='siege', cat='rule4', city=city['name'], hp=city['hp'], maxhp=city['maxhp'], score=len(pairs) * 10 + sum(1 for x in pairs if x[2] == 1) * 5 - city['hp'] * 10 // city['maxhp'], pairs=pairs, lost=lost, dumb=[x[0] for x in pairs]))
    else:
        zone = city['range']
        for u in s['units']:
            if u['owner'] == city['owner'] and u.get('ranged') and u.get('range') and d((u['x'], u['y'])) <= 1:
                zone = max(zone, d((u['x'], u['y'])) + u['range'])
        inside = [i for i, q in pos.items() if d(q) <= zone and q not in cityplots]
        edge = [i for i, q in pos.items() if zone < d(q) <= zone + 2]
        end = dict(pos)
        for a in p['ai']:
            if a.get('id') in end:
                if a['kind'] in ('ranged', 'melee', 'last strike'):
                    end[a['id']] = tuple(a['from'])
                elif a.get('to'):
                    end[a['id']] = tuple(a['to'])
        entered = [i for i in pos if d(pos[i]) > zone and d(end[i]) <= zone and end[i] not in cityplots]
        after_in = [i for i in end if d(end[i]) <= zone and end[i] not in cityplots]
        if len(after_in) == 1 and (entered or inside) and len(edge) + len(inside) >= 2:
            cat = 'rule5-lone'
        elif not inside and not entered and len(edge) >= 3:
            cat = 'rule5-edge'
        else:
            continue
        rows.append(dict(id=p['id'], file=f, game=game, turn=p['turn'], kind='siege', cat=cat, city=city['name'], hp=city['hp'], maxhp=city['maxhp'], score=len(edge) * 3 + len(lost) * 5 + (5 if entered else 0), zone=zone, inside=len(inside), edge=len(edge), entered=len(entered), lost=lost, dumb=lost or [ours[0]['type']]))
print('candidates', len(rows), collections.Counter(r['cat'] for r in rows))
cats = {'rule4': [('rule4', count)], 'rule5': [('rule5-lone', count - count // 3), ('rule5-edge', count // 3)], 'defense': [('defense', count)]}[mode]
picked = []
for cat, n in cats:
    pool = sorted([r for r in rows if r['cat'] == cat], key=lambda r: (-r['score'], r['id']))
    got = 0
    for r in pool:
        if any(r['game'] == x['game'] and abs(r['turn'] - x['turn']) < 8 for x in picked):
            continue
        if sum(1 for x in picked if x['game'] == r['game']) >= 2 or sum(1 for x in picked if x['city'] == r['city']) >= 2:
            continue
        picked.append(r)
        got += 1
        if got >= n:
            break
for r in picked:
    print(r['cat'], r['id'], r['city'], r['hp'], {k: r[k] for k in ('pairs', 'zone', 'inside', 'edge', 'entered', 'foes', 'lost') if k in r})
json.dump(picked, open(out, 'w'), ensure_ascii=False)
