# SPDX-License-Identifier: GPL-2.0-or-later
"""Copy an app to a unit running in synemu3 and run it there."""
import os, re, socket, struct, sys, time
from pathlib import Path
import toolchain as T

BASE = '/fs/tmpfs/synkit'
ENV = '''SYNKIT_APP_DIR={dir}
LD_LIBRARY_PATH=/proc/boot:/lib:/lib/dll:/usr/lib:/apps/lib:/fs/mp/apps/usr/lib:/fs/mp/lib:/fs/mp/lib/dll:/fs/mp/usr/lib:/fs/mp/fordhmi/lib:/fs/mp/qt5/lib
QML2_IMPORT_PATH=/fs/mp/qt5/qml
QT_PLUGIN_PATH=/fs/mp/qt5/plugins
QT_QPA_FONTDIR=/fs/mp/fordhmi/fonts
QT_QPA_PLATFORM=qnx
QT_HARFBUZZ=old
QQNX_PHYSICAL_SCREEN_SIZE=175,105
HOME=/fs/tmpfs
'''


# synemu3's connections: a socket in its folder out/, on Windows a port of this computer (its hostipc.py has the same list)
PORTS = {'shell2': 3, 'files': 7}


def connect(emu, name, timeout):
    if T.WINDOWS:
        return socket.create_connection(('127.0.0.1', int(os.environ.get('SYNEMU_PORT_BASE', '18450')) + PORTS[name]), timeout=timeout)
    s = socket.socket(socket.AF_UNIX)
    s.settimeout(timeout)
    s.connect(str(emu / f'out/{name}.sock'))
    return s


class Shell:
    """the unit's root shell on its serial port"""
    def __init__(self, emu):
        try:
            self.s = connect(emu, 'shell2', 3)
        except OSError:
            raise T.ToolError(f"No running unit in {emu}. Start it there with {'sync3-start.bat' if T.WINDOWS else './start.sh'} and wait for its home screen.")
        self.n = int(time.time() * 1000)
        self.told = False
        self.s.sendall(b'\x03\r')                     # leave a line that somebody did not finish
        self._drain(0.5)

    def _drain(self, seconds, until=None):
        self.s.settimeout(0.2)
        buf, end = b'', time.time() + seconds
        while time.time() < end:
            try:
                d = self.s.recv(65536)
                if not d:
                    break
                buf += d
            except socket.timeout:
                pass
            if until and until in buf:
                break
        return buf

    def run(self, cmd, timeout=120):
        self.n += 1
        mark = f'__END_{self.n}__'
        # the mark is split by quotes in the command, so that the echo of the typed line does not contain it
        self.s.sendall(f'{cmd}; echo __END_""{self.n}__\r'.encode())
        out = self._drain(8, (mark + '\r').encode())
        if mark.encode() + b'\r' not in out:                   # on a slow computer the unit's shell gets little time
            if not self.told:
                print('The unit is busy, waiting for its answer ...', flush=True)
                self.told = True
            out += self._drain(timeout - 8, (mark + '\r').encode())
        out = out.decode('latin1').replace('\r', '')
        if mark not in out:
            raise T.ToolError(f'The unit did not answer for {timeout} seconds. Is its home screen there? On a slow computer '
                              "synemu3's Lite mode helps. The command was: " + cmd[:60])
        echo = f'__END_""{self.n}__\n'                            # the end of the typed line, as the unit shows it
        return out.split(echo, 1)[-1].split(mark)[0].rstrip('\n')


class Files:
    """the emulator's file connection (the one its tools/qfiles.py uses); it serves one program at a time"""
    BUSY = ("The unit's file connection does not answer. It serves one program at a time: if synemu3's web interface has its "
            'Files page in use, stop the web interface, run this again, and start it again afterwards.')

    def __init__(self, emu):
        self.id = 0
        try:
            self.s = connect(emu, 'files', 30)
            self._call(1, b'')
        except (OSError, T.ToolError):
            raise T.ToolError(self.BUSY)
        self.s.settimeout(30)

    def _recv(self, n):
        out = b''
        while len(out) < n:
            d = self.s.recv(n - len(out))
            if not d:
                raise T.ToolError(self.BUSY)
            out += d
        return out

    def _call(self, op, payload):
        self.id += 1
        self.s.sendall(struct.pack('<4I', 0x51465953, self.id, op, len(payload)) + payload)
        magic, _, status, n = struct.unpack('<IIiI', self._recv(16))
        self._recv(n)
        if magic != 0x52465953 or status < 0:
            raise T.ToolError(f'the unit refused a file operation (error {-status})')

    def put(self, path, data):
        for off in range(0, len(data) or 1, 0x40000):
            self._call(5, struct.pack('<QI', off, 0 if off else 1) + path.encode() + b'\0' + data[off:off + 0x40000])

    def close(self):
        self.s.close()


def find(path=None):
    """synemu3's folder with run.py: the one given, the remembered one, or one next to synkit3"""
    given = path or T.config().get('emulator')
    places = [Path(given).expanduser().resolve()] if given else [T.ROOT.parent / n for n in ('synemu3', 'synemu3-windows')]
    for p in [x for place in places for x in (place, place / 'app')]:         # app: the Windows package
        if (p / 'run.py').exists() and (p / 'web').is_dir():
            if path:
                T.save_config(emulator=str(p))
            return p
    raise T.ToolError(f'synemu3 is not in {places[0]}. Say where it is:  {T.COMMAND} run --emulator FOLDER  (remembered)')


