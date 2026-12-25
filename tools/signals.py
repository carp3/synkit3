# SPDX-License-Identifier: GPL-2.0-or-later
"""The list of everything the car sends, worked out from the user's own firmware at `synkit setup`.

Ford's service VS_CANShadow takes each CAN message apart with a function of its own and hands the result, a record, to the
programs that asked for it. Its functions also log every signal by name. Here each function runs in tools/arm.py with one
bit of the message changed at a time; that shows which bits belong to a name and where they end up in the record. The result
is a table for sdk/src/signals.cpp and a text for `synkit signals`. Nothing of the firmware is copied into this repository.
"""
import json
import re
import struct

import arm

RAW, REC, OUT, OLD, MORE = (0x60000000 + 0x1000 * i for i in range(5))
SIZE = 512
NIL = 0x4f000000                                                 # an empty std::map


class Decoder:
    def __init__(self, data):
        self.p = arm.Program(data); self.m = arm.Machine(self.p, self.external); self.log = []
        at, size = self.p.symbols['g_PasLogParams']; self.m.write(at, b'\xff' * size)      # all log switches on
        self.m.write(NIL, struct.pack('<3I', NIL, NIL, NIL) + bytes(8) + b'\1\1')
        for name in ('g_FilterFBMP_CANMessage', 'g_TimerCtrl'):
            if name in self.p.symbols: self.m.write(self.p.symbols[name][0] + 4, struct.pack('<I', NIL))
        self.m.patch()

    def external(self, name, m):
        r = m.r; out = 0
        if name == 'NsLog':
            text = self.p.string(r[3], 8000); p = r[13]; args = []
            for k in re.finditer(r'%[-0-9.]*l*([a-zA-Z])', text):
                if k.group(1) in 'fFeEgG': p = p + 7 & ~7; args.append(struct.unpack('<d', m.read(p, 8))[0]); p += 8
                else: args.append(struct.unpack('<i', m.read(p, 4))[0]); p += 4
            names = re.findall(r'([A-Za-z]\w*(?:\[\d\])?)\s*-+>\s*(?:0x)?%', text)
            if names and len(names) == len(args): self.log.append(([re.sub(r'\[(\d)\]', r'_\1', n) for n in names], args))
        elif name in ('_Znwj', '_Znaj', 'malloc'): out = m.brk; m.brk += r[0] + 15 & ~15
        elif name in ('memcpy', 'memmove'): m.write(r[0], m.read(r[1], r[2])); out = r[0]
        elif name == 'memset': m.write(r[0], bytes([r[1] & 255]) * r[2]); out = r[0]
        elif name == 'memcmp': a, b = m.read(r[0], r[2]), m.read(r[1], r[2]); out = (a > b) - (a < b) & arm.M
        r[0] = out

    def run(self, fn, raw, fill=0):
        self.m.reset(); self.log.clear()
        self.m.write(RAW, raw.to_bytes(8, 'little')); self.m.write(REC, bytes([fill]) * SIZE)
        self.m.call(fn, [RAW, REC, OUT, OLD, MORE])
        seen = {}
        for names, args in self.log:
            for n, a in zip(names, args): seen.setdefault(n, a)
        return self.m.read(REC, SIZE), seen

    def table(self):
        """(bus, id, function) of every message: records of six words, the function in the third"""
        lo, hi = self.p.text; img, out = self.p.image, {}
        for a in range(0, len(img) - 24, 4):
            key, other, fn = struct.unpack_from('<3I', img, a)
            if 1 <= key >> 16 <= 15 and 0 < key & 0xffff < 0x800 and key & 0xffff == other & 0xffff and other >> 16 and lo <= fn < hi and not fn & 3:
                out.setdefault((key >> 16, key & 0xffff), fn)
        return out


KINDS = {'B': '<B', 'b': '<b', 'H': '<H', 's': '<h', 'h': '>H', 'I': '<I', 'l': '<i', 'i': '>I', 'f': '<f', 'd': '<d'}


