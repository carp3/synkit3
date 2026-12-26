# Commands and project files

## Commands

`synkit` works in every folder if setup added it to your PATH; `./synkit path` does that later. Otherwise call it from synkit3's folder: `./synkit`, on
Windows `.\synkit`.

`FOLDER` is the app's folder; without it the current one is used.

| Command | |
|---|---|
| `synkit setup [PACKAGE]` | Once: fetches Qt's headers and builds the libraries, and asks where synemu3 is. With a SYNC 3 firmware package (folder, `.tar.gz` or `.zip`) apps can also read [the car's signals by name](signals.md). `--qt FILE` uses a Qt source package you already have |
| `synkit new TEMPLATE FOLDER` | Starts an app from the template `qml`, `qt` or `gles` |
| `synkit build [FOLDER]` | Builds it into `build/<name>/`. `--verbose` shows every command |
| `synkit run [FOLDER]` | Builds it and runs it on a unit in synemu3. `--emulator DIR` says where synemu3 is and is remembered; `--seconds N` shows the output that long and leaves the app running |
| `synkit stop [FOLDER]` | Stops it there |
| `synkit package [FOLDER]` | Makes a zip that installs the app from a USB stick, see [install.md](install.md). `--usb`: the app runs from the stick and nothing is installed |
| `synkit signals [WORD ...]` | Lists what the car sends, see [signals.md](signals.md) |
| `synkit path` | Makes `synkit` work in every folder: adds a folder to your PATH (Windows) or makes a link in `~/.local/bin` (macOS, Linux). `--remove` undoes it |
| `synkit doctor` | Checks this computer |

## The app's folder

| | |
|---|---|
| `synkit.json` | the settings below |
| `src/` | C and C++ files. All of them are compiled, also those in subfolders |
| `files/` | QML, pictures and anything else. Copied as it is; `synkit_app_dir()` says where it is on the unit. A `main.qml` is needed for the kinds `qml` and `qt` |
| `icon.png` | optional: the tile's icon, see [install.md](install.md) |
| `README-USB.txt` | optional: comes along on the USB stick |
| `build/` | results, made by `synkit build`. Do not keep them under version control |

## synkit.json

```json
{"name": "my-app", "kind": "qt", "title": "My app", "version": "1.0", "flags": ["-std=gnu++20"]}
```

| | |
|---|---|
| `"name"` | needed. Lower-case letters, digits and `-`, starting with a letter |
| `"kind"` | needed. `"qml"`: QML only. `"qt"`: QML and C++. `"native"`: C or C++ without Qt |
| `"flags"` | more options for the compiler |
| `"title"`, `"version"`, `"author"` | for the package, see [install.md](install.md) |

## Building on GitHub

Setup needs no firmware and asks nothing when nobody is there to answer, so GitHub can build your app. For an app at the top of your
repository, `.github/workflows/build.yml`:

```yaml
on: push
jobs:
  build:
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@v4
        with: {path: my-app}
      - uses: actions/checkout@v4
        with: {repository: carp3/synkit3, path: synkit3}
      - run: synkit3/synkit setup < /dev/null
      - run: synkit3/synkit package my-app
      - uses: actions/upload-artifact@v4
        with: {name: usb, path: my-app/build/*.zip}
```
