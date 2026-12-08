import os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gr2

FILE_TEXTURES, FILE_MATERIALS, FILE_SKELETONS, FILE_VDATAS, FILE_TOPOS, FILE_MESHES, FILE_MODELS, FILE_ANIMS = 3, 4, 5, 6, 7, 8, 9, 11


def vals(d):
    return list(d.values()) if isinstance(d, dict) else d


def vertex_streams(g, varr):
    tag, ptr, cnt, vt = varr
    lay, stride = g.layout(vt)
    b, o = g.mem(ptr)
    raw = np.frombuffer(bytes(b[o:o + stride * cnt]), dtype=np.uint8).reshape(cnt, stride)
    out = {'count': cnt, 'f3': [], 'f2': []}
    for name, kind, width, off in lay:
        if kind == gr2.REAL32:
            a = raw[:, off:off + 4 * width].copy().view('<f4').reshape(cnt, width)
            if width == 3:
                out['f3'].append(a)
            elif width == 2:
                out['f2'].append(a)
        elif kind == gr2.REAL16:
            a = raw[:, off:off + 2 * width].copy().view('<f2').astype(np.float32).reshape(cnt, width)
            (out['f3'] if width == 3 else out['f2']).append(a)
        elif kind == gr2.NORMAL_UINT8 and width == 4:
            out['weights'] = raw[:, off:off + 4].astype(np.float32) / 255.0
        elif kind == gr2.UINT8 and width == 4:
            out['bones'] = raw[:, off:off + 4].copy()
    out['layout'] = [(k, w) for n, k, w, o in lay]
    return out


def topo_indices(g, topo):
    tv = vals(topo)
    groups = g.array_values(tv[0]) if isinstance(tv[0], tuple) else tv[0]
    groups = [vals(x) for x in groups]
    i32, i16 = tv[1], tv[2]
    if isinstance(i32, tuple) and i32[2]:
        idx = np.array([r for r in (x for x in g.array_values(i32))], dtype=object)
        idx = np.array([list(r.values())[0] for r in g.array_values(i32)], dtype=np.uint32)
    else:
        idx = np.array([list(r.values())[0] for r in g.array_values(i16)], dtype=np.uint32)
    return groups, idx.reshape(-1, 3)


def meshes(path_or_bytes):
    g = gr2.load(path_or_bytes)
    r = vals(g.root())
    out = []
    for m in r[FILE_MESHES]:
        mv = vals(m)
        vd = vals(mv[1])
        s = vertex_streams(g, vd[0])
        groups, tris = topo_indices(g, mv[3])
        pos = s['f3'][0]
        nrm = s['f3'][1] if len(s['f3']) > 1 else None
        uv = None
        if s['f2']:
            uv = s['f2'][0]
        elif len(s['f3']) > 4:
            uv = s['f3'][-1][:, :2]
        out.append({'name': mv[0], 'pos': pos, 'nrm': nrm, 'uv': uv, 'tris': tris, 'groups': groups, 'layout': s['layout'], 'weights': s.get('weights'), 'bones': s.get('bones')})
    return g, r, out


R2 = 2 ** 0.5
QTABLE = [(R2, -R2 / 2), (R2 / 2, -R2 / 4), (R2 / 4, -3 * R2 / 8), (R2 / 4, -R2 / 8), (R2 / 4, R2 / 8), (R2 / 8, -R2 / 8), (R2 / 8, -R2 / 16), (R2 / 8, 0.0)]
QTABLE += [(-s, -o) for s, o in QTABLE]


def quat_dropped(sel, words, bits):
    top = 1 << (bits - 1)
    mask = top - 1
    inv = 1.0 / mask
    sc = [QTABLE[(sel >> (4 * k)) & 15][0] * inv for k in range(4)]
    of = [QTABLE[(sel >> (4 * k)) & 15][1] for k in range(4)]
    a, b, c = words
    gift = (((b & top) != 0) << 1) | ((c & top) != 0)
    q = [0.0] * 4
    i = gift
    s2 = 0.0
    for w in (a, b, c):
        i = (i + 1) & 3
        q[i] = (w & mask) * sc[i] + of[i]
        s2 += q[i] * q[i]
    d = max(0.0, 1.0 - s2) ** 0.5
    q[gift] = -d if a & top else d
    return q


