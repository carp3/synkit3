# SPDX-License-Identifier: GPL-2.0-or-later
"""The compiled half of LLVM's libc++ (streams, locale, file system, regular expressions): its source for exactly the
compiler that is installed, from LLVM's own repository (Apache License 2.0 with LLVM Exceptions). Not part of synkit3."""
import hashlib, io, json, re, shutil, subprocess
from concurrent.futures import ThreadPoolExecutor
import fetch as F, toolchain as T

URL = 'https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-{}/libcxx/{}'
HERE = T.ROOT / 'llvm/libcxx' if T.BUNDLED else T.OUT / 'llvm'
SUMS = T.ROOT / 'tools/llvm-sums.json'                             # {version: {file: SHA-256}} of the versions that were tested
COMPILE = ['ios.cpp', 'ios.instantiations.cpp', 'iostream.cpp', 'locale.cpp', 'ostream.cpp', 'strstream.cpp', 'regex.cpp', 'random.cpp',
           'valarray.cpp', 'memory_resource.cpp', 'ryu/d2fixed.cpp', 'ryu/d2s.cpp', 'ryu/f2s.cpp', 'filesystem/directory_entry.cpp', 'filesystem/directory_iterator.cpp',
           'filesystem/filesystem_clock.cpp', 'filesystem/filesystem_error.cpp', 'filesystem/operations.cpp', 'filesystem/path.cpp']
OTHER = ['include/to_chars_floating_point.h'] + ['include/ryu/' + f for f in ('common.h', 'd2fixed.h', 'd2fixed_full_table.h', 'd2s.h', 'd2s_full_table.h', 'd2s_intrinsics.h', 'digit_table.h', 'f2s.h', 'ryu.h')] + ['iostream_init.h', 'std_stream.h', 'memory_resource_init_helper.h', 'include/atomic_support.h', 'include/config_elast.h', 'include/sso_allocator.h', 'filesystem/error.h',
         'filesystem/file_descriptor.h', 'filesystem/format_string.h', 'filesystem/path_parser.h', 'filesystem/posix_compat.h', 'filesystem/time_utils.h']


def version(tools):
    m = re.search(r'version (\d+\.\d+\.\d+)', subprocess.run([tools['clang'], '--version'], capture_output=True, text=True).stdout)
    if not m:
        raise T.ToolError('Cannot tell the version of ' + tools['clang'])
    return m[1]


def current(tools):
    """is what we have for the compiler that is installed now?"""
    f = HERE / 'version'
    return f.exists() and f.read_text() == version(tools) and all((HERE / 'src' / x).exists() for x in COMPILE + OTHER)


def source(tools):
    """-> folder with the source files for the installed compiler; fetches them if they are not there"""
    if current(tools):
        return HERE / 'src'
    fetch(version(tools), HERE)
    return HERE / 'src'


def fetch(v, to):
    sums = json.loads(SUMS.read_text()).get(v)
    print(f"  downloading the source of LLVM's C++ library {v} (1 MB)" + ('' if sums else ': this version is not tested with synkit3, going on anyway'))
    files = ['LICENSE.TXT'] + ['src/' + f for f in COMPILE + OTHER]

    def get(f):
        data = io.BytesIO()
        F.download(URL.format(v, f), data)
        return f, data.getvalue()
    with ThreadPoolExecutor(8) as ex:
        got = dict(ex.map(get, files))
    if sums:
        for f, data in got.items():
            if hashlib.sha256(data).hexdigest() != sums.get(f):
                raise T.ToolError(f"{f} of LLVM's C++ library {v} is not the expected file")
    new = to.with_name(to.name + '.new')
    shutil.rmtree(new, ignore_errors=True)
    for f, data in got.items():
        (new / f).parent.mkdir(parents=True, exist_ok=True)
        (new / f).write_bytes(data)
    (new / 'version').write_text(v)
    T.replace_folder(new, to)


def build(tools, obj):
    """-> object files"""
    src = source(tools)
    files = [src / f for f in COMPILE] + [T.SDK / 'src/cxxchars.cpp']
    out = [obj / 'llvm' / (f.parent.name + '_' + f.name + '.o') for f in files]
    T.compile_all(tools, list(zip(files, out)), show_warnings=False, extra=[
        '-std=gnu++23', '-w', '-fvisibility=hidden', '-fvisibility-inlines-hidden', '-D_LIBCPP_BUILDING_LIBRARY', '-D_LIBCPP_REMOVE_TRANSITIVE_INCLUDES',
        '-I' + str(src), '-include', str(T.SDK / 'src/llvm_compat.h')])
    return out
