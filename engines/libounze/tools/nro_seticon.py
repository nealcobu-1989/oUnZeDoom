# Replace the icon in an NRO's asset section (ASET), keeping the NACP and romfs bytes unchanged.
import struct, sys
src, icon, dst = sys.argv[1], sys.argv[2], sys.argv[3]
b = open(src, 'rb').read()
size = struct.unpack_from('<I', b, 0x18)[0]
assert b[0x10:0x14] == b'NRO0' and b[size:size + 4] == b'ASET'
ver = struct.unpack_from('<I', b, size + 4)[0]
(io, isz, no, nsz, ro, rsz) = struct.unpack_from('<QQQQQQ', b, size + 8)
nacp = b[size + no:size + no + nsz]
romfs = b[size + ro:size + ro + rsz] if rsz else b''
ic = open(icon, 'rb').read()
hdr = 8 + 6 * 8
new_io = hdr
new_no = new_io + len(ic)
new_ro = new_no + len(nacp)
aset = b'ASET' + struct.pack('<I', ver) + struct.pack('<QQQQQQ', new_io, len(ic), new_no, len(nacp), new_ro if rsz else 0, rsz)
out = b[:size] + aset + ic + nacp + romfs
open(dst, 'wb').write(out)
# verify
c = open(dst, 'rb').read()
(io2, isz2, no2, nsz2, ro2, rsz2) = struct.unpack_from('<QQQQQQ', c, size + 8)
assert c[:size] == b[:size] and c[size + no2:size + no2 + nsz2] == nacp and c[size + ro2:size + ro2 + rsz2] == romfs and c[size + io2:size + io2 + isz2] == ic
print(dst, 'icon', isz, '->', len(ic), 'romfs', rsz, 'ok')
