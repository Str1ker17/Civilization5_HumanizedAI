import struct
import sys

PATCHES = (
    (0x45dc3f, '8b4e4003c83bf97333', '8bd72bd03b56407333'),
    (0x466e4e, '814d2000001000', '814d2000000000'),
)

path = sys.argv[1]
b = bytearray(open(path, 'rb').read())
pe = struct.unpack_from('<I', b, 0x3c)[0]
nsec = struct.unpack_from('<H', b, pe + 6)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
base = struct.unpack_from('<I', b, pe + 24 + 28)[0]
sec = pe + 24 + opt


def file_offset(va):
    rva = va - base
    for i in range(nsec):
        name, vsize, vaddr, rsize, raddr = struct.unpack_from('<8sIIII', b, sec + 40 * i)
        if vaddr <= rva < vaddr + vsize:
            return rva - vaddr + raddr
    sys.exit('va %#x outside sections' % va)


changed = False
for va, old, new in PATCHES:
    fo = file_offset(va)
    old, new = bytes.fromhex(old), bytes.fromhex(new)
    cur = bytes(b[fo:fo + len(old)])
    if cur == new:
        print('%#x already patched' % va)
        continue
    if cur != old:
        sys.exit('unexpected bytes at %#x: %s' % (va, cur.hex()))
    b[fo:fo + len(old)] = new
    changed = True
    print('%#x patched at file offset %#x' % (va, fo))
if changed:
    open(path, 'wb').write(b)
