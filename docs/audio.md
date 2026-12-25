# Sound

`synkit/audio.h` plays raw samples (PCM). There is no decoder for MP3 or other files yet.

```c
#include <synkit/audio.h>

synkit_audio *a = synkit_audio_open(48000, 2);
synkit_audio_write(a, samples, frames);         /* waits while the buffer is full */
synkit_audio_close(a);                          /* plays the rest */
```

* 8000 to 48000 Hz, one or two channels, 16 bit samples or floats (`synkit_audio_write_float`).
* `synkit_audio_open_with` sets the latency. It moves in steps of 16 or 20 ms, so 60 can mean 80.
* `synkit_audio_delay` says how much is not played yet, `synkit_audio_room` how much fits without waiting.
* `synkit_audio_stop` is silence at once, `synkit_audio_drain` waits for the end. There is no pause: stop writing (and call
  `synkit_audio_stop`), later write on.
* When a program is too slow the sound breaks off and goes on by itself; `synkit_audio_dropouts` counts it.
* The unit mixes several programs. `synkit_audio_volume` is only for this sound; the car's volume is the driver's.

## Getting the speakers

In the car the radio module decides which source is heard. While it plays its own radio, the sound of the unit may not be
heard. So an app that plays music has to ask, when the user starts it:

```c
synkit_car_start("myapp");
...
synkit_speakers_request();                      /* the radio or music stops */
if (synkit_speakers()) ...                      /* 1: we have them */
synkit_speakers_release();                      /* the radio comes back; also happens when the app ends */
```

* During a call or voice control the unit takes them away. `synkit_audio_write` then plays silence and keeps the time, so
  your program needs no special case. Afterwards synkit3 asks for them again by itself.
* When the driver chooses another source, your app loses them and does not take them back. Look at `synkit_speakers()`, and
  stop playing.
* After a crash the unit still thinks the app has them, until the next synkit3 app starts or the driver chooses a source.

How it works: the unit's audio manager knows a fixed list of sources, each tied to one of Ford's programs. synkit3 uses the one
of Ford's audio test program (0x71), which is always there and makes no sound of its own. The manager then requests the car's
speakers as it does for USB music. **All this was seen in the emulator only.** The emulator's radio module is a simple stand-in,
so what a real car does with it is open. Volume, fading and what the screen shows meanwhile are not explored.
