# Legal

**synkit3 is an independent hobby project. It is not affiliated with, endorsed by or sponsored by Ford Motor Company, BlackBerry
Limited (QNX) or The Qt Company.** Ford and SYNC are trademarks of Ford Motor Company, QNX of BlackBerry Limited, Qt of The Qt
Company. The names are used only to say what synkit3 works with.

## What is in it, and what is not

* **Nothing from Ford**: no firmware, files, program code, pictures, sounds, documents or keys, and no list of the car's signals.
* **Nothing from QNX**: no libraries, header files, tools or source code.
* The C headers in `sdk/include/libc` were written for this project. Names come from the public C and POSIX standards; numbers and
  sizes have to match the unit's system and were compared with QNX's own. No text was copied.
* `tools/names/` lists the names of public library functions, which a linker needs. There is no code in it.
* Parts by others (LLVM, Qt, Khronos, Python) are open source and named with their licences in [NOTICE](../NOTICE).

synkit3 breaks no encryption or copy protection. How the unit's services talk to each other was found out by studying and testing
the software, only to let independently written apps work with it.

## Your part

* **Firmware is not included and not offered.** If you use a package, use only one you have a right to use. It stays under Ford's terms.
* **Do not pass on `out/`** after a setup with a firmware package: part of it is made from that package. Apps that use signals by name
  contain a table made from it too. Think about that before you publish such an app.
* An app runs with full rights on the unit. Installing one can affect the warranty and is at your own risk. synkit3 comes
  **without any warranty**, as its licences say. Never use its values for something that must be safe.

## Something wrong?

If you hold rights to something here and object to it, please open an [issue](https://github.com/carp3/synkit3/issues).

This page describes the project. It is not legal advice.
