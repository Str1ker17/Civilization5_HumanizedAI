import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
HN = {'england-1': 'Англия', 'egypt-1': 'Египет', 'germany-1': 'Германия', 'babylon-1': 'Вавилон', 'assyria-2': 'Ассирия', 'france-2': 'Франция', 'persia-1': 'Персия'}
for g, hn in HN.items():
    rows = lib.expend(g)
    civs = collections.defaultdict(lambda: collections.Counter())
    hl = []
    for r in rows:
        c = r['Civ Name']
        plot = int(r['Cost of Plot:'] or 0); item = r['City Bought:']; spent = int(r['City Spent:'] or 0)
        gift = int(r['Gold Gift Amount:'] or 0); up = int(r['Spent on Upgrade:'] or 0); ra = int(r['Research Agreement Cost:'] or 0)
        civs[c]['plot'] += plot; civs[c]['item'] += spent; civs[c]['gift'] += gift; civs[c]['upgrade'] += up; civs[c]['ra'] += ra
        civs[c]['n'] += 1
        if c == hn:
            what = []
            if plot: what.append('plot %d' % plot)
            if spent: what.append('%s %d' % (item, spent))
            if gift: what.append('CS gift %s %d' % (r['City State Gold Gifted:'], gift))
            if up: what.append('upgrade %s %d' % (r['Unit Upgrade:'], up))
            if ra: what.append('RA %d' % ra)
            hl.append('T%s:%s' % (r['Turn'], '+'.join(what)))
    print('=' * 10, g)
    for c, v in civs.items(): print('   %-10s %s' % (c, dict(v)))
    print('   human: ' + ' | '.join(hl))
