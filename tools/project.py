# SPDX-License-Identifier: GPL-2.0-or-later
"""Setting up the SDK's own libraries, and building apps."""
import json, re, shutil, struct
from pathlib import Path
import arm, llvm, signals, stubs, toolchain as T
from firmware import Firmware, TESTED

LIBS = ['libc.so.3', 'libm.so.2', 'libsocket.so.3', 'libcpp.so.4', 'libasound.so.2', 'libscreen.so.1', 'libEGL.so.1',
        'libGLESv2.so.1', 'libQt5Core.so.5', 'libQt5Gui.so.5', 'libQt5Qml.so.5', 'libQt5Quick.so.5', 'libQt5Network.so.5']
NAMES = Path(__file__).with_name('names')                     # libc.txt ...: written by tools/names.py
SERVICE = 'VS_CANShadow'                                      # Ford's program that takes the car's messages apart
NAME = re.compile(r'^[a-z][a-z0-9-]{0,30}$')
HOOKS = ['g_PasLogParams', 'g_PasVersion', '_Z14PasOnDebugDumpPv', '_Z9PasOnStopPv', '_Z10PasOnStartPv', '_Z12PasOnDestroyPv',
         '_Z23PasSSFrameworkInterfacePv', '_Z19PasOnInitializationPv', '_Z21PasCreateStateMachinePv']


def setup_firmware(tools, package, keep):
    fw = Firmware(package, T.OUT / 'cache')
    note = TESTED.get(fw.part)
    print(f'  firmware {fw.part}' + (f' ({note})' if note else ': not tested with synkit3, going on anyway'))
    found = fw.find([*LIBS, SERVICE])
    missing = [n for n in LIBS if n not in found]
    if missing:
        raise T.ToolError('Not found in the firmware: ' + ', '.join(missing))
    shutil.rmtree(T.STUBS, ignore_errors=True)
    T.STUBS.mkdir(parents=True)
    for n in LIBS:
        stubs.make(tools['clang'], tools['lld'], n, stubs.usable(n, found[n]), T.STUBS)
    print(f'  {len(LIBS)} libraries read')
    make_signals(found.get(SERVICE))
    if not keep:
        fw.image.unlink()
    return fw.part


def setup_names(tools):
    """without a firmware package: the names of the unit's functions come from tools/names/"""
    shutil.rmtree(T.STUBS, ignore_errors=True)
    T.STUBS.mkdir(parents=True)
    for n in LIBS:
        stubs.make(tools['clang'], tools['lld'], n, stubs.listed(NAMES / (n.split('.')[0] + '.txt')), T.STUBS)


def make_signals(program):
    """the car's signals: out/signals.c for the library, out/signals.json for `synkit signals`. False: there is no firmware"""
    try:
        if program is False: table = []
        elif program is None: raise arm.Fault('not in this firmware')
        else: table = signals.extract(program)
    except (arm.Fault, KeyError, ValueError, struct.error) as e:
        print(f"  the car's signals could not be read ({e}); everything else works"); table = []
    else:
        if program: print(f"  {sum(len(m['signals']) for m in table)} signals of the car in {sum(1 for m in table if m['signals'])} messages")
    T.OUT.mkdir(parents=True, exist_ok=True)
    (T.OUT / 'signals.json').write_text(json.dumps(table))
    (T.OUT / 'signals.c').write_text(signals.source(table))


def moc(header, out):
    out.parent.mkdir(parents=True, exist_ok=True)
    T.run([T.QT / ('bin/moc' + T.EXE), header, '-o', out], f'moc {Path(header).name}')
    return out


def build_sdk(tools):
    src, obj = T.SDK / 'src', T.OUT / 'obj'
    shutil.rmtree(obj, ignore_errors=True)
    if not (T.OUT / 'signals.c').exists(): make_signals(False)     # set up by an older synkit3
    T.compile_all(tools, [(src / f, obj / (f + '.o')) for f in ('start.c', 'rt.c', 'tls.c', 'stop.c', 'gfx.c', 'audio.c', 'camera.c', 'usb.c', 'signals.c', 'car.cpp')])
    T.compile_all(tools, [(T.OUT / 'signals.c', obj / 'signals_table.c.o')], extra=['-I' + str(src)])
    hidden = ['-fvisibility=hidden', '-fvisibility-inlines-hidden']
    T.compile_all(tools, [(src / f, obj / (f + '.o')) for f in ('cxxrt.cpp', 'cxxthread.cpp', 'cxxwide.cpp')], extra=hidden)
    T.compile_all(tools, [(src / 'cxxsync20.cpp', obj / 'cxxsync20.cpp.o')], extra=[*hidden, '-std=gnu++20'])
    streams = llvm.build(tools, obj)
    m = moc(src / 'qml_car.h', obj / 'moc_qml_car.cpp')
    T.compile_all(tools, [(src / 'qml.cpp', obj / 'qml.cpp.o'), (src / 'qml_main.cpp', obj / 'qml_main.cpp.o'), (m, obj / 'moc_qml_car.o')],
                  qt=True, extra=['-I' + str(src)])
    shutil.rmtree(T.LIB, ignore_errors=True)
    T.LIB.mkdir(parents=True)
    shutil.copy(obj / 'start.c.o', T.LIB / 'start.o')
    for lib, parts in (('libsynkit.a', ['rt.c.o', 'tls.c.o', 'cxxthread.cpp.o', 'cxxsync20.cpp.o', 'cxxwide.cpp.o', 'stop.c.o', 'gfx.c.o', 'audio.c.o', 'camera.c.o', 'usb.c.o', 'signals.c.o', 'signals_table.c.o', 'car.cpp.o', 'cxxrt.cpp.o']),
                       ('libsynkitcxx.a', streams),
                       ('libsynkitqml.a', ['qml.cpp.o', 'moc_qml_car.o']), ('libsynkitqmlmain.a', ['qml_main.cpp.o'])):
        T.run([tools['ar'], 'rcs', T.LIB / lib, *[obj / p for p in parts]], 'making ' + lib)


