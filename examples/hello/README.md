# hello

A small complete app: a screen in QML and a button that calls C++.

| File | What it is |
|---|---|
| `synkit.json` | the app's name and kind (`qt`: C++ and QML) |
| `files/main.qml` | the screen; copied to the unit as it is, Qt there reads it |
| `src/greeter.h` | the C++ class the screen uses |
| `src/main.cpp` | its code, and `main()` |

From the synkit3 folder, build it and show every command:

```bash
./synkit build examples/hello --verbose
```

1. **moc** reads `greeter.h` and writes `build/obj/moc_greeter.h.cpp`, the code that connects the class to QML.
2. **clang** compiles `main.cpp` and the moc file for the unit's ARM processor: the `.o` files in `build/obj/`.
3. **ld.lld** joins them with synkit's own code (`out/lib/`) into the program `build/hello/hello`. It checks the names of
   the unit's functions in the stand-in libraries (`out/stubs/`).
4. `main.qml` is copied next to the program.

`build/hello/` is the finished app. With synemu3 running, this builds it, copies it to the unit and starts it:

```bash
./synkit run examples/hello
```
