import hashlib
import json
import os
import re
import struct
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import dxbc

APITRACE = os.environ.get('APITRACE', os.path.expanduser('~/tmp/claude/civ5/dl/apitrace-linux/apitrace-14.0-Linux/bin/apitrace'))
EXE = os.environ.get('CIV5_EXE', os.path.expanduser("~/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V/CivilizationV_DX11.exe"))
STAGES = ('VS', 'HS', 'DS', 'GS', 'PS', 'CS')
HEAD = re.compile(r'^(\d+) (?:(\w+)::)?(\w+)\((.*)$')


def value(s, i):
    if s.startswith('&', i):
        i += 1
    if i < len(s) and s[i] in '{"':
        if s[i] == '"':
            j = i + 1
            while j < len(s) and s[j] != '"':
                j += 2 if s[j] == '\\' else 1
            return s[i:j + 1]
        d = 0
        for j in range(i, len(s)):
            if s[j] == '{':
                d += 1
            elif s[j] == '}':
                d -= 1
                if d == 0:
                    return s[i:j + 1]
        return s[i:]
    j = i
    d = 0
    while j < len(s):
        c = s[j]
        if c in '({':
            d += 1
        elif c in ')}':
            if d == 0:
                break
            d -= 1
        elif c == ',' and d == 0:
            break
        j += 1
    return s[i:j]


def arg(s, name):
    m = re.search(r'(?:^|[ ({])' + name + r' = ', s)
    if not m:
        return None
    return value(s, m.end())


def ptr(v):
    if v is None:
        return None
    v = v.lstrip('&')
    return None if v in ('NULL', '0x0') else v


def arr(v):
    if v is None or v == 'NULL':
        return []
    v = v.lstrip('&')
    if v.startswith('{'):
        return [x.strip() for x in split_top(v[1:-1])]
    return [v]


def split_top(s):
    out, d, cur = [], 0, ''
    for c in s:
        if c in '({':
            d += 1
        elif c in ')}':
            d -= 1
        if c == ',' and d == 0:
            out.append(cur)
            cur = ''
        else:
            cur += c
    if cur.strip():
        out.append(cur)
    return out


def num(v, default=0):
    try:
        return int(v, 0)
    except (TypeError, ValueError):
        return default


def new_state():
    return {'sh': {}, 'cb': {k: {} for k in STAGES}, 'srv': {k: {} for k in STAGES}, 'smp': {k: {} for k in STAGES},
            'vb': {}, 'ib': None, 'il': None, 'topo': None, 'rtv': [], 'dsv': None, 'blend': None, 'dss': None, 'rs': None, 'vp': None}


def snap(st):
    return {'sh': dict(st['sh']), 'cb': {k: dict(v) for k, v in st['cb'].items() if v},
            'srv': {k: dict(v) for k, v in st['srv'].items() if v}, 'smp': {k: dict(v) for k, v in st['smp'].items() if v},
            'vb': dict(st['vb']), 'ib': st['ib'], 'il': st['il'], 'topo': st['topo'], 'rtv': list(st['rtv']), 'dsv': st['dsv'],
            'blend': st['blend'], 'dss': st['dss'], 'rs': st['rs'], 'vp': st['vp']}


