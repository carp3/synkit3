# SPDX-License-Identifier: GPL-2.0-or-later
"""Qt 5.6.3 for building: the headers of QtCore and QtGui and the moc tool, from Qt's own source package (LGPL).
The programs then use the Qt libraries that are on the unit."""
import os, re, shutil, subprocess, sys, tarfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import fetch, toolchain as T

NAME = 'qtbase-opensource-src-5.6.3'
CONFIG_H = '''#define QT_VERSION_MAJOR 5
#define QT_VERSION_MINOR 6
#define QT_VERSION_PATCH 3
#define QT_VERSION_STR "5.6.3"
'''
# Current clang no longer accepts T(-1) for an enum in a constant expression (QtPrivate::is_unsigned).
PATCH_OLD = '(T(0) < T(-1))'
PATCH_NEW = '''
// changed by synkit3: T(-1) of an enum is not a constant expression in current clang
template <typename T, bool E = __is_enum(T)> struct qt_enum_unsigned { static const bool value = T(0) < T(-1); };
template <typename T> struct qt_enum_unsigned<T, true> { typedef __underlying_type(T) U; static const bool value = U(0) < U(-1); };
'''


def _patch(src):
    p = src / 'src/corelib/global/qtypetraits.h'
    s = p.read_text()
    if s.count(PATCH_OLD) != 1:
        raise T.ToolError('Qt header patch does not fit: ' + str(p))
    s = s.replace(PATCH_OLD, 'qt_enum_unsigned<T>::value').replace('namespace QtPrivate {', 'namespace QtPrivate {' + PATCH_NEW, 1)
    p.write_text(s)
    # only for moc on Intel processors: clang has these two as macros now, Qt defines functions with the same names
    p = src / 'src/corelib/tools/qsimd_p.h'
    s, mark = p.read_text(), '// GCC only added it in version 4.5\n'
    if s.count(mark) != 1:
        raise T.ToolError('Qt header patch does not fit: ' + str(p))
    p.write_text(s.replace(mark, mark + '#undef _bit_scan_reverse\n#undef _bit_scan_forward\n'))


# what differs: files of bootstrap.pro to leave out, folder in mkspecs, options for the linker
SYSTEMS = {
    'darwin': (r'_win|qsystemlibrary|standardpaths_unix', 'macx-clang', ['-framework', 'Foundation', '-framework', 'CoreServices']),
    'linux': (r'_win|qsystemlibrary|_mac', 'linux-g++', []),
    'win32': (r'_unix|_mac', 'win32-g++', ['-static', '-luser32', '-lole32', '-ladvapi32', '-lshell32']),
}


def host_compiler():
    """for programs that run on this computer (ours makes programs for the unit)"""
    if sys.platform == 'darwin':
        return ['/usr/bin/clang++']
    found = next((c for c in ('c++', 'g++', 'clang++') if shutil.which(c)), None)
    if not found:
        raise T.ToolError("A C++ compiler for this computer is needed to build Qt's moc tool. Debian and Ubuntu: sudo apt install g++   Fedora: sudo dnf install gcc-c++")
    return [found]


def _build_moc(src, work, out, system, cxx):
    leave_out, spec, libs = SYSTEMS[system]
    pro = (src / 'src/tools/bootstrap/bootstrap.pro').read_text()
    skip = re.compile(leave_out + r'|zlib|qdom|qxml\.cpp')
    files = [(src / 'src/tools/bootstrap' / m).resolve() for m in re.findall(r'\.\./\.\./(?:corelib|xml)/\S+\.(?:cpp|mm)', pro) if not skip.search(m)]
    files += [src / 'src/tools/moc' / (f + '.cpp') for f in ('moc', 'preprocessor', 'generator', 'parser', 'token', 'main')]
    inc = work / 'inc'
    (inc / 'QtCore').mkdir(parents=True, exist_ok=True)
    (inc / 'QtCore/qconfig.h').write_text(CONFIG_H + '#define QT_REDUCE_EXPORTS\n')
    (inc / 'QtCore/qfeatures.h').write_text('')
    (inc / 'qplatformdefs.h').write_text(f'#include "{(src / "mkspecs" / spec / "qplatformdefs.h").as_posix()}"\n')
    defs = ('QT_BOOTSTRAPPED QT_LITE_UNICODE QT_NO_CAST_TO_ASCII QT_NO_CODECS QT_NO_DATASTREAM QT_NO_LIBRARY QT_NO_QOBJECT '
            'QT_NO_SYSTEMLOCALE QT_NO_THREAD QT_NO_UNICODETABLES QT_NO_USING_NAMESPACE QT_NO_DEPRECATED QT_NO_TRANSLATION '
            'QT_CRYPTOGRAPHICHASH_ONLY_SHA1 QT_NO_CAST_FROM_ASCII QT_MOC QT_NO_COMPRESS QT_BUILD_BOOTSTRAP_LIB QT_USE_QSTRINGBUILDER').split() + (['UNICODE', '_UNICODE'] if system == 'win32' else [])
    base = src / 'include'
    flags = ['-std=gnu++11', '-w', '-O1', f'-ffile-prefix-map={src}=qt'] + ['-D' + d for d in defs]
    flags += ['-I' + str(p) for p in (inc, inc / 'QtCore', base, base / 'QtCore', base / 'QtCore/5.6.3', base / 'QtCore/5.6.3/QtCore', src / 'src/tools/moc', src / 'mkspecs' / spec)]

    def one(f):
        o = work / (f.name + '.o')
        r = subprocess.run([*cxx, *flags, '-c', str(f), '-o', str(o)], capture_output=True, text=True)
        return f, o, r
    with ThreadPoolExecutor(max(2, (os.cpu_count() or 4) - 2)) as ex:
        done = list(ex.map(one, files))
    for f, _, r in done:
        if r.returncode:
            raise T.ToolError(f'building moc: {f.name}\n{r.stderr[:2000]}')
    T.run([*cxx, '-o', out, *[o for _, o, _ in done], *libs], 'linking moc')


