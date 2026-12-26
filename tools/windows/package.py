#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Make dist/synkit3-windows.zip: synkit3 with everything it needs on Windows (compiler, Qt's headers and moc, Python).
Runs on macOS and Linux, needs a compiler as for synkit3 itself. The parts are downloaded, never kept in the repository.

  python3 tools/windows/package.py [folder for the downloads]
"""
import os, re, shutil, sys, zipfile
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import fetch, llvm, qt, toolchain as T

HERE = Path(__file__).resolve().parent
CACHE = Path(sys.argv[1]) if len(sys.argv) > 1 else T.OUT / 'cache'
DIST = T.ROOT / 'dist'
TOP = DIST / 'synkit3-windows'
OURS = ['synkit', 'README.md', 'NOTICE', 'LICENSE-MIT.txt', 'LICENSE-GPL-2.0.txt', 'LICENSE-APACHE-2.0-LLVM.txt', 'sdk', 'tools', 'templates', 'examples', 'tests', 'docs']


def cross_compiler(package):
    """a compiler command that makes Windows programs here, with headers and libraries of the Windows package"""
    root = DIST / 'sysroot'
    want = re.compile(r'[^/]+/((include|x86_64-w64-mingw32/(include|lib)|lib/clang/\d+/(include|lib/windows))/.+)')
    with zipfile.ZipFile(package) as z:
        for m in z.infolist():
            if not m.is_dir() and (at := want.fullmatch(m.filename)):
                f = root / at[1]
                f.parent.mkdir(parents=True, exist_ok=True)
                f.write_bytes(z.read(m))
    t = fetch.compiler()
    if llvm.version(t) != fetch.LLVM:
        print(f'note: the compiler here is {llvm.version(t)}, the one in the package {fetch.LLVM}')
    resources = next((root / 'lib/clang').iterdir())
    return [t['clangxx'], '--no-default-config', '-target', 'x86_64-w64-windows-gnu', f'--sysroot={root}', '-resource-dir', str(resources), '-stdlib=libc++',
            '-rtlib=compiler-rt', '-unwindlib=libunwind', f"--ld-path={t['lld']}", '-Wno-unused-command-line-argument']


def main():
    if T.BUNDLED:
        sys.exit('This is the Windows package already.')
    shutil.rmtree(DIST, ignore_errors=True)
    TOP.mkdir(parents=True)
    for name in OURS:
        if (T.ROOT / name).is_dir():
            shutil.copytree(T.ROOT / name, TOP / name, ignore=shutil.ignore_patterns('build', '__pycache__', '.DS_Store', '._*'))
        else:
            shutil.copy(T.ROOT / name, TOP / name)
    (TOP / 'bin').mkdir()
    for f in [*HERE.glob('*'), HERE / 'bin/synkit.cmd']:
        if f.suffix in ('.cmd', '.txt'):
            (TOP / f.relative_to(HERE)).write_bytes(f.read_bytes().replace(b'\r\n', b'\n').replace(b'\n', b'\r\n'))
    print('compiler')
    package = fetch.get('compiler-windows-x86_64', CACHE)
    fetch.unpack_compiler(package, TOP / 'llvm')
    llvm.fetch(fetch.LLVM, TOP / 'llvm/libcxx')
    print('Python')
    with zipfile.ZipFile(fetch.get('python-windows-x86_64', CACHE)) as z:
        z.extractall(TOP / 'python')
    print('Qt')
    source = fetch.get('qt-source', CACHE)
    qt.make(source, TOP / 'qt', 'win32', cross_compiler(package))
    shutil.rmtree(DIST / 'sysroot')
    files = sorted(f for f in TOP.rglob('*') if f.is_file())
    # Names of folders here must not end up in the package. What was downloaded has those of LLVM's own build computer: a GitHub
    # one, whose home folder is called like that of the computer this runs on at GitHub. There, look for our own folder only.
    private = str(T.ROOT if os.environ.get('GITHUB_ACTIONS') else Path.home()).encode()
    home = [f for f in files if not {TOP / 'llvm', TOP / 'python'} & set(f.parents) and private in f.read_bytes()]
    if home:
        sys.exit('Folder names of this computer are in: ' + ', '.join(str(f.relative_to(TOP)) for f in home[:5]))
    out = DIST / 'synkit3-windows.zip'
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in files:
            z.write(f, f.relative_to(DIST))
    longest = max(len(str(f.relative_to(DIST))) for f in files)
    print(f'{out}: {out.stat().st_size >> 20} MB, {len(files)} files, {sum(f.stat().st_size for f in files) >> 20} MB unpacked, longest path {longest}')


if __name__ == '__main__':
    try:
        main()
    except T.ToolError as e:
        if os.environ.get('GITHUB_ACTIONS'):
            print(f'::error::{e}')                               # readable on the page of the run
        sys.exit(f'package: {e}')
