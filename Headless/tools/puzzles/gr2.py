import os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
WORK = os.path.expanduser(os.environ.get('GR2_WORK', '~/tmp/claude/civ5/work/3d/oodle'))
GAME = os.environ.get('CIV5', os.path.expanduser("~/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"))
SRC = os.path.join(HERE, 'oodle')
LOADER = os.path.join(WORK, 'loader')
IMAGE = os.path.join(WORK, 'image.bin')
IMAGE_END = 0xb39200
MAGIC = 0x4a4f4231

END, INLINE, REFERENCE, REF_ARRAY, ARRAY_OF_REFS, VARIANT_REF, UNSUPPORTED, REF_VARIANT_ARRAY, STRING, TRANSFORM, REAL32, INT8, UINT8, BINORMAL_INT8, NORMAL_UINT8, INT16, UINT16, BINORMAL_INT16, NORMAL_UINT16, INT32, UINT32, REAL16, EMPTY_REF = range(23)
SCALAR = {REAL32: ('<f', 4), INT8: ('<b', 1), UINT8: ('<B', 1), BINORMAL_INT8: ('<b', 1), NORMAL_UINT8: ('<B', 1), INT16: ('<h', 2), UINT16: ('<H', 2), BINORMAL_INT16: ('<h', 2), NORMAL_UINT16: ('<H', 2), INT32: ('<i', 4), UINT32: ('<I', 4), REAL16: ('<e', 2)}
TYPE_SIZE = 32
STRINGS = os.path.join(WORK, 'strings.json')
FIELDS = '''ArtToolInfo ExporterInfo FromFileName Textures Materials Skeletons VertexDatas TriTopologies Meshes Models TrackGroups Animations ExtendedData
Name PrimaryVertexData MorphTargets PrimaryTopology MaterialBindings BoneBindings Position BoneWeights BoneIndices Normal Tangent Binormal
TextureCoordinates0 TextureCoordinates1 TextureCoordinates2 DiffuseColor0 Maps Texture Usage Material TextureType Width Height Encoding SubFormat Layout Images
ParentIndex LocalTransform InverseWorld4x4 LODError Skeleton InitialPlacement MeshBindings Mesh Groups Indices Indices16 MaterialIndex TriFirst TriCount
Duration TimeStep Oversampling VectorTracks TransformTracks TransformLODErrors TextTracks AccumulationFlags LoopTranslation PeriodicLoop RootMotion Flags
OrientationCurve PositionCurve ScaleShearCurve CurveData Format Degree Padding Controls Knots KnotsControls OneOverKnotScale OneOverKnotScaleTrunc
ControlScales ControlOffsets ScaleOffsetTableEntries Dimension BoneName OBBMin OBBMax TriangleCount TriangleIndices Vertices VertexComponentNames
VertexAnnotationSets LODType Bones Strings DatabaseCRC String VertexToVertexMap VertexToTriangleMap SideToNeighborMap PolygonIndexStarts PolygonIndices
BonesForTriangle TriangleToBoneIndices TriAnnotationSets FromArtToolName ArtToolMajorRevision ArtToolMinorRevision UnitsPerMeter Origin RightVector
UpVector BackVector ExporterName ExporterMajorRevision ExporterMinorRevision ExporterCustomization ExporterBuildNumber'''.split()
_names = None


def crc(s):
    import zlib
    return zlib.crc32(s.encode('latin-1')) ^ 0xffffffff


def names():
    global _names
    if _names is None:
        import json
        _names = {crc(s): s for s in FIELDS}
        if not os.path.exists(STRINGS):
            build_strings()
        if os.path.exists(STRINGS):
            for s in json.load(open(STRINGS)):
                _names.setdefault(crc(s), s)
    return _names


def build_strings():
    import glob, json
    sys.path.insert(0, HERE)
    from fpk import entries
    out = set()
    for f in glob.glob(os.path.join(GAME, 'Resource', '**', '*.fpk'), recursive=True):
        try:
            data, items = entries(f)
        except SystemExit:
            continue
        for n, s, o in items:
            if n.lower().endswith('.gsd'):
                db = Gr2(data[o:o + s], named=False).root(raw_arrays=False)
                for x in list(db.values())[0]:
                    v = list(x.values())[0]
                    if isinstance(v, str):
                        out.add(v)
    os.makedirs(WORK, exist_ok=True)
    json.dump(sorted(out), open(STRINGS, 'w'))
    return len(out)