def curve_first(g, curve):
    cd = vals(curve)[0]
    v = cd['value'] if isinstance(cd, dict) else None
    if v is None:
        return None
    f = vals(v)
    hdr = vals(f[0])
    fmt = hdr[0]
    if fmt == 2:
        return None
    if fmt == 3:
        return g.flat(f[2])
    if fmt in (4, 5):
        return list(f[2])
    if fmt == 1:
        knots, ctrl = g.flat(f[2]), g.flat(f[3])
        dim = len(ctrl) // max(1, len(knots))
        return ctrl[:dim]
    if fmt in (8, 9):
        data = g.flat(f[3])
        n = len(data) // 4
        return quat_dropped(f[1], data[n:n + 3], 16 if fmt == 8 else 8)
    if fmt in (10, 11):
        data = g.flat(f[4])
        n = len(data) // 4
        return [data[n + i] * f[2][i] + f[3][i] for i in range(3)]
    if fmt in (16, 17, 18):
        data = g.flat(f[4])
        n = len(data) // 2
        return [data[n] * f[2][i] + f[3][i] for i in range(3)]
    raise ValueError('curve format %d' % fmt)


def quat_mat(q):
    x, y, z, w = q
    n = (x * x + y * y + z * z + w * w) ** 0.5 or 1.0
    x, y, z, w = x / n, y / n, z / n, w / n
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def compose(pos, rot, ss):
    m = np.eye(4)
    m[:3, :3] = quat_mat(rot) @ np.array(ss).reshape(3, 3)
    m[:3, 3] = pos
    return m


def skeleton(g, r):
    bones = []
    for skr in r[FILE_SKELETONS]:
        base = len(bones)
        for b in vals(skr)[1]:
            bv = vals(b)
            lt = bv[2]
            bones.append({'name': bv[0], 'parent': bv[1] + base if bv[1] >= 0 else -1, 'pos': list(lt['pos']), 'rot': list(lt['rot']), 'ss': list(lt['scale']), 'iw': np.array(bv[3]).reshape(4, 4).T})
    return bones


def anim_locals(ga, ra, bones):
    out = {}
    if ga is None:
        return out
    names = {b['name']: i for i, b in enumerate(bones)}
    for a in ra[FILE_ANIMS]:
        for tg in vals(a)[4]:
            for tt in vals(tg)[2]:
                tv = vals(tt)
                i = names.get(tv[0])
                if i is None:
                    continue
                rot, pos, ss = curve_first(ga, tv[2]), curve_first(ga, tv[3]), curve_first(ga, tv[4])
                out[i] = (pos if pos is not None else [0.0, 0.0, 0.0], rot if rot is not None else [0.0, 0.0, 0.0, 1.0], ss if ss is not None and len(ss) == 9 else [1, 0, 0, 0, 1, 0, 0, 0, 1])
        break
    return out


def world(bones, locals_):
    w = []
    for i, b in enumerate(bones):
        p, q, s = locals_.get(i, (b['pos'], b['rot'], b['ss']))
        m = compose(p, q, s)
        w.append(w[b['parent']] @ m if b['parent'] >= 0 else m)
    return w


def pose_meshes(g, r, ms, ga=None, ra=None):
    bones = skeleton(g, r)
    names = {b['name']: i for i, b in enumerate(bones)}
    rest = world(bones, {})
    err = max(np.abs(rest[i] @ b['iw'] - np.eye(4)).max() for i, b in enumerate(bones))
    wp = world(bones, anim_locals(ga, ra, bones) if ga is not None else {})
    out = []
    for m, mraw in zip(ms, r[FILE_MESHES]):
        binds = [names.get(vals(bb)[0], 0) for bb in vals(mraw)[5]]
        mats = np.array([wp[k] @ bones[k]['iw'] for k in binds]) if binds else np.array([np.eye(4)])
        p = np.c_[m['pos'], np.ones(len(m['pos']))]
        n = m['nrm']
        if m['weights'] is not None and binds:
            acc = np.zeros((len(p), 4))
            nacc = np.zeros((len(p), 3)) if n is not None else None
            for j in range(4):
                M = mats[np.clip(m['bones'][:, j], 0, len(mats) - 1)]
                wj = m['weights'][:, j:j + 1]
                acc += wj * np.einsum('nij,nj->ni', M, p)
                if n is not None:
                    nacc += wj * np.einsum('nij,nj->ni', M[:, :3, :3], n)
            pos = acc[:, :3]
            nrm = nacc / np.maximum(np.linalg.norm(nacc, axis=1, keepdims=True), 1e-9) if n is not None else None
        else:
            M = mats[0]
            pos = (p @ M.T)[:, :3]
            nrm = n @ M[:3, :3].T if n is not None else None
        out.append(dict(m, pos=pos.astype(np.float32), nrm=None if nrm is None else nrm.astype(np.float32)))
    return out, err


