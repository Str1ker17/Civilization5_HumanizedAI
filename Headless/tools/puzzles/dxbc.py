import os
import re
import struct
import sys

OPS = ('add and break breakc call callc case continue continuec cut default deriv_rtx deriv_rty discard div dp2 dp3 dp4 else emit '
       'emit_then_cut endif endloop endswitch eq exp frc ftoi ftou ge iadd if ieq ige ilt imad imax imin imul ine ineg ishl ishr itof '
       'label ld ld_ms log loop lt mad min max customdata mov movc mul ne nop not or resinfo ret retc round_ne round_ni round_pi round_z '
       'rsq sample sample_c sample_c_lz sample_l sample_d sample_b sqrt switch sincos udiv ult uge umul umad umax umin ushr utof xor '
       'dcl_resource dcl_constantbuffer dcl_sampler dcl_index_range dcl_outputtopology dcl_inputprimitive dcl_maxout dcl_input '
       'dcl_input_sgv dcl_input_siv dcl_input_ps dcl_input_ps_sgv dcl_input_ps_siv dcl_output dcl_output_sgv dcl_output_siv '
       'dcl_temps dcl_indexableTemp dcl_globalFlags reserved0 lod gather4 samplepos sample_info reserved1 hs_decls '
       'hs_control_point_phase hs_fork_phase hs_join_phase emit_stream cut_stream emit_then_cut_stream fcall bufinfo deriv_rtx_coarse '
       'deriv_rtx_fine deriv_rty_coarse deriv_rty_fine gather4_c gather4_po gather4_po_c rcp f32tof16 f16tof32 uaddc usubb '
       'countbits firstbit_hi firstbit_lo firstbit_shi ubfe ibfe bfi bfrev swapc').split()
REG = {0: 'r', 1: 'v', 2: 'o', 3: 'x', 4: 'l', 5: 'd', 6: 's', 7: 't', 8: 'cb', 9: 'icb', 10: 'label', 11: 'vPrim', 12: 'oDepth',
       13: 'null', 15: 'oMask', 30: 'u', 31: 'g', 32: 'vThreadID', 33: 'vThreadGroupID', 34: 'vThreadIDInGroup', 35: 'vCoverage',
       36: 'vThreadIDInGroupFlattened', 37: 'vGSInstanceID', 38: 'oDepthGE', 39: 'oDepthLE'}
DIMS = {1: 'buffer', 2: 'texture1d', 3: 'texture2d', 4: 'texture2dms', 5: 'texture3d', 6: 'texturecube', 7: 'texture1darray',
        8: 'texture2darray', 9: 'texture2dmsarray', 10: 'texturecubearray'}
INTERP = {1: 'constant', 2: 'linear', 3: 'linear centroid', 4: 'linear noperspective', 5: 'linear noperspective centroid',
          6: 'linear sample', 7: 'linear noperspective sample'}
SV = {0: 'undefined', 1: 'position', 2: 'clip_distance', 3: 'cull_distance', 4: 'rendertarget_array_index',
      5: 'viewport_array_index', 6: 'vertex_id', 7: 'primitive_id', 8: 'instance_id', 9: 'is_front_face', 10: 'sample_index'}
RET = {1: 'unorm', 2: 'snorm', 3: 'sint', 4: 'uint', 5: 'float', 6: 'mixed', 7: 'double', 8: 'continued', 9: 'unused'}
KIND = {0: 'ps', 1: 'vs', 2: 'gs', 3: 'hs', 4: 'ds', 5: 'cs'}
TEST_OPS = {'breakc', 'callc', 'continuec', 'discard', 'if', 'retc'}


def blobs(data):
    out = []
    for m in re.finditer(b'DXBC', data):
        o = m.start()
        if o + 32 > len(data):
            continue
        size, n = struct.unpack_from('<II', data, o + 24)
        if not (32 < size < 4 << 20) or not (0 < n < 16) or o + size > len(data):
            continue
        blob = data[o:o + size]
        offs = struct.unpack_from('<%dI' % n, blob, 32)
        if any(c + 8 > size for c in offs):
            continue
        out.append((o, blob))
    return out


def chunks(blob):
    n = struct.unpack_from('<I', blob, 28)[0]
    res = {}
    for c in struct.unpack_from('<%dI' % n, blob, 32):
        tag = blob[c:c + 4].decode('latin1')
        ln = struct.unpack_from('<I', blob, c + 4)[0]
        res[tag] = blob[c + 8:c + 8 + ln]
    return res