def ask():
    """during setup: where is synemu3? It is not needed for building, only for `synkit run`"""
    try:
        print(f'synemu3 found in {find()}')
        return
    except T.ToolError:
        if not (sys.stdin.isatty() and sys.stdout.isatty()):
            return
    print('Apps can be tried out in the synemu3 emulator (https://github.com/carp3/synemu3).')
    while answer := input('Is it installed here? Its folder, or just Enter if not: ').strip().strip('"\''):
        try:
            print(f'synemu3 found in {find(answer)}')
            return
        except T.ToolError:
            print(f'There is no synemu3 in {answer}.')
    print(f'Fine. If you install it later:  {T.COMMAND} run --emulator FOLDER')


def own_env(project):
    """the app's own variables from synkit.json, as shell lines"""
    for k, v in project.get('env', {}).items():
        if not re.match(r'^[A-Za-z_]\w*$', k) or not re.match(r'^[\w ./:,+=-]*$', str(v)):
            raise T.ToolError(f'synkit.json: "env" {k}: only letters, digits, spaces and . / : , + = - _')
        yield f"{k}='{v}'\n"


def deploy(emu, project, stage):
    name, d = project['name'], f'{BASE}/{project["name"]}'
    sh, files = Shell(emu), Files(emu)
    sh.run('export PATH=$PATH:/proc/boot:/bin:/usr/bin:/fs/mp/bin:/fs/mp/usr/bin')
    stop(sh, name)
    folders = {d} | {f'{d}/{f.relative_to(stage).as_posix()}' for f in stage.rglob('*') if f.is_dir()}
    sh.run(f'rm -rf {d}; mkdir -p ' + ' '.join(f"'{x}'" for x in sorted(folders)))
    total = 0
    for f in sorted(stage.rglob('*')):
        if f.is_file():
            data = f.read_bytes()
            files.put(f'{d}/{f.relative_to(stage).as_posix()}', data)
            total += len(data)
    env = ENV.format(dir=d)
    env += ''.join(own_env(project))
    script = 'set -a\n' + env + "SYNKIT_FIRMWARE=$SW_VERSION\nset +a\n" + f'cd {d}\n./{name} > {BASE}/{name}.log 2>&1 &\np=$!\necho $p > {BASE}/{name}.pid\nwait $p\necho $? > {BASE}/{name}.exit\n'
    files.put(f'{d}/.run', script.encode())
    files.close()
    sh.run(f'chmod 755 {d}/{name}')
    print(f'copied {total / 1024:.0f} KB to {d}')
    return sh, d


def stop(sh, name):
    """ask it to end; after 3 seconds end it"""
    pid = f'{BASE}/{name}.pid'
    sh.run(f'if [ -f {pid} ]; then p=$(cat {pid}); kill $p 2>/dev/null && for i in 1 2 3; do sleep 1; kill -0 $p 2>/dev/null || break; '
           f'[ $i = 3 ] && [ ! -f {BASE}/{name}/.waiting ] && kill -9 $p; done; rm -f {pid}; fi')     # .waiting: it ends after reverse gear


def launch(sh, d, name, seconds=None):
    """start it and show its output until it ends, Ctrl+C, or after `seconds` (then it keeps running); -> exit code"""
    log = f'{BASE}/{name}.log'
    # the app writes to a file: QNX buffers that, so messages can come late
    sh.run(f'version=$(sed -n "s/.*\\([0-9]\\.[0-9]\\.[0-9]*\\).*/\\1/p" /tmp/ExportSWVersion.txt 2>/dev/null | head -1); export SW_VERSION=${{SW_VERSION:-$version}}')
    code = f'{BASE}/{name}.exit'
    sh.run(f'rm -f {code} {log} {BASE}/{name}.pid; (ksh {d}/.run > /dev/null 2>&1 &); '
           f'for i in 1 2 3 4 5; do [ -f {BASE}/{name}.pid ] && break; sleep 1; done')
    print(f'{name} is running on the unit' + ('' if seconds else '; Ctrl+C stops it'), flush=True)
    shown, end = 0, time.time() + seconds if seconds else None
    try:
        while True:
            out = sh.run(f'tail -n +{shown + 1} {log}; kill -0 $(cat {BASE}/{name}.pid) 2>/dev/null || echo @ENDED')
            lines = out.split('\n') if out else []
            ended = bool(lines) and lines[-1] == '@ENDED'
            for x in lines[:-1] if ended else lines:
                print('  | ' + x, flush=True)
                shown += 1
            if ended:
                time.sleep(0.3)
                n = sh.run(f'cat {code}').strip()
                print(f'{name} has ended (exit code {n})')
                return int(n) if n.isdigit() else 1
            if end and time.time() > end:
                return 0
            time.sleep(0.7)
    except KeyboardInterrupt:
        stop(sh, name)
        print(f'\n{name} stopped')
        return 0
