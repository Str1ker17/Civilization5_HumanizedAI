import collections, io, json, runpy, sys, contextlib, re, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
pl, recs, cand, ngames, keep, first = sys.argv[1:7]
sys.argv = [pl, recs, '/dev/null', cand, ngames, keep]
with contextlib.redirect_stdout(io.StringIO()):
    g = runpy.run_path(pl, run_name='pickloss')
picked, cells, snap, survived = g['picked'], g['cells'], g['snap'], g['survived']
used = collections.Counter(x['game'] for x in picked)
used[first.rsplit('-p1-', 1)[0]] += 1
rows = [r for r in cells[('вне тактики', 'вне тактики, враг виден')] if r['arm'] == 'стрелок' and r['ctx'] == 'осада, в стороне от города']
out = []
for r in sorted(rows, key=lambda r: (r.get('vis', 9), r['game'], r['turn'])):
    if r.get('vis', 9) > 2 or used[r['game']] >= 2 or any(x['game'] == r['game'] and abs(x['turn'] - r['turn']) < 8 for x in picked):
        continue
    f, p = snap(r['game'], r['turn'])
    if p is None or survived(r['game'], r['turn'], r['uid']):
        continue
    s = p['snapshot']
    u = next((u for u in s['units'] if u['owner'] == s['player'] and str(u['id']) == r['uid']), None)
    if u is None or not any(o['id'] == u['id'] for o in s['options']):
        continue
    st = None
    for l in open(os.path.join(ROOT, 'runs', 'h8-%s', 'HumanizedUnitLog.csv') % r['game'], encoding='utf-8', errors='replace'):
        a = l.split(', ')
        if len(a) > 6 and a[0] == str(r['turn']) and a[1] == 'start' and a[3] == r['uid']:
            st = l
    m = dict(re.findall(r'(\w+)=(\S+)', st or ''))
    out.append((p['id'], r['typ'], r['vis'], u['hp'], m.get('danger'), m.get('nearestvis'), r.get('goal_dist')))
for o in out[:12]:
    print(*o)
