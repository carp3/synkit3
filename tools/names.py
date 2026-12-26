#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Writes tools/names/: the names of the functions in the unit's libraries, so that apps can be built without a firmware package.
Only for people who work on synkit3 itself, after `synkit setup`:

  python3 tools/names.py PACKAGE [PACKAGE ...]      names that all these firmware packages have

A list has one name in a line, and "data" after it if it is a variable. Nothing else of the firmware gets into it, and only names
that programs can use: what the headers of synkit3 and of Khronos declare, the public functions for windows (screen_...) and sound
(snd_...), what compilers call, and Qt without its private classes."""
import re, subprocess, sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import project, stubs, toolchain as T
from firmware import Firmware, FirmwareError

HELPER = re.compile(r'^(__aeabi_|__gnu_(ld|Unwind|unwind)|_Unwind_|___Unwind_|__cxa_|__(u?div|u?mod)[sd]i[34]$)')      # called by compiled code, not by people
PUBLIC = {'libscreen.so.1': re.compile(r'^screen_[a-z]'), 'libasound.so.2': re.compile(r'^snd_[a-z]')}
HIDDEN = re.compile(r'QV4|QQmlJS|QtSharedPointer.*Private')


def private(name):
    """a name of Qt that belongs to a private class: _ZN14QObjectPrivate..., told by the length in front of each word"""
    i = 0
    while m := re.compile(r'\d+').search(name, i):
        word = name[m.end():m.end() + int(m[0])]
        if word.endswith('Private') and word != 'QtPrivate' or word.endswith('PrivateData'):
            return True
        i = m.end() + (int(m[0]) if re.fullmatch(r'\w+', word) and not word[0].isdigit() else 0)
    return bool(HIDDEN.search(name))


def declared(tools):
    """every word in our own headers and those of Khronos, and what our library calls"""
    files = [f for f in T.SDK.rglob('*') if f.is_file()] + [f for f in (T.QT / 'khronos').rglob('*.h')]
    words = {w for f in files for w in re.findall(r'[A-Za-z_]\w*', f.read_text(errors='replace'))}
    nm = Path(tools['ar']).with_name('llvm-nm' + T.EXE)
    for lib in T.LIB.glob('*.a'):
        out = subprocess.run([nm, '-u', '-j', lib], capture_output=True, text=True, check=True).stdout
        words |= {x.strip() for x in out.splitlines()}
    return words


def main(packages):
    tools, lists = T.find_tools(), []
    for p in packages:
        fw = Firmware(p, T.OUT / 'cache')
        lists.append({n: {x[0]: x[1] for x in stubs.usable(n, d)} for n, d in fw.find(project.LIBS).items()})
        fw.image.unlink()
    words, seen = declared(tools), set()
    project.NAMES.mkdir(exist_ok=True)
    for lib in ['libc.so.3', 'libcpp.so.4', *[n for n in project.LIBS if n not in ('libc.so.3', 'libcpp.so.4')]]:
        both = {n: v for n, v in lists[0][lib].items() if all(x[lib].get(n) == v for x in lists[1:])}
        if lib.startswith('libQt5'):
            keep = {n for n in both if (n.startswith('_Z') and 'Q' in n or n.startswith('q')) and not private(n)}
        elif lib in PUBLIC:
            keep = {n for n in both if PUBLIC[lib].match(n)}
        elif lib.startswith('libcpp'):
            keep = set(both)                                 # stubs.py has already left out all but the basics of the language
        else:
            keep = {n for n in both if n in words}
        keep = {n for n in keep | {n for n in both if HELPER.match(n)} if n not in seen or not HELPER.match(n)}
        seen |= keep
        text = f'# names of functions in {lib} of SYNC 3; written by tools/names.py\n' + ''.join(n + (' data' if both[n] else '') + '\n' for n in sorted(keep))
        (project.NAMES / (lib.split('.')[0] + '.txt')).write_text(text, newline='\n')
        print(f'{lib:20} {len(keep):5} of {len(both):5} names, {len(text) // 1024} KB')


if __name__ == '__main__':
    if not sys.argv[1:]: sys.exit(__doc__)
    try: main(sys.argv[1:])
    except (T.ToolError, FirmwareError) as e: sys.exit(f'names: {e}')
