#ifndef BROGUE_SDL2_AUDIO_H
#define BROGUE_SDL2_AUDIO_H

/* Small SDL2-only audio adapter for the Android build.  It intentionally uses
   SDL's core WAV loader instead of SDL_mixer so the existing vendored SDL2
   build remains self-contained. */
int sdlAudioInit(void);
void sdlAudioShutdown(void);
void sdlAudioPlaySfx(const char *filename);
void sdlAudioPlayRandomMusic(void);
void sdlAudioUpdate(void);
int sdlAudioIsMusicEnabled(void);
void sdlAudioSetMusicEnabled(int enabled);
int sdlAudioIsSfxEnabled(void);
void sdlAudioSetSfxEnabled(int enabled);
int sdlAudioGetMusicVolume(void);
void sdlAudioSetMusicVolume(int volume);
int sdlAudioGetSfxVolume(void);
void sdlAudioSetSfxVolume(int volume);

#endif