class Trace:
    def __init__(self):
        self.objs = {}
        self.views = {}
        self.writes = {}
        self.maps = {}
        self.ctx = {}
        self.deferred = set()
        self.lastw = {}
        self.pending = {}
        self.lists = {}
        self.frame = []
        self.frames = 0
        self.last = None

    def st(self, c):
        if c not in self.ctx:
            self.ctx[c] = new_state()
        return self.ctx[c]

    def emit(self, c, ev):
        if c not in self.deferred:
            self.frame.append(ev)
        else:
            self.pending.setdefault(c, []).append(ev)

    def write(self, res, call, c, kind, n, off=0, sub=0):
        self.writes.setdefault(res, []).append((call, c, kind, n, off, sub))
        self.lastw.setdefault(res, {})[c] = call

    def version(self, res, call, c):
        vs = [v for k, v in self.lastw.get(res, {}).items() if v < call and (k == c or k not in self.deferred)]
        return max(vs) if vs else None

    def line(self, n, iface, meth, rest):
        this = ptr(arg(rest, 'this'))
        if meth.startswith('Create') and iface and iface.startswith('ID3D11Device'):
            out = re.search(r'pp\w+ = &(0x[0-9a-f]+)\)', rest) or re.search(r'pp\w+ = &(0x[0-9a-f]+)', rest)
            if not out:
                return
            o = out.group(1)
            rec = {'call': n, 'type': meth[6:]}
            desc = arg(rest, 'pDesc')
            if desc:
                rec['desc'] = desc
            if meth.endswith('View'):
                rec['res'] = ptr(arg(rest, 'pResource'))
                self.views[o] = rec
            elif meth == 'CreateDeferredContext':
                self.ctx[o] = new_state()
                self.deferred.add(o)
            elif meth.endswith('Shader'):
                rec['len'] = num(arg(rest, 'BytecodeLength'))
            elif meth == 'CreateInputLayout':
                rec['desc'] = arg(rest, 'pInputElementDescs')
            init = arg(rest, 'pInitialData')
            if init and init != 'NULL':
                self.write(o, n, None, 'init', 0)
            self.objs[o] = rec
            return
        if iface and iface.startswith('ID3D11DeviceContext'):
            st = self.st(this)
            if meth.endswith('SetShader') and meth[:2] in STAGES:
                st['sh'][meth[:2]] = ptr(re.search(r'p\w*Shader = (\w+)', rest).group(1))
            elif meth.endswith(('SetConstantBuffers', 'SetShaderResources', 'SetSamplers')) and meth[:2] in STAGES:
                key = 'cb' if 'Constant' in meth else 'srv' if 'Resources' in meth else 'smp'
                vals = arr(arg(rest, 'ppConstantBuffers' if key == 'cb' else 'ppShaderResourceViews' if key == 'srv' else 'ppSamplers'))
                s0 = num(arg(rest, 'StartSlot'))
                for i, v in enumerate(vals):
                    if ptr(v):
                        st[key][meth[:2]][s0 + i] = ptr(v)
                    else:
                        st[key][meth[:2]].pop(s0 + i, None)
            elif meth == 'IASetVertexBuffers':
                s0 = num(arg(rest, 'StartSlot'))
                bs, ss, os_ = arr(arg(rest, 'ppVertexBuffers')), arr(arg(rest, 'pStrides')), arr(arg(rest, 'pOffsets'))
                for i, b in enumerate(bs):
                    st['vb'][s0 + i] = (ptr(b), num(ss[i]) if i < len(ss) else 0, num(os_[i]) if i < len(os_) else 0)
            elif meth == 'IASetIndexBuffer':
                st['ib'] = (ptr(arg(rest, 'pIndexBuffer')), arg(rest, 'Format'), num(arg(rest, 'Offset')))
            elif meth == 'IASetInputLayout':
                st['il'] = ptr(arg(rest, 'pInputLayout'))
            elif meth == 'IASetPrimitiveTopology':
                st['topo'] = arg(rest, 'Topology')
            elif meth.startswith('OMSetRenderTargets'):
                st['rtv'] = [ptr(v) for v in arr(arg(rest, 'ppRenderTargetViews'))]
                st['dsv'] = ptr(arg(rest, 'pDepthStencilView'))
            elif meth == 'OMSetBlendState':
                st['blend'] = ptr(arg(rest, 'pBlendState'))
            elif meth == 'OMSetDepthStencilState':
                st['dss'] = ptr(arg(rest, 'pDepthStencilState'))
            elif meth == 'RSSetState':
                st['rs'] = ptr(arg(rest, 'pRasterizerState'))
            elif meth == 'RSSetViewports':
                st['vp'] = arg(rest, 'pViewports')
            elif meth == 'ClearState':
                self.ctx[this] = new_state()
            elif meth.startswith('Draw') or meth.startswith('Dispatch'):
                ev = {'call': n, 'ctx': this, 'op': meth, 'args': rest.rsplit(')', 1)[0], 'st': snap(st)}
                ev['cbv'] = {}
                for stg, slots in st['cb'].items():
                    for sl, b in slots.items():
                        ev['cbv']['%s%d' % (stg, sl)] = self.version(b, n, this)
                self.emit(this, ev)
            elif meth.startswith('Clear') or meth.startswith('Copy') or meth == 'GenerateMips' or meth == 'ResolveSubresource':
                self.emit(this, {'call': n, 'ctx': this, 'op': meth, 'args': rest.rsplit(')', 1)[0]})
            elif meth == 'Map':
                pd = re.search(r'pData = (0x[0-9a-f]+)', rest)
                if pd:
                    self.maps[pd.group(1)] = (ptr(arg(rest, 'pResource')), this, num(arg(rest, 'Subresource')))
            elif meth == 'UpdateSubresource':
                self.write(ptr(arg(rest, 'pDstResource')), n, this, 'update', 0, 0, num(arg(rest, 'DstSubresource')))
            elif meth == 'FinishCommandList':
                cl = re.search(r'ppCommandList = &(0x[0-9a-f]+)', rest).group(1)
                self.lists[cl] = self.pending.pop(this, [])
                if arg(rest, 'RestoreDeferredContextState') in ('FALSE', '0'):
                    self.ctx[this] = new_state()
            elif meth == 'ExecuteCommandList':
                self.frame.extend(self.lists.pop(ptr(arg(rest, 'pCommandList')), []))
                if arg(rest, 'RestoreContextState') in ('FALSE', '0'):
                    self.ctx[this] = new_state()
            return
        if meth == 'memcpy':
            dest = arg(rest, 'dest')
            m = self.maps.get(dest)
            if m:
                self.write(m[0], n, m[1], 'map', num(arg(rest, 'n')), 0, m[2])
            return
        if meth == 'Present' and iface and iface.startswith('IDXGISwapChain'):
            self.frames += 1
            if any(e['op'].startswith('Draw') for e in self.frame):
                self.last = {'present': n, 'index': self.frames, 'events': self.frame}
            self.frame = []