def signature(ch):
    if not ch:
        return []
    n = struct.unpack_from('<I', ch, 0)[0]
    out = []
    for i in range(n):
        name, idx, sv, ctype, reg, mask, rw = struct.unpack_from('<IIIIIBB', ch, 8 + 24 * i)
        nm = ch[name:ch.index(b'\0', name)].decode('latin1')
        out.append((nm, idx, sv, ctype, reg, mask, rw))
    return out


def comp(i):
    return 'xyzw'[i]


class Dis:
    def __init__(self, toks):
        self.t = toks
        self.p = 0

    def word(self):
        w = self.t[self.p]
        self.p += 1
        return w

    def index(self, rep):
        if rep == 0:
            return str(self.word())
        if rep == 1:
            lo, hi = self.word(), self.word()
            return str(lo | hi << 32)
        if rep == 2:
            return self.operand()
        if rep == 3:
            imm = self.word()
            return '%s + %d' % (self.operand(), imm)
        lo, hi = self.word(), self.word()
        return '%s + %d' % (self.operand(), lo | hi << 32)

    def operand(self, as_int=False):
        tok = self.word()
        ncomp = tok & 3
        mode = tok >> 2 & 3
        typ = tok >> 12 & 0xff
        idim = tok >> 20 & 3
        reps = [tok >> 22 & 7, tok >> 25 & 7, tok >> 28 & 7]
        mod = ''
        ext = tok >> 31
        while ext:
            e = self.word()
            if e & 0x3f == 1:
                mod = {1: '-', 2: '|', 3: '-|'}.get(e >> 6 & 0xff, '')
            ext = e >> 31
        if typ == 4:
            vals = [self.word() for _ in range(4 if ncomp == 2 else 1)]
            fs = []
            for v in vals:
                f = struct.unpack('<f', struct.pack('<I', v))[0]
                if as_int or not (abs(f) < 1e12):
                    fs.append('%d' % v if v < 0x80000000 else '0x%08x' % v)
                else:
                    fs.append(repr(round(f, 7)))
            return 'l(' + ', '.join(fs) + ')'
        name = REG.get(typ, 'reg%d' % typ)
        idx = [self.index(reps[d]) for d in range(idim)]
        if typ in (8, 9) and len(idx) >= 1:
            s = name + idx[0] + ''.join('[%s]' % x for x in idx[1:]) if typ == 8 else name + ''.join('[%s]' % x for x in idx)
        elif len(idx) == 1 and reps[0] == 0:
            s = name + idx[0]
        else:
            s = name + ''.join('[%s]' % x for x in idx)
        if ncomp == 2:
            if mode == 0:
                m = tok >> 4 & 15
                if m and m != 15:
                    s += '.' + ''.join(comp(i) for i in range(4) if m >> i & 1)
            elif mode == 1:
                sw = [tok >> (4 + 2 * i) & 3 for i in range(4)]
                if sw != [0, 1, 2, 3]:
                    s += '.' + ''.join(comp(i) for i in sw)
            else:
                s += '.' + comp(tok >> 4 & 3)
        if mod == '|':
            return '|' + s + '|'
        if mod == '-|':
            return '-|' + s + '|'
        return mod + s

    def program(self):
        ver = self.word()
        kind = KIND.get(ver >> 16, '?')
        total = self.word()
        lines = ['%s_%d_%d' % (kind, ver >> 4 & 15, ver & 15)]
        depth = 0
        while self.p < total:
            start = self.p
            tok = self.word()
            op = tok & 0x7ff
            ln = tok >> 24 & 0x7f
            name = OPS[op] if op < len(OPS) else 'op%d' % op
            if op == 53:
                cnt = self.word()
                cls = tok >> 11
                data = self.t[self.p:start + cnt]
                self.p = start + cnt
                if cls == 3:
                    vals = [struct.unpack('<f', struct.pack('<I', v))[0] for v in data]
                    rows = ['{ ' + ', '.join(repr(round(x, 7)) for x in vals[i:i + 4]) + '}' for i in range(0, len(vals), 4)]
                    lines.append('dcl_immediateConstantBuffer { ' + ',\n    '.join(rows) + ' }')
                else:
                    lines.append('customdata class %d, %d dwords' % (cls, len(data)))
                continue
            if ln == 0:
                raise ValueError('zero length op %d at %d' % (op, start))
            end = start + ln
            ext = tok >> 31
            suffix = ''
            while ext:
                e = self.word()
                et = e & 0x3f
                if et == 1:
                    u, v, w = [((e >> s & 15) ^ 8) - 8 for s in (9, 13, 17)]
                    suffix += '_aoffimmi(%d,%d,%d)' % (u, v, w)
                elif et == 2:
                    suffix += '_indexable(%s)' % DIMS.get(e >> 6 & 31, '?')
                elif et == 3:
                    suffix += '(%s)' % ','.join(RET.get(e >> (6 + 4 * i) & 15, '?') for i in range(4))
                ext = e >> 31
            if name in ('else', 'endif', 'endloop', 'endswitch', 'case', 'default'):
                depth = max(0, depth - 1)
            pad = '  ' * depth
            if op == 104:
                text = 'dcl_temps %d' % self.word()
            elif op == 106:
                flags = tok >> 11 & 0x1fff
                text = 'dcl_globalFlags 0x%x' % flags
            elif op == 105:
                r, c, k = self.word(), self.word(), self.word()
                text = 'dcl_indexableTemp x%d[%d], %d' % (r, c, k)
            elif op == 88:
                text = 'dcl_resource_%s ' % DIMS.get(tok >> 11 & 31, '?')
                o = self.operand()
                rt = self.word()
                text += '(%s) %s' % (','.join(RET.get(rt >> (4 * i) & 15, '?') for i in range(4)), o)
            elif op == 89:
                text = 'dcl_constantbuffer %s, %s' % (self.operand(), 'dynamicIndexed' if tok >> 11 & 1 else 'immediateIndexed')
            elif op == 90:
                text = 'dcl_sampler %s, %s' % (self.operand(), {0: 'mode_default', 1: 'mode_comparison', 2: 'mode_mono'}.get(tok >> 11 & 15, '?'))
            elif op == 98:
                text = 'dcl_input_ps %s %s' % (INTERP.get(tok >> 11 & 15, '?'), self.operand())
            elif op in (96, 97, 99, 100, 102, 103):
                interp = INTERP.get(tok >> 11 & 15, '') if op in (99, 100) else ''
                o = self.operand()
                text = '%s %s%s, %s' % (name, interp + ' ' if interp else '', o, SV.get(self.word(), '?'))
            elif op in (95, 101):
                text = '%s %s' % (name, self.operand())
            elif op in (92, 93, 94):
                text = '%s %d' % (name, tok >> 11 & 0x3f if op != 94 else self.word())
            else:
                ints = name.startswith(('i', 'u', 'ld', 'resinfo', 'bufinfo', 'and', 'or', 'xor', 'not', 'switch', 'case', 'ishl', 'ishr', 'ushr'))
                ops = []
                while self.p < end:
                    ops.append(self.operand(as_int=ints))
                nm = name
                if name in TEST_OPS:
                    nm += '_nz' if tok >> 18 & 1 else '_z'
                if tok >> 13 & 1 and op < 88:
                    nm += '_sat'
                text = nm + suffix + (' ' + ', '.join(ops) if ops else '')
            if self.p != end:
                raise ValueError('op %s length %d consumed %d at %d' % (name, ln, self.p - start, start))
            lines.append(pad + text)
            if name in ('if', 'else', 'loop', 'switch', 'case', 'default'):
                depth += 1
        return kind, lines


