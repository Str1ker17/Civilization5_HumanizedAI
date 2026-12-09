import csv, sys
A = sys.argv[1]; B = sys.argv[2]
def load(d):
    return {int(r['turn']): r for r in csv.DictReader(open(d + '/players.csv')) if r['player'] == '2'}
a = load(A); b = load(B)
F = ['cities', 'pop', 'production', 'food', 'science', 'gold', 'gpt', 'excess', 'luxuries', 'techs', 'workers', 'military', 'melee', 'ranged', 'siege', 'mounted', 'unit_upkeep']
print('turn  ' + ' '.join('%11s' % f[:11] for f in F))
for t in [int(x) for x in sys.argv[3].split(',')]:
    if t in a and t in b:
        print('%4d  ' % t + ' '.join('%11s' % ('%s/%s' % (a[t][f], b[t][f])) for f in F))
