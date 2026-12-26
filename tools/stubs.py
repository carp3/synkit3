# SPDX-License-Identifier: GPL-2.0-or-later
"""Link stubs: libraries with the names of the unit's functions and no code. The linker needs only the names;
on the unit the loader binds to the real libraries. The names come from tools/names/ or from the user's firmware."""
import re, subprocess
import elf

LINKER_NAMES = {'_init', '_fini', '_end', '_edata', '_etext', '_btext', '__bss_start', '__bss_start__', '__bss_end__',
                '_bss_end__', '__end__', '__data_start', '_stack', '__exidx_start', '__exidx_end'}
# The firmware's C++ library is not the one our programs are compiled with. Only the language runtime is taken from
# it; a std:: class with the same name but another layout must never be bound by accident.
CXX_RUNTIME = re.compile(
    r'^(_Zn[wa]|_Zd[la]|__cxa_|__dynamic_cast$|__gxx_personality|_Unwind_|___Unwind_|__gnu_[Uu]nwind|__aeabi_unwind|'
    r'_ZT[ISV]N10__cxxabiv1|_ZN10__cxxabiv1|_ZTIP?K?[a-z]$|_ZTSP?K?[a-z]$|'
    r'_ZT[ISV]St(9exception|9bad_alloc|8bad_cast|10bad_typeid|13bad_exception|9type_info)$|'
    r'_ZNK?St(9exception|9bad_alloc|8bad_cast|10bad_typeid|13bad_exception|9type_info)|'
    r'_ZSt(9terminatev|13set_terminate|7nothrow|18uncaught_exception|10unexpected))')


def usable(soname, data):
    """-> [(name, is a variable, weak, size)] of a library of the firmware"""
    seen, out = set(), []
    for s in elf.read(data)['symbols']:
        n = s['name']
        if not s['defined'] or not n or n in seen or n in LINKER_NAMES or s['type'] not in (0, 1, 2, 10):
            continue
        if soname.startswith('libcpp') and not CXX_RUNTIME.match(n):
            continue
        seen.add(n)
        out.append((n, s['type'] == 1, s['weak'], max(s['size'], 1)))
    return out


def listed(file):
    """the same from a list in tools/names/"""
    lines = [x.split() for x in file.read_text().splitlines() if x and not x.startswith('#')]
    return [(x[0], len(x) > 1, False, 8) for x in lines]


def make(clang, lld, soname, names, outdir):
    text, objs = ['.syntax unified', '.text'], ['.data', '.balign 8']
    for n, variable, weak, size in names:
        bind = '.weak' if weak else '.globl'
        if variable:
            objs += [f'{bind} "{n}"', f'.type "{n}",%object', f'.size "{n}",{size}', f'"{n}": .space {size}']
        else:
            text += [f'{bind} "{n}"', f'.type "{n}",%function', f'"{n}": .word 0']
    asm, obj = outdir / (soname + '.s'), outdir / (soname + '.o')
    asm.write_text('\n'.join(text + objs) + '\n')
    subprocess.run([clang, '-target', 'armv7-none-eabi', '-c', str(asm), '-o', str(obj)], check=True)
    subprocess.run([lld, '-m', 'armelf_linux_eabi', '-shared', '-soname', soname, '--hash-style=sysv',
                    '-o', str(outdir / soname), str(obj)], check=True)
    asm.unlink()
    obj.unlink()
