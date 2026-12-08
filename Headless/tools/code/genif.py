#!/usr/bin/env python3
import re
import sys

SAL = re.compile(r'\b(_In_z_|_In_opt_z_|_In_opt_|_In_|_Out_|_Inout_|_Ret_maybenull_|__checkReturn|DECLSPEC_DEPRECATED|_Check_return_)\b')
SALCAP = re.compile(r'\b_\w*?_cap_(?:c_)?\([^)]*\)')


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text


def class_body(text, name):
    m = re.search(r'\bclass\s+' + re.escape(name) + r'\b[^;{]*\{', text)
    if not m:
        raise SystemExit('class not found: ' + name)
    i = m.end()
    depth = 1
    j = i
    while depth:
        if text[j] == '{':
            depth += 1
        elif text[j] == '}':
            depth -= 1
        j += 1
    return text[i:j - 1]


def statements(body):
    out = []
    depth = 0
    cur = ''
    for ch in body:
        if ch == '{':
            depth += 1
        elif ch == '}':
            depth -= 1
            if depth == 0:
                cur = ''
                continue
        if depth:
            continue
        if ch == ';':
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    return out


def split_params(s):
    parts = []
    depth = 0
    cur = ''
    for ch in s:
        if ch in '<(':
            depth += 1
        elif ch in '>)':
            depth -= 1
        if ch == ',' and depth == 0:
            parts.append(cur.strip())
            cur = ''
        else:
            cur += ch
    if cur.strip():
        parts.append(cur.strip())
    return parts


TYPEWORDS = {'int', 'uint', 'bool', 'float', 'char', 'short', 'long', 'unsigned', 'const', 'void', 'double', 'int32'}


def parse_param(p, idx):
    p = SALCAP.sub(' ', p)
    p = SAL.sub(' ', p)
    p = re.sub(r'\s+', ' ', p).strip()
    if '=' in p:
        p = p[:p.index('=')].strip()
    arr = False
    if p.endswith('[]'):
        arr = True
        p = p[:-2].strip()
    m = re.match(r'^(.*?)([A-Za-z_]\w*)$', p)
    if m and m.group(1).strip() and m.group(2) not in TYPEWORDS and not m.group(1).strip().endswith('::'):
        typ, name = m.group(1).strip(), m.group(2)
    else:
        typ, name = p, 'a%d' % idx
    if arr:
        typ += '*'
    return typ, name


def parse_method(st):
    if 'virtual' not in st or not re.search(r'=\s*0\s*$', st):
        return None
    st = re.sub(r'=\s*0\s*$', '', st).strip()
    st = SAL.sub(' ', st)
    st = st.replace('virtual', ' ')
    st = re.sub(r'\s+', ' ', st).strip()
    m = re.match(r'^(.*?)\b([A-Za-z_]\w*)\s*\((.*)\)\s*(const)?$', st)
    if not m:
        raise SystemExit('cannot parse: ' + st)
    ret, name, params, const = m.group(1).strip(), m.group(2), m.group(3).strip(), bool(m.group(4))
    cc = ''
    if ret.endswith('DLLCALL'):
        cc = 'DLLCALL'
        ret = ret[:-len('DLLCALL')].strip()
    plist = []
    if params and params != 'void':
        plist = [parse_param(p, i) for i, p in enumerate(split_params(params))]
    return dict(ret=ret, cc=cc, name=name, params=plist, const=const)


def methods(header, classes):
    text = strip_comments(open(header, encoding='latin-1').read())
    out = []
    for c in classes:
        for st in statements(class_body(text, c)):
            st = re.sub(r'^\s*(public|protected|private)\s*:', '', st).strip()
            m = parse_method(st)
            if m:
                m['cls'] = c
                out.append(m)
    return out


INTLIKE = re.compile(r'^(const )?(int|uint|unsigned int|unsigned|short|bool|int32|unsigned char|char|[A-Z]\w*Types|SlotStatus|SlotClaim|GameMode|EAchievement|ESteamStat|TradeConnectionType|WonderCommandType|NotificationTypes|InterfaceDirtyBits|CameraLookAtTypes|CityUpdateTypes|EndTurnBlockingTypes|CvDLLInterfaceIFaceBase::TURN_STATUS_TYPE)$')


def fmt_arg(typ, name):
    t = typ.strip()
    if INTLIKE.match(t) and t not in ('char', 'const char'):
        return '%d', '(int)' + name
    if t in ('float', 'const float'):
        return '%g', '(double)' + name
    if re.match(r'^(const )?char ?\*$', t) or t in ('LPCTSTR', 'LPCSTR'):
        return '%s', '(%s ? %s : "(null)")' % (name, name)
    if re.match(r'^(const )?CvString ?&$', t) or t == 'CvString':
        return '%s', name + '.c_str()'
    return '?', None


