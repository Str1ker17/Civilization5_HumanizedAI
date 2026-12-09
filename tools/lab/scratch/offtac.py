import os, re, glob, collections, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossmap
R = os.path.join(ROOT, 'runs')
UID = re.compile(r'(?:UNIT_\w+|\S+) (-?\d+) (?:from|at|to) ')
kinds = collections.Counter()
mis = collections.Counter()
tot = 0
off = 0
games = 0
for pre in sys.argv[1:]:
    for d in sorted(glob.glob(R + '/h8-' + pre + '-*')):
        out = lossmap.game(d)
        if out is None:
            continue
        games += 1
        f = d + '/HumanizedUnitLog.csv'
        last = {}
        for l in open(f, encoding='utf-8', errors='replace'):
            x = l.split(', ')
            if len(x) < 9 or x[2] != '1' or 'combat=1' not in l or x[1] != 'end':
                continue
            last[x[3]] = int(x[0])
        lostturn = {}
        cnt = collections.Counter((t, typ) for cat, typ, t, hp in out if cat == 'вне тактики')
        acts = collections.defaultdict(list)
        for l in open(d + '/HumanizedTacticsLog.csv', encoding='utf-8', errors='replace'):
            p = l.split(', ', 3)
            if len(p) < 4 or p[1] != '1' or p[2] != 'tactics':
                continue
            body = p[3].strip()
            k = body.split(', ')[0]
            kinds[k] += 1
            u = UID.search(body)
            if u:
                acts[(int(p[0]), u.group(1))].append(k)
        for uid, t in last.items():
            pass
        for cat, typ, t, hp in out:
            tot += 1
            if cat != 'вне тактики':
                continue
            off += 1
        for uid, t in last.items():
            ks = acts.get((t, uid))
            if not ks:
                continue
            if any(lossmap.ACT.match(k + ', x, 0') for k in ks):
                continue
            o = [c for c in out if c[2] == t and c[0] == 'вне тактики']
            if not o:
                continue
            mis[ks[-1]] += 0
        lostu = {}
        for l in open(f, encoding='utf-8', errors='replace'):
            pass
print('games', games, 'losses', tot, 'off', off)
print('tactics kinds', kinds.most_common())
