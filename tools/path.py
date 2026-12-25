# SPDX-License-Identifier: GPL-2.0-or-later
"""Make `synkit` work in every folder. Windows: the package's bin folder goes into the user's PATH. macOS and Linux: a link in
~/.local/bin. Only for this user, only after asking, and undone with `synkit path --remove`."""
import os, sys
from pathlib import Path
import toolchain as T

KEY = 'Environment'                                              # below HKEY_CURRENT_USER
BIN = T.ROOT / 'bin'


def _ours(entry):
    """is this entry of PATH the bin folder of a synkit3, this one or another version?"""
    p = Path(os.path.expandvars(entry.strip('"')))
    return p == BIN or p.name.lower() == 'bin' and (p / 'synkit.cmd').exists() and (p.parent / 'tools/toolchain.py').exists()


def _windows(add):
    """change the user's PATH in the registry (setx would cut a long one off). -> was there anything to do"""
    import ctypes, winreg
    with winreg.CreateKeyEx(winreg.HKEY_CURRENT_USER, KEY, 0, winreg.KEY_READ | winreg.KEY_WRITE) as key:
        try:
            old, kind = winreg.QueryValueEx(key, 'Path')
        except FileNotFoundError:
            old, kind = '', winreg.REG_EXPAND_SZ
        if kind not in (winreg.REG_SZ, winreg.REG_EXPAND_SZ):
            raise T.ToolError('PATH has an unusual form here, so it was left alone.')
        parts = [p for p in old.split(';') if p and not _ours(p)] + ([str(BIN)] if add else [])
        if parts == [p for p in old.split(';') if p]:
            return False
        winreg.SetValueEx(key, 'Path', 0, kind, ';'.join(parts))
    # tell Explorer, so that new windows know it without signing out
    ctypes.windll.user32.SendMessageTimeoutW(0xFFFF, 0x1A, 0, ctypes.c_wchar_p('Environment'), 2, 2000, None)
    return True


def _link():
    return Path.home() / '.local/bin/synkit'


def _on_path(folder):
    return any(p and Path(p) == folder for p in os.environ.get('PATH', '').split(os.pathsep))


def added():
    if not T.WINDOWS:
        return _link().is_symlink() and _link().resolve() == T.ROOT / 'synkit'
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, KEY) as key:
            return str(BIN).lower() in winreg.QueryValueEx(key, 'Path')[0].lower().split(';')
    except FileNotFoundError:
        return False


def add():
    if T.WINDOWS:
        if not (BIN / 'synkit.cmd').exists():
            raise T.ToolError(f'{BIN} is missing')
        _windows(True)
        print('Done. New command windows know synkit; those already open do not.')
        return
    link = _link()
    if link.exists() and not (link.is_symlink() and (link.resolve().parent / 'tools/toolchain.py').exists()):
        raise T.ToolError(f'{link} is something else, so it was left alone.')
    link.parent.mkdir(parents=True, exist_ok=True)
    link.unlink(missing_ok=True)
    link.symlink_to(T.ROOT / 'synkit')
    print(f'Made the link {link}.')
    if not _on_path(link.parent):
        profile = '~/.zshrc' if os.environ.get('SHELL', '').endswith('zsh') else '~/.bashrc' if os.environ.get('SHELL', '').endswith('bash') else "your shell's settings"
        print(f'Your shell does not look there yet. Add this line to {profile} and open a new terminal:\n  export PATH="$HOME/.local/bin:$PATH"')


def remove():
    if T.WINDOWS:
        done = _windows(False)
    elif done := added():
        _link().unlink()
    print('Removed.' if done else 'There was nothing to remove.')


def ask():
    """at the end of setup"""
    if added() or not (sys.stdin.isatty() and sys.stdout.isatty()):
        return
    what = 'Adds a folder to your PATH' if T.WINDOWS else f'Makes a link in {_link().parent}'
    try:
        answer = input(f'Shall "synkit" work in every folder? {what}; "synkit path --remove" undoes it. [Y/n] ').strip().lower()
    except EOFError:
        answer = 'n'
    if answer in ('', 'y', 'yes'):
        try:
            add()
        except (T.ToolError, OSError) as e:                      # setup itself is fine
            print(f'That did not work: {e}')
    else:
        print(f'Fine. Later:  {T.COMMAND} path')