def scan(trace):
    t = Trace()
    p = subprocess.Popen([APITRACE, 'dump', '--color=never', '--multiline=no', trace], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                         text=True, errors='replace', bufsize=1 << 20)
    k = 0
    for line in p.stdout:
        m = HEAD.match(line)
        if not m:
            continue
        t.line(int(m.group(1)), m.group(2), m.group(3), m.group(4).rstrip('\n'))
        k += 1
        if k % 2000000 == 0:
            print('calls', k, 'frames', t.frames, file=sys.stderr, flush=True)
    p.wait()
    return t


def blobs(trace, calls, out):
    os.makedirs(out, exist_ok=True)
    todo = sorted(c for c in calls if not os.path.exists(os.path.join(out, 'blob_call%d.bin' % c)))
    for i in range(0, len(todo), 3000):
        part = ','.join(str(c) for c in todo[i:i + 3000])
        subprocess.run([APITRACE, 'dump', '--blobs', '--color=never', '--calls=' + part, os.path.abspath(trace)], cwd=out,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)


def exe_index():
    data = open(EXE, 'rb').read()
    return {hashlib.sha1(b).hexdigest(): o for o, b in dxbc.blobs(data)}


def fmt_cb(data):
    fl = struct.unpack('<%df' % (len(data) // 4), data[:len(data) // 4 * 4])
    rows = []
    for i in range(0, len(fl), 4):
        rows.append('[%d] ' % (i // 4) + ' '.join('%.6g' % x for x in fl[i:i + 4]))
    return rows


def short_desc(rec):
    d = rec.get('desc') or ''
    w = re.search(r'Width = (\d+)', d)
    h = re.search(r'Height = (\d+)', d)
    f = re.search(r'Format = DXGI_FORMAT_(\w+)', d)
    b = re.search(r'ByteWidth = (\d+)', d)
    if b:
        return 'buf%s' % b.group(1)
    z = re.search(r'Depth = (\d+)', d)
    return '%sx%s%s %s' % (w.group(1) if w else '?', h.group(1) if h else '?', 'x' + z.group(1) if z else '', f.group(1) if f else '?')


FOURCC = {'BC1': b'DXT1', 'BC2': b'DXT3', 'BC3': b'DXT5'}


def tex_png(rec, data, path):
    from PIL import Image
    import io
    d = rec.get('desc') or ''
    w = int(re.search(r'Width = (\d+)', d).group(1))
    h = int(re.search(r'Height = (\d+)', d).group(1))
    f = re.search(r'Format = DXGI_FORMAT_(\w+)', d).group(1)
    k = f.split('_')[0]
    if k in FOURCC:
        hdr = struct.pack('<4sIIIIIII44sII4sI16sI16x', b'DDS ', 124, 0x1007, h, w, 0, 0, 1, b'', 32, 4, FOURCC[k], 0, b'', 0x1000)
        Image.open(io.BytesIO(hdr + data)).save(path)
        return True
    if k in ('R8G8B8A8', 'B8G8R8A8') and len(data) >= w * h * 4:
        im = Image.frombytes('RGBA', (w, h), data[:w * h * 4], 'raw', 'RGBA' if k == 'R8G8B8A8' else 'BGRA')
        im.save(path)
        return True
    if k in ('R8', 'A8') and len(data) >= w * h:
        Image.frombytes('L', (w, h), data[:w * h]).save(path)
        return True
    return False


def blob_file(out, call, sub):
    return os.path.join(out, 'blob_call%d%s.bin' % (call, '_%d' % sub if sub else ''))


def lut_png(rec, data, path):
    from PIL import Image
    d = rec.get('desc') or ''
    w, h, z = (int(re.search(k + r' = (\d+)', d).group(1)) for k in ('Width', 'Height', 'Depth'))
    if 'R8G8B8A8' not in d and 'B8G8R8A8' not in d or len(data) < w * h * z * 4:
        return False
    im = Image.new('RGBA', (w * z, h))
    for k in range(z):
        sl = Image.frombytes('RGBA', (w, h), data[k * w * h * 4:(k + 1) * w * h * 4], 'raw', 'BGRA' if 'B8G8R8A8' in d else 'RGBA')
        im.paste(sl, (k * w, 0))
    im.save(path)
    return True


def textures(t, trace, rows, out):
    os.makedirs(out, exist_ok=True)
    want = {}
    for r in rows:
        for slots in r['srv'].values():
            for v in slots.values():
                if not v:
                    continue
                res = v.split()[0]
                rec = t.objs.get(res)
                if not rec or not rec['type'].startswith(('Texture2D', 'Texture3D')):
                    continue
                desc = rec.get('desc') or ''
                mips = re.search(r'MipLevels = (\d+)', desc)
                mips = max(1, int(mips.group(1))) if mips else 1
                arrs = re.search(r'ArraySize = (\d+)', desc)
                arrs = int(arrs.group(1)) if arrs and rec['type'].startswith('Texture2D') else 1
                for sl in range(arrs):
                    best = None
                    for w in t.writes.get(res, ()):
                        if w[0] < r['call'] and (w[2] == 'init' or w[5] == sl * mips):
                            best = w
                    if best:
                        want[(res, sl)] = (best[0], sl * mips if best[2] == 'init' else 0)
    blobs(trace, set(c for c, k in want.values()), out)
    meta = {}
    for (res, sl), (c, sub) in sorted(want.items()):
        f = blob_file(out, c, sub)
        rec = t.objs[res]
        name = '%s-%d' % (res, sl)
        ok = False
        if os.path.exists(f):
            data = open(f, 'rb').read()
            ok = lut_png(rec, data, os.path.join(out, name + '.png')) if rec['type'].startswith('Texture3D') else tex_png(rec, data, os.path.join(out, name + '.png'))
        meta[name] = {'call': c, 'sub': sub, 'type': rec['type'], 'desc': short_desc(rec), 'png': bool(ok)}
    json.dump(meta, open(os.path.join(out, 'textures.json'), 'w'), indent=1)


def main(trace, out):
    os.makedirs(out, exist_ok=True)
    t = scan(trace)
    fr = t.last
    if not fr:
        sys.exit('no frame with draws')
    ev = fr['events']
    shaders, cbcalls = set(), set()
    for e in ev:
        for s in e.get('st', {}).get('sh', {}).values():
            if s and s in t.objs:
                shaders.add(t.objs[s]['call'])
        for v in e.get('cbv', {}).values():
            if v:
                cbcalls.add(v)
    bdir = os.path.join(out, 'blobs')
    blobs(trace, shaders | cbcalls, bdir)
    idx = exe_index()

    def sid(p):
        if not p or p not in t.objs:
            return None
        o = t.objs[p]
        f = os.path.join(bdir, 'blob_call%d.bin' % o['call'])
        if not os.path.exists(f):
            return 'call%d' % o['call']
        off = idx.get(hashlib.sha1(open(f, 'rb').read()).hexdigest())
        return '%06x' % off if off is not None else 'call%d' % o['call']

    def res_of_view(v):
        r = t.views.get(v)
        if not r:
            return None
        res = r.get('res')
        vf = re.search(r'Format = DXGI_FORMAT_(\w+)', r.get('desc') or '')
        rec = t.objs.get(res)
        return '%s %s%s' % (res, short_desc(rec) if rec else 'swapchain', ' as ' + vf.group(1) if vf else '')

    lines, rows = [], []
    for e in ev:
        if 'st' not in e:
            lines.append('%d %s %s' % (e['call'], e['op'], e['args'][:160]))
            continue
        st = e['st']
        sh = {k: sid(v) for k, v in st['sh'].items() if v}
        cbs = {}
        for stg, slots in st['cb'].items():
            for sl, b in slots.items():
                cbs['%s%d' % (stg, sl)] = {'buf': b, 'call': e['cbv'].get('%s%d' % (stg, sl))}
        srv = {stg: {sl: res_of_view(v) for sl, v in slots.items()} for stg, slots in st['srv'].items()}
        rt = [res_of_view(v) for v in st['rtv']]
        cnt = re.search(r'(?:IndexCount\w*|VertexCount\w*) = (\d+)', e['args'])
        inst = re.search(r'InstanceCount = (\d+)', e['args'])
        rows.append({'call': e['call'], 'ctx': e['ctx'], 'op': e['op'], 'args': e['args'], 'shaders': sh, 'cb': cbs, 'srv': srv,
                     'rt': rt, 'dsv': res_of_view(st['dsv']), 'topo': st['topo'], 'vb': st['vb'], 'vp': st['vp'],
                     'blend': st['blend'], 'dss': st['dss'], 'rs': st['rs'], 'il': st['il']})
        lines.append('%d %s n=%s i=%s %s rt=%s %s' % (e['call'], e['op'][4:] or e['op'], cnt.group(1) if cnt else '-',
                                                    inst.group(1) if inst else '-',
                                                    ' '.join('%s:%s' % kv for kv in sorted(sh.items())),
                                                    ','.join(x or '-' for x in rt) or '-',
                                                    ' '.join('%s=%s' % (k, v['call']) for k, v in sorted(cbs.items()))))
    states = {p: t.objs[p] for r in rows for p in (r['blend'], r['dss'], r['rs'], r['il']) if p and p in t.objs}
    json.dump({'present': fr['present'], 'frame': fr['index'], 'draws': rows, 'states': states}, open(os.path.join(out, 'frame.json'), 'w'), indent=1)
    open(os.path.join(out, 'frame.txt'), 'w').write('\n'.join(lines) + '\n')
    cbdir = os.path.join(out, 'cb')
    os.makedirs(cbdir, exist_ok=True)
    for c in sorted(cbcalls):
        f = os.path.join(bdir, 'blob_call%d.bin' % c)
        if os.path.exists(f):
            open(os.path.join(cbdir, '%d.txt' % c), 'w').write('\n'.join(fmt_cb(open(f, 'rb').read())) + '\n')
    if os.environ.get('TEX'):
        textures(t, trace, rows, os.path.join(out, 'tex'))
    print('frame', fr['index'], 'present call', fr['present'], 'events', len(ev), 'draws', len(rows), 'shaders', len(shaders), 'cb writes', len(cbcalls))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
