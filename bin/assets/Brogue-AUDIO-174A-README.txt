Brogue-AUDIO 174Afinal conversion
================================

The sound effects in this directory come from the user-supplied
Brogue-AUDIO_174Afinal pack.  The pack documents itself as an older Brogue
1.7.4 build with music, sound effects, and Oryx tiles, but it does not provide
a separate audio license or redistribution permission.  Its background music
was replaced by the CC0 OpenGameArt tracks listed in
`audio/OPEN_GAME_ART_MUSIC_CREDITS.md`.  All music and sound effects default
to **off** on fresh installs and must be explicitly enabled from Display ->
Audio.

The mobile/SDL audio adapter exposes independent music/effects toggles and
volume controls.  Existing preference files are respected; the disabled
fallback only applies when a preference has not yet been saved.

The source pack's change notes, build notes, and included license texts are
retained in the import staging directory for provenance.  Confirm the
upstream audio terms before redistributing a release with playback enabled.
The existing Oryx tile attribution in `bin/assets/LICENSE.txt` remains
applicable to the game's graphical atlas.
