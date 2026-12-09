import json, os, sys
A = os.environ.get('ANS', os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'answers-backup-2026-12-06', 'packs61-63-analysis', 'answers'))
S = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'puzzles', 'civart-old', 'site')
def hd(a, b, W, wrap):
    x1, y1 = a; x2, y2 = b
    if wrap:
        d = x2 - x1
        if d > W / 2: x2 -= W
        elif d < -W / 2: x2 += W
    hx1, hx2 = x1 - (y1 >> 1), x2 - (y2 >> 1); dx, dy = hx2 - hx1, y2 - y1
    return abs(dx) + abs(dy) if (dx >= 0) == (dy >= 0) else max(abs(dx), abs(dy))
for idx in sys.argv[1:]:
    items = json.load(open(os.path.join(S, idx)))
    for n, it in enumerate(items, 1):
        pz = json.load(open(os.path.join(S, 'puzzles', it['id'] + '.json'))); s = pz['snapshot']
        W, wrap = s['width'], s.get('wrapx', 0); t = tuple(s['target'])
        U = {u['id']: u for u in s['units']}
        a = json.load(open(os.path.join(A, it['id'] + '.json'))) if os.path.exists(os.path.join(A, it['id'] + '.json')) else None
        print('=== %s.%d %s | %s' % (idx, n, it['title'], it['id']))
        city = next((c for c in s['cities'] if (c['x'], c['y']) == t), None)
        if city: print('  target', city['name'], '%d/%d' % (city['hp'], city['maxhp']), 'range', city['range'], 'owner', city['owner'])
        if not a:
            print('  NO ANSWER'); continue
        print('  user comment:', (a.get('comment') or '').strip()[:400])
        for x in a.get('actions', []):
            u = U.get(x.get('unit'), {})
            d0 = hd(tuple(x['from']), t, W, wrap) if x.get('from') else None
            d1 = hd(tuple(x['to']), t, W, wrap) if x.get('to') else None
            extra = ''
            if x['t'] == 'attack': extra = ' -> %s dealt %s taken %s%s' % (x['target'], x.get('dealt'), x.get('taken'), ' DIES' if x.get('died') else '')
            if x['t'] == 'hold': extra = ' ' + x.get('kind', '')
            if x['t'] == 'swap': extra = ' with %s' % (x.get('otherType') or '').replace('UNIT_', '')
            print('   U %-6s %-22s hp%-3s %s(d%s)->%s(d%s)%s %s' % (x['t'], (x.get('type') or x.get('name') or x['t']).replace('UNIT_', ''), u.get('hp'), x.get('from'), d0, x.get('to'), d1, extra, ('| ' + x['note']) if x.get('note') else ''))
        print('  user result:', a.get('result'))
        for x in pz.get('ai', [])[:14]:
            if x['kind'] in ('capture plan',): continue
            print('   AI %-12s %s' % (x['kind'], x['text'][:90]))
        print('  after:', pz.get('after'))
