#ifdef BROGUE_ANDROID

#include <stdio.h>
#include <string.h>

#include <SDL.h>

#include "platform.h"
#include "sdl2-audio.h"

#define AUDIO_SFX_CHANNELS 6
#define AUDIO_MUSIC_VOLUME_BASE 64
#define AUDIO_SFX_VOLUME_BASE 112
#define AUDIO_MUSIC_CONFIG_FILE "brogue-music.cfg"
#define AUDIO_SFX_CONFIG_FILE "brogue-sfx.cfg"
#define AUDIO_MUSIC_VOLUME_CONFIG_FILE "brogue-music-volume.cfg"
#define AUDIO_SFX_VOLUME_CONFIG_FILE "brogue-sfx-volume.cfg"
#define AUDIO_MUSIC_TRACK_COUNT 6

typedef struct audioClip {
    Uint8 *data;
    Uint32 length;
    Uint32 position;
    boolean loop;
} audioClip;

static SDL_AudioDeviceID audioDevice;
static SDL_AudioSpec audioSpec;
static audioClip musicClip;
static audioClip sfxClips[AUDIO_SFX_CHANNELS];
static boolean audioReady;
static boolean audioPreferencesLoaded;
static boolean musicEnabled = false;
static boolean sfxEnabled = false;
static volatile boolean musicTrackFinished;
static unsigned int musicRandomState;
static int lastMusicTrack = -1;
/* The slider is exposed as a percentage, while the legacy mixer gains above
   preserve the port's existing loudness at the 100% setting. */
static int musicVolume = 100;
static int sfxVolume = 100;

static const char *const musicTracks[AUDIO_MUSIC_TRACK_COUNT] = {
    "bkg_dungeon_ambience.wav",
    "bkg_dark_cavern_001.wav",
    "bkg_dark_cavern_002.wav",
    "bkg_ancient_caverns.wav",
    "bkg_dungeon_ambient_loop.wav",
    "bkg_into_the_caves.wav"
};

static boolean loadAudioPreference(const char *filename, boolean fallback) {
    FILE *file = fopen(filename, "r");
    int enabled = fallback ? 1 : 0;
    if (file) {
        if (fscanf(file, "%d", &enabled) != 1) enabled = fallback ? 1 : 0;
        fclose(file);
    }
    return enabled != 0;
}

static void saveAudioPreference(const char *filename, boolean enabled) {
    FILE *file = fopen(filename, "w");
    if (!file) return;
    fprintf(file, "%d\n", enabled ? 1 : 0);
    fclose(file);
}

static int clampAudioVolume(int volume) {
    if (volume < 0) return 0;
    if (volume > 100) return 100;
    return volume;
}

static int loadAudioVolume(const char *filename, int fallback) {
    FILE *file = fopen(filename, "r");
    int volume = fallback;
    if (file) {
        if (fscanf(file, "%d", &volume) != 1) volume = fallback;
        fclose(file);
    }
    return clampAudioVolume(volume);
}

static void saveAudioVolume(const char *filename, int volume) {
    FILE *file = fopen(filename, "w");
    if (!file) return;
    fprintf(file, "%d\n", clampAudioVolume(volume));
    fclose(file);
}

static void ensureAudioPreferencesLoaded(void) {
    if (audioPreferencesLoaded) return;
    /* The imported pack has no separate audio license in its documentation.
       Keep playback opt-in on fresh installs; users can enable each channel
       from Display -> Audio after reviewing the pack terms. */
    musicEnabled = loadAudioPreference(AUDIO_MUSIC_CONFIG_FILE, false);
    sfxEnabled = loadAudioPreference(AUDIO_SFX_CONFIG_FILE, false);
    musicVolume = loadAudioVolume(AUDIO_MUSIC_VOLUME_CONFIG_FILE, 100);
    sfxVolume = loadAudioVolume(AUDIO_SFX_VOLUME_CONFIG_FILE, 100);
    audioPreferencesLoaded = true;
}

static void freeClip(audioClip *clip) {
    if (!clip) return;
    if (clip->data) SDL_free(clip->data);
    memset(clip, 0, sizeof(*clip));
}

