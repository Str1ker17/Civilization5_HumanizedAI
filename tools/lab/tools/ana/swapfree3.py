import json, glob, os
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'swapfree2.py')).read().split("print('kind")[0])
def danger(o, p):
    if not o or not o.get('danger'): return None
    e = next((d for d in o['danger'] if (d[0], d[1]) == tuple(p)), None)
    if e is None: return 0
    units = sum(x[3] for x in e[2] if x[0] == 1); city = max([x[3] for x in e[2] if x[0] == 0] or [0])
    return units + city
out = []
for f in sorted(glob.glob(A + '/*.json')):
    a = json.load(open(f)); pid = a.get('puzzle') or os.path.basename(f)[:-5]
    pf = os.path.join(P, pid + '.json')
    if not os.path.exists(pf): continue
    s = json.load(open(pf))['snapshot']; W, wrap = s['width'], s.get('wrapx', 0); tgt = tuple(s['target'])
    U = {u['id']: u for u in s['units']}; O = {o['id']: o for o in s['options']}
    plots = {(p[0], p[1]): p for p in s['plots']}
    defm = lambda p: (25 if plots[tuple(p)][4] else 0) + (25 if plots[tuple(p)][3] in ('FEATURE_FOREST', 'FEATURE_JUNGLE') else 0)
    acts = a.get('actions') or []
    role = lambda u: 'ranged' if u.get('ranged') else ('siege' if u.get('cao') else 'melee')
    for i, x in enumerate(acts):
        if x['t'] == 'swap':
            r, m = U.get(x['other'], {}), U.get(x['unit'], {}); T, S = tuple(x['to']), tuple(x['from'])
            if role(m) == 'ranged' and role(r) != 'ranged': r, m = m, r; T, S = S, T
            if role(r) != 'ranged' or role(m) == 'ranged': continue
            o = O.get(r['id'])
            alts = [sp for sp in (o or {}).get('spots', []) if (sp[0], sp[1]) != T and hd((sp[0], sp[1]), tgt, W, wrap) <= r.get('range', 0)]
            best = min([danger(o, sp[:2]) or 0 for sp in alts] or [None]) if alts else None
            out.append(('swap', pid, 'S danger', danger(o, S), 'S def', defm(S), 'best alt danger in range', best, 'hp', r.get('hp')))
        if x['t'] == 'move':
            T = tuple(x['from'])
            for j, y in enumerate(acts[i + 1:], i + 1):
                if y['t'] in ('move', 'swap') and tuple(y.get('to', ())) == T and y.get('unit') != x['unit']:
                    r, m = U.get(x['unit'], {}), U.get(y['unit'], {})
                    if role(r) != 'ranged' or role(m) == 'ranged' or hd(T, tgt, W, wrap) > 2: break
                    S = tuple(y['from']); D = tuple(x['to']); o = O.get(r['id'])
                    out.append(('free', pid, 'S danger', danger(o, S), 'S def', defm(S), 'dest danger', danger(o, D), 'dest def', defm(D), 'S in range', hd(S, tgt, W, wrap) <= r.get('range', 0), 'S adj', hd(S, T, W, wrap) == 1, 'hp', r.get('hp')))
                    break
for e in out: print(*e)
