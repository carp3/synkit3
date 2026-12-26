# Everything the car sends, by name

The unit receives well over a hundred kinds of CAN messages: doors, lights, tyres, fuel, engine, climate, warning lamps, parking
aid, hybrid battery and more. Ford's service on the unit takes them apart. Your program can ask it for any single value:

```c
#include <synkit/signals.h>

synkit_signal_watch("FuelLvl_Pc_Dsply");            /* or "*" for everything */
synkit_car_start("myapp");
...
double fuel = synkit_signal("FuelLvl_Pc_Dsply", -1);        /* -1 if not known */
```
```qml
Component.onCompleted: car.watch("FuelLvl_Pc_Dsply")
Connections { target: car; onSignalsChanged: fuel.text = car.value("FuelLvl_Pc_Dsply") }       // undefined while unknown
```

* **All of it is inside your executable.** Nothing is installed on the unit or changed there, no other program is needed, and it
  works without a window too. It only listens; nothing is sent to the car.

* **It needs a firmware package at setup**: `synkit setup PACKAGE`. synkit3 reads from it where each value is in a message. Without it these
  functions know no signals and every value stays unknown; [speed, gear, GPS and the rest](car-data.md) and [CAN messages](can.md) work.

## The list

**[All 1,331 signal names](signal-names.txt)**, with a filter. On your computer the same list also says which values a signal can have:

```bash
synkit signals                  # all of them
synkit signals tire press       # those with both words in the name
synkit signals 3b4              # those of one CAN message
```
```
FuelLvl_Pc_Dsply                     434   number, scaled
```

That is the name, the CAN message it comes in, and its values. Some names come in several messages, so there are 1,394 signals in all.

## What to expect

* **No car sends everything.** The list covers all cars that got SYNC 3, hybrids and vans too. What yours does not send stays unknown.
* **The same thing can have several names**, one for each generation of cars. Watch them all and take the one that is known.
* **The names are short and there is no manual.** `_St`, `_Stat`, `_Actl`: a state; `_Rq`: a request; `_Pc`: percent; `_Te`: temperature;
  `_Dsply`: as shown to the driver; `_B_`: yes or no; `LF RF LR RR`: left/right front/rear wheel.
* **States are numbers** and what each one means is not written anywhere. [examples/signals](../examples/signals/) helps: tap "Hide
  these", change one thing in the car, and see what appears.
* "number, scaled" in the list means that Ford's program has already converted it to a real quantity. The unit of measure is a guess
  from the name. Compare with the car's own display before you trust it.
* `synkit_signal` gives the **last** value the car sent. When the car goes to sleep, it stays. Look at `ignition` in `synkit_car` too.
* For some signals the list says "0 can also mean: not sent".
* When a record has another size than expected (another firmware), it is ignored and the values stay unknown.

For speed, reverse gear, temperature, parking aid and position use `synkit_car` ([car-data.md](car-data.md)): those are checked and have
clear units.

## Trying it in a car

`synkit package examples/signals --usb` makes a zip for a USB stick. The app starts from the stick, installs nothing, leads through
a list of things to do (doors, lights, belts and so on) and writes every change to `results/signals.txt` on the stick, with the step
it belongs to. Signals about the car's keys are left out of that file.

## How sure is this?

The list was compared on a unit in the emulator (firmware 3.4.23188): random data in 123 messages, and about 960 signals read by a
program there against what Ford's own function gives for the same data. All were equal, except for a few where the unit rightly
kept the last valid value. That shows that the *places* are right. What a value *means*, and which cars send it, **has not been
checked in a real car**. Never use any of it for something that must be safe.

About 16 more names appear in Ford's program, but their value is not, or not in a simple way, in what it hands out. They are left out.
