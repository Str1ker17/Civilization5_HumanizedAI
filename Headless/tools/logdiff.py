import sys,os,re
A,B=sys.argv[1],sys.argv[2]
maxturn=int(sys.argv[3]) if len(sys.argv)>3 else 9999
names=sys.argv[4].split(',') if len(sys.argv)>4 else sorted(set(os.listdir(A))&set(os.listdir(B)))
strip=lambda l: re.sub(r'^\[\d+\.\d+\] ','',l.rstrip('\r\n'))
def turn(l):
    m=re.match(r'^(\d{3}),',l)
    if m: return int(m.group(1))
    p=l.split(',')
    if len(p)>2 and p[2].strip().isdigit(): return int(p[2])
    return -1
for f in names:
    pa,pb=os.path.join(A,f),os.path.join(B,f)
    if not (os.path.isfile(pa) and os.path.isfile(pb)) or not f.endswith('.csv'): continue
    a=[strip(x) for x in open(pa,encoding='utf-8',errors='replace') if strip(x)]
    b=[strip(x) for x in open(pb,encoding='utf-8',errors='replace') if strip(x)]
    a=[x for x in a if turn(x)<=maxturn]; b=[x for x in b if turn(x)<=maxturn]
    d=next((i for i in range(min(len(a),len(b))) if a[i]!=b[i]),None)
    if d is None and len(a)==len(b): print('%-34s same (%d lines)'%(f,len(a)))
    elif d is None: print('%-34s prefix same, len %d vs %d'%(f,len(a),len(b)))
    else: print('%-34s diff at %d: A[%s] B[%s]'%(f,d,a[d][:80],b[d][:80]))
