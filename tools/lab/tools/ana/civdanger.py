import os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
agg = {}
def kv(rest):
    return dict(x.split('=', 1) for x in rest.split(' ') if '=' in x)
for pre in sys.argv[1:]:
    for d in sorted(os.listdir(RUNS)):
        m = re.match(r'h8-%s-duelr-(\w+)-s(\d+)$' % pre, d)
        if not m:
            continue
        path = os.path.join(RUNS, d)
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(path, 'run.txt')))
        stock = int(re.search(r'WAR_STOCK=(\d+)', info['options']).group(1))
        last = {}
        for line in open(os.path.join(path, 'HumanizedUnitLog.csv'), encoding='utf-8', errors='replace'):
            f = line.rstrip('\n').split(', ')
            if len(f) < 9:
                continue
            p = int(f[2])
            g = 'stock' if (stock >> p) & 1 else 'hum'
            a = agg.setdefault(g, {})
            k = kv(f[8])
            typ = f[4]
            civ = typ in ('UNIT_SETTLER', 'UNIT_WORKER')
            if f[1] == 'end' and civ:
                a['civ_end'] = a.get('civ_end', 0) + 1
                if int(k['danger']) > 0 and k['city'] == '0':
                    a['civ_end_danger'] = a.get('civ_end_danger', 0) + 1
                if int(k['enemy1']) > 0 and k['city'] == '0':
                    a['civ_end_adj_enemy'] = a.get('civ_end_adj_enemy', 0) + 1
            if f[1] == 'start' and not civ and k.get('combat') == '1':
                a['mil_start'] = a.get('mil_start', 0) + 1
                if int(k['enemy2']) > 0:
                    a['mil_start_enemy2'] = a.get('mil_start_enemy2', 0) + 1
                if k['city'] == '1':
                    a['mil_start_city'] = a.get('mil_start_city', 0) + 1
            if f[1] == 'start' and civ and int(k['enemy2']) > 0:
                a['civ_start_enemy2'] = a.get('civ_start_enemy2', 0) + 1
            last[(p, f[3])] = (f[1] if int(f[0]) < 199 else 'alive', typ, g)
        for (p, uid), (kind, typ, g) in last.items():
            if kind == 'barb' and typ in ('UNIT_SETTLER', 'UNIT_WORKER'):
                agg[g]['lost_' + typ] = agg[g].get('lost_' + typ, 0) + 1
for g in sorted(agg):
    print(g, ' '.join('%s %d' % kv for kv in sorted(agg[g].items())))
