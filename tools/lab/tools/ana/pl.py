import csv,sys
rows=list(csv.DictReader(open(sys.argv[1])))
turns=[int(t) for t in sys.argv[2].split(',')]
cols=sys.argv[3].split(',')
by={}
for r in rows: by[(int(r['turn']),int(r['player']))]=r
pl=sorted(set(int(r['player']) for r in rows if int(r['player'])<8))
print('turn pl hum '+' '.join(cols))
for t in turns:
  for p in pl:
    r=by.get((t,p))
    if r: print(t,p,r['human'],' '.join(r[c] for c in cols))
