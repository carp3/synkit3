# Car data

The values here are checked and have clear units. Everything else that the car sends: [signals.md](signals.md).

The unit's services tell each other what happens by publishing named items. `synkit_car_start()` listens to some of them and to
several CAN messages in a background thread. It publishes nothing and sends nothing to the car.

```c
#include <synkit/synkit.h>

synkit_car_start("myapp");             /* once, at the start; QML apps do this by themselves */
synkit_car car;
synkit_car_get(&car);                  /* whenever you like: the latest values */
if (car.reverse == 1) { ... }
```

Always handle `SYNKIT_UNKNOWN` (-1). It is the value before the first message arrives, on a firmware that has no such item,
and when a message does not look as expected. In QML, `car.driverRestricted` is `true` when unknown: the safe side.

| Item | Content | Used for |
|---|---|---|
| `PwrMgr/IgnitionEvent` | 4 bytes: 0 off, 1 accessory, 2 on | `ignition` |
| `CANShadow/GearStateEvent` | 4 bytes: 1 reverse, 0 any other gear | `reverse` |
| `HMI/HmiDriverRestrictionStatus` | 1 byte: 1 restricted, 0 not | `driver_restricted` |
| `NAV/NTFY_NavCurrentPositionData` | 56 bytes, once a second: whole degrees and fraction for latitude (0, 8) and longitude (16, 24), heading in degrees (36), compass direction 0 to 7 (48) | position, `heading`, `compass` |
| `AUDIO/MODE_NOTIFICATION` | 12 bytes: number of the source that plays | `audio_source`, see [audio.md](audio.md) |
| `ILLUM/DimmingStatus` | 20 bytes, first number: 1 day or 2 night chosen by the driver, 3 day or 4 night when automatic; then dim level, brightness setting, automatic dimming possible, and on | `night` |
| `HMI/HmiUpdateCurrentDistanceUnit` | 1 byte: 0 kilometres, 1 miles | `miles` |
| `HMI/HmiUpdateCurrLanguage` | 1 byte: Ford's number of the language | `language` |
| `HMI/HmiVehicleNamePlates` | 43 bytes: text, starting with a space | `vehicle_name` |
| file `/tmp/ExportRegion.txt` | text; the country as two letters of an old US code (`GM` is Germany), given to you as the usual one (`DE`) | `country` |
| car settings, see below | | `parking_aid` |
| CAN 2, `0x109` | see [can.md](can.md) | `speed` |
| CAN 2, `0x3B3` | see [can.md](can.md) | `outside_temperature` |
| CAN 2, `0x3AA` and `0x3AB`, or `0x305` and `0x306` | see below | `parking` |
| `VehicleSrv/ClockTime` | 8 bytes: year (2, low byte first), month, day, hour, minute, second, 0 | date and time |

These meanings come from watching the unit in the emulator with firmware 3.4.23188 while changing gear, speed and
ignition. Ignition "off" (0) was not observed there.

Speed, parking sensors and position turn "unknown" when nothing has arrived for 5 seconds, the temperature after 30.
All of this works in any program: with a window, without one, or in the background.

## Does it work in every car?

SYNC 3 was built into cars of several generations, and they do not all send the same messages. What synkit3 relies on:

* Items with a name do not depend on the car. Ford's services fill them.
* Ford's CAN service has one decoder for each message of a network, so `0x109` on bus 2 is the speed in every car that sends it. In
  a car that does not, the value stays unknown.
* A message or a settings block of another size than the known one counts as unknown, never as a guess.

Checked in the emulator with firmware 3.4.23188 only, **not yet in a real car**.

**Outside temperature.** Degrees Celsius. Unknown is `SYNKIT_TEMPERATURE_UNKNOWN` (-100), because -1 is a real temperature. In QML:
`car.outsideTemperatureKnown` and `car.outsideTemperature`.

**Parking sensors.** `car.parking[SYNKIT_PARK_REAR_LEFT]` and so on, in QML `car.parking[0]` to `[7]`. 1 is touching, 7 far away, 0 nothing
there. Cars use one of two sets of messages, which even count in opposite directions; a setting of the car says which one.
synkit3 reads that setting where Ford's programs do, and uses the same seven steps as Ford's picture of the car. Unknown means
that the car has no parking aid, or that it is not sending. The set with `0x305` has no number of its own for "nothing there"; it
gives 7. This is a hint for a picture. Never let anything that must be safe depend on it.

**Position.** It comes from the unit's own location service and works without navigation maps. When the GPS signal is lost,
that service goes on with its last or estimated position, and nothing in the data says so. The heading is the direction of
travel, so it stays as it was while the car stands. Do not use it for anything that must be right.

## Buttons

`synkit_button_next()` returns what was pressed, released or turned since the last call. In QML there are signals:

```c
synkit_button b;
while (synkit_button_next(&b)) printf("%s %d\n", synkit_button_name(b.id), b.value);     /* "seek_up 1", "seek_up 0", "volume 2" */
```
```qml
Connections { target: car; onButtonPressed: console.log(name); onKnobTurned: console.log(name, steps) }
```

* Faceplate: 1 to 9, radio, menu, sound, phone, nav, power, seek_down, seek_up, eject, info, mute, play, pause, source, display,
  home, play_pause, and the knobs volume and tune. Which ones exist depends on the car.
* Steering wheel: wheel_up, wheel_down, wheel_left, wheel_right, wheel_ok, wheel_mode, wheel_seek_left, wheel_seek_right, wheel_voice,
  wheel_volume_up, wheel_volume_down, wheel_media, wheel_mute, wheel_phone. Which byte is which button was read from the
  texts in Ford's software; not checked with a real wheel.
* **Ford's software gets every button too** and does its usual thing: "radio" still switches to the radio. An app
  cannot keep a button for itself.

## Look, language and units

```qml
color: car.night ? "#101820" : "white"                                     // as Ford's own screens do
text: car.miles ? Math.round(car.speed / 1.609344) + " mph" : Math.round(car.speed) + " km/h"
```

* `night` is what the unit shows at the moment, whether the car's light sensor or the driver decided it. Use it instead of the clock.
* `language` ("de-DE") is the language of the unit's screens, `country` ("DE") the one the car was set up for. They can differ.
* Tested in the emulator: day, night and automatic, both units, one language (en-GB), one country (Germany). The numbers of
  the other languages come from Ford's own list, and the table of countries is in `sdk/src/countries.h`.

## Listening to other items

```c
static void show(const char *item, const void *data, unsigned size, void *user) {
    printf("%s: %u bytes\n", item, size);
}
synkit_watch("HMI_AL/State", show, 0);      /* before synkit_car_start */
```

The function runs in the background thread. In a Qt app, do not touch Qt objects from it; store the value and let a
timer pick it up. Items seen so far besides the ones above: `CANShadow/Availability` (4 bytes), `HMI_AL/State` (4 bytes),
`VehicleSrv/ClockTimeInfo` (12 bytes).
