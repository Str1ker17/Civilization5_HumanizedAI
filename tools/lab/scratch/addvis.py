import collections, io, json, runpy, sys, contextlib
pl, recs, out, cand, ngames, keep = sys.argv[1:7]
sys.argv = [pl, recs, '/dev/null', cand, ngames, keep]
with contextlib.redirect_stdout(io.StringIO()):
    g = runpy.run_path(pl, run_name='pickloss')
picked, cells, snap, survived, pick = g['picked'], g['cells'], g['snap'], g['survived'], g['pick']
used = collections.Counter(x['game'] for x in picked)
rows = cells[('вне тактики', 'вне тактики, враг виден')]
modes = collections.Counter((r['arm'], r['ctx']) for r in rows if r['ctx'] != 'нет снимка')
print('cell', len(rows), 'per game %.2f' % (len(rows) / int(ngames)))
for (k, ctx), n in modes.most_common(8):
    print('  %-16s %-30s %4d' % (k, ctx, n))
new = []
for (k, ctx), n in modes.most_common():
    pool = sorted((r for r in rows if r['arm'] == k and r['ctx'] == ctx), key=lambda r: (used[r['game']], r['game'], r['turn']))
    for r in pool:
        f, p = snap(r['game'], r['turn'])
        if p is None or survived(r['game'], r['turn'], r['uid']) or used[r['game']] >= 2 or any(x['game'] == r['game'] and abs(x['turn'] - r['turn']) < 8 for x in picked + new):
            continue
        s = p['snapshot']
        u = next((u for u in s['units'] if u['owner'] == s['player'] and str(u['id']) == r['uid']), None)
        if u is None or not any(o['id'] == u['id'] for o in s['options']):
            continue
        new.append(pick(r, f, p, rows, n))
        used[r['game']] += 1
        break
    if len(new) >= 2:
        break
for x in new:
    print('NEW', x['id'], x['typ'], x['arm'], x['ctx'], x['hp'] if x.get('hp') is not None else '-', x.get('goal_dist'), x['uid'], x['x'], x['y'])
json.dump(picked + new, open(out, 'w'), ensure_ascii=False)
print('total', len(picked + new))
