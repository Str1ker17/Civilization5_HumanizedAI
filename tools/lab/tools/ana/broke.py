import os, re, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
R = os.path.join(ROOT, 'runs')
for pre in sys.argv[1:]:
    c = collections.Counter()
    for d in sorted(os.listdir(R)):
        m = re.match(r'h8-%s([AB])-\w+-\w+-s\d+$' % pre, d)
        if not m:
            continue
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(R, d, 'run.txt')))
        mm = re.search(r'WAR_STOCK=(\d+)', info.get('options', ''))
        stock = int(mm.group(1)) if mm else 0
        broke = collections.defaultdict(int)
        neg = collections.defaultdict(int)
        players = set()
        for kind, ints, blob in journal.parse(journal.load(os.path.join(R, d, 'journal.hj.gz'))):
            if kind == 10 and ints[2] == 0 and 1 <= ints[1] <= 4 and ints[0] <= 200:
                f = dict(zip(journal.PLAYER_FIELDS, ints[4:]))
                players.add(ints[1])
                if f['gold'] <= 0 and f['gpt'] < 0:
                    broke[ints[1]] += 1
                if f['gpt'] < 0:
                    neg[ints[1]] += 1
        for p in players:
            g = 'stock' if (stock >> p) & 1 else 'hum'
            c[g + ' n'] += 1
            c[g + ' broke players'] += broke[p] > 0
            c[g + ' broke turns'] += broke[p]
            c[g + ' neg gpt turns'] += neg[p]
    print(pre, ' '.join('%s=%s' % (k, c[k]) for k in sorted(c)))