def build_loader():
    os.makedirs(WORK, exist_ok=True)
    subprocess.run(['gcc', '-m32', '-ffreestanding', '-fno-pic', '-no-pie', '-fno-stack-protector', '-fno-builtin', '-nostdlib', '-static', '-O1', '-Wall', '-o', LOADER, os.path.join(SRC, 'loader.c')], check=True)


def build_image():
    sys.path.insert(0, SRC)
    import peimg
    d, base, img, secs, imp = peimg.load(os.path.join(GAME, 'CivilizationV.exe'))
    body = bytes(img[:IMAGE_END - base])
    os.makedirs(WORK, exist_ok=True)
    with open(IMAGE, 'wb') as f:
        f.write(struct.pack('<I', len(body)))
        f.write(body)


def decompress_many(jobs):
    if not os.path.exists(LOADER):
        build_loader()
    if not os.path.exists(IMAGE):
        build_image()
    with tempfile.TemporaryDirectory() as t:
        jp, op = os.path.join(t, 'jobs.bin'), os.path.join(t, 'out.bin')
        with open(jp, 'wb') as f:
            for comp, s0, s1, s2 in jobs:
                f.write(struct.pack('<5I', MAGIC, len(comp), s0, s1, s2))
                f.write(comp)
        r = subprocess.run([LOADER, IMAGE, jp, op], capture_output=True)
        if r.returncode:
            raise RuntimeError('loader failed %d %s' % (r.returncode, r.stderr.decode(errors='replace')))
        out = open(op, 'rb').read()
    res, p = [], 0
    for comp, s0, s1, s2 in jobs:
        res.append(out[p:p + s2])
        p += s2
    return res


