# What works on the unit

The unit is an ARM computer with QNX 6.5 and an 800 x 480 screen. Your app is a normal program there and uses the unit's own Qt and
graphics.

## Qt

Qt 5.6.3 as it is on the unit: QtQuick 2.6, Window 2.2, Controls up to 1.2. In C++: QtCore and QtGui.
C++ classes cannot be registered as new QML types (`qmlRegisterType`); pass objects with `app.set()` instead.

## C++

* C++17 with the standard library, exceptions included.
* Threads: `<thread>`, `<mutex>`, `<condition_variable>`, `<future>`, `<atomic>` and `thread_local`. A thread gets 512 KB of stack unless
  the program asks for another size.
* C++20 with `"flags": ["-std=gnu++20"]`: also `<semaphore>`, `<latch>`, `<barrier>`, `<format>` and `jthread`.
* `<iostream>`, `<sstream>`, `<fstream>`, `<regex>`, `<locale>` and `<filesystem>` work, but streams and `<regex>` make an app 250 to
  350 KB larger. `printf` costs nothing.
* The only language is "C": no number or date formats of other countries. Wide text (`std::wcout`) is written as UTF-8.
* Not included: `std::from_chars` for float and double, `<print>`, time zones.

## C

Files and folders, processes, threads, signals, timers, shared memory, sockets and name lookup, terminals, wide characters and
mathematics: 55 headers in `sdk/include/libc`.

* The unit itself lacks some functions other systems have: `popen`, `getline`, `scandir`, `glob`, `regcomp`, `strnlen`, `strndup`,
  `asprintf`, `strptime`, `random`, `getopt_long` and `sigaltstack`.
* Files over 2 GB need the functions ending in 64.
* `fork` does not work in a program with threads.

## Not there yet

* Decoding music and video files. Raw sound works: [Sound](audio.md).
* Climate control, and sending anything to the car.
* Any test in a car. Everything here was tested in the synemu3 emulator with an 8 inch screen.

## How it works

An app does not contain the unit's libraries, only the names of the functions it calls; on the unit it uses the real ones. So the
linker needs only names. `setup` makes 13 empty libraries from the lists in `tools/names/`, or from your firmware package if you give
it one. The lists hold what synkit3's headers offer and what both tested firmware versions have. If the linker says "undefined symbol"
for a function that the unit does have, set up with a firmware package, or add the name to the list. LLVM's clang compiles for the unit's ARM processor. Qt's
headers and its moc tool come from Qt's own source package, whose checksum is verified. All results stay in `out/`.
**Do not publish `out/`** if you set up with a firmware package: a part of it is made from Ford's firmware. See [Legal](legal.md).
