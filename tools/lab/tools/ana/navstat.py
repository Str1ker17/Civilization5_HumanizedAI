import os, re, sys, sqlite3, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
db = sqlite3.connect('file:%s?mode=ro' % journal.DEFAULT_DB, uri=True)
domain = {r[0]: r[1] for r in db.execute('select ID, Domain from Units')}
for pre in sys.argv[1:]:
    agg = collections.Counter()
    for d in sorted(os.listdir(RUNS)):
        m = re.match(r'h8-(%s)-(duel[nr])-(\w+)-s(\d+)$' % pre, d)
        if not m or not os.path.exists(os.path.join(RUNS, d, 'journal.hj.gz')):
            continue
        path = os.path.join(RUNS, d)
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(path, 'run.txt')))
        mm = re.search(r'WAR_STOCK=(\d+)', info.get('options', ''))
        stock = int(mm.group(1)) if mm else 0
        grp = lambda p: 'stock' if (stock >> p) & 1 else 'hum'
        agg['games'] += 1
        for kind, ints, blob in journal.parse(journal.load(os.path.join(path, 'journal.hj.gz'))):
            if kind == 10 and ints[2] == 0 and ints[0] in (150, 200) and 0 < ints[1] <= 8:
                f = dict(zip(journal.PLAYER_FIELDS, ints[4:]))
                agg['%s ships T%d' % (grp(ints[1]), ints[0])] += f.get('naval', 0)
                agg['%s players T%d' % (grp(ints[1]), ints[0])] += 1
            elif kind == 12:
                c = dict(zip(journal.COMBAT_FIELDS, ints))
                a = c['attacker']
                if a < 1 or a > 8 or c['flags'] & 14 or domain.get(c['attacker_unit']) != 'DOMAIN_SEA':
                    continue
                g = grp(a)
                agg[g + ' ship attacks'] += 1
                if c['flags'] & 16:
                    agg[g + ' ship city attacks'] += 1
                    if not c['flags'] & 1 and c['defender_final'] >= c['defender_max']:
                        agg[g + ' ship captures'] += 1
        log = os.path.join(path, 'HumanizedWarLog.csv')
        if os.path.exists(log):
            for line in open(log, encoding='utf-8', errors='replace'):
                if 'campaign launched' in line:
                    mm = re.search(r'ships (\d+) sea (\d)', line)
                    if mm:
                        agg['launch with ships'] += int(mm.group(1)) > 0
                        agg['launch sea only'] += int(mm.group(2))
    print(pre, ' | '.join('%s %d' % kv for kv in sorted(agg.items())))
