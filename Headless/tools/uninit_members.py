import re, sys
hdr, src, cls = sys.argv[1], sys.argv[2], sys.argv[3]
funcs = sys.argv[4].split(',')
h = open(hdr, encoding='latin-1').read()
cpp = open(src, encoding='latin-1').read()
m = re.search(r'\bclass\s+' + cls + r'\b[^;{]*\{', h)
depth = 1
i = m.end()
j = i
while depth:
    if h[j] == '{':
        depth += 1
    elif h[j] == '}':
        depth -= 1
    j += 1
body = re.sub(r'//[^\n]*', '', h[i:j])
body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
decl = []
for st in body.split(';'):
    st = st.strip()
    if '(' in st or 'static' in st.split() or st.startswith('typedef') or st.startswith('friend'):
        continue
    mm = re.search(r'(m_\w+)\s*(\[[^\]]*\])*\s*$', st)
    if mm:
        decl.append(mm.group(1))


def fbody(name):
    k = cpp.find(name)
    if k < 0:
        return ''
    k = cpp.index('{', k)
    d = 0
    for e in range(k, len(cpp)):
        if cpp[e] == '{':
            d += 1
        elif cpp[e] == '}':
            d -= 1
            if d == 0:
                return cpp[k:e]
    return ''


text = ''.join(fbody(f) for f in funcs)
missing = [x for x in dict.fromkeys(decl) if not re.search(r'\b' + x + r'\b', text)]
print(cls, len(decl), 'members; not set in', funcs, ':', missing)
