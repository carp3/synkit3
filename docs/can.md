# CAN messages

Most apps do not need this page: [signals.md](signals.md) reads the same data by name.

An app cannot read the car's network directly, and does not need to. Ford's service `VS_CANShadow` receives the messages
the unit knows, takes each one apart and gives the result to every program that asked for it. synkit3 asks:

```c
#include <synkit/can.h>
#include <synkit/synkit.h>

static void speed(int bus, int id, const void *data, unsigned size, void *user) {
    if (size == 20) printf("%.1f km/h\n", synkit_can_float(data, size, 8));
}

synkit_can_watch(2, 0x109, SYNKIT_CAN_ON_CHANGE, speed, 0);      /* before or after synkit_car_start */
synkit_car_start("myapp");
```

The function runs in the background thread: be quick, store the value, use it elsewhere. In QML:

```qml
Component.onCompleted: car.watchCan(2, 0x109)
Connections { target: car; onCanMessage: if (id === 0x109) console.log(bytes[4]) }      // bytes: numbers from 0 to 255
```

QML gets the newest state of a message about 30 times a second at most, C and C++ get every one.

Good to know:

* The data is **Ford's own record**, not the 8 bytes from the wire: one field per signal, already scaled where Ford does
  that. The layout is different for every message and may change with the firmware, so check `size`.
* Only messages the unit knows can be watched. Others are never delivered, and there is no error.
* Nothing is sent to the car. The request goes to Ford's service on the unit. Sending CAN messages is not offered.
* The service remembers a program by its name, even when it crashed. synkit3 cancels old requests at the start and at
  the end. Give every app its own name, and do not run two copies of one app.

## Known messages

Bus 2 carries most of the car's messages, bus 1 a few, bus 4 is the faceplate (LIN).

| Bus, id | Size | Content |
|---|---|---|
| 2, `0x109` | 20 | byte 4: gear lever; byte 5: fuel level state; float at 8: speed in km/h |
| 2, `0x3B3` | 16 | float at 8: outside temperature in °C; 87 and more: unknown |
| 2, `0x3AA` | 18 | parking sensors in front, left to right: bytes 8, 9, 10, 13 (0 nothing, 1 touching, 12 and more far) |
| 2, `0x3AB` | 14 | the same for the rear: bytes 3, 4, 5, 8 |
| 2, `0x305` | 8 | front sensors of the other kind of car: bytes 0, 2, 3, 4 (31 touching, 0 far) |
| 2, `0x306` | 5 | the same for the rear: bytes 0, 2, 3, 4 |
| 2, `0x081` | 14 | steering wheel buttons, one byte each: 1 pressed, 0 not, 0xFF not reported |
| 4, `0x002` | 20 | faceplate: byte 0 volume knob, byte 1 tune knob (signed steps); buttons; bytes 16 to 19: time |

`synkit_car` and `synkit_button_next` already read all of these. The gear and fuel fields come from names in Ford's
software and were not tried out. More ids that Ford's user interface watches on bus 2 (contents not looked at):

`048 081 102 109 123 166 19E 1A6 1E9 202 219 221 228 22C 22D 275 277 279 27B 27C 281 28B 28E 295 29F 2A1 2A2 2D5 2D8 2D9
2DB 2DC 2DE 2E6 2F1 2F5 2F7 301 303 305 306 307 34A 34B 34C 34D 355 356 35C 35D 360 361 365 368 36D 373 374 38D 3A8 3AA
3AB 3B2 3B3 3D0 3D8 3DD 3DE 3DF 3E1 3E3 3E5 3E6 3E7 3E8 3EC 3EE 3F3 3F4 3F5 3F6 3FB 42D 430 433 434 440 447 472 473 475 479`

## Finding out what a message means

[examples/canwatch](../examples/canwatch/) prints messages when they change and marks the new bytes. Put ids in its list, run it, change
one thing (a door, a light, the temperature) and watch.
