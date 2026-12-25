# SPDX-License-Identifier: GPL-2.0-or-later
"""Read libraries out of a SYNC 3 firmware package. Nothing is changed in the package.

open_package(path)  -> Firmware (finds the package in a folder, unpacks apps.img into a cache file once)
Firmware.find(names) -> {name: bytes}: looks in the system partition, in the boot image and in every image
                        filesystem (IFS) stored on the partition.
"""
import contextlib, mmap, re, struct, tarfile, zipfile
from pathlib import Path

PACKAGE = re.compile(r'^([A-Z0-9]{4}-14G381-[A-Z]{1,3})(_\d+)?\.(tar\.gz|tgz)$', re.I)
TESTED = {'NU5T-14G381-AD': 'SYNC 3.4.23188', 'NU5T-14G381-AE': 'SYNC 3.4.26057'}


class FirmwareError(Exception):
    pass


# ---- compressed boot image (UCL NRV2B blocks)
def nrv2b(src, out):
    ip = bb = 0
    last = 1

    def bit():
        nonlocal bb, ip
        if bb & 0x7f:
            bb *= 2
        else:
            bb = src[ip] * 2 + 1
            ip += 1
        return (bb >> 8) & 1

    while True:
        while bit():
            out.append(src[ip])
            ip += 1
        off = 1
        while True:
            off = off * 2 + bit()
            if bit():
                break
        if off == 2:
            off = last
        else:
            off = (off - 3) * 256 + src[ip]
            ip += 1
            if off == 0xffffffff:
                return
            off += 1
            last = off
        n = bit()
        n = n * 2 + bit()
        if n == 0:
            n = 1
            while True:
                n = n * 2 + bit()
                if bit():
                    break
            n += 2
        n += off > 0xd00
        s = len(out) - off
        for k in range(n + 1):
            out.append(out[s + k])


STARTUP = struct.pack('<I', 0x00ff7eeb)


def ifs_image(data):
    """image filesystem of a boot image or IFS file, decompressed if needed"""
    i = data.find(STARTUP, 0, 4096)
    if i < 0:
        j = data.find(b'imagefs')
        if j < 0:
            raise FirmwareError('not an image filesystem')
        return data[j:]
    flags = data[i + 6]
    p = i + struct.unpack_from('<I', data, i + 32)[0]
    if not flags & 0x1c:
        return data[p:]
    out = bytearray()
    while p + 2 <= len(data):
        n = data[p] << 8 | data[p + 1]
        p += 2
        if n == 0:
            break
        nrv2b(data[p:p + n], out)
        p += n
    return bytes(out)


def ifs_files(img):
    """yield (path, offset, size) for the regular files of one image filesystem"""
    if img[:7] != b'imagefs':
        return
    end, p = struct.unpack_from('<II', img, 12)
    while p + 28 < end:
        size, _, _, mode = struct.unpack_from('<HHII', img, p)
        if size == 0:
            break
        if mode & 0o170000 == 0o100000:
            off, n = struct.unpack_from('<II', img, p + 24)
            yield img[p + 32:p + size].split(b'\0')[0].decode('latin1'), off, n
        p += (size + 3) & ~3


def all_ifs_files(data):
    """the same for an image and every image stored behind it in the same file"""
    img = ifs_image(data)
    for m in re.finditer(b'imagefs', img):
        sub = img[m.start():]
        if m.start() % 4 or len(sub) < 64:
            continue
        size, end, first = struct.unpack_from('<III', sub, 8)
        if not (0 < first < end <= size <= len(sub) + 4):
            continue
        for path, off, n in ifs_files(sub):
            yield path, sub, off, n


