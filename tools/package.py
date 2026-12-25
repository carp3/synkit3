# SPDX-License-Identifier: GPL-2.0-or-later
"""Pack an app as a zip for the Custom Apps Loader (FMods). Only the format is theirs; every file in the zip is the app's
or written here. What ends up in the zip (INSTALL, FROM_USB, RUN, UNINSTALL, START_PAGE) is under the MIT licence."""
import re, struct, zipfile
from pathlib import Path
import emulator, toolchain as T

ICON = Path(__file__).with_name('icon.png')
TITLE = re.compile(r'^[^\W_][\w .+&()-]{0,29}$')              # goes into shell scripts and JSON: no quotes, $ or backslash
AUTHOR = re.compile(r'^[A-Za-z0-9][A-Za-z0-9_-]{0,30}$')
VERSION = re.compile(r'^\d+(\.\d+){0,3}$')
APPS = '/fs/mp/fordhmi/qml/hmicustomapps/apps'
STATE = '/fs/tmpfs/synkit'

RUN = r'''#!/bin/sh
# Starts @TITLE@ from its page in the Custom Apps menu: run.sh MARK. The page follows @STATE@/@NAME@.state:
# "MARK running", then "MARK ended CODE". Written by synkit3.
DIR=@DIR@
STATE=@STATE@/@NAME@
mkdir -p @STATE@
say() { echo "$MARK $1" > $STATE.new; mv $STATE.new $STATE.state; }
MARK=$1
if [ -f $STATE.pid ] && kill -0 $(cat $STATE.pid) 2>/dev/null; then      # still running: only wait for its end
    say running
    while kill -0 $(cat $STATE.pid 2>/dev/null) 2>/dev/null; do sleep 1; done
    say "ended 0"
    exit 0
fi
cd $DIR || exit 1
set -a
@ENV@SYNKIT_FIRMWARE=${SW_VERSION:-$(sed -n "s/.*\([0-9]\.[0-9]\.[0-9]*\).*/\1/p" /tmp/ExportSWVersion.txt 2>/dev/null | head -1)}
SYNKIT_EXIT_CORNER=1
SYNKIT_CAMERA_NOTE=$STATE.camera
set +a
./@NAME@ > $STATE.log 2>&1 &
PID=$!
echo $PID > $STATE.pid
say running
wait $PID
CODE=$?
[ -f $STATE.camera ] && SYNKIT_CAMERA_OFF=1 ./@NAME@ >> $STATE.log 2>&1      # it crashed with the camera on
rm -f $STATE.pid $STATE.camera
say "ended $CODE"
'''

UNINSTALL = r'''#!/bin/sh
# The Custom Apps menu runs this before it deletes the app's folder. Nothing of the app is anywhere else. Written by synkit3.
STATE=@STATE@/@NAME@
[ -f $STATE.pid ] && kill $(cat $STATE.pid) 2>/dev/null
rm -f $STATE.pid $STATE.state $STATE.log
exit 0
'''

