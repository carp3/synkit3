# SPDX-License-Identifier: GPL-2.0-or-later
"""Where things are, and how the compiler and linker are called."""
import json, os, shlex, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SDK = ROOT / 'sdk'
OUT = Path(os.environ.get('SYNKIT_OUT') or ROOT / 'out')       # everything made on this computer; never published
STUBS, LIB, CONFIG = OUT / 'stubs', OUT / 'lib', OUT / 'config.json'
# The Windows package has the compiler, its library's source and Qt with it; elsewhere setup puts them into out/
BUNDLED = (ROOT / 'llvm/bin').is_dir() and (ROOT / 'qt/bin').is_dir()
QT = ROOT / 'qt' if BUNDLED else OUT / 'qt'
COMPILER = ROOT / 'llvm' if BUNDLED else OUT / 'compiler'
WINDOWS = os.name == 'nt'
EXE = '.exe' if WINDOWS else ''


def _command():
    """how the user calls us, for messages: `synkit` if that is this one in every folder"""
    if WINDOWS:
        return 'synkit' if any(p and Path(p) == ROOT / 'bin' for p in os.environ.get('PATH', '').split(';')) else '.\\synkit'
    found = shutil.which('synkit')
    return 'synkit' if found and Path(found).resolve() == ROOT / 'synkit' else './synkit'


COMMAND = _command()
VERSION = '0.1.1'
SETUP = '0.1.0'                     # the version whose setup is still good; raise it when setup makes something different

ARCH = ['-target', 'armv7-none-eabi', '-march=armv7-a', '-mtune=cortex-a15', '-mfloat-abi=softfp', '-mfpu=vfpv3-d16',
        '-mno-unaligned-access']
COMMON = ARCH + ['-D__QNXNTO__', '-D__SYNKIT__=1', '-fPIC', '-O2', '-fno-builtin', '-femulated-tls', '-ffunction-sections', '-fdata-sections',
                 '-nostdlibinc', '-Wno-unused-command-line-argument']
CXX = ['-std=gnu++17', '-nostdinc++', '-fexceptions', '-frtti', '-fno-sized-deallocation']
# --no-rosegment: the unit's loader looks for the exception tables in the segment that holds the code
LINK = ['-m', 'armelf_linux_eabi', '-z', 'max-page-size=4096', '-z', 'norelro', '-z', 'noseparate-code', '--no-rosegment',
        '--hash-style=sysv', '--wrap=pthread_create', '-z', 'nognustack', '--gc-sections', '--image-base=0x100000',
        '--dynamic-linker=/usr/lib/ldqnx.so.2']

verbose = False                     # show every command (--verbose)


def show(what, cmd):
    if verbose:
        print(f'\n[{what}]\n' + ' '.join(shlex.quote(str(c)) for c in cmd), flush=True)


class ToolError(Exception):
    pass


def short(path):
    """a path for messages: from here if that is shorter"""
    try:
        return min(os.path.relpath(path), str(path), key=len)
    except ValueError:                                              # Windows: on another drive
        return str(path)


def replace_folder(new, old):
    """put the finished folder in place of the old one"""
    shutil.rmtree(old, ignore_errors=True)
    for i in range(20):
        try:
            return Path(new).replace(old)
        except PermissionError:                                     # Windows: a virus scanner is still reading new files
            if i == 19: raise
            time.sleep(0.5)


def _brew(formula):
    for prefix in ('/opt/homebrew/opt', '/usr/local/opt'):
        if (Path(prefix) / formula).is_dir():
            return Path(prefix) / formula
    return None


