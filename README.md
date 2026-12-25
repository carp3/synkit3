# synkit3

Write apps for Ford SYNC 3 with free tools: QML, C++ and QML, or C with OpenGL ES 2.

You need no QNX software, licence or account. You need your own copy of a SYNC 3 firmware package, the same one that
[synemu3](https://github.com/carp3/synemu3) uses. synkit3 reads from it the names of the functions the unit offers.

**Status: 0.1, first version.** It runs on macOS, Linux and Windows. Everything below was tested in the synemu3 emulator with an 8 inch
screen and firmware NU5T-14G381-AD (SYNC 3.4.23188); setup, the self-test and the car's signal list also with NU5T-14G381-AE
(SYNC 3.4.26057). **It has not been tested in a car yet.**

## Start

**macOS**: Xcode's command line tools and Python 3.12 or newer, then

```bash
brew install llvm lld
```

**Linux** (Intel or ARM, tested on Ubuntu 24.04, Debian 13 and Fedora): Python 3.12 or newer and a C++ compiler. Setup downloads the
rest, LLVM included, into this folder.

```bash
sudo apt install python3 g++
```

**Windows** 10 or 11, 64 bit: download `synkit3-windows.zip` from the releases and unpack it. Everything is in it: compiler, Qt's
headers and Python. Nothing gets installed. Drag the firmware package onto `setup.cmd`, then open `command window.cmd` and leave out
the `./` of the commands below.

Then, once, with your firmware package (its folder, the `.tar.gz`, or the zip it came in):

```bash
./synkit setup ~/Downloads/NU5T-14G381-AD
```
```bash
./synkit new qml ../my-app
```

Start synemu3, wait for the home screen, then build the app and run it there:

```bash
./synkit run ../my-app
```

Setup looks for the emulator and asks for its folder if it is not next to synkit3; `--emulator FOLDER` changes it later. Messages of
the app appear in the terminal; Ctrl+C stops it. synemu3's web interface can stay open, except its Files page: that and synkit3
cannot use the unit's file connection at the same time.

Setup needs 4 GB of free disk space for a moment and keeps about 70 MB, on Linux 240 MB. It downloads 47 MB, on Linux about 130 MB, on
Windows nothing.

| Template | Use it for |
|---|---|
| `qml` | a user interface in QML and JavaScript only |
| `qt` | the same with your own C++17 classes behind it |
| `gles` | your own drawing with OpenGL ES 2, in C or C++: 3D, games, ports |

Finished examples:

| | |
|---|---|
| [hello](examples/hello/) | the smallest app with QML and C++; explains its files and how it is built |
| [signals](examples/signals/) | everything the car sends, live; helps to find out what a signal means (C++ and QML) |
| [dashboard](examples/dashboard/) | speed, compass, position, buttons, outside temperature and parking sensors, in QML only |
| [canwatch](examples/canwatch/) | prints CAN messages and marks what changed |
| [camera](examples/camera/) | the rear view camera inside an app at any time, flipping in 3D, with OpenGL ES |

An app is a folder: `synkit.json` (name and kind), `src/` (C and C++ files) and `files/` (QML, pictures and anything
else, copied as it is). `./synkit build` puts the finished app in `build/<name>/`.

`./synkit package` makes a zip that installs the app from a USB stick into the Apps menu, with FMods' Custom Apps Loader:
[docs/install.md](docs/install.md).

All commands and settings: [docs/commands.md](docs/commands.md). Everything QML apps can use: [docs/qml.md](docs/qml.md).

## Car data (read only)

| | QML | C and C++ (`synkit/synkit.h`) |
|---|---|---|
| Ignition: off, accessory, on | `car.ignition` | `ignition` |
| Reverse gear | `car.reverse` | `reverse` |
| Car is moving, distracting features are locked | `car.driverRestricted` | `driver_restricted` |
| Speed in km/h | `car.speed` | `speed` |
| Outside temperature | `car.outsideTemperatureKnown`, `car.outsideTemperature` | `outside_temperature` |
| Parking sensors, 1 near to 7 far | `car.parking[0]` to `[7]` | `parking[SYNKIT_PARK_...]` |
| GPS position | `car.positionKnown`, `car.latitude`, `car.longitude` | `position_known`, `latitude`, `longitude` |
| Direction of travel, compass | `car.heading`, `car.compass` | `heading`, `compass` |
| Buttons and knobs, faceplate and steering wheel | signals `buttonPressed`, `buttonReleased`, `knobTurned` | `synkit_button_next()` |
| Day or night look, km or miles, language, country, vehicle name, parking aid fitted ([how](docs/car-data.md)) | `car.night`, `car.miles`, `car.language` ... | `synkit_car` |
| **Everything else the car sends, by name** ([how](docs/signals.md)) | `car.watch()`, `car.value()` | `synkit_signal()` in `synkit/signals.h` |
| USB devices: type, name, folder ([how](docs/usb.md)) | `car.usbDevices` | `synkit/usb.h` |
| CAN messages ([how](docs/can.md)) | `car.watchCan()`, signal `canMessage` | `synkit_can_watch()` in `synkit/can.h` |
| Rear view camera, also without reverse gear (experimental) | not yet | `synkit/camera.h` |
| The unit's date and time | `car.hour`, `car.minute`, `car.second` | `year` ... `second` |
| Is any of this available | `car.connected` | `connected` |

What the unit has not told is "unknown", never a guess. [docs/car-data.md](docs/car-data.md) has the details and shows
how to listen to other items. Touch works by itself in QML; for OpenGL see `synkit/gfx.h`.

The library offers no way to change anything in the car, except that an app can ask for the
speakers and switch on the rear view camera. That is a promise about the library, **not a sandbox**: an app
is a native program with the rights of whoever starts it. Run only apps you trust.

Two things happen by themselves: while reverse gear is engaged the app goes behind Ford's screen, so it does not cover
the camera, and the templates lock their buttons while the car moves. Please keep it that way in your own apps. An app that shows the camera itself
may stay in front, as long as new pictures arrive (`synkit_gfx_stay_in_reverse`).

## What works on the unit

* Qt 5.6.3 as it is on the unit: QtQuick 2.6, Window 2.2, Controls up to 1.2. In C++: QtCore and QtGui.
* C++17 with the standard library, exceptions included. Threads work too: `<thread>`, `<mutex>`,
  `<condition_variable>`, `<future>`, `<atomic>`, `thread_local`; with `"flags": ["-std=gnu++20"]` also `<semaphore>`, `<latch>`,
  `<barrier>`, `<format>` and `jthread`. `<iostream>`, `<sstream>`, `<fstream>`, `<regex>`, `<locale>` and `<filesystem>`
  work as well, but streams and `<regex>` make an app 250 to 350 KB larger; `printf` costs nothing. The only language is "C":
  no number or date formats of other countries. Wide text (`std::wcout`, `std::wofstream`) is written as UTF-8. Not included:
  `std::from_chars` for float and double, `<print>`, time zones.
* A thread gets 512 KB of stack unless the program asks for another size (the unit's own default is 128 KB).
* From C: files and folders, processes, threads, signals, timers, shared memory, sockets and name lookup, terminals, wide
  characters, mathematics: 55 headers in `sdk/include/libc`. The unit itself lacks some functions other systems have, among
  them `popen`, `getline`, `scandir`, `glob`, `regcomp`, `strnlen`, `strndup`, `asprintf`, `strptime`, `random`,
  `getopt_long` and `sigaltstack`. Files over 2 GB need the functions ending in 64. `fork` does not work in a program with threads.
* Raw sound output with `synkit/audio.h`, and asking the car for the speakers (experimental): [docs/audio.md](docs/audio.md).

## Not there yet

* Any test in a car.
* Decoding music and video files. Climate control. Sending anything to the car.
* C++ classes as new QML types (`qmlRegisterType`). Passing objects with `app.set()` works.
* Use synemu3 0.13 or newer: in older versions a crashed app's last picture stays on the screen, and after 15 app starts pictures are wrong.

## How it works

`setup` reads 13 libraries from your firmware package and makes empty ones with the same function names. The linker needs
only those names; on the unit the app uses the real libraries. LLVM's clang compiles for the unit's ARM processor. Qt's
headers and its moc tool come from Qt's own source package, whose checksum is verified. All results stay in `out/`.
**Do not publish `out/`**: it is made from Ford's firmware.

## The website

**https://carp3.github.io/synkit3/** is made with Doxygen from the guides in `docs/` and the comments in `sdk/include/synkit/`:

```bash
doxygen docs/site/Doxyfile
```

The result, `build/site/`, is copied to the folder `synkit3` of the repository carp3/carp3.github.io.

## The Windows package

`python3 tools/windows/package.py` (on macOS or Linux) makes `dist/synkit3-windows.zip`. Its parts, the compiler, Python and Qt, are
downloaded with fixed checksums and are **not in the repository**. On GitHub the workflow `build` does it: push a tag such as `v0.1`
and it creates the release with the package; the tag's message becomes the text, and `v0.2-rc1` becomes a test release.

## Tests

With synemu3 running, `./synkit run tests/selftest` checks the runtime on the unit: C++ library, exceptions, threads,
files, sockets, number conversions, car data and CAN (the car must stand still). It ends with `PASS` and the number of checks.
`tests/streams` checks streams, files, folders, locale and regular expressions. `tests/cxx` checks C++ threads, locks, futures and exceptions that go from one thread to another. `tests/libc` checks the C headers against what the unit's functions really read and write. `tests/sound` plays five seconds of sound and checks the timing.

## Licences

The tools (`synkit`, `tools/`) are GPL-2.0-or-later, since parts come from synemu3 ([LICENSE-GPL-2.0.txt](LICENSE-GPL-2.0.txt)).
What ends up in your app or its package (`sdk/`, `templates/`, the scripts and icon that `synkit package` adds) is under the MIT licence ([LICENSE-MIT.txt](LICENSE-MIT.txt)), so your app can
have any licence you like. Two small files come from LLVM's libc++ and keep its licence, Apache-2.0 with LLVM exception
([LICENSE-APACHE-2.0-LLVM.txt](LICENSE-APACHE-2.0-LLVM.txt)): `sdk/src/cxxchars.cpp` and `sdk/include/cxx/__config_site`. Apps also contain parts of LLVM's libc++ (Apache-2.0 with LLVM exception) and Qt headers
(LGPL); see [NOTICE](NOTICE).

synkit3 is an independent hobby project. It is not connected with or endorsed by Ford, BlackBerry QNX or The Qt Company.
It contains no Ford or QNX files.
