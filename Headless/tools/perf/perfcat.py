import sys, re, collections, bisect
exec(open(__import__('os').path.join(__import__('os').path.dirname(__import__('os').path.abspath(__file__)), 'perfagg.py')).read().split("cnt = collections.Counter()")[0])
def cls(name):
    if name.startswith('??$') or name.startswith('?_') or 'std@@' in name and '@std@@' in name.split('@@')[0]:
        return 'std templates'
    m = re.match(r'\?+\$?[^@]*@([A-Za-z0-9_]+)@@', name)
    if m and m.group(1) not in ('std', 'stdext'):
        return m.group(1)
    m = re.match(r'\?([A-Za-z0-9_]+)@@', name)
    return 'free: ' + m.group(1) if m else name[:40]
total = 0
dll = 0
byc = collections.Counter()
for line in sys.stdin:
    m = re.match(r'\s*([0-9a-f]+)\s+\((.*)\)\s*$', line)
    if not m:
        continue
    total += 1
    ip = int(m.group(1), 16)
    if base <= ip < base + 0x2000000:
        dll += 1
        i = bisect.bisect_right(keys, ip - base) - 1
        byc[cls(syms[i][1]) if i >= 0 else '?'] += 1
print('total', total, 'dll', dll)
for k, v in byc.most_common(45):
    print('%6.2f%% %s' % (100.0 * v / total, k))
