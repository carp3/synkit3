#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""For the automatic builds, which have no firmware: get the compiler and Qt, build synkit3's libraries and compile the examples.
Linking and running need the firmware, so this does not replace a real setup and the tests in tests/."""
import sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import fetch, project, qt, toolchain as T

try:
    tools = fetch.compiler()
    qt.setup()
    project.build_sdk(tools)
    for folder in sorted(p.parent for d in ('examples', 'templates', 'tests') for p in (T.ROOT / d).glob('*/synkit.json')):
        _, p = project.load(folder) if folder.parent.name != 'templates' else (0, {'kind': 'native' if folder.name == 'gles' else 'qt'})
        jobs, obj = [], T.OUT / 'check' / folder.name
        for f in sorted((folder / 'src').rglob('*')):
            if f.suffix in ('.c', '.cpp'):
                jobs.append((f, obj / (f.name + '.o')))
            elif f.suffix == '.h' and 'Q_OBJECT' in f.read_text():
                jobs.append((project.moc(f, obj / f'moc_{f.stem}.cpp'), obj / f'moc_{f.stem}.o'))
        T.compile_all(tools, jobs, qt=p['kind'] != 'native', extra=['-I' + str(folder / 'src'), *p.get('flags', [])], show_warnings=False)
        print(f'compiled {folder.relative_to(T.ROOT).as_posix()}')
except T.ToolError as e:
    sys.exit(f'check: {e}')
