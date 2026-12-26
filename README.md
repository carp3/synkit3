# synkit3

Write your own apps for Ford SYNC 3 in QML, C++ or C, on macOS, Linux or Windows. You need no QNX software, licence or
account, and no firmware.

**[Documentation](https://carp3.github.io/synkit3/)** | **[Get started](docs/start.md)** | **[Download for Windows](https://github.com/carp3/synkit3/releases)**

![The camera example: the rear view camera's picture, turned in 3D](docs/site/pictures/camera.jpg)

```qml
import QtQuick 2.6
import QtQuick.Window 2.2

Window {
    visible: true; width: 800; height: 480
    Text { anchors.centerIn: parent; font.pixelSize: 120; text: Math.round(car.speed) + " km/h" }
}
```
```bash
./synkit setup                                          # once
synkit new qml my-app                                   # in any folder
synkit run my-app                                       # in the synemu3 emulator
```

**Tested in the [synemu3](https://github.com/carp3/synemu3) emulator with firmware 3.4.23188 and 3.4.26057, not in a car yet.**

## What an app can use

* **Car data, read only**: speed, gear, ignition, outside temperature, parking sensors, GPS position and compass ([how](docs/car-data.md)), and
  over 1,000 more signals by name ([how](docs/signals.md))
* Buttons and knobs of the faceplate and steering wheel, touch
* USB devices and the files on them ([how](docs/usb.md)), raw sound ([how](docs/audio.md)), CAN messages ([how](docs/can.md))
* The rear view camera's picture, at any time (experimental)
* Qt 5.6.3, OpenGL ES 2, C++17 and C++20 with threads ([details](docs/runtime.md))

## Examples

| | |
|---|---|
| [hello](examples/hello/) | the smallest app with QML and C++; explains its files and how it is built |
| [signals](examples/signals/) | everything the car sends, live; helps to find out what a signal means |
| [dashboard](examples/dashboard/) | speed, compass, position, buttons, temperature and parking sensors, in QML only |
| [canwatch](examples/canwatch/) | prints CAN messages and marks what changed |
| [camera](examples/camera/) | the rear view camera inside an app, flipping in 3D, with OpenGL ES |

## Safety

The library offers no way to change anything in the car, except asking for the speakers and switching on the rear view camera. That is a
promise about the library, **not a sandbox**: an app is a native program with the rights of whoever starts it. Run only apps you trust.

While reverse gear is engaged an app goes behind Ford's screen, so it does not cover the camera, and the templates lock their buttons while
the car moves. Please keep it that way in your own apps.

## Working on synkit3

**Tests.** With synemu3 running, `./synkit run tests/selftest` checks the runtime on the unit: C++ library, exceptions, threads,
files, sockets, number conversions, car data and CAN (the car must stand still). It ends with `PASS` and the number of checks.
`tests/streams` checks streams, files, folders, locale and regular expressions. `tests/cxx` checks C++ threads, locks, futures and exceptions that go from one thread to another. `tests/libc` checks the C headers against what the unit's functions really read and write. `tests/sound` plays five seconds of sound and checks the timing.

**The website** is made from the guides in `docs/` and the comments in `sdk/include/synkit/`. `python3 docs/site/build.py` (needs Doxygen) puts it
into `build/site/`; copy that to the folder `synkit3` of the repository carp3/carp3.github.io.

**The Windows package.** `python3 tools/windows/package.py` (on macOS or Linux) makes `dist/synkit3-windows.zip`. The compiler, Python and Qt in it
are downloaded with fixed checksums and are not in the repository. Pushing a tag such as `v0.1` makes GitHub build it and create the release; the
tag's message becomes the text.

## Licences

The tools (`synkit`, `tools/`) are GPL-2.0-or-later, since parts come from synemu3 ([LICENSE-GPL-2.0.txt](LICENSE-GPL-2.0.txt)).
What ends up in your app or its package (`sdk/`, `templates/`, the scripts and icon that `synkit package` adds) is under the MIT licence ([LICENSE-MIT.txt](LICENSE-MIT.txt)), so your app can
have any licence you like. Two small files come from LLVM's libc++ and keep its licence, Apache-2.0 with LLVM exception
([LICENSE-APACHE-2.0-LLVM.txt](LICENSE-APACHE-2.0-LLVM.txt)): `sdk/src/cxxchars.cpp` and `sdk/include/cxx/__config_site`. Apps also contain parts of LLVM's libc++ (Apache-2.0 with LLVM exception) and Qt headers
(LGPL); see [NOTICE](NOTICE).

## Legal

synkit3 is an independent hobby project. It is **not affiliated with, endorsed by or sponsored by Ford Motor Company, BlackBerry Limited (QNX) or
The Qt Company**. It contains no Ford or QNX files, program code, firmware or documents. Use only firmware you have a right to use, and do not
pass on `out/`. More in [Legal](docs/legal.md).