def find_tools():
    """{clang, clangxx, ar, lld, cxxinc}; needs LLVM's own clang (Apple's has no C++ headers we can use)"""
    if os.environ.get('SYNKIT_LLVM'):
        llvm = Path(os.environ['SYNKIT_LLVM'])
    else:
        llvm = COMPILER if (COMPILER / 'bin').is_dir() else _brew('llvm')
    if not llvm or not (llvm / ('bin/clang' + EXE)).exists():
        raise ToolError('LLVM is missing. ' + ('Install it with:  brew install llvm lld' if sys.platform == 'darwin' else f'Get it with:  {COMMAND} setup PATH-TO-FIRMWARE-PACKAGE'))
    lld = llvm / ('bin/ld.lld' + EXE)
    if not lld.exists():
        lld = (_brew('lld') or Path('/none')) / 'bin/ld.lld'
    if not lld.exists():
        found = shutil.which('ld.lld')
        if not found:
            raise ToolError('The linker lld is missing.' + (' Install it with:  brew install lld' if sys.platform == 'darwin' else ''))
        lld = Path(found)
    inc = llvm / 'include/c++/v1'
    if not (inc / 'vector').exists():
        raise ToolError(f'No C++ headers in {inc}')
    return {'clang': str(llvm / ('bin/clang' + EXE)), 'clangxx': str(llvm / ('bin/clang++' + EXE)), 'ar': str(llvm / ('bin/llvm-ar' + EXE)),
            'lld': str(lld), 'cxxinc': str(inc)}


def config():
    try:
        return json.loads(CONFIG.read_text())
    except (OSError, ValueError):
        return {}


def save_config(**kv):
    OUT.mkdir(parents=True, exist_ok=True)
    CONFIG.write_text(json.dumps({**config(), **kv}, indent=1) + '\n')


def need_setup():
    if config().get('setup') != SETUP:
        raise ToolError(f'Not set up yet. Run:  {COMMAND} setup PATH-TO-FIRMWARE-PACKAGE')


def include_flags(t, cxx, qt):
    f = []
    if cxx:
        f += ['-I' + str(SDK / 'include/cxx'), '-isystem', t['cxxinc']]
    f += ['-isystem', str(SDK / 'include/libc'), '-I' + str(SDK / 'include')]
    khr = QT / 'khronos'
    if khr.is_dir():
        f += ['-isystem', str(khr)]
    if qt:
        base = QT / 'include'
        f += ['-isystem', str(QT / 'config'), '-isystem', str(QT / 'config/QtCore'), '-isystem', str(base)]
        f += [x for m in ('QtCore', 'QtGui', 'QtNetwork') for x in ('-isystem', str(base / m))]
        f += ['-DQT_NO_KEYWORDS_CHECK', '-DQT_NO_DEBUG']         # as the unit's Qt is built; the checks would also put paths into the app
    return f


def compile_one(t, src, obj, qt=False, extra=()):
    cxx = src.suffix in ('.cpp', '.cc', '.cxx')
    obj.parent.mkdir(parents=True, exist_ok=True)
    cmd = [t['clangxx' if cxx else 'clang']] + COMMON + (CXX if cxx else ['-std=gnu11']) + include_flags(t, cxx, qt)
    # no folder names of this computer (they often hold a person's name) in what gets published; the last match counts
    cmd += [f'-ffile-prefix-map={a}={b}' for a, b in ((Path.home(), '~'), (ROOT, 'synkit3'), (src.parent, '.'))]
    cmd += [*extra, '-c', str(src), '-o', str(obj)]
    show(f'compile {src.name}', cmd)
    r = subprocess.run(cmd, capture_output=True, text=True)
    return src, r.returncode, r.stderr


def compile_all(t, jobs, qt=False, extra=(), show_warnings=True):
    """jobs: [(source, object)]"""
    with ThreadPoolExecutor(max(2, (os.cpu_count() or 4) - 2)) as ex:
        results = list(ex.map(lambda j: compile_one(t, j[0], j[1], qt, extra), jobs))
    for src, code, err in results:
        if err and (code or show_warnings):
            sys.stderr.write(err)
    if any(code for _, code, _ in results):
        raise ToolError('compilation failed')


def run(cmd, what):
    show(what, cmd)
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if r.returncode:
        raise ToolError(f'{what} failed:\n{r.stderr or r.stdout}')
    return r.stdout
