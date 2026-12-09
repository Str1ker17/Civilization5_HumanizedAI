import struct, sys

path = sys.argv[1]
b = bytearray(open(path, 'rb').read())
pe = struct.unpack_from('<I', b, 0x3c)[0]
nsec = struct.unpack_from('<H', b, pe + 6)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
base = struct.unpack_from('<I', b, pe + 24 + 28)[0]
sec = pe + 24 + opt
va = 0x45dc3f - base
fo = None
for i in range(nsec):
    name, vsize, vaddr, rsize, raddr = struct.unpack_from('<8sIIII', b, sec + 40 * i)
    if vaddr <= va < vaddr + vsize:
        fo = va - vaddr + raddr
        break
old = bytes(b[fo:fo + 9])
new = bytes.fromhex('8bd72bd03b56407333')
if old == new:
    print('already patched')
    sys.exit(0)
if old != bytes.fromhex('8b4e4003c83bf97333'):
    sys.exit('unexpected bytes at %#x: %s' % (fo, old.hex()))
b[fo:fo + 9] = new
open(path, 'wb').write(b)
print('patched pool range check at file offset %#x' % fo)
