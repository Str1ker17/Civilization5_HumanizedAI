import os, sys, re, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
RUNS = os.path.join(ROOT, 'runs')
HP = re.compile(r'heal (\d+) hp (\d+)')
for P in sys.argv[1:]:
    eps = []
    for d in sorted(os.listdir(RUNS)):
        log = os.path.join(RUNS, d, 'HumanizedWarLog.csv')
        if not d.startswith('h8-%s-' % P) or not os.path.exists(log): continue
        cur = {}
        for l in open(log, encoding='utf-8', errors='replace'):
            x = l.split(', ')
            if len(x) < 5: continue
            t, pl, kind = int(x[0]), int(x[1]), x[3]
            if kind == 'campaign siege':
                m = HP.search(l); heal, hp = int(m.group(1)), int(m.group(2))
                if hp <= heal + 3:
                    e = cur.setdefault(pl, {'start': t, 'turns': 0})
                    e['turns'] += 1
            elif kind in ('campaign won', 'campaign ended', 'campaign regroup'):
                if pl in cur:
                    e = cur.pop(pl); e['end'] = kind; e['at'] = t; eps.append(e)
        for pl, e in cur.items():
            e['end'] = 'open at game end'; eps.append(e)
    c = collections.Counter(e['end'] for e in eps)
    won = [e for e in eps if e['end'] == 'campaign won']
    print('%s: %d floor episodes, floor turns %d; outcomes %s; won after floor turns mean %.1f' % (P, len(eps), sum(e['turns'] for e in eps), dict(c), sum(e['turns'] for e in won) / max(1, len(won))))
