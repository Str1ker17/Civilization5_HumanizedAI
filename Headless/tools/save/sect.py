import sys, os, re
sys.path.insert(0, os.path.dirname(__file__))
import c5s
def secs(line): return [(m.group(1), int(m.group(2))) for m in re.finditer(r'(\w+)=(\d+)', line)]
def get(f, line, name):
    b = c5s.split(f)[2]; pos = 0
    for n, s in secs(line):
        if n == name: return b[pos:pos + s]
        pos += s
def difruns(a, b):
    runs = []; i = 0; m = min(len(a), len(b))
    while i < m:
        if a[i] != b[i]:
            j = i
            while j < m and a[j] != b[j]: j += 1
            runs.append((i, j)); i = j
        else: i += 1
    return runs

def align(a, b, maxins=200000, probe=64):
    ops = []
    i = j = 0
    while i < len(a) and j < len(b):
        if a[i] == b[j]:
            k = 0
            while i + k < len(a) and j + k < len(b) and a[i + k] == b[j + k]:
                k += 1
            i += k; j += k
            continue
        best = None
        for d in range(1, maxins):
            if i + d + probe <= len(a) and a[i + d:i + d + probe] == b[j:j + probe]:
                best = ('insA', d); break
            if j + d + probe <= len(b) and a[i:i + probe] == b[j + d:j + d + probe]:
                best = ('insB', d); break
            if i + d + probe <= len(a) and j + d + probe <= len(b) and a[i + d:i + d + probe] == b[j + d:j + d + probe]:
                best = ('chg', d); break
        if not best:
            ops.append(('rest', i, j, len(a) - i, len(b) - j)); break
        kind, d = best
        ops.append((kind, i, j, d))
        if kind == 'insA': i += d
        elif kind == 'insB': j += d
        else: i += d; j += d
    return ops
