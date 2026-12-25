# SPDX-License-Identifier: GPL-2.0-or-later
"""Symbols of ELF32 ARM libraries, read through the program headers (firmware libraries have no usable sections)."""
import struct


def read(d):
    po, = struct.unpack_from('<I', d, 28)
    n, = struct.unpack_from('<H', d, 44)
    ph = [struct.unpack_from('<8I', d, po + 32 * i) for i in range(n)]

    def off(v):
        for p in ph:
            if p[0] == 1 and p[2] <= v < p[2] + p[4]:
                return v - p[2] + p[1]
        raise ValueError(hex(v))
    o = next(p for p in ph if p[0] == 2)[1]
    tags, need = {}, []
    while True:
        a, b = struct.unpack_from('<II', d, o)
        o += 8
        if a == 0:
            break
        need.append(b) if a == 1 else tags.__setitem__(a, b)
    st, sy = off(tags[5]), off(tags[6])
    name = lambda i: d[st + i:d.index(b'\0', st + i)].decode('latin1')
    syms = []
    for i in range(1, struct.unpack_from('<II', d, off(tags[4]))[1]):
        nm, value, size, info, _, shn = struct.unpack_from('<IIIBBH', d, sy + 16 * i)
        syms.append({'name': name(nm), 'type': info & 15, 'weak': info >> 4 == 2, 'size': size, 'defined': shn != 0})
    return {'needed': [name(x) for x in need], 'symbols': syms}