def sig(m, cls_prefix=''):
    params = ', '.join('%s %s' % (t, n) for t, n in m['params'])
    cc = (m['cc'] + ' ') if m['cc'] else ''
    return '%s %s%s%s(%s)%s' % (m['ret'], cc, cls_prefix, m['name'], params, ' const' if m['const'] else '')


def trace_call(m, label, ret_var=None):
    fmts = []
    args = []
    for t, n in m['params']:
        f, a = fmt_arg(t, n)
        fmts.append(f)
        if a:
            args.append(a)
    rf = None
    if ret_var:
        rf, ra = fmt_arg(m['ret'], ret_var)
        if ra:
            args.append(ra)
    fmt = '(' + ','.join(fmts) + ')'
    if ret_var and rf and rf != '?':
        fmt += ' -> ' + rf
    a = ''.join(', ' + x for x in args)
    return 'HTraceF("%s::%s", "%s"%s);' % (label, m['name'], fmt.replace('"', '\\"'), a)


def gen_proxy(header, classes, name, label, special):
    ms = methods(header, classes)
    top = classes[-1]
    o = []
    o.append('class %s : public %s' % (name, top))
    o.append('{')
    o.append('public:')
    o.append('\t%s* m_p;' % top)
    o.append('\t%s(%s* p) : m_p(p) {}' % (name, top))
    if 'QueryInterface' not in special:
        o.append('\tvoid* DLLCALL QueryInterface(GUID g) { void* r = m_p->QueryInterface(g); HTraceF("%s::QueryInterface", "() -> %%d", r ? 1 : 0); return r ? (void*)this : NULL; }' % label)
    o.append('protected:')
    o.append('\tvoid DLLCALL Destroy() { HTraceF("%s::Destroy", "()"); delete m_p; m_p = NULL; }' % label)
    o.append('public:')
    for m in ms:
        if m['name'] in special:
            o.append('\t' + special[m['name']])
            continue
        args = ', '.join(n for t, n in m['params'])
        body = []
        rt = m['ret']
        if rt == 'void':
            body.append('m_p->%s(%s);' % (m['name'], args))
            body.append(trace_call(m, label))
        else:
            body.append('%s r = m_p->%s(%s);' % (rt if rt.endswith('&') or rt.endswith('*') else re.sub(r'^const ', '', rt), m['name'], args))
            body.append(trace_call(m, label, 'r'))
            body.append('return r;')
        o.append('\t%s { %s }' % (sig(m), ' '.join(body)))
    o.append('};')
    return '\n'.join(o)


def default_return(rt):
    t = rt.strip()
    if t == 'void':
        return None
    if t.endswith('*'):
        return 'NULL'
    if t.endswith('&'):
        base = t[:-1].replace('const ', '').strip()
        return '*(new %s())' % base
    if t in ('bool', 'const bool'):
        return 'false'
    if t in ('float', 'const float'):
        return '0.0f'
    if re.match(r'^(const )?(int|uint|unsigned int|unsigned|short|int32|long)$', t):
        return '0'
    if re.match(r'^(const )?[A-Z]\w*$', t) and INTLIKE.match(t):
        return '(%s)-1' % t.replace('const ', '')
    return '%s()' % t.replace('const ', '')


def gen_stub(header, classes, name, label, skip):
    ms = methods(header, classes)
    top = classes[-1]
    o = []
    o.append('class %s : public %s' % (name, top))
    o.append('{')
    o.append('public:')
    for m in ms:
        if m['name'] in skip:
            continue
        r = default_return(m['ret'])
        body = 'HStub("%s::%s");' % (label, m['name'])
        if r is not None:
            body += ' return %s;' % r
        o.append('\t%s { %s }' % (sig(m), body))
    o.append('};')
    return '\n'.join(o)


def list_methods(header, classes):
    for m in methods(header, classes):
        print('%-22s %s' % (m['cls'], sig(m)))


if __name__ == '__main__':
    mode = sys.argv[1]
    header = sys.argv[2]
    classes = sys.argv[3].split(',')
    if mode == 'list':
        list_methods(header, classes)
    elif mode == 'stub':
        print(gen_stub(header, classes, sys.argv[4], sys.argv[5], set(sys.argv[6].split(',')) if len(sys.argv) > 6 else set()))
