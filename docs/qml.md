# QML reference

Every QML app has an object called `car`. There is nothing to import or to start.

```qml
import QtQuick 2.6
import QtQuick.Window 2.2

Window {
    visible: true
    Text { text: car.speed < 0 ? "unknown" : Math.round(car.speed) + " km/h" }
    Connections { target: car; onButtonPressed: console.log(name) }
}
```

Properties follow the car by themselves, so bindings are enough. What the values mean in detail: [car-data.md](car-data.md).
C++ classes of your own come in with `synkit::QmlApp::set()`, see `synkit/qml.h`.

## Properties

All are read-only.

| Property | Type | Value | If unknown |
|---|---|---|---|
| `connected` | bool | the unit's message system answers | `false` |
| `ignition` | int | 0 off, 1 accessory, 2 on | -1 |
| `reverse` | bool | reverse gear is engaged | `false` |
| `driverRestricted` | bool | the car is moving, lock what distracts the driver | `true` |
| `speed` | real | km/h | below 0 |
| `outsideTemperatureKnown` | bool | `outsideTemperature` is valid | `false` |
| `outsideTemperature` | real | degrees Celsius | -100 |
| `parking` | list of 8 int | 1 touching to 7 far, 0 nothing there. Front left, left center, right center, right, then the same for the rear | -1 each |
| `parkingAid` | bool | the car has a parking aid | `false` |
| `positionKnown` | bool | `latitude` and `longitude` are valid | `false` |
| `latitude`, `longitude` | real | degrees; south and west are negative | 0 |
| `heading` | int | direction of travel in degrees, 0 north, 90 east | -1 |
| `compass` | string | `"N"`, `"NE"`, `"E"`, `"SE"`, `"S"`, `"SW"`, `"W"`, `"NW"` | `""` |
| `hour`, `minute`, `second` | int | the unit's clock | -1 |
| `night` | bool | the unit shows its dark look | `false` |
| `miles` | bool | the driver wants miles; `speed` stays in km/h | `false` |
| `language` | string | of the unit's screens: `"en-GB"` | `""` |
| `country` | string | the car was made for: `"DE"` | `""` |
| `vehicleName` | string | `"Ford Fiesta"` | `""` |
| `audioSource` | int | the unit's number for what it plays, see [audio.md](audio.md) | -1 |
| `usbDevices` | list of objects | what is plugged in: `type`, `name`, `maker`, `vendor`, `product` and `folders`, see [usb.md](usb.md) | empty |
| `firmware` | string | `"3.4.23188"` | `""` |

## Functions

| Function | |
|---|---|
| `bool watch(string name)` | Asks for one of the car's signals; `"*"` asks for all. `false` if there is none with that name. See [signals.md](signals.md) |
| `value(string name)` | The last value the car sent for a signal, or `undefined` while it is unknown. It does not update a binding: use it in `onSignalsChanged` |
| `bool watchCan(int bus, int id)` | Asks for a CAN message; it arrives as the signal `canMessage`. Up to 32 different ones. `false` if that is not possible. See [can.md](can.md) |
| `unwatchCan(int bus, int id)` | Stops listening to it |

## Signals

| Signal | Handler in `Connections` | When |
|---|---|---|
| `buttonPressed(string name)` | `onButtonPressed` | a button on the faceplate or steering wheel: `"radio"`, `"wheel_ok"` ... |
| `buttonReleased(string name)` | `onButtonReleased` | it was let go |
| `knobTurned(string name, int steps)` | `onKnobTurned` | `"volume"` or `"tune"`; negative steps to the left |
| `signalsChanged()` | `onSignalsChanged` | a signal you watch has a new value |
| `canMessage(int bus, int id, list bytes)` | `onCanMessage` | a CAN message you watch has changed; `bytes` are numbers from 0 to 255 |

The names of all buttons are in [car-data.md](car-data.md). Changes of properties can be heard too: `onSpeedChanged`,
`onPositionChanged` (position, heading, compass), `onParkingChanged`, `onOutsideTemperatureChanged`, `onClockChanged`,
`onAudioSourceChanged`, `onUsbDevicesChanged`, `onSettingsChanged` (night, miles, parking aid, language, country, vehicle
name) and `onChanged` (connected, ignition, reverse, driver restricted).

## Closing the app

`Qt.quit()` ends it. In an app that was started from the unit's menu or from a USB stick, two quick taps in the top left
corner do the same.
