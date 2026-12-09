import sys, collections, re
for d in sys.argv[1:]:
    sci = collections.defaultdict(lambda: collections.Counter())
    pop = collections.defaultdict(lambda: collections.Counter())
    techs = collections.Counter()
    for l in open(d + '/Logs/HumanizedEconomyLog.csv', encoding='utf-8', errors='replace'):
        p = l.rstrip('\r\n').split(', ')
        if len(p) > 4 and p[2] == 'city':
            m = re.search(r' pop (\d+) .* sci (\d+) ', p[4])
            if m:
                t, pl = int(p[0]), int(p[1])
                sci[t][pl] += int(m.group(2))
                pop[t][pl] += int(m.group(1))
        elif len(p) > 3 and p[2] == 'tech':
            techs[int(p[1])] += 1
    out = []
    for t in (160, 170, 180, 185):
        if t in sci:
            out.append('T%d sci %s pop %s' % (t, ' '.join('%d' % sci[t][pl] for pl in (1, 2, 3)), ' '.join('%d' % pop[t][pl] for pl in (1, 2, 3))))
    print(d, '|', ' | '.join(out), '| techs started', ' '.join('%d' % techs[pl] for pl in (1, 2, 3)))
