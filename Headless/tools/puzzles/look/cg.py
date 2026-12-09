import re, sys
lines = open(sys.argv[1]).read().split('\n')
addr = []
text = []
for l in lines:
    m = re.match(r'\s+([0-9a-f]+):\s+(.*)', l)
    if m:
        addr.append(int(m.group(1), 16))
        text.append(m.group(2))
idx = {a: i for i, a in enumerate(addr)}


def func(start):
    i = idx[start]
    out = []
    while i < len(addr):
        t = text[i]
        out.append((addr[i], t))
        if t.startswith('int3') and len(out) > 1:
            break
        i += 1
    return out


roots = [int(x, 16) for x in sys.argv[2:]]
seen = set()
todo = list(roots)
ext = set()
fs = []
while todo:
    f = todo.pop()
    if f in seen:
        continue
    seen.add(f)
    for a, t in func(f):
        m = re.match(r'call\s+0x([0-9a-f]+)$', t)
        if m:
            todo.append(int(m.group(1), 16))
        if ('call' in t or 'jmp' in t) and 'ds:' in t:
            ext.add('%x %s' % (a, t))
        if 'fs:' in t:
            fs.append('%x %s' % (a, t))
print('funcs', sorted(hex(x) for x in seen))
print('ext', sorted(ext))
print('fs', fs[:5])
