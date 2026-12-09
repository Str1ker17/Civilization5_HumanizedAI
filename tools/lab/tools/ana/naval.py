import os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
agg = {}
for pre in sys.argv[1:]:
    for d in sorted(os.listdir(RUNS)):
        m = re.match(r'h8-(%s)-(duel[nr])-(\w+)-s(\d+)$' % pre, d)
        if not m:
            continue
        path = os.path.join(RUNS, d)
        if not os.path.exists(os.path.join(path, 'journal.hj.gz')):
            continue
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(path, 'run.txt')))
        mm = re.search(r'WAR_STOCK=(\d+)', info.get('options', ''))
        stock = int(mm.group(1)) if mm else 0
        naval_att = {}
        for kind, ints, blob in journal.parse(journal.load(os.path.join(path, 'journal.hj.gz'))):
            if kind == 10 and ints[2] == 0 and ints[0] in (100, 150, 200) and 0 < ints[1] <= 8:
                f = dict(zip(journal.PLAYER_FIELDS, ints[4:]))
                g = ('stock' if (stock >> ints[1]) & 1 else 'hum', m.group(3), ints[0])
                a = agg.setdefault(g, [0, 0])
                a[0] += 1
                a[1] += f.get('naval', 0)
for k in sorted(agg):
    print(k, 'players %d naval avg %.2f' % (agg[k][0], agg[k][1] / agg[k][0]))