static boolean loadClip(const char *filename, audioClip *clip) {
    char path[BROGUE_FILENAME_MAX];
    SDL_AudioSpec sourceSpec;
    Uint8 *sourceBuffer = NULL;
    Uint32 sourceLength = 0;
    SDL_AudioCVT converter;

    if (!filename || !clip || !audioReady) return false;
    snprintf(path, sizeof(path), "%s/assets/audio/%s", dataDirectory, filename);
    if (!SDL_LoadWAV(path, &sourceSpec, &sourceBuffer, &sourceLength)) {
        /* Audio assets are optional; a missing clip is a normal silent no-op
           rather than a runtime error. */
        return false;
    }

    if (SDL_BuildAudioCVT(&converter, sourceSpec.format, sourceSpec.channels,
                          sourceSpec.freq, audioSpec.format, audioSpec.channels,
                          audioSpec.freq) < 0) {
        SDL_FreeWAV(sourceBuffer);
        return false;
    }

    if (converter.needed) {
        converter.len = (int)sourceLength;
        converter.buf = (Uint8 *)SDL_malloc((size_t)converter.len * converter.len_mult);
        if (!converter.buf) {
            SDL_FreeWAV(sourceBuffer);
            return false;
        }
        memcpy(converter.buf, sourceBuffer, sourceLength);
        if (SDL_ConvertAudio(&converter) < 0) {
            SDL_free(converter.buf);
            SDL_FreeWAV(sourceBuffer);
            return false;
        }
        clip->data = converter.buf;
        clip->length = (Uint32)converter.len_cvt;
        SDL_FreeWAV(sourceBuffer);
    } else {
        clip->data = sourceBuffer;
        clip->length = sourceLength;
    }
    clip->position = 0;
    return true;
}

static void mixClip(audioClip *clip, Uint8 *stream, int length, int volume) {
    if (!clip || !clip->data || !clip->length || !length) return;
    int remaining = length;
    Uint8 *destination = stream;
    while (remaining > 0 && clip->data) {
        Uint32 available = clip->length - clip->position;
        Uint32 amount = (Uint32)remaining < available ? (Uint32)remaining : available;
        SDL_MixAudioFormat(destination, clip->data + clip->position,
                           audioSpec.format, amount, volume);
        destination += amount;
        remaining -= (int)amount;
        clip->position += amount;
        if (clip->position < clip->length) continue;
        if (clip->loop) {
            clip->position = 0;
        } else {
            freeClip(clip);
        }
    }
}

/* Music tracks are loaded by the game thread, not from the audio callback.
 * Leave a completed track in place and notify the next game-loop poll so it
 * can select/load another track without doing filesystem work on the callback
 * thread. */
static void mixMusic(Uint8 *stream, int length, int volume) {
    if (!musicClip.data || !musicClip.length || !length) return;
    if (musicClip.position >= musicClip.length) {
        musicTrackFinished = true;
        return;
    }

    int remaining = length;
    Uint8 *destination = stream;
    while (remaining > 0 && musicClip.position < musicClip.length) {
        Uint32 available = musicClip.length - musicClip.position;
        Uint32 amount = (Uint32)remaining < available ? (Uint32)remaining : available;
        SDL_MixAudioFormat(destination, musicClip.data + musicClip.position,
                           audioSpec.format, amount, volume);
        destination += amount;
        remaining -= (int)amount;
        musicClip.position += amount;
    }
    if (musicClip.position >= musicClip.length) musicTrackFinished = true;
}

static void audioCallback(void *userdata, Uint8 *stream, int length) {
    (void)userdata;
    SDL_memset(stream, 0, (size_t)length);
    if (musicEnabled) {
        mixMusic(stream, length, AUDIO_MUSIC_VOLUME_BASE * musicVolume / 100);
    }
    if (sfxEnabled) {
        for (int i = 0; i < AUDIO_SFX_CHANNELS; i++) {
            mixClip(&sfxClips[i], stream, length,
                    AUDIO_SFX_VOLUME_BASE * sfxVolume / 100);
        }
    }
}

int sdlAudioInit(void) {
    if (audioReady) return 1;
    ensureAudioPreferencesLoaded();
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        SDL_Log("Brogue audio disabled: %s", SDL_GetError());
        return 0;
    }

    SDL_AudioSpec desired;
    SDL_zero(desired);
    desired.freq = 22050;
    desired.format = AUDIO_S16SYS;
    desired.channels = 2;
    desired.samples = 1024;
    desired.callback = audioCallback;
    audioDevice = SDL_OpenAudioDevice(NULL, 0, &desired, &audioSpec,
                                      SDL_AUDIO_ALLOW_FREQUENCY_CHANGE
                                          | SDL_AUDIO_ALLOW_CHANNELS_CHANGE);
    if (!audioDevice) {
        SDL_Log("Brogue audio disabled: %s", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return 0;
    }
    audioReady = true;
    SDL_PauseAudioDevice(audioDevice, 0);
    return 1;
}