# ---- QNX6 filesystem (read only)
class Qnx6:
    def __init__(self, path):
        self.f = open(path, 'rb')
        self.d = mmap.mmap(self.f.fileno(), 0, access=mmap.ACCESS_READ)
        sb = self._super(0x2000)
        if sb is None:
            raise FirmwareError('no QNX6 filesystem in ' + str(path))
        self.bs, nb = struct.unpack_from('<I', sb, 48)[0], struct.unpack_from('<I', sb, 60)[0]
        other = self._super(0x3000 + nb * self.bs)
        if other and struct.unpack_from('<Q', other, 8)[0] > struct.unpack_from('<Q', sb, 8)[0]:
            sb = other
        self.inodes = self._tree(*self._root(sb, 72))
        self.names = self._tree(*self._root(sb, 72 + 160))

    def _super(self, off):
        b = self.d[off:off + 512]
        return b if len(b) == 512 and struct.unpack_from('<I', b)[0] == 0x68191122 else None

    def close(self):
        self.d.close()
        self.f.close()

    @staticmethod
    def _root(sb, o):
        return struct.unpack_from('<Q', sb, o)[0], struct.unpack_from('<16I', sb, o + 8), sb[o + 72]

    def _block(self, n):
        o = 0x3000 + n * self.bs
        return self.d[o:o + self.bs]

    def _tree(self, size, ptrs, levels):
        need, out = (size + self.bs - 1) // self.bs, []

        def walk(p, level):
            if len(out) >= need:
                return
            if p == 0xffffffff or level == 0:
                out.append(None if p == 0xffffffff else p)
                return
            for q in struct.unpack('<%dI' % (self.bs // 4), self._block(p)):
                walk(q, level - 1)
        for p in ptrs:
            walk(p, levels)
        return out

    def inode(self, n):
        o = (n - 1) * 128
        b = self._block(self.inodes[o // self.bs])[o % self.bs:][:128]
        return struct.unpack_from('<Q', b)[0], struct.unpack_from('<H', b, 32)[0], struct.unpack_from('<16I', b, 36), b[100]

    def read(self, n):
        size, _, ptrs, levels = self.inode(n)
        return b''.join(self._block(p) if p is not None else bytes(self.bs) for p in self._tree(size, ptrs, levels))[:size]

    def entries(self, n):
        d = self.read(n)
        for k in range(0, len(d) - 31, 32):
            ino, ln = struct.unpack_from('<IB', d, k)
            if not ino:
                continue
            if ln <= 27:
                name = d[k + 5:k + 5 + ln]
            else:
                b = self._block(self.names[struct.unpack_from('<I', d, k + 8)[0]])
                name = b[2:2 + struct.unpack_from('<H', b)[0]]
            if name not in (b'.', b'..'):
                yield name.decode('latin1'), ino

    def walk(self, n=1, at=''):
        for name, ino in self.entries(n):
            kind = self.inode(ino)[1] & 0o170000
            if kind == 0o040000:
                yield from self.walk(ino, at + name + '/')
            elif kind == 0o100000:
                yield at + name, ino


# ---- package
def find_package(path):
    p = Path(path).expanduser()
    if p.is_file():
        return p
    if not p.exists():
        raise FirmwareError(f'{p} does not exist')
    if p.is_dir():
        for f in sorted(p.rglob('*')):
            if f.is_file() and PACKAGE.match(f.name):
                return f
    raise FirmwareError(f'No SYNC 3 firmware package (like NU5T-14G381-AD.tar.gz) found in {p}')


@contextlib.contextmanager
def open_package(path):
    """(name, tar archive) of a package; it may still be inside the zip it was downloaded in"""
    if path.suffix.lower() != '.zip':
        with tarfile.open(path, 'r:gz') as t:
            yield path.name, t
        return
    with zipfile.ZipFile(path) as z:
        for m in z.infolist():
            name = re.split(r'[\\/]', m.filename)[-1]
            if PACKAGE.match(name):
                with z.open(m) as f, tarfile.open(fileobj=f, mode='r|gz') as t:
                    yield name, t
                return
    raise FirmwareError(f'No SYNC 3 firmware package (like NU5T-14G381-AD.tar.gz) in {path}')


def _wanted(have, wanted):
    """does the file name have match a wanted library (libx.so.1 also as libx.so or libx.so.1.2)?"""
    base = have.rsplit('/', 1)[-1]
    return next((w for w in wanted if base == w or w.startswith(base + '.') or base.startswith(w + '.')), None)


class Firmware:
    def __init__(self, package, cache, say=print):
        self.package, self.say = find_package(package), say
        cache = Path(cache)
        cache.mkdir(parents=True, exist_ok=True)
        self.image = cache / 'apps.img'
        self.boot = None
        with open_package(self.package) as (name, outer):
            m = PACKAGE.match(name)
            self.part = m.group(1).upper() if m else name
            for member in outer:
                name = member.name.rsplit('/', 1)[-1]
                if name == 'QNX-IFS':
                    self.boot = outer.extractfile(member).read()
                elif name == 'apps.tar.gz':
                    self._unpack(outer.extractfile(member))
        if self.boot is None or not self.image.exists():
            raise FirmwareError(f'{self.package.name} is not a complete SYNC 3 system package')

    def _unpack(self, stream):
        with tarfile.open(fileobj=stream, mode='r|gz') as inner:
            for m in inner:
                if m.name.rsplit('/', 1)[-1] != 'apps.img':
                    continue
                part, src, done = self.image.with_suffix('.part'), inner.extractfile(m), 0
                with open(part, 'wb') as f:
                    while chunk := src.read(8 << 20):
                        f.write(chunk)
                        done += len(chunk)
                        self.say(f'\r  unpacking the system image: {done * 100 // m.size:3d}%', end='', flush=True)
                self.say()
                part.replace(self.image)
                return

    def find(self, wanted):
        """{soname: bytes}; wanted are sonames such as libc.so.3"""
        out, images = {}, [('boot image', self.boot)]

        def take(path, data):
            w = _wanted(path, [w for w in wanted if w not in out])
            if w and data[:4] == b'\x7fELF':
                out[w] = data
        fs = Qnx6(self.image)
        try:
            self._search(fs, wanted, images, out, take)
        finally:
            fs.close()                                          # or Windows would not let us delete the image
        return out

    @staticmethod
    def _search(fs, wanted, images, out, take):
        for path, ino in fs.walk():
            if path.endswith(('.ifs', '-ifs')):
                images.append((path, ino))
            elif ('.so' in path and '/qt4/' not in path and _wanted(path, wanted)) or path.rsplit('/', 1)[-1] in wanted:
                take(path, fs.read(ino))
        for name, data in images:
            if len(out) == len(wanted):
                break
            data = fs.read(data) if isinstance(data, int) else data
            for path, sub, off, n in all_ifs_files(data):
                if ('.so' in path and _wanted(path, wanted)) or path.rsplit('/', 1)[-1] in wanted:
                    take(path, sub[off:off + n])
