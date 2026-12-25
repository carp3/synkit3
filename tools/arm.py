# SPDX-License-Identifier: GPL-2.0-or-later
"""A small interpreter for 32-bit ARM programs: enough to run single functions of the user's own firmware on this computer
and see what they do with their input (tools/signals.py). Pure Python, no operating system calls, nothing leaves the sandbox."""
import re
import struct

M = 0xffffffff
PAGE = 0x1000


class Fault(Exception):
    pass


def f32(v): return struct.unpack('<f', struct.pack('<I', v))[0]


def u32(x):
    try: return struct.unpack('<I', struct.pack('<f', x))[0]
    except OverflowError: return 0x7f800000 if x > 0 else 0xff800000


def ror(v, n): n &= 31; return (v >> n | v << 32 - n) & M if n else v
def signed(v, bits=32): return v - (1 << bits) if v >> bits - 1 & 1 else v
def clamp(x, lo, hi): return 0 if x != x else max(lo, min(hi, int(x)))


class Program:
    """an ELF file without section headers, loaded and with its imports turned into calls of `external(name, machine)`"""

    def __init__(self, data):
        d = self.data = data
        if d[:4] != b'\x7fELF' or struct.unpack_from('<H', d, 18)[0] != 40: raise Fault('not an ARM program')
        ph, = struct.unpack_from('<I', d, 28); n, = struct.unpack_from('<H', d, 44)
        self.segments, dyn, self.text = [], None, None
        for i in range(n):
            t, off, va, _, size, mem, flags, _ = struct.unpack_from('<8I', d, ph + 32 * i)
            if t == 1:
                self.segments.append((va, off, size, mem))
                if flags & 1: self.text = (va, va + size)
            if t == 2: dyn = (off, size)
        low = min(s[0] for s in self.segments) & -PAGE; high = max(s[0] + s[3] for s in self.segments) + PAGE - 1 & -PAGE
        self.low, self.high = low, high
        self.image = bytearray(high - low)
        for va, off, size, _ in self.segments: self.image[va - low:va - low + size] = d[off:off + size]
        tag = {}
        for i in range(0, dyn[1], 8):
            k, v = struct.unpack_from('<II', d, dyn[0] + i)
            if not k: break
            tag[k] = v
        word = lambda a: struct.unpack_from('<I', self.image, a - low)[0]
        self.symbols, order = {}, []
        for i in range(word(tag[4] + 4)):
            name, val, size, _, _, sh = struct.unpack_from('<IIIBBH', self.image, tag[6] + 16 * i - low)
            s = self.string(tag[5] + name); order.append((s, val if sh or val else 0))
            if val: self.symbols[s] = (val, size)
        self.calls, self.outside = {}, {}
        for table, size in ((tag.get(23), tag.get(2, 0)), (tag.get(17), tag.get(18, 0))):
            for i in range(0, size, 8):
                at, info = word(table + i), word(table + i + 4)
                if info & 255 == 23: continue
                name, val = order[info >> 8]
                if table == tag.get(23):
                    val = 0x50000000 + 4 * len(self.calls); self.calls[val] = name
                elif not val: val = self.outside.setdefault(name, 0x48000000 + PAGE * len(self.outside))
                struct.pack_into('<I', self.image, at - low, val)

    def string(self, a, most=2000):
        o = a - self.low
        if not 0 <= o < len(self.image): return ''
        e = self.image.find(b'\0', o, o + most)
        return self.image[o:e].decode('latin1') if e > 0 else ''


