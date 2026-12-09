import os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
for pre in sys.argv[1:]:
    caps = lost = 0
    delays = []
    for d in sorted(os.listdir(RUNS)):
        if not re.match(r'h8-(%s)-duel[nr]-\w+-s\d+$' % pre, d) or not os.path.exists(os.path.join(RUNS, d, 'journal.hj.gz')):
            continue
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(RUNS, d, 'run.txt')))
        stock = int(re.search(r'WAR_STOCK=(\d+)', info['options']).group(1))
        events = []
        for kind, ints, blob in journal.parse(journal.load(os.path.join(RUNS, d, 'journal.hj.gz'))):
            if kind == 12:
                c = dict(zip(journal.COMBAT_FIELDS, ints))
                if c['flags'] & 16 and not c['flags'] & 1 and c['defender_final'] >= c['defender_max'] and 0 < c['attacker'] <= 8:
                    events.append((c['turn'], c['plot'], c['attacker']))
        for i, (t, plot, a) in enumerate(events):
            if (stock >> a) & 1:
                continue
            caps += 1
            back = [t2 for t2, p2, a2 in events[i + 1:] if p2 == plot and a2 != a]
            if back:
                lost += 1
                delays.append(back[0] - t)
    print(pre, 'hum captures', caps, 'lost again', lost, 'after turns', sorted(delays))