class Gr2:
    def __init__(self, data, named=True):
        self.data = data
        info = 0x20
        self.version, self.total, self.crc, secoff, nsec = struct.unpack_from('<5I', data, info)
        self.root_type = struct.unpack_from('<II', data, info + 20)
        self.root_obj = struct.unpack_from('<II', data, info + 28)
        self.heads = [struct.unpack_from('<11I', data, info + secoff + 44 * i) for i in range(nsec)]
        jobs, which = [], []
        self.secs = [None] * nsec
        for i, h in enumerate(self.heads):
            comp, off, size, exp, align, s16, s8 = h[:7]
            raw = data[off:off + size]
            if comp == 0 or exp == 0:
                self.secs[i] = bytearray(raw.ljust(exp, b'\0'))
            elif comp == 2:
                jobs.append((raw, s16, s8, exp))
                which.append(i)
            else:
                raise ValueError('compression %d not supported' % comp)
        for i, b in zip(which, decompress_many(jobs) if jobs else []):
            self.secs[i] = bytearray(b)
        self.relocate()
        self.named = named

    def addr(self, sec, off):
        return ((sec + 1) << 24) + off

    def relocate(self):
        self.ptrs = set()
        for i, h in enumerate(self.heads):
            roff, rn = h[7], h[8]
            for k in range(rn):
                src, tsec, toff = struct.unpack_from('<3I', self.data, roff + 12 * k)
                struct.pack_into('<I', self.secs[i], src, self.addr(tsec, toff))
                self.ptrs.add(self.addr(i, src))

    def mem(self, a):
        return self.secs[(a >> 24) - 1], a & 0xffffff

    def u32(self, a):
        b, o = self.mem(a)
        return struct.unpack_from('<I', b, o)[0]

    def i32(self, a):
        b, o = self.mem(a)
        return struct.unpack_from('<i', b, o)[0]

    def cstr(self, a):
        if not a:
            return None
        b, o = self.mem(a)
        return bytes(b[o:b.index(b'\0', o)]).decode('latin-1')

    def text(self, at):
        v = self.u32(at)
        if at in self.ptrs:
            return self.cstr(v)
        if not v:
            return None
        n = names().get(v) if self.named else None
        return n if n is not None else '#%08x' % v

    def members(self, t):
        out = []
        while t:
            kind = self.u32(t)
            if kind == END:
                break
            out.append((kind, self.text(t + 4), self.u32(t + 8), self.i32(t + 12)))
            t += TYPE_SIZE
        return out

    def size_of(self, t):
        n = 0
        for kind, name, ref, width in self.members(t):
            n += self.member_size(kind, ref) * max(1, width)
        return n

    def member_size(self, kind, ref):
        if kind == INLINE:
            return self.size_of(ref)
        if kind in (REFERENCE, STRING):
            return 4
        if kind in (REF_ARRAY, ARRAY_OF_REFS, VARIANT_REF):
            return 8
        if kind == REF_VARIANT_ARRAY:
            return 12
        if kind == TRANSFORM:
            return 68
        if kind in SCALAR:
            return SCALAR[kind][1]
        if kind == EMPTY_REF:
            return 4
        raise ValueError('member kind %d' % kind)

    def read(self, a, t, depth=0, raw_arrays=False):
        if not a:
            return None
        out = {}
        p = a
        for kind, name, ref, width in self.members(t):
            n = max(1, width)
            vals = []
            for _ in range(n):
                vals.append(self.read_member(p, kind, ref, depth, raw_arrays))
                p += self.member_size(kind, ref)
            out[name or '#%d' % len(out)] = vals[0] if width <= 1 else vals
        return out

    def read_member(self, p, kind, ref, depth, raw_arrays):
        if kind == INLINE:
            return self.read(p, ref, depth + 1, raw_arrays)
        if kind == REFERENCE:
            return self.read(self.u32(p), ref, depth + 1, raw_arrays)
        if kind == STRING:
            return self.text(p)
        if kind == REF_ARRAY:
            cnt, ptr = self.u32(p), self.u32(p + 4)
            if raw_arrays and self.is_flat(ref):
                return ('array', ptr, cnt, ref)
            sz = self.size_of(ref)
            return [self.read(ptr + sz * i, ref, depth + 1, raw_arrays) for i in range(cnt)] if ptr else []
        if kind == ARRAY_OF_REFS:
            cnt, ptr = self.u32(p), self.u32(p + 4)
            return [self.read(self.u32(ptr + 4 * i), ref, depth + 1, raw_arrays) for i in range(cnt)] if ptr else []
        if kind == VARIANT_REF:
            vt, vp = self.u32(p), self.u32(p + 4)
            return {'type': vt, 'value': self.read(vp, vt, depth + 1, raw_arrays) if vt and vp else None}
        if kind == REF_VARIANT_ARRAY:
            vt, cnt, ptr = self.u32(p), self.u32(p + 4), self.u32(p + 8)
            if raw_arrays:
                return ('varray', ptr, cnt, vt)
            sz = self.size_of(vt) if vt else 0
            return [self.read(ptr + sz * i, vt, depth + 1, raw_arrays) for i in range(cnt)] if ptr and vt else []
        if kind == TRANSFORM:
            b, o = self.mem(p)
            v = struct.unpack_from('<I16f', b, o)
            return {'flags': v[0], 'pos': v[1:4], 'rot': v[4:8], 'scale': v[8:17]}
        if kind in SCALAR:
            fmt, sz = SCALAR[kind]
            b, o = self.mem(p)
            return struct.unpack_from(fmt, b, o)[0]
        if kind == EMPTY_REF:
            return None
        raise ValueError('member kind %d' % kind)

    def is_flat(self, t):
        return all(k in SCALAR for k, n, r, w in self.members(t))

    def layout(self, t):
        out, off = [], 0
        for kind, name, ref, width in self.members(t):
            sz = self.member_size(kind, ref)
            out.append((name, kind, max(1, width), off))
            off += sz * max(1, width)
        return out, off

    def root(self, raw_arrays=True):
        return self.read(self.addr(*self.root_obj), self.addr(*self.root_type), raw_arrays=raw_arrays)

    def array_values(self, arr):
        tag, ptr, cnt, t = arr
        lay, stride = self.layout(t)
        b, o = self.mem(ptr) if ptr else (b'', 0)
        rows = []
        for i in range(cnt):
            row = {}
            for name, kind, width, off in lay:
                fmt, sz = SCALAR[kind]
                vals = [struct.unpack_from(fmt, b, o + stride * i + off + sz * k)[0] for k in range(width)]
                row[name] = vals if width > 1 else vals[0]
            rows.append(row)
        return rows


    def flat(self, arr):
        if not isinstance(arr, tuple):
            return [list(x.values())[0] for x in arr]
        tag, ptr, cnt, t = arr
        lay, stride = self.layout(t)
        if not cnt or not ptr:
            return []
        name, kind, width, off = lay[0]
        fmt, sz = SCALAR[kind]
        b, o = self.mem(ptr)
        return list(struct.unpack_from('<%d%s' % (cnt * width, fmt[1]), b, o))


def load(path_or_bytes):
    data = path_or_bytes if isinstance(path_or_bytes, (bytes, bytearray)) else open(path_or_bytes, 'rb').read()
    return Gr2(data)


if __name__ == '__main__':
    g = load(sys.argv[1])
    r = g.root()
    print({k: (type(v).__name__ if not isinstance(v, (str, int, float)) else v) for k, v in r.items()})