def setup(given=None):
    if T.BUNDLED:
        return
    package = fetch.get('qt-source', T.OUT / 'cache', given)
    make(package, T.QT, 'linux' if sys.platform.startswith('linux') else sys.platform, host_compiler())


def make(package, to, system, cxx):
    """the folder `to`: headers, and moc for `system`, built with the compiler `cxx`"""
    if system not in SYSTEMS:
        raise T.ToolError(f'synkit3 does not know this system: {system}')
    work = to.with_name('work-qt')
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    print('  unpacking Qt')
    want = re.compile(r'^[^/]+/(include/Qt(Core|Gui)(/|$)|src/(corelib|gui|xml|tools/(bootstrap|moc))/|src/3rdparty/(angle/include|freebsd|zlib|forkfd|harfbuzz|md4|md5|sha1|sha3)|mkspecs/(macx-clang|linux-g\+\+|win32-g\+\+|common)/|LICENSE|LGPL_EXCEPTION)')
    with tarfile.open(package, 'r:xz') as tar:
        tar.extractall(work, [m for m in tar if want.match(m.name)], filter='data')
    src = (work / NAME).resolve()
    _patch(src)
    new = to.with_name(to.name + '.new')
    shutil.rmtree(new, ignore_errors=True)
    (new / 'bin').mkdir(parents=True)
    print('  building moc')
    _build_moc(src, work, new / ('bin/moc.exe' if system == 'win32' else 'bin/moc'), system, cxx)
    # include/ holds forwarding headers to ../../src/..., so both go along
    for module, part in (('QtCore', 'corelib'), ('QtGui', 'gui')):
        shutil.copytree(src / 'include' / module, new / 'include' / module)
        for h in (src / 'src' / part).rglob('*.h'):
            copy = new / 'src' / part / h.relative_to(src / 'src' / part)
            copy.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(h, copy)
    for f in list(src.glob('LICENSE*')) + list(src.glob('LGPL*')):
        shutil.copy(f, new / f.name)
    (new / 'config/QtCore').mkdir(parents=True)
    (new / 'config/QtCore/qconfig.h').write_text(CONFIG_H + '#define QT_REDUCE_RELOCATIONS\n#define QT_OPENGL_ES\n#define QT_OPENGL_ES_2\n')
    (new / 'config/QtCore/qfeatures.h').write_text('')
    for d in ('EGL', 'GLES2', 'KHR'):                              # Khronos' own headers, shipped with Qt's source
        shutil.copytree(src / 'src/3rdparty/angle/include' / d, new / 'khronos' / d)
    # window handles are plain pointers on the unit
    p = new / 'khronos/EGL/eglplatform.h'
    p.write_text('#ifndef __eglplatform_h_\n#define __eglplatform_h_\n/* written by synkit3 for the unit */\n#include <KHR/khrplatform.h>\n#define EGLAPI KHRONOS_APICALL\n#define EGLAPIENTRY KHRONOS_APIENTRY\n#define EGLAPIENTRYP EGLAPIENTRY*\n'
                 'typedef int EGLNativeDisplayType;\ntypedef void *EGLNativePixmapType;\ntypedef void *EGLNativeWindowType;\ntypedef khronos_int32_t EGLint;\n#endif\n')
    T.replace_folder(new, to)
    shutil.rmtree(work)