def describe(blob):
    ch = chunks(blob)
    code = ch.get('SHEX') or ch.get('SHDR')
    toks = struct.unpack('<%dI' % (len(code) // 4), code)
    kind, lines = Dis(toks).program()
    sig = []
    for tag in ('ISGN', 'OSGN', 'OSG5', 'PCSG'):
        for nm, idx, sv, ctype, reg, mask, rw in signature(ch.get(tag)):
            sig.append('// %s %s%d reg %d mask %s%s' % (tag, nm, idx, reg, ''.join(comp(i) for i in range(4) if mask >> i & 1),
                                                     ' sv %d' % sv if sv else ''))
    return kind, sig + lines


def main(exe, out):
    data = open(exe, 'rb').read()
    os.makedirs(out, exist_ok=True)
    bad = 0
    found = blobs(data)
    for o, blob in found:
        try:
            kind, lines = describe(blob)
        except Exception as e:
            bad += 1
            kind, lines = 'bad', ['// ' + str(e)]
        open(os.path.join(out, '%06x-%s.dxbc' % (o, kind)), 'wb').write(blob)
        open(os.path.join(out, '%06x-%s.asm' % (o, kind)), 'w').write('\n'.join(lines) + '\n')
    print('blobs', len(found), 'failed', bad)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
