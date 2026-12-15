# SPDX-License-Identifier: GPL-2.0-or-later
"""Set the link time recorded in a PE file (COFF header and debug directory) to a fixed value,
so that rebuilds are comparable byte for byte. The linker otherwise writes the current time.

usage: pe_stamp.py <dll> [hex time]   (default 6B2125DB, the Adaptive 4.17 link time)
"""
import struct, sys

def stamp(path, ts):
    d = bytearray(open(path, 'rb').read())
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    assert d[pe:pe + 4] == b'PE\0\0'
    nsec, osz = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
    opt = pe + 24
    assert struct.unpack_from('<H', d, opt)[0] == 0x20b  # PE32+
    assert struct.unpack_from('<I', d, opt + 64)[0] == 0  # no checksum to update
    struct.pack_into('<I', d, pe + 8, ts)
    secs = [struct.unpack_from('<IIII', d, opt + osz + 40 * i + 8) for i in range(nsec)]
    rva, size = struct.unpack_from('<II', d, opt + 112 + 8 * 6)
    for vs, va, rs, ro in secs:
        if va <= rva < va + max(vs, rs):
            at = rva - va + ro
            for i in range(size // 28):
                struct.pack_into('<I', d, at + 28 * i + 4, ts)
    open(path, 'wb').write(d)

if __name__ == '__main__':
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    stamp(sys.argv[1], int(sys.argv[2] if len(sys.argv) == 3 else '6B2125DB', 16))
