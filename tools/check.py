#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""For the automatic builds: get the compiler and Qt, build synkit3's libraries, and build every example, template and test the way
apps are built without a firmware package. Running them needs an emulator, so this does not replace the tests in tests/."""
import sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import fetch, project, qt, toolchain as T

try:
    tools = fetch.compiler()
    qt.setup()
    if not (T.OUT / 'signals.c').exists(): project.make_signals(False)
    project.build_sdk(tools)
    T.STUBS = T.OUT / 'check/stubs'                          # also where synkit3 is set up with a firmware: only the lists count here
    T.config = lambda: {'setup': T.SETUP}
    project.setup_names(tools)
    for folder in sorted(p.parent for d in ('examples', 'templates', 'tests') for p in (T.ROOT / d).glob('*/synkit.json')):
        project.build(folder)
        print(f'built {folder.relative_to(T.ROOT).as_posix()}')
except T.ToolError as e:
    sys.exit(f'check: {e}')
