import re, sys, math
runs = {}
cur = None
for l in open(sys.argv[1], encoding='utf-8'):
    m = re.match(r'^(hun\w+?)-(\S+) turn', l)
    if m:
        cur = (m.group(1), m.group(2))
        continue
    if cur and l.strip().startswith('p1 '):
        g = re.search(r'cities\s+(\d+) \+(\d+) -(\d+) cap \+(\d+) -(\d+)', l)
        s = re.search(r'sci (\d+)/(\d+)/(\d+)', l) or re.search(r'(0)()()', '0')
        lost = re.search(r'lost\s+(\d+)', l)
        runs.setdefault(cur[0], {})[cur[1]] = dict(cities=int(g.group(1)), won=int(g.group(2)), cap=int(g.group(4)), lostc=int(g.group(3)), s100=int(s.group(1) or 0), s150=int(s.group(2) or 0), s200=int(s.group(3) or 0), lost=int(lost.group(1)))
        cur = None
base = sys.argv[2]
for other in sys.argv[3:]:
    ks = sorted(set(runs[base]) & set(runs[other]))
    print('%s vs %s, %d pairs' % (base, other, len(ks)))
    for f in ('won', 'cap', 'lostc', 'cities', 'lost', 's100', 's150', 's200'):
        d = [runs[other][k][f] - runs[base][k][f] for k in ks]
        m = sum(d) / len(d)
        sd = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1))
        print('  %-7s %7.2f %7.2f %+6.2f ± %.2f' % (f, sum(runs[base][k][f] for k in ks) / len(ks), sum(runs[other][k][f] for k in ks) / len(ks), m, sd / math.sqrt(len(d))))
