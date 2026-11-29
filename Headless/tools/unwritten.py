import sys
a = open(sys.argv[1], 'rb').read()
b = open(sys.argv[2], 'rb').read()
base = int(sys.argv[3])
size = int(sys.argv[4])
count = int(sys.argv[5])
fa = int(sys.argv[6], 0) if len(sys.argv) > 6 else 0
fb = int(sys.argv[7], 0) if len(sys.argv) > 7 else 0xff
cnt = {}
for t in range(count):
    o0 = base + t * size
    for k in range(size):
        if a[o0 + k] == fa and b[o0 + k] == fb:
            cnt[k] = cnt.get(k, 0) + 1
groups = []
for k in sorted(cnt):
    if groups and k == groups[-1][1] + 1 and cnt[k] == groups[-1][2]:
        groups[-1][1] = k
    else:
        groups.append([k, k, cnt[k]])
for g in groups:
    print('offset %d-%d (%d bytes) in %d objects' % (g[0], g[1], g[1] - g[0] + 1, g[2]))