INSTALL = r'''#!/bin/sh
# Installs @TITLE@ @VERSION@ into the Custom Apps menu, from a USB stick. Written by synkit3.
# Needs FMods Tools 3.0 or newer and the Custom Apps Loader on the unit.
PATH=/fs/rwdata/dev:$PATH
HERE=$(cd "$(dirname "$0")" && pwd)
MENU=/fs/mp/fordhmi/qml/hmicustomapps/apps.json
DIR=@DIR@
FILE=@AUTHOR@/@NAME@/Start.qml
LOG=/tmp/synkit-install.txt

show() { echo "$1" > /fs/tmpfs/status; echo "$1" >> $LOG; sleep ${2:-1}; }
finish() {                                                   # the unit restarts once the stick is out
    cp $LOG "$HERE/../install-log.txt" 2>/dev/null; sync
    while [ -e /fs/usb0 ]; do sleep 1; done
    show REBOOT 3
    exit $1
}
refuse() {                                                   # before anything was changed: only a message
    echo "$1" > /tmp/popup.txt; echo "$1" >> $LOG
    utserviceutility popup /tmp/popup.txt
    cp $LOG "$HERE/../install-log.txt" 2>/dev/null; sync
    exit 1
}
undo() { rm -rf $DIR; remount_ro.sh; show "ERROR $1"; finish 1; }

echo "@TITLE@ @VERSION@" > $LOG
[ -x /fs/mp/apps/fmods/qml2shell ] && [ -x /fs/rwdata/dev/jq ] || refuse "Please install FMods Tools 3.0 or newer first."
grep -q CUSTOM_APPS_LOADER /fs/mp/etc/installed_mods.txt && [ -f $MENU ] || refuse "Please install the Custom Apps Loader first."

instutility &
sleep 2
show "DEV @TITLE@ @VERSION@ - @AUTHOR@" 2
show "PROGRESS 10"
show "Preparing..."
sh "$HERE/app/uninstall.sh"                                  # an older version may be running
remount_rw.sh
sleep 1

show "PROGRESS 30"
show "Copying the app..."
rm -rf $DIR
mkdir -p $DIR || undo "The app folder could not be made."
cp -R "$HERE/app/"* $DIR/ >> $LOG 2>&1 || undo "The app could not be copied. Is there enough room?"
cmp "$HERE/app/@NAME@" $DIR/@NAME@ >> $LOG 2>&1 || undo "The app was not copied correctly."
chmod 755 $DIR/@NAME@ $DIR/run.sh $DIR/uninstall.sh

show "PROGRESS 70"
show "Adding it to the menu..."
jq --arg file "$FILE" --arg name "@TITLE@" --arg icon "@AUTHOR@/@NAME@/Icon" --arg version "@VERSION@" \
   '.apps |= (map(select(.appFile != $file)) + [{"appId": null, "appName": $name, "appFile": $file, "appIcon": $icon, "appVersion": $version, "appHideTitle": true}])' \
   $MENU > /tmp/synkit-apps.json 2>> $LOG && [ -s /tmp/synkit-apps.json ] || undo "The menu could not be changed."
cp /tmp/synkit-apps.json $MENU.new && mv $MENU.new $MENU || undo "The menu could not be saved."
rm -f /tmp/synkit-apps.json

show "PROGRESS 90"
remount_ro.sh
sync
show "PROGRESS 100"
show "Installed. Please remove the USB stick to restart the unit."
finish 0
'''

FROM_USB = r'''#!/bin/sh
# Runs @TITLE@ @VERSION@ from the USB stick. Nothing is installed and nothing on the unit is changed: the app is copied into
# memory, started, and deleted when it ends. Files it writes to $SYNKIT_RESULTS come to the folder "results" on the stick.
# Needs only the FMods USB Installer on the unit, which starts this script. Written by synkit3.
HERE=$(cd "$(dirname "$0")" && pwd)
DIR=@DIR@
SAVE="$HERE/../results"
save() { [ -d "$HERE" ] && cp -R $DIR/results/. "$SAVE/" 2>/dev/null && sync; }

main() {                                                     # a function is read as a whole: the stick may be pulled out while it runs
mkdir -p "$SAVE" $DIR 2>/dev/null
echo "@TITLE@ @VERSION@ was started" > "$SAVE/log.txt"
rm -rf $DIR; mkdir -p $DIR/results
if cp -R "$HERE/app/." $DIR/ && cmp "$HERE/app/@NAME@" $DIR/@NAME@; then
    chmod 755 $DIR/@NAME@
    sh $DIR/run.sh usb &
    RUN=$!
    while kill -0 $RUN 2>/dev/null; do                       # often, because the stick may be pulled out at any time
        for i in 1 2 3 4 5; do kill -0 $RUN 2>/dev/null && sleep 1; done
        save
    done
    wait $RUN
    { cat @STATE@/@NAME@.state; echo; cat @STATE@/@NAME@.log; } >> "$SAVE/log.txt" 2>/dev/null
else
    echo "The app could not be copied into memory." >> "$SAVE/log.txt"
fi
rm -rf $DIR @STATE@/@NAME@.state @STATE@/@NAME@.log
sync
}
main; exit 0
'''

