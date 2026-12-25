# Installing an app on a unit

`./synkit package` packs an app for the **Custom Apps Loader** from [FMods](https://syncdb.fmods.net). The app then has a
tile under Apps and is started from there, with no computer connected.

**Tested only in the synemu3 emulator** (firmware NU5T-14G381-AD, FMods Installer 1.0, FMods Tools 3.6, Custom Apps
Loader 2.5), not in a car yet. FMods is an independent project; synkit3 contains none of its files.

## What the unit needs

Install these once, in this order, each as FMods describes it:

1. the FMods USB Installer
2. FMods Tools 3.0 or newer
3. the Custom Apps Loader (SYNC 3.4)

Without them the package changes nothing; if the Tools are there, a message says what is missing.

## Make the package

```bash
./synkit package ../my-app
```

The result is `build/<name>-<version>.zip`. These lines in `synkit.json` are optional:

| | |
|---|---|
| `"title"` | the name on the tile, up to 30 letters |
| `"version"` | such as `"1.2"` |
| `"author"` | letters, digits, `-` and `_`. Together with the app's name it is the app's folder on the unit: keep both, and a new version replaces the old one |

Put an `icon.png` next to `synkit.json` for your own icon: square, best 80 x 80, white on transparent like the unit's own.

## Install it

1. Unpack the zip onto an empty USB stick (FAT32 or exFAT). `SyncMyMod` must be at the top of the stick, not inside
   another folder.
2. Park, switch the ignition on and wait a minute after the unit has started. Then plug in the stick.
3. Wait for "Installed", remove the stick; the unit restarts.
4. Apps, then the app's tile.

If something goes wrong, `install-log.txt` on the stick says how far it got. The app's own messages are on the unit in
`/fs/tmpfs/synkit/<name>.log`, until the unit is switched off.

To close an app, tap twice quickly in the top left corner; the library does this in every app started from the menu. To
uninstall it, hold its tile.

## Run it from the stick, without installing

```bash
./synkit package ../my-app --usb
```

makes `build/<name>-<version>-usb.zip`. Plug the stick in and the app starts by itself. It is copied into the unit's memory, runs from
there and is deleted when it ends; nothing on the unit is changed. This needs only the FMods USB Installer on the unit.

* Files that the app writes to the folder in the environment variable `SYNKIT_RESULTS` are copied to `results` on the stick every
  few seconds. The app's own messages are in `results/log.txt` once it has ended.
* A file `README-USB.txt` next to `synkit.json` comes along as `README.txt`.
* The app must have a way to close it; two quick taps in the top left corner work too.
* Between taking a stick out and plugging it in again wait 10 seconds, or the FMods service does not notice the change.

[examples/signals](../examples/signals/) is made this way.

## Before you give an app to somebody

* It covers the whole screen, also messages and incoming calls of the unit. In reverse gear it steps aside by itself.
* It is a native program with all rights on the unit.
* Try it in synemu3 first: its Mods page installs the FMods Installer and Tools, and the USB stick on its Unit page takes
  the zips of the loader and of your app as they are.

## What is in the zip

`SyncMyMod/autoinstall.sh` copies `SyncMyMod/app` to `/fs/mp/fordhmi/qml/hmicustomapps/apps/<author>/<name>` and adds the
app to the loader's `apps.json`. It touches nothing else. `Start.qml` is the page behind the tile: it has FMods Tools'
`qml2shell` run `run.sh`, which starts the program, and closes when the program ends.
