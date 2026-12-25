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

`setup` reads 13 libraries from your firmware package and makes empty ones with the same function names. The linker needs
only those names; on the unit the app uses the real libraries. LLVM's clang compiles for the unit's ARM processor. Qt's
headers and its moc tool come from Qt's own source package, whose checksum is verified. All results stay in `out/`.
**Do not publish `out/`**: it is made from Ford's firmware.
