import os
import collections, glob, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
L = re.compile(r'^(\d+), 1, war, campaign (launched|ended), (.*)$')
T = re.compile(r'at (\d+:\d+)')
sets = sys.argv[1:]
for pre in sets:
    runs = sorted(glob.glob(R + '/h8-%s-*' % pre))
    launched = 0
    ends = collections.Counter()
    repeat = 0
    short_fail = 0
    turns_fail = 0
    for d in runs:
        seen = collections.Counter()
        cur = None
        start = 0
        import os
        if not os.path.exists(d + '/HumanizedWarLog.csv'):
            continue
        for l in open(d + '/HumanizedWarLog.csv', encoding='utf-8', errors='replace'):
            m = L.match(l)
            if not m:
                continue
            t, kind, rest = int(m.group(1)), m.group(2), m.group(3)
            if kind == 'launched':
                launched += 1
                tgt = T.search(rest).group(1)
                if seen[tgt] > 0:
                    repeat += 1
                seen[tgt] += 1
                cur, start = tgt, t
            else:
                why = rest.split(' target')[0].split(',')[0]
                ends[why] += 1
                if why != 'won' and not why.startswith('captured'):
                    turns_fail += t - start
    n = len(runs)
    print('%s %d games: launched %.2f, relaunch on same target %.2f, failed campaign turns %.1f per game' % (pre, n, launched / n, repeat / n, turns_fail / n))
    for k, v in ends.most_common(8):
        print('   ended %-30s %.2f' % (k, v / n))
