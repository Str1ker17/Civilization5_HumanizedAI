import os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.path.join(ROOT, 'runs')
tot_on = tot_off = 0
for d in sorted(x for x in os.listdir(RUNS) if x.startswith('h8-%s-' % sys.argv[1])):
    targets = []
    for line in open(os.path.join(RUNS, d, 'HumanizedWarLog.csv'), encoding='utf-8', errors='replace'):
        f = [x.strip() for x in line.split(',')]
        if len(f) > 4 and f[1] == '1' and f[3] in ('campaign launched', 'campaign retarget'):
            m = re.search(r' at (\d+):(\d+)', f[4])
            if m:
                targets.append((int(f[0]), (int(m.group(1)), int(m.group(2)))))
        if len(f) > 4 and f[1] == '1' and f[3] in ('campaign ended', 'campaign won'):
            targets.append((int(f[0]), None))
    cities = {}
    hits = {}
    for kind, ints, blob in journal.parse(journal.load(os.path.join(RUNS, d, 'journal.hj.gz'))):
        if kind == 10 and ints[2] == 1:
            c = dict(zip(journal.CITY_FIELDS, ints[4:]))
            cities[(ints[1], c['city'])] = (c['x'], c['y'])
        elif kind == 12:
            c = dict(zip(journal.COMBAT_FIELDS, ints))
            if c['attacker'] == 1 and c['flags'] & 16:
                xy = cities.get((c['defender'], c['defender_id']))
                cur = None
                for t, tg in targets:
                    if t <= c['turn']:
                        cur = tg
                if cur is None:
                    continue
                k = 'on' if xy == cur else 'off'
                hits[k] = hits.get(k, 0) + 1
    tot_on += hits.get('on', 0); tot_off += hits.get('off', 0)
    print(d[3:], 'strikes on target', hits.get('on', 0), 'off target', hits.get('off', 0))
print('total on', tot_on, 'off', tot_off)
