# SPDX-License-Identifier: GPL-2.0-or-later
"""Downloads: always the same files, each with its checksum. And the compiler for Linux and Windows: LLVM, taken from the
llvm-mingw project's packages because they are small and have LLVM's C++ headers. Only the part synkit3 needs is unpacked."""
import hashlib, http.client, platform, re, shutil, sys, tarfile, time, urllib.request, zipfile
from pathlib import Path, PurePosixPath
import toolchain as T

LLVM = '23.1.7'
_MINGW = 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261202/llvm-mingw-20261202-ucrt-'
FILES = {                                                       # name: (address, SHA-256, MB)
    'compiler-linux-aarch64': (_MINGW + 'ubuntu-22.04-aarch64.tar.xz', 'b2cf20bc5e8ca2a1c9a15b4d060ab8de51cde47df4c98dd3eb4e7fab755bf4b7', 74),
    'compiler-linux-x86_64': (_MINGW + 'ubuntu-22.04-x86_64.tar.xz', 'a6e2251b0e80035795726afe6b8f5be7c095826ff28434188ce18c4b82f0802b', 80),
    'compiler-windows-x86_64': (_MINGW + 'x86_64.zip', '89853ceeae5863c9e69b13576d0da910b586aff5b250a3a4c2951cd71b497158', 182),
    'python-windows-x86_64': ('https://www.python.org/ftp/python/3.14.2/python-3.14.2-embed-amd64.zip', 'f05e28d161c6b15af64a7cb7f08b4a22b3a6b03eee71baee24ea557b3bdd5798', 11),
    'qt-source': ('https://download.qt.io/new_archive/qt/5.6/5.6.3/submodules/qtbase-opensource-src-5.6.3.tar.xz', 'fef48529a6fc2617a30d75d952cb327c6be341fd104154993922184b3b3b4da1', 46),
}


def sha256(path):
    with open(path, 'rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def download(url, to):
    """to: an open file. A connection can break: five attempts, with longer and longer breaks"""
    for left in (4, 3, 2, 1, 0):
        try:
            to.seek(0)
            to.truncate()
            with urllib.request.urlopen(url, timeout=60) as r:
                shutil.copyfileobj(r, to, 1 << 20)
            return
        except (OSError, http.client.HTTPException) as e:
            if not left:
                raise T.ToolError(f'Cannot download {url}: {e}')
            time.sleep(3 * 2 ** (4 - left))                     # 3, 6, 12, 24 seconds


def get(name, cache, given=None):
    """-> path of the file; from `cache`, or `given`, or downloaded"""
    url, want, mb = FILES[name]
    path = Path(given).expanduser() if given else Path(cache) / url.rsplit('/', 1)[1]
    if not path.exists():
        if given:
            raise T.ToolError(f'{path} does not exist')
        path.parent.mkdir(parents=True, exist_ok=True)
        part = path.with_name(path.name + '.part')
        print(f'  downloading {url} ({mb} MB)', flush=True)
        with open(part, 'wb') as f:
            download(url, f)
        part.replace(path)
    have = sha256(path)
    if have != want:
        raise T.ToolError(f'{path} is not the expected file (SHA-256 {have}). Delete it and try again.')
    return path


# file in the package -> where it goes
_KEEP = [(re.compile(a), b) for a, b in (
    (r'bin/clang-\d+(\.exe)?$', r'bin/clang\1'), (r'bin/lld$', 'bin/ld.lld'), (r'bin/(ld\.lld\.exe|llvm-ar(\.exe)?)$', r'bin/\1'),
    (r'bin/((libLLVM-\d+|libclang-cpp|libc\+\+|libunwind|libwinpthread-1|zlib1|libzstd)\.dll)$', r'bin/\1'),
    (r'lib/((libLLVM|libclang-cpp)\.so\.[\d.]+)$', r'lib/\1'),
    (r'(lib/clang/\d+/include/.+)$', r'\1'), (r'(?:generic-w64-mingw32/)?(include/c\+\+/v1/.+)$', r'\1'), (r'(LICENSE\.TXT)$', r'\1'), (r'x86_64-w64-mingw32/share/mingw32/(COPYING.*)$', r'\1'))]


def _place(name):
    inside = str(PurePosixPath(*PurePosixPath(name).parts[1:]))
    for pattern, to in _KEEP:
        if m := pattern.match(inside):
            return m.expand(to)
    return None


def unpack_compiler(package, to):
    """the needed part of an llvm-mingw package"""
    new = Path(to).with_name(Path(to).name + '.new')
    shutil.rmtree(new, ignore_errors=True)

    def put(name, stream, program):
        f = new / name
        f.parent.mkdir(parents=True, exist_ok=True)
        with stream, open(f, 'wb') as out:
            shutil.copyfileobj(stream, out)
        if program:
            f.chmod(0o755)
    if package.suffix == '.zip':
        with zipfile.ZipFile(package) as z:
            for m in z.infolist():
                if not m.is_dir() and (at := _place(m.filename)):
                    put(at, z.open(m), False)
        shutil.copy(new / 'bin/clang.exe', new / 'bin/clang++.exe')      # the name tells it the language
    else:
        with tarfile.open(package) as t:
            for m in t:
                if m.isfile() and (at := _place(m.name)):
                    put(at, t.extractfile(m), at.startswith('bin/'))
        shutil.copy(new / 'bin/clang', new / 'bin/clang++')
    T.replace_folder(new, to)


def compiler():
    """before setup: get a compiler if this computer has none that fits (Linux)"""
    try:
        return T.find_tools()
    except T.ToolError:
        machine = {'arm64': 'aarch64', 'amd64': 'x86_64'}.get(platform.machine().lower(), platform.machine().lower())
        name = f"compiler-{'windows' if T.WINDOWS else 'linux'}-{machine}"
        if sys.platform == 'darwin' or name not in FILES:
            raise
    package = get(name, T.OUT / 'cache')
    print('  unpacking the compiler', flush=True)
    unpack_compiler(package, T.COMPILER)
    package.unlink()
    return T.find_tools()