def value(rec, kind, at):
    return struct.unpack_from(KINDS[kind], rec, at)[0]


def place(bits, base, runs):
    """where a number whose bits (lowest first) are `bits` stands in the record: (kind, offset, shift, mask), or None. With a
    mask: the bits themselves; mask 0: the whole field is the value, already scaled or shifted by Ford's function"""
    changed = {i for b in bits for i in range(SIZE) if runs[b][0][i] != base[i]}
    if not changed: return None
    n = len(bits)
    for kind, size in (('d', 8), ('f', 4)):
        for a in sorted({i & -size for i in changed}):
            v = [value(r, kind, a) for r in [base] + [runs[b][0] for b in bits]]
            if any(x != x or abs(x) > 1e9 for x in v): continue
            top = v[-1] - v[0]; step = top / (1 << n - 1)
            if n > 1 and abs(step) > 1e-9 and all(abs(x - v[0] - step * (1 << i)) <= 2e-6 * max(abs(x), abs(v[0]), abs(top)) for i, x in enumerate(v[1:])): return kind, a, 0, 0
    whole = None
    for kind, size in (('B', 1), ('H', 2), ('I', 4), ('h', 2), ('i', 4)):
        full = 1 << 8 * size
        for a in sorted({x for i in changed for x in range(max(i - size + 1, 0), i + 1)}):
            if kind in 'HI' and a % size: continue
            v0 = value(base, kind, a); d = [(value(runs[b][0], kind, a) - v0) % full for b in bits]
            if not all(d) or any(x != d[0] << i for i, x in enumerate(d)): continue
            if d[0] & d[0] - 1 == 0 and not v0 & d[0] * ((1 << n) - 1): return kind, a, d[0].bit_length() - 1, (1 << n) - 1
            # an offset below zero: a signed field
            whole = whole or ({'B': 'b', 'H': 's', 'I': 'l'}.get(kind, kind) if v0 >= full // 2 else kind, a, 0, 0)
    return whole


def message(dec, fn):
    """(signals, record size, names without a place)"""
    zero, seen0 = dec.run(fn, 0)
    single = {b: dec.run(fn, 1 << b) for b in range(64)}
    # a signal may count only while its "update bit" X_UB is set: set them all, then change the others one by one
    gates = {n: b for n in seen0 if '_UB' in n for b in range(64) if single[b][1].get(n, seen0[n]) != seen0[n]}
    start = sum({1 << b for b in gates.values()})
    base, seen = dec.run(fn, start)
    runs = {b: dec.run(fn, start ^ 1 << b) for b in range(64)}
    parts = {}
    for n in seen:
        if '_UB' in n: continue
        w = sorted((abs(runs[b][1].get(n, seen[n]) - seen[n]), b) for b in range(64) if runs[b][1].get(n, seen[n]) != seen[n])
        if w: parts[n] = [b for _, b in w]
    # "X_0" and "X_1" are the bytes of one number; the byte that comes first in the message is the high one
    whole = {}
    for n, bits in parts.items():
        k = re.fullmatch(r'(.*)_(\d)', n)
        stem = k and k.group(1)
        family = [f'{stem}_{i}' for i in range(10) if f'{stem}_{i}' in parts] if k else []
        joined = len(family) > 1 and len({b // 8 for f in family for b in parts[f]}) == len(family) and sum(len(parts[f]) for f in family) > 8
        if joined: whole[stem] = [b for f in sorted(family, key=lambda f: -(parts[f][0] // 8)) for b in parts[f]]
        else: whole[n] = bits
    out, lost = [], []
    for n, bits in whole.items():
        at = place(bits, base, runs)
        if at is None: lost.append(n); continue
        k = re.fullmatch(r'(.*?)(_\d)?', n)
        gate = next((gates[g] for g in (n + '_UB', k.group(1) + '_UB' + (k.group(2) or '')) if g in gates), None)
        flag = place([gate], zero, single) if gate is not None else None
        if flag and flag[0] != 'B': flag = None
        absent = None
        if gate is not None and not flag:                        # is there a value that only means "not sent"?
            off = start & ~(1 << gate); every = sum(1 << b for b in bits)
            v = {value(dec.run(fn, off | x)[0], at[0], at[1]) for x in (0, every)}
            on = [value(dec.run(fn, start | x)[0], at[0], at[1]) for x in (0, every)]
            if len(v) == 1:
                v = v.pop()
                if (v & ~(at[3] << at[2])) != (on[0] & ~(at[3] << at[2])) if at[3] else not min(on) <= v <= max(on): absent = v
        out.append(dict(name=n, kind=at[0], at=at[1], shift=at[2], mask=at[3], bits=len(bits), gate=flag and (flag[1], flag[2]), absent=absent, gated=gate is not None))
    # shifted, but alone in its bytes: that is no packing, Ford's function has multiplied (engine speed: by 2)
    width = lambda s: struct.calcsize(KINDS[s['kind']])
    for s in out:
        if s['shift'] and s['mask'] and not any(o is not s and o['at'] < s['at'] + width(s) and s['at'] < o['at'] + width(o) for o in out): s['shift'] = s['mask'] = 0
    size = 0
    for raw in (0, start, 2 ** 64 - 1):
        a, b = dec.run(fn, raw)[0], dec.run(fn, raw, 0xAA)[0]
        size = max([size] + [i + 1 for i in range(SIZE) if a[i] == b[i]])
    return out, size, lost


def extract(data):
    dec = Decoder(data); out = []
    for (bus, id), fn in sorted(dec.table().items()):
        try: signals, size, lost = message(dec, fn)
        except arm.Fault as e: signals, size, lost = [], 0, [f'({e})']
        out.append(dict(bus=bus, id=id, size=size, signals=signals, lost=lost))
    return out


def source(messages):
    """the table as C, for sdk/src/signals.c"""
    rows, heads, n = [], [], 0
    for m in messages:
        if not m['signals']: continue
        heads.append(f"    {{{m['bus']}, {m['id']:#x}, {m['size']}, {n}, {len(m['signals'])}}},")
        for s in sorted(m['signals'], key=lambda s: s['name']):
            how, a, b, v = (1, *s['gate'], 0) if s['gate'] else (2, 0, 0, s['absent']) if s['absent'] is not None else (0, 0, 0, 0)
            rows.append(f"    {{\"{s['name']}\", '{s['kind']}', {s['at']}, {s['shift']}, {s['mask']:#x}u, {how}, {a}, {b}, {float(v)!r}}},"); n += 1
    return '\n'.join(['/* made by `synkit setup` from your firmware package; not for publishing */', '#include "signals.h"',
                      'const struct Message synkit_messages[] = {', *heads, '    {0, 0, 0, 0, 0}};', f'const int synkit_message_count = {len(heads)};',
                      'const struct Signal synkit_signals[] = {', *rows, "    {0, 0, 0, 0, 0, 0, 0, 0, 0}};", f'const int synkit_signal_total = {n};', ''])


if __name__ == '__main__':
    import sys, time
    t = time.time(); r = extract(open(sys.argv[1], 'rb').read())
    s = [x for m in r for x in m['signals']]
    print(len(r), 'messages,', len(s), 'signals,', len({x['name'] for x in s}), 'different names,', sum(len(m['lost']) for m in r), 'lost,', round(time.time() - t, 1), 's')
    json.dump(r, open(sys.argv[2], 'w'))
    print('messages without signals', [(m['bus'], hex(m['id']), m['size'], m['lost'][:2]) for m in r if not m['signals']])
    print('lost', [(hex(m['id']), m['lost'][:6]) for m in r if m['lost'] and m['signals']][:40])
    print('0 can also mean not sent:', sum(x['gated'] and not x['gate'] and x['absent'] is None for x in s), 'of', sum(x['gated'] for x in s))
    import collections; print(collections.Counter(x['kind'] for x in s))