def render(ms, tex, out_png, size=512, yaw=35.0, pitch=25.0):
    from PIL import Image
    allp = np.concatenate([m['pos'] for m in ms])
    lo, hi = allp.min(0), allp.max(0)
    c = (lo + hi) / 2
    ext = (hi - lo).max()
    cy, sy = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
    cp, sp = np.cos(np.radians(pitch)), np.sin(np.radians(pitch))
    R = np.array([[cy, -sy, 0], [sy, cy, 0], [0, 0, 1]]) @ np.eye(3)
    P = np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]])
    img = np.zeros((size, size, 3), dtype=np.float32) + 0.2
    zb = np.full((size, size), -1e9, dtype=np.float32)
    light = np.array([0.4, -0.6, 0.7])
    light /= np.linalg.norm(light)
    tx = np.asarray(tex.convert('RGB'), dtype=np.float32) / 255.0 if tex is not None else None
    for m in ms:
        p = (m['pos'] - c) @ R.T
        q = np.stack([p[:, 0], p[:, 2], p[:, 1]], 1) @ P.T
        sx = (q[:, 0] / ext * 0.9 + 0.5) * size
        syy = (0.5 - q[:, 1] / ext * 0.9) * size
        z = q[:, 2]
        n = m['nrm'] if m['nrm'] is not None else np.tile([0, 0, 1.0], (len(p), 1))
        shade = 0.35 + 0.65 * np.clip(n @ light, 0, 1)
        for t in m['tris']:
            a, b, cc = t
            xs = np.array([sx[a], sx[b], sx[cc]])
            ys = np.array([syy[a], syy[b], syy[cc]])
            x0, x1 = int(max(0, np.floor(xs.min()))), int(min(size - 1, np.ceil(xs.max())))
            y0, y1 = int(max(0, np.floor(ys.min()))), int(min(size - 1, np.ceil(ys.max())))
            if x1 < x0 or y1 < y0:
                continue
            X, Y = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            if abs(d) < 1e-9:
                continue
            w0 = ((ys[1] - ys[2]) * (X - xs[2]) + (xs[2] - xs[1]) * (Y - ys[2])) / d
            w1 = ((ys[2] - ys[0]) * (X - xs[2]) + (xs[0] - xs[2]) * (Y - ys[2])) / d
            w2 = 1 - w0 - w1
            inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
            if not inside.any():
                continue
            zz = w0 * z[a] + w1 * z[b] + w2 * z[cc]
            yy, xx = np.nonzero(inside)
            gy, gx = yy + y0, xx + x0
            zi = zz[yy, xx]
            ok = zi > zb[gy, gx]
            gy, gx, zi = gy[ok], gx[ok], zi[ok]
            ww0, ww1, ww2 = w0[yy, xx][ok], w1[yy, xx][ok], w2[yy, xx][ok]
            zb[gy, gx] = zi
            sh = ww0 * shade[a] + ww1 * shade[b] + ww2 * shade[cc]
            mtx = m.get('img', tx)
            if mtx is not None and m['uv'] is not None:
                u = ww0 * m['uv'][a, 0] + ww1 * m['uv'][b, 0] + ww2 * m['uv'][cc, 0]
                v = ww0 * m['uv'][a, 1] + ww1 * m['uv'][b, 1] + ww2 * m['uv'][cc, 1]
                ix = (np.mod(u, 1) * (mtx.shape[1] - 1)).astype(int)
                iy = (np.mod(v, 1) * (mtx.shape[0] - 1)).astype(int)
                col = mtx[iy, ix]
            else:
                col = np.full((len(gy), 3), 0.8)
            img[gy, gx] = col * sh[:, None]
    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(out_png)


if __name__ == '__main__':
    import io
    from PIL import Image
    g, r, ms = meshes(sys.argv[1])
    for m in ms:
        print(m['name'], len(m['pos']), len(m['tris']), m['layout'], m['pos'].min(0), m['pos'].max(0), 'uv', None if m['uv'] is None else (m['uv'].min(0), m['uv'].max(0)))
    anim = [a for a in sys.argv[2:-1] if a.endswith('.gr2')]
    texs = [a for a in sys.argv[2:-1] if a.endswith('.dds')]
    if anim:
        ga = gr2.load(anim[0])
        ms, err = pose_meshes(g, r, ms, ga, vals(ga.root()))
        print('rest error', err)
    tex = Image.open(texs[0]) if texs else None
    render(ms, tex, sys.argv[-1])