static int nextMusicTrack(void) {
    if (!musicRandomState) {
        musicRandomState = SDL_GetTicks() ^ 0xB70A6E5Du;
        if (!musicRandomState) musicRandomState = 1;
    }
    musicRandomState = musicRandomState * 1664525u + 1013904223u;
    int index = (int)(musicRandomState % AUDIO_MUSIC_TRACK_COUNT);
    if (AUDIO_MUSIC_TRACK_COUNT > 1 && index == lastMusicTrack) {
        index = (index + 1) % AUDIO_MUSIC_TRACK_COUNT;
    }
    lastMusicTrack = index;
    return index;
}

void sdlAudioPlayRandomMusic(void) {
    audioClip next;
    ensureAudioPreferencesLoaded();
    if (!audioReady || !musicEnabled) return;
    const char *filename = musicTracks[nextMusicTrack()];
    memset(&next, 0, sizeof(next));
    if (!loadClip(filename, &next)) return;
    SDL_LockAudioDevice(audioDevice);
    freeClip(&musicClip);
    musicClip = next;
    musicTrackFinished = false;
    SDL_UnlockAudioDevice(audioDevice);
}

void sdlAudioUpdate(void) {
    if (!audioReady) return;
    boolean advance = false;
    SDL_LockAudioDevice(audioDevice);
    if (musicTrackFinished) {
        musicTrackFinished = false;
        advance = true;
    }
    SDL_UnlockAudioDevice(audioDevice);
    if (advance && musicEnabled) sdlAudioPlayRandomMusic();
}

void sdlAudioPlaySfx(const char *filename) {
    audioClip next;
    ensureAudioPreferencesLoaded();
    if (!audioReady || !sfxEnabled || !filename) return;
    memset(&next, 0, sizeof(next));
    if (!loadClip(filename, &next)) return;
    SDL_LockAudioDevice(audioDevice);
    int channel = -1;
    for (int i = 0; i < AUDIO_SFX_CHANNELS; i++) {
        if (!sfxClips[i].data) {
            channel = i;
            break;
        }
    }
    if (channel < 0) channel = 0;
    freeClip(&sfxClips[channel]);
    sfxClips[channel] = next;
    SDL_UnlockAudioDevice(audioDevice);
}

int sdlAudioIsMusicEnabled(void) {
    ensureAudioPreferencesLoaded();
    return musicEnabled ? 1 : 0;
}

void sdlAudioSetMusicEnabled(int enabled) {
    ensureAudioPreferencesLoaded();
    musicEnabled = enabled != 0;
    saveAudioPreference(AUDIO_MUSIC_CONFIG_FILE, musicEnabled);
    if (!audioReady) return;
    if (!musicEnabled) {
        SDL_LockAudioDevice(audioDevice);
        freeClip(&musicClip);
        musicTrackFinished = false;
        SDL_UnlockAudioDevice(audioDevice);
    } else {
        sdlAudioPlayRandomMusic();
    }
}

int sdlAudioIsSfxEnabled(void) {
    ensureAudioPreferencesLoaded();
    return sfxEnabled ? 1 : 0;
}

void sdlAudioSetSfxEnabled(int enabled) {
    ensureAudioPreferencesLoaded();
    sfxEnabled = enabled != 0;
    saveAudioPreference(AUDIO_SFX_CONFIG_FILE, sfxEnabled);
    if (!audioReady || sfxEnabled) return;
    SDL_LockAudioDevice(audioDevice);
    for (int i = 0; i < AUDIO_SFX_CHANNELS; i++) freeClip(&sfxClips[i]);
    SDL_UnlockAudioDevice(audioDevice);
}

int sdlAudioGetMusicVolume(void) {
    ensureAudioPreferencesLoaded();
    return musicVolume;
}

void sdlAudioSetMusicVolume(int volume) {
    ensureAudioPreferencesLoaded();
    musicVolume = clampAudioVolume(volume);
    saveAudioVolume(AUDIO_MUSIC_VOLUME_CONFIG_FILE, musicVolume);
}

int sdlAudioGetSfxVolume(void) {
    ensureAudioPreferencesLoaded();
    return sfxVolume;
}

void sdlAudioSetSfxVolume(int volume) {
    ensureAudioPreferencesLoaded();
    sfxVolume = clampAudioVolume(volume);
    saveAudioVolume(AUDIO_SFX_VOLUME_CONFIG_FILE, sfxVolume);
}

void sdlAudioShutdown(void) {
    if (!audioReady) return;
    SDL_LockAudioDevice(audioDevice);
    freeClip(&musicClip);
    for (int i = 0; i < AUDIO_SFX_CHANNELS; i++) freeClip(&sfxClips[i]);
    SDL_UnlockAudioDevice(audioDevice);
    SDL_CloseAudioDevice(audioDevice);
    audioDevice = 0;
    audioReady = false;
    musicTrackFinished = false;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

#endif
