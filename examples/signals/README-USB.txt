CAR SIGNALS 1.0 - a test app for Ford SYNC 3 (firmware 3.4)

It shows what the car sends to the SYNC 3 unit and writes it to this USB stick. It only listens. Nothing is sent to the car,
nothing is installed, and nothing on the unit is changed: the app runs from memory and is deleted when you close it.

It has been tested only in an emulator, never in a car. You use it at your own risk.

YOU NEED
  - SYNC 3 with the FMods USB Installer already on it. Nothing else of FMods is needed.
  - an empty USB stick, FAT32 or exFAT

START
  1. Unpack the zip onto the stick. The folder SyncMyMod must be at the top of the stick.
  2. Park the car outside, with the parking brake on. Switch the ignition on. Wait two minutes after the unit has started.
  3. Take all other USB sticks out, plug this one in. The app appears after some seconds.

TEST (about 10 minutes, only while parked)
  1. Tap Start. Do what the line at the bottom says, then tap Next.
  2. Skip whatever your car does not have: just tap Next.
  3. In the last step, write down fuel level, outside temperature and tyre pressures as the car itself shows them.
  4. Tap Close, wait 10 seconds, take the stick out.

PLEASE SEND BACK
  - the folder "results" from the stick (signals.txt and log.txt)
  - your car's model and year, and what you wrote down
  - anything odd: a warning lamp, a message, a unit that got slow

WHAT IS IN THE RECORDING
  Names and numbers of car signals with the time since the start, for example doors, lights, speed, fuel, perhaps the mileage. It has
  no position and no phone data, and signals about the car's keys are left out. It is plain text: read it before you send it.

IF SOMETHING GOES WRONG
  - The app does not appear: take the stick out, wait 10 seconds, plug it in again.
  - The app covers the whole screen. Close it with the red button or with two quick taps in the top left corner.
  - Take the stick out and restart the unit: the app is gone then, because it was only in memory.
