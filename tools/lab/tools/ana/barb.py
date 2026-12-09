import os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
TURNS = (30, 60, 100, 150, 200)
KEYS = ['cities', 'pop', 'workers', 'military', 'science', 'gpt', 'unit_upkeep', 'techs', 'production']
prefixes = sys.argv[1:]
agg = {}
for pre in prefixes:
    for d in sorted(os.listdir(RUNS)):
        m = re.match(r'h8-%s-duelr-(\w+)-s(\d+)$' % pre, d)
        if not m:
            continue
        path = os.path.join(RUNS, d)
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(path, 'run.txt')))
        mm = re.search(r'WAR_STOCK=(\d+)', info.get('options', ''))
        stock = int(mm.group(1)) if mm else 0
        recs = journal.parse(journal.load(os.path.join(path, 'journal.hj.gz')))
        barb_kills = {}
        barb_lost = {}
        for kind, ints, blob in recs:
            if kind == 10 and ints[2] == 0 and ints[0] in TURNS:
                f = dict(zip(journal.PLAYER_FIELDS, ints[4:]))
                if f.get('human') or ints[1] > 8:
                    continue
                g = 'stock' if (stock >> ints[1]) & 1 else 'hum'
                a = agg.setdefault((g, ints[0]), {'n': 0})
                a['n'] += 1
                for k in KEYS:
                    a[k] = a.get(k, 0) + f.get(k, 0)
            elif kind == 12:
                c = dict(zip(journal.COMBAT_FIELDS, ints))
                if c['flags'] & 14:
                    continue
                for side, other in (('attacker', 'defender'), ('defender', 'attacker')):
                    p = c[side]
                    if p < 0 or p > 8 or c[other] != 63:
                        continue
                    g = 'stock' if (stock >> p) & 1 else 'hum'
                    t = 0 if c['turn'] <= 60 else (1 if c['turn'] <= 120 else 2)
                    a = agg.setdefault((g, 'barb', t), {'att': 0, 'def': 0, 'kills': 0, 'lost': 0, 'dealt': 0, 'taken': 0})
                    a['att' if side == 'attacker' else 'def'] += 1
                    o_final, o_max = c[other + '_final'], c[other + '_max']
                    s_final, s_max = c[side + '_final'], c[side + '_max']
                    if o_final >= o_max and not c['flags'] & 16:
                        a['kills'] += 1
                    if s_final >= s_max and not c['flags'] & 32 and not (c['flags'] & 1 and side == 'attacker'):
                        a['lost'] += 1
for g in ('hum', 'stock'):
    for t in TURNS:
        a = agg.get((g, t))
        if a:
            print('%-5s T%-3d n %2d ' % (g, t, a['n']) + ' '.join('%s %.1f' % (k, a[k] / a['n']) for k in KEYS))
for g in ('hum', 'stock'):
    for t in range(3):
        a = agg.get((g, 'barb', t))
        if a:
            print('%-5s barb %s ' % (g, ['<=60', '61-120', '121-200'][t]) + ' '.join('%s %d' % kv for kv in a.items()))
