# Get started

From nothing to your own app in the emulator. It takes about ten minutes, most of it waiting.

To build an app you need nothing but synkit3. To try it without a car you also need
**[synemu3](https://github.com/carp3/synemu3)** 0.13 or newer, an emulator of the unit. It runs Ford's software, so it needs a SYNC 3 firmware
package, NU5T-14G381-AE or -AD. The download links are in the [list of CyanLabs](https://cyanlabs.net/fhub/sync3/sw-db/?ivsu=NU5T-14G381-AE).

## 1. Install the tools

**macOS.** Xcode's command line tools, Python 3.12 or newer, and:

```bash
brew install llvm lld
```

**Linux**, Intel or ARM. Python 3.12 or newer and a C++ compiler; setup downloads the rest.

```bash
sudo apt install python3 g++
```

**Windows** 10 or 11. Download `synkit3-windows.zip` from the [releases](https://github.com/carp3/synkit3/releases) and unpack it. The
compiler, Qt's headers and Python are inside, nothing gets installed.

On macOS and Linux, get synkit3 itself:

```bash
git clone https://github.com/carp3/synkit3.git
cd synkit3
```

## 2. Set it up, once

```bash
./synkit setup
```

On Windows double-click `setup.cmd`.

If you have a firmware package, give it to setup: the `.tar.gz`, the zip it came in, or its folder. Then your apps can also read
[the car's signals by name](signals.md). You can do this at any time later.

```bash
./synkit setup ~/Downloads/NU5T-14G381-AE_1778770590000.TAR.GZ
```

Setup asks two things: where synemu3 is, if it does not find it, and whether `synkit` shall work in every folder. If you say yes, it adds a folder to
your PATH (Windows) or makes a link in `~/.local/bin` (macOS, Linux). `synkit path` does that later, `synkit path --remove` undoes it.

It needs 4 GB of free disk space for a moment and keeps about 70 MB, on Linux 240 MB.

## 3. Make an app and run it

Open a new terminal in the folder where you keep your projects:

```bash
synkit new qml my-app
```

Start synemu3, wait for the home screen, then:

```bash
synkit run my-app
```

Your app can be in any folder. Keep it outside of synkit3's own, so that an update of synkit3 cannot touch it. If `synkit` is not in your PATH, call it
from synkit3's folder: `./synkit new qml ../my-app`, on Windows `.\synkit new qml ..\my-app`.

This builds the app, copies it to the unit and starts it. What the app prints appears in your terminal; Ctrl+C stops it. Now change
`my-app/files/main.qml` and run it again.

There are three templates:

| Template | Use it for |
|---|---|
| `qml` | a user interface in QML and JavaScript only |
| `qt` | the same with your own C++17 classes behind it |
| `gles` | your own drawing with OpenGL ES 2, in C or C++: 3D, games, ports |

## If it does not work

* **"The unit is busy"**: on a slow computer the emulated unit takes its time. synemu3's Lite mode helps.
* **"The unit's file connection does not answer"**: synemu3's web interface has its Files page open. That page and synkit3 cannot use the
  connection at the same time; the other pages are fine.
* **Anything else**: `synkit doctor` checks your computer, `synkit build --verbose` shows every command.

## Where to go next

* [The hello example](../examples/hello/) explains each file of a small app with QML and C++.
* [Car data](car-data.md) shows how to read speed, gear, position and buttons.
* [What works on the unit](runtime.md) lists the Qt modules and C++ features you can use.
* [Installing on a unit](install.md) makes a zip for the USB stick.