def uses_signals(folder):
    files = [f for d in ('src', 'files') for f in (folder / d).rglob('*') if f.suffix in ('.c', '.cpp', '.cc', '.cxx', '.h', '.qml', '.js')]
    return any(re.search(r'\bsynkit_signal\w*\s*\(|\bcar\.(watch|value)\s*\(', f.read_text(errors='replace')) for f in files)


def load(folder):
    folder = Path(folder).resolve()
    f = folder / 'synkit.json'
    if not f.exists():
        raise T.ToolError(f'{folder} is not a synkit project (no synkit.json)')
    try:
        p = json.loads(f.read_text())
    except ValueError as e:
        raise T.ToolError(f'{f}: {e}')
    if not NAME.match(str(p.get('name', ''))):
        raise T.ToolError(f'{f}: "name" must be lower-case letters, digits and -, starting with a letter')
    if p.get('kind') not in ('qml', 'qt', 'native'):
        raise T.ToolError(f'{f}: "kind" must be "qml", "qt" or "native"')
    return folder, p


def build(folder):
    """-> (project, folder with everything the app needs on the unit)"""
    T.need_setup()
    tools = T.find_tools()
    folder, p = load(folder)
    built = T.LIB / 'libsynkitqmlmain.a'                     # the last one made; synkit3 itself was updated since?
    if not built.exists() or not llvm.current(tools) or any(f.stat().st_mtime > built.stat().st_mtime for f in T.SDK.rglob('*') if f.is_file()):
        print("synkit3's own library changed: building it again")
        build_sdk(tools)
    firmware = T.config().get('firmware')
    if not firmware and any(f.stat().st_mtime > (T.STUBS / LIBS[-1]).stat().st_mtime for f in NAMES.iterdir()): setup_names(tools)
    out = folder / 'build'
    qt = p['kind'] != 'native'
    srcdir = folder / 'src'
    sources = sorted(f for f in srcdir.rglob('*') if f.suffix in ('.c', '.cpp', '.cc', '.cxx')) if srcdir.is_dir() else []
    if p['kind'] == 'qml' and sources:
        raise T.ToolError('kind "qml" has no C++ sources; use "kind": "qt" in synkit.json')
    if p['kind'] != 'qml' and not sources:
        raise T.ToolError(f'no sources in {srcdir}')
    obj = out / 'obj'
    shutil.rmtree(obj, ignore_errors=True)
    jobs = [(s, obj / (str(s.relative_to(srcdir)) + '.o')) for s in sources]
    if qt and srcdir.is_dir():
        for h in sorted(srcdir.rglob('*.h')):
            if re.search(r'^\s*(Q_OBJECT|Q_GADGET)\b', h.read_text(errors='replace'), re.M):
                rel = str(h.relative_to(srcdir)).replace('/', '_')
                jobs.append((moc(h, obj / f'moc_{rel}.cpp'), obj / f'moc_{rel}.o'))
    flags = ['-I' + str(srcdir)] + [str(x) for x in p.get('flags', [])]
    if not firmware and uses_signals(folder):
        print("note: this app reads signals of the car by name. They stay unknown, because synkit3 was set up without a firmware package.\n"
              f"      To get them:  {T.COMMAND} setup PACKAGE")
    T.compile_all(tools, jobs, qt=qt, extra=flags)
    stage = out / p['name']
    shutil.rmtree(stage, ignore_errors=True)
    stage.mkdir(parents=True)
    exe = stage / p['name']
    libs = [T.LIB / 'libsynkitqmlmain.a'] if p['kind'] == 'qml' else []
    libs += [T.LIB / 'libsynkitqml.a'] if qt else []
    libs += [T.LIB / 'libsynkit.a', T.LIB / 'libsynkitcxx.a']
    so = ['libscreen.so.1', 'libEGL.so.1', 'libGLESv2.so.1', 'libasound.so.2', 'libsocket.so.3', 'libm.so.2', 'libcpp.so.4', 'libc.so.3']
    if qt:
        so = ['libQt5Quick.so.5', 'libQt5Qml.so.5', 'libQt5Network.so.5', 'libQt5Gui.so.5', 'libQt5Core.so.5'] + so
    T.run([tools['lld'], *T.LINK, *[f'--export-dynamic-symbol={h}' for h in HOOKS], '-o', exe, T.LIB / 'start.o', *[o for _, o in jobs],
           '--start-group', *libs, '--end-group', '--as-needed', *[T.STUBS / s for s in so]], 'linking')
    files = folder / 'files'                                 # QML, pictures, ...: copied as they are
    if files.is_dir():
        shutil.copytree(files, stage, dirs_exist_ok=True, ignore=shutil.ignore_patterns('.DS_Store'))
    if qt and not (stage / 'main.qml').exists():
        raise T.ToolError(f'{files}/main.qml is missing')
    return p, stage