class Machine:
    STACK, HEAP, STOP = 0x70080000, 0x40000000, 0x5fff0000

    def __init__(self, program, external):
        self.p, self.external = program, external
        self.code, self.first = {}, {}
        self.reset()

    def reset(self):
        """memory as after loading, but with what `patch` changed"""
        self.pages = {k: bytearray(v) for k, v in self.first.items()}
        self.brk = self.HEAP

    def patch(self):
        self.first = {k: bytes(v) for k, v in self.pages.items()}

    def page(self, a):
        k = a & -PAGE; p = self.pages.get(k)
        if p is None:
            o = k - self.p.low
            p = self.pages[k] = bytearray(self.p.image[o:o + PAGE]) if 0 <= o < len(self.p.image) else bytearray(PAGE)
        return p

    def load(self, a, n):
        a &= M; o = a & PAGE - 1
        if o + n <= PAGE: return int.from_bytes(self.page(a)[o:o + n], 'little')
        return int.from_bytes(self.read(a, n), 'little')

    def store(self, a, n, v):
        a &= M; o = a & PAGE - 1; b = (v & (1 << 8 * n) - 1).to_bytes(n, 'little')
        if o + n <= PAGE: self.page(a)[o:o + n] = b
        else: self.write(a, b)

    def read(self, a, n):
        out = bytearray()
        while n > 0:
            o = a & PAGE - 1; k = min(n, PAGE - o); out += self.page(a)[o:o + k]; a += k; n -= k
        return bytes(out)

    def write(self, a, b):
        i = 0
        while i < len(b):
            o = a & PAGE - 1; k = min(len(b) - i, PAGE - o); self.page(a)[o:o + k] = b[i:i + k]; a += k; i += k

    def call(self, fn, args, limit=200000):
        self.r = r = [0] * 16; self.s = [0] * 32
        self.n = self.z = self.c = self.v = 0; self.fn = self.fz = self.fc = self.fv = 0
        r[13] = self.STACK; r[14] = self.STOP; r[15] = fn
        for i, v in enumerate(args[:4]): r[i] = v
        self.write(self.STACK, struct.pack(f'<{max(len(args) - 4, 0)}I', *args[4:]))
        code, stop, lo, hi = self.code, self.STOP, *self.p.text
        while limit:
            limit -= 1; pc = r[15]
            step = code.get(pc)
            if step is None:
                if pc == stop: return r[0]
                if pc in self.p.calls: self.external(self.p.calls[pc], self); r[15] = r[14]; continue
                if not lo <= pc < hi: raise Fault('jump to %#x' % pc)
                step = code[pc] = self.decode(struct.unpack_from('<I', self.p.image, pc - self.p.low)[0], pc)
            r[15] = pc + 4
            step()
        raise Fault('does not end')

    # decoding: every instruction becomes a function without arguments
    def decode(self, w, pc):
        f = self.plain(w, pc)
        if f is None: raise Fault('instruction %#010x at %#x' % (w, pc))
        c = w >> 28
        if c == 14: return f
        test = [lambda: self.z, lambda: not self.z, lambda: self.c, lambda: not self.c, lambda: self.n, lambda: not self.n,
                lambda: self.v, lambda: not self.v, lambda: self.c and not self.z, lambda: not self.c or self.z,
                lambda: self.n == self.v, lambda: self.n != self.v, lambda: not self.z and self.n == self.v,
                lambda: self.z or self.n != self.v]
        if c == 15: return None
        t = test[c]
        def maybe():
            if t(): f()
        return maybe

    def shifted(self, w, pc):
        """operand 2 as a function that gives (value, carry)"""
        if w >> 25 & 1:
            v = ror(w & 255, (w >> 8 & 15) * 2); keep = not w >> 8 & 15
            return lambda: (v, self.c if keep else v >> 31)
        m, kind = w & 15, w >> 5 & 3
        reg = (lambda: pc + 8) if m == 15 else (lambda: self.r[m])
        if w >> 4 & 1: s = w >> 8 & 15; amount = lambda: self.r[s] & 255
        else:
            n = w >> 7 & 31
            if n == 0:
                if kind == 0: return lambda: (reg(), self.c)
                if kind == 3: return lambda: (reg() >> 1 | self.c << 31, reg() & 1)
                n = 32
            amount = lambda: n
        def go():
            v, n = reg(), amount()
            if n == 0: return v, self.c
            if kind == 0: return (v << n & M, v >> 32 - n & 1) if n <= 32 else (0, 0)
            if kind == 1: return (v >> n, v >> n - 1 & 1) if n <= 32 else (0, 0)
            if kind == 2: x = signed(v); n = min(n, 32); return x >> min(n, 31) & M, x >> n - 1 & 1
            v = ror(v, n); return v, v >> 31
        return go

    def add(self, a, b, c, flags):
        t = a + b + c
        if flags:
            v = t & M; self.n = v >> 31; self.z = int(v == 0); self.c = t >> 32; self.v = (~(a ^ b) & (a ^ v)) >> 31 & 1
        return t & M

    def plain(self, w, pc):
        kind = w >> 25 & 7
        n, d, s, m = w >> 16 & 15, w >> 12 & 15, w >> 8 & 15, w & 15
        R = self
        base = (lambda: pc + 8) if n == 15 else (lambda: R.r[n])
        if w & 0x0ffffff0 == 0x012fff10 or w & 0x0ffffff0 == 0x012fff30:
            link = w >> 5 & 1
            def f():
                t = R.r[m]
                if link: R.r[14] = pc + 4
                R.r[15] = t & -2
            return f
        if kind == 5:
            t = pc + 8 + (signed(w & 0xffffff, 24) << 2) & M
            if w >> 24 & 1:
                def f(): R.r[14] = pc + 4; R.r[15] = t
            else:
                def f(): R.r[15] = t
            return f
        if w >> 20 & 0xff in (0x30, 0x34):
            v = w >> 4 & 0xf000 | w & 0xfff
            if w >> 22 & 1:
                def f(): R.r[d] = R.r[d] & 0xffff | v << 16
            else:
                def f(): R.r[d] = v
            return f
        if kind in (0, 1) and not (kind == 0 and w >> 4 & 9 == 9):
            op, S = w >> 21 & 15, w >> 20 & 1
            if op in (8, 9, 10, 11) and not S: return None
            o2 = self.shifted(w, pc)
            if op in (0, 1, 8, 9, 12, 13, 14, 15):
                g = {0: lambda a, b: a & b, 8: lambda a, b: a & b, 1: lambda a, b: a ^ b, 9: lambda a, b: a ^ b, 12: lambda a, b: a | b,
                     13: lambda a, b: b, 14: lambda a, b: a & ~b, 15: lambda a, b: ~b & M}[op]
                def f():
                    b, c = o2(); v = g(base(), b)
                    if S: R.n = v >> 31; R.z = int(v == 0); R.c = int(c)
                    if op not in (8, 9): R.r[d] = v
                return f
            def f():
                a, b = base(), o2()[0]
                if op in (2, 10): v = R.add(a, ~b & M, 1, S)
                elif op == 3: v = R.add(b, ~a & M, 1, S)
                elif op in (4, 11): v = R.add(a, b, 0, S)
                elif op == 5: v = R.add(a, b, R.c, S)
                elif op == 6: v = R.add(a, ~b & M, R.c, S)
                else: v = R.add(b, ~a & M, R.c, S)
                if op not in (10, 11): R.r[d] = v
            return f
        if kind == 0:                                            # multiply, half words, double words
            sh = w >> 5 & 3
            if sh == 0:
                op = w >> 21 & 15; lo, hi = d, n                 # here Rd is in bits 16 to 19, Rn in 12 to 15
                if op in (0, 1, 3):
                    def f():
                        v = R.r[m] * R.r[s]; v = v + R.r[d] if op == 1 else R.r[d] - v if op == 3 else v
                        R.r[n] = v & M
                        if w >> 20 & 1: R.n = R.r[n] >> 31; R.z = int(not R.r[n])
                    return f
                if op in (4, 6):
                    def f():
                        v = R.r[m] * R.r[s] if op == 4 else signed(R.r[m]) * signed(R.r[s]); R.r[lo] = v & M; R.r[hi] = v >> 32 & M
                    return f
                return None
            imm = w >> 4 & 0xf0 | m
            off = (lambda: imm) if w >> 22 & 1 else (lambda: R.r[m])
            pre, up, back, get = w >> 24 & 1, w >> 23 & 1, w >> 21 & 1, w >> 20 & 1
            def f():
                a = base(); e = a + (off() if up else -off()) & M; at = e if pre else a
                if get: v = R.load(at, 1 if sh == 2 else 2); R.r[d] = v if sh == 1 else signed(v, 8 if sh == 2 else 16) & M
                elif sh == 1: R.store(at, 2, R.r[d])
                elif sh == 2: R.r[d] = R.load(at, 4); R.r[d + 1] = R.load(at + 4, 4)
                else: R.store(at, 4, R.r[d]); R.store(at + 4, 4, R.r[d + 1])
                if not pre or back:
                    if not (get and d == n): R.r[n] = e
            return f
        if kind == 3 and w >> 4 & 1:                             # bit fields and extension
            op = w >> 20 & 0x1f; low, top = w >> 7 & 31, w >> 16 & 31
            if op in (0x1a, 0x1b, 0x1e, 0x1f) and w >> 5 & 3 == 2:
                width = top + 1; mask = (1 << width) - 1; sign = op < 0x1e
                def f(): v = R.r[m] >> low & mask; R.r[d] = signed(v, width) & M if sign else v
                return f
            if op in (0x1c, 0x1d) and w >> 5 & 3 == 0:
                mask = (1 << top - low + 1) - 1 << low
                def f(): R.r[d] = R.r[d] & ~mask & M | ((R.r[m] << low & mask) if m != 15 else 0)
                return f
            if op & 0x18 == 8 and w >> 4 & 15 == 7 and op & 7 in (2, 3, 6, 7):
                bits = 8 if op & 1 == 0 else 16; sign = op & 4 == 0; rot = (w >> 10 & 3) * 8
                def f():
                    v = ror(R.r[m], rot) & (1 << bits) - 1; v = signed(v, bits) & M if sign else v
                    R.r[d] = v if n == 15 else v + R.r[n] & M
                return f
            return None
        if kind in (2, 3):
            size = 1 if w >> 22 & 1 else 4
            off = (lambda v=w & 0xfff: v) if kind == 2 else (lambda g=self.shifted(w & ~(1 << 25), pc): g()[0])
            pre, up, back, get = w >> 24 & 1, w >> 23 & 1, w >> 21 & 1, w >> 20 & 1
            def f():
                a = base(); e = a + (off() if up else -off()) & M; at = e if pre else a
                if get: v = R.load(at, size)
                else: R.store(at, size, R.r[d] if d != 15 else pc + 8)
                if not pre or back: R.r[n] = e
                if get: R.r[d] = v & -2 if d == 15 else v
            return f
        if kind == 4:
            regs = [i for i in range(16) if w >> i & 1]; k = 4 * len(regs)
            pre, up, back, get = w >> 24 & 1, w >> 23 & 1, w >> 21 & 1, w >> 20 & 1
            def f():
                b = R.r[n]; a = (b if up else b - k) + (4 if pre == up else 0); e = b + k if up else b - k
                if get:
                    v = [R.load(a + 4 * i, 4) for i in range(len(regs))]
                    if back: R.r[n] = e & M
                    for i, x in zip(regs, v): R.r[i] = x & -2 if i == 15 else x
                else:
                    for i, x in enumerate(regs): R.store(a + 4 * i, 4, R.r[x])
                    if back: R.r[n] = e & M
            return f
        return self.floating(w, n, d, m) if s in (10, 11) else None

    # floating point: S registers are kept as 32 bit patterns
    def fd(self, i): return struct.unpack('<d', struct.pack('<II', self.s[2 * i], self.s[2 * i + 1]))[0]
    def fd_set(self, i, x): self.s[2 * i], self.s[2 * i + 1] = struct.unpack('<II', struct.pack('<d', x))

    def floating(self, w, n, d, m):
        R, dbl = self, w >> 8 & 1
        N, D, K = w >> 7 & 1, w >> 22 & 1, w >> 5 & 1
        sn, sd, sm = n << 1 | N, d << 1 | D, m << 1 | K; dn, dd, dm = N << 4 | n, D << 4 | d, K << 4 | m
        if w >> 25 & 7 == 6:
            pre, up, back, get, off = w >> 24 & 1, w >> 23 & 1, w >> 21 & 1, w >> 20 & 1, (w & 255) * 4
            if not pre and not up and not back:                  # between two core registers and D
                if not dbl: return None
                def f():
                    if get: R.r[d], R.r[n] = R.s[2 * dm], R.s[2 * dm + 1]
                    else: R.s[2 * dm], R.s[2 * dm + 1] = R.r[d], R.r[n]
                return f
            first = 2 * dd if dbl else sd
            if pre and not back:
                count = 2 if dbl else 1
                def f():
                    b = (R.r[15] + 4 if n == 15 else R.r[n]); a = b + (off if up else -off)
                    for i in range(count):
                        if get: R.s[first + i] = R.load(a + 4 * i, 4)
                        else: R.store(a + 4 * i, 4, R.s[first + i])
                return f
            count = w & 255
            def f():
                b = R.r[n]; a = b if up else b - off
                for i in range(count):
                    if get: R.s[first + i] = R.load(a + 4 * i, 4)
                    else: R.store(a + 4 * i, 4, R.s[first + i])
                if back: R.r[n] = (b + off if up else b - off) & M
            return f
        if w >> 4 & 1:
            if w & 0x0fff0fff == 0x0ef10a10:
                def f():
                    if d == 15: R.n, R.z, R.c, R.v = R.fn, R.fz, R.fc, R.fv
                    else: R.r[d] = R.fn << 31 | R.fz << 30 | R.fc << 29 | R.fv << 28
                return f
            if w >> 21 & 7 == 0 and not dbl:
                def f():
                    if w >> 20 & 1: R.r[d] = R.s[sn]
                    else: R.s[sn] = R.r[d]
                return f
            return None
        get = (lambda i: R.fd(i)) if dbl else (lambda i: f32(R.s[i]))
        put = (lambda i, x: R.fd_set(i, x)) if dbl else (lambda i, x: R.s.__setitem__(i, u32(x)))
        a, t, b = (dn, dd, dm) if dbl else (sn, sd, sm)
        op, o6 = (w >> 23 & 1) << 2 | w >> 20 & 3, w >> 6 & 1
        if op == 7:
            if not o6:
                h = n << 4 | m; v = (h >> 7) << 31 | (0x3e000000 if h >> 6 & 1 else 0x40000000) | (h & 63) << 19
                x = f32(v)
                return lambda: put(t, x)
            e, top = n, w >> 7 & 1
            if e == 0 and not top: return (lambda: put(t, get(b)))
            if e == 0: return lambda: put(t, abs(get(b)))
            if e == 1 and not top: return lambda: put(t, -get(b))
            if e in (4, 5):
                def f():
                    x, y = get(t), 0.0 if e == 5 else get(b)
                    if x != x or y != y: R.fn, R.fz, R.fc, R.fv = 0, 0, 1, 1
                    else: R.fn, R.fz, R.fc, R.fv = int(x < y), int(x == y), int(x >= y), 0
                return f
            if e == 7 and top:
                return (lambda: R.s.__setitem__(sd, u32(R.fd(dm)))) if dbl else (lambda: R.fd_set(dd, f32(R.s[sm])))
            if e == 8: return lambda: put(t, float(signed(R.s[sm]) if top else R.s[sm]))
            if e in (12, 13):
                lim = (-2**31, 2**31 - 1) if e == 13 else (0, M)
                return lambda: R.s.__setitem__(sd, clamp(get(b), *lim) & M)
            return None
        def f():
            x, y = get(a), get(b)
            if op < 3:
                v = x * y if dbl else f32(u32(x * y))            # the product is rounded before it is added
                if o6: v = -v
                if op < 2: v += -get(t) if op else get(t)
            elif op == 3: v = x - y if o6 else x + y
            else: v = x / y if y else float('inf')
            put(t, v)
        return f if op < 5 else None