START_PAGE = r'''// Start page of @TITLE@ in the Custom Apps menu: starts the program, waits for its end and closes. Written by synkit3.
import QtQuick 2.6

Rectangle {
    id: page
    anchors.fill: parent
    color: "#0f1721"
    property string mark: ""
    property int waited: 0
    property string problem: ""

    function start() {
        mark = "" + Date.now(); waited = 0; problem = "";
        var x = new XMLHttpRequest();
        x.open("PUT", "file:///fs/tmpfs/commands");           // read by FMods Tools' qml2shell
        x.send("sh @DIR@/run.sh " + mark + " > /dev/null 2>&1 &");
    }
    function look() {
        var x = new XMLHttpRequest();
        x.onreadystatechange = function() {
            if (x.readyState !== 4 || page.problem !== "") return;
            var words = x.responseText.trim().split(" ");
            if (words[0] !== page.mark) { if (++page.waited > 16) page.problem = "@TITLE@ did not start."; }
            else if (words[1] === "ended") {
                if (words[2] === "0") back();                // the menu's own function
                else page.problem = "@TITLE@ has stopped (code " + words[2] + ").";
            }
        }
        x.open("GET", "file://@STATE@/@NAME@.state");
        x.send();
    }
    Component.onCompleted: start()
    Timer { interval: 500; repeat: true; running: page.problem === ""; onTriggered: look() }

    Column {
        anchors.centerIn: parent
        spacing: 24
        Image { source: "Icon_active.png"; anchors.horizontalCenter: parent.horizontalCenter }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            color: "white"; font.pixelSize: 30
            text: page.problem !== "" ? page.problem : "Starting @TITLE@..."
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            color: "#9fb0c3"; font.pixelSize: 20
            visible: page.problem === ""
            text: "To close it, tap twice in the top left corner"
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 24
            visible: page.problem !== ""
            Repeater {
                model: ["Start again", "Close"]
                Rectangle {
                    width: 200; height: 64; radius: 6
                    color: area.pressed ? "#3f7fc0" : "#22364d"
                    Text { anchors.centerIn: parent; color: "white"; font.pixelSize: 24; text: modelData }
                    MouseArea { id: area; anchors.fill: parent; onClicked: index === 0 ? page.start() : back() }
                }
            }
        }
    }
}
'''


def details(p):
    """what the menu shows, from synkit.json"""
    d = {'NAME': p['name'], 'TITLE': str(p.get('title') or p['name'].replace('-', ' ').capitalize()),
         'AUTHOR': str(p.get('author') or 'synkit'), 'VERSION': str(p.get('version') or '1.0')}
    if not TITLE.match(d['TITLE']):
        raise T.ToolError('synkit.json: "title" may have up to 30 letters, digits, spaces and . + & ( ) -')
    if not AUTHOR.match(d['AUTHOR']):
        raise T.ToolError('synkit.json: "author" may have letters, digits, - and _, no spaces')
    if not VERSION.match(d['VERSION']):
        raise T.ToolError('synkit.json: "version" must look like 1.0 or 1.2.3')
    return d


def icon(folder):
    f = folder / 'icon.png' if (folder / 'icon.png').exists() else ICON
    data = f.read_bytes()
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise T.ToolError(f'{f} is not a PNG picture')
    w, h = struct.unpack('>II', data[16:24])
    if w != h or not 40 <= w <= 256:
        raise T.ToolError(f'{f} is {w} x {h}: it must be square, best 80 x 80')
    return data


def make(folder, p, stage, usb=False):
    """-> the zip file. usb: the app runs from the stick, nothing is installed"""
    folder = Path(folder).resolve()
    d = details(p)
    d['DIR'], d['STATE'] = f"{STATE}/usb-{d['NAME']}" if usb else f"{APPS}/{d['AUTHOR']}/{d['NAME']}", STATE
    env = emulator.ENV.format(dir=d['DIR']) + ''.join(emulator.own_env(p)) + (f"SYNKIT_RESULTS={d['DIR']}/results\n" if usb else '')
    d['ENV'] = env

    def fill(text):
        return re.sub(r'@([A-Z]+)@', lambda m: d[m[1]], text).encode()
    mine = {'Start.qml': fill(START_PAGE), 'run.sh': fill(RUN), 'uninstall.sh': fill(UNINSTALL),
            'Icon_active.png': icon(folder), 'Icon_activepressed.png': icon(folder)}
    if usb: mine = {'run.sh': mine['run.sh']}
    files = {f.relative_to(stage).as_posix(): f.read_bytes() for f in sorted(stage.rglob('*')) if f.is_file()}
    both = {x.lower() for x in mine} & {x.lower() for x in files}       # a USB stick does not tell capitals from small letters
    if both:
        raise T.ToolError('These names in files/ are needed for the package: ' + ', '.join(sorted(both)))
    for name, data in {**files, **mine}.items():
        if str(Path.home()).encode() in data:
            print(f'warning: {name} contains the name of your home folder ({Path.home()})')
    out = folder / 'build' / f"{d['NAME']}-{d['VERSION']}{'-usb' if usb else ''}.zip"
    out.unlink(missing_ok=True)
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('DONTINDX.MSA', b'')                                  # tells the unit not to look for music here
        z.writestr('SyncMyMod/autoinstall.sh', fill(FROM_USB if usb else INSTALL))
        if (folder / 'README-USB.txt').exists() and usb: z.writestr('README.txt', (folder / 'README-USB.txt').read_bytes())
        for name, data in {**files, **mine}.items():
            z.writestr('SyncMyMod/app/' + name, data)
    return out, d
