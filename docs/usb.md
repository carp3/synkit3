# USB devices

What is plugged in, what it is, and in which folder its files are. Only reading; it needs no other program on the unit.

```c
#include <synkit/usb.h>

synkit_usb_device d[SYNKIT_USB_MAX];
int n = synkit_usb_list(d, SYNKIT_USB_MAX);
for (int i = 0; i < n; i++)
    if (d[i].type == SYNKIT_USB_STORAGE && d[i].folders)
        printf("%s is in %s\n", d[i].name, d[i].folder[0].path);         /* /fs/usb0: use fopen, opendir ... */
```
```qml
Repeater {
    model: car.usbDevices                      // follows by itself; there is also the signal onUsbDevicesChanged
    Text { text: modelData.type + ": " + modelData.name + (modelData.folders.length ? " in " + modelData.folders[0].path : "") }
}
```

| for each device | |
|---|---|
| `type` | `storage`, `keyboard`, `mouse`, `input` (gamepad and the like), `phone`, `serial`, `network`, `audio`, `video`, `bluetooth`, `printer`, `hub`, `other`, `unknown` |
| `name`, `maker` | as the device says |
| `vendor`, `product` | its USB numbers |
| `serial` (C only) | the device's serial number. It identifies the device, and so its owner: do not pass it on |
| `folders` | one for each partition: `path`, `label`, `format`, `size` in bytes, `read_only` (QML: `readOnly`). Empty if not mounted |

## Good to know

* A stick appears first without a folder; the folder follows a second or two later.
* A stick can be pulled out at any time. Close files soon, and expect errors.
* A phone that shares its files has a folder too, only for reading. Many phones ask their owner first, and only charge until then.
* Being in the list does not mean that the unit can use a device: for most gamepads, network adapters and so on it has no driver.
  Ford's screen then says "This USB device is not supported".
* A gamepad says only that it is an input device, so its type is `input`.
* The unit does not list hubs, at least not in the emulator.

## Tested

In the emulator with emulated devices: stick, phone (file sharing), keyboard, mouse, tablet, gamepad, serial adapter, network adapter
and card reader for chip cards. **Not in a car yet.**
