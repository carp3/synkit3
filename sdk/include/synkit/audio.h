/* SPDX-License-Identifier: MIT */
/**
 * @file synkit/audio.h
 * @brief Raw sound output (PCM), and asking the car for the speakers.
 */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup api_audio Sound
 * @brief Plays samples on the unit's sound card.
 *
 * The unit mixes them with its own sounds and converts the rate. Decoding files (MP3 and so on) is not part of it. Use one
 * synkit_audio from one thread at a time. In a car you also have to ask for the @ref api_speakers. More in docs/audio.md.
 *
 * @code{.c}
 * synkit_audio *a = synkit_audio_open(48000, 2);
 * synkit_audio_write(a, samples, frames);         // waits while the buffer is full
 * synkit_audio_close(a);                          // plays the rest
 * @endcode
 * @{
 */

/** An open sound output. */
typedef struct synkit_audio synkit_audio;

/** Settings for synkit_audio_open_with(). */
typedef struct synkit_audio_options {
    int rate;               /**< 8000 to 48000 samples per second; the unit itself works at 48000 */
    int channels;           /**< 1 or 2 (left, right, left, right, ...) */
    int latency_ms;         /**< how much sound is kept ready: 0 for the normal 200, else 50 to 1000. Small for games and
                                 instruments, large if your program is sometimes busy */
} synkit_audio_options;

/**
 * Opens a sound output with normal latency.
 * @param rate      8000 to 48000 samples per second
 * @param channels  1 or 2
 * @return the output, or NULL on error
 */
synkit_audio *synkit_audio_open(int rate, int channels);

/**
 * Opens a sound output with your own settings.
 * @param options  the settings
 * @return the output, or NULL on error
 */
synkit_audio *synkit_audio_open_with(const synkit_audio_options *options);

/**
 * Plays samples, waiting until there is room for them. If the program was too slow and the sound broke off, it goes on by
 * itself. Playing starts once the buffer is full, or with synkit_audio_drain().
 * @param audio    the output
 * @param samples  16 bit samples; with two channels left and right in turn
 * @param frames   how many. A frame is one sample for each channel
 * @return the number of frames, or -1 on error
 */
int synkit_audio_write(synkit_audio *audio, const short *samples, int frames);

/**
 * The same as synkit_audio_write() for floats.
 * @param audio    the output
 * @param samples  -1.0 to 1.0; louder is cut off
 * @param frames   how many. A frame is one sample for each channel
 * @return the number of frames, or -1 on error
 */
int synkit_audio_write_float(synkit_audio *audio, const float *samples, int frames);

/**
 * How much can be written now without waiting.
 * @param audio  the output
 * @return frames
 */
int synkit_audio_room(synkit_audio *audio);

/**
 * How much was written but not played yet, to keep pictures in step with the sound.
 * @param audio  the output
 * @return frames
 */
int synkit_audio_delay(synkit_audio *audio);

/**
 * How often the sound broke off so far because the program was too slow.
 * @param audio  the output
 * @return the number of times
 */
int synkit_audio_dropouts(synkit_audio *audio);

/**
 * Sets the volume of this output only. The car's volume is the driver's.
 * @param audio   the output
 * @param volume  0.0 silent to 1.0 unchanged (the start value)
 */
void synkit_audio_volume(synkit_audio *audio, float volume);

/**
 * Waits until everything written has been played. Then you can write again.
 * @param audio  the output
 * @return 0, or -1 on error
 */
int synkit_audio_drain(synkit_audio *audio);

/**
 * Silence at once: throws away what is waiting. Then you can write again.
 * @param audio  the output
 * @return 0, or -1 on error
 */
int synkit_audio_stop(synkit_audio *audio);

/**
 * Plays the rest, then closes the output. Call synkit_audio_stop() before it to end at once.
 * @param audio  the output; do not use it afterwards
 */
void synkit_audio_close(synkit_audio *audio);

/** @} */

/**
 * @defgroup api_speakers Speakers
 * @brief Asks the car for the speakers. **Experimental**, tested in the emulator only.
 *
 * The car's radio module decides what is heard; while the radio plays, it may not listen to the unit at all. All of this needs
 * synkit_car_start() and works in the background, so ask again later for the state.
 * @{
 */

/** Values of synkit_car::audio_source: the unit's number for what it plays. Others exist. */
enum synkit_audio_source {
    SYNKIT_SOURCE_PHONE = 0x40,         /**< a phone call */
    SYNKIT_SOURCE_EMERGENCY = 0x41,     /**< an emergency call */
    SYNKIT_SOURCE_VOICE = 0x50,         /**< voice control */
    SYNKIT_SOURCE_APP = 0x71,           /**< an app has the speakers (synkit_speakers_request()) */
    SYNKIT_SOURCE_NONE = 0xF0           /**< nothing of the unit's own; the radio may be playing */
};

/**
 * Asks for the speakers: the radio or music stops, as if the driver had chosen another source. Do it when the user wants to
 * hear your app, not at the start. Granted once synkit_speakers() is 1.
 * @return 0 if asked, -1 if not possible
 */
int synkit_speakers_request(void);

/** Gives the speakers back; the radio returns. Happens by itself when the app ends. */
void synkit_speakers_release(void);

/**
 * Tells whether this app has the speakers.
 * @return 1: yes. 0: not, or no longer (a call, voice control, or the driver chose another source)
 */
int synkit_speakers(void);

/**
 * Tells whether something more important is heard. synkit_audio_write() then plays silence by itself; time goes on.
 * @return 1 during a phone call, an emergency call or voice control, else 0
 */
int synkit_audio_interrupted(void);

/** @} */

#ifdef __cplusplus
}
#endif
