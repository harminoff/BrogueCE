Brogue-AUDIO 174Afinal conversion
================================

The WAV files in this directory come from the user-supplied
Brogue-AUDIO_174Afinal pack.  The pack documents itself as an older Brogue
1.7.4 build with music, sound effects, and Oryx tiles, but it does not provide
a separate audio license or redistribution permission.  The bank is included
in `bin/assets/audio/` again at the user's request, but both music and sound
effects default to **off** on fresh installs.  They must be explicitly enabled
from Display -> Audio.

The mobile/SDL audio adapter exposes independent music/effects toggles and
volume controls.  Existing preference files are respected; the disabled
fallback only applies when a preference has not yet been saved.

The optional `tiles-174a.png` atlas was converted from the pack's animated
`fonts/font-2_anim.png` sheet.  The third frame supplies the 174A text glyphs;
the first frame supplies the graphical glyphs, remapped into CE's 16x24 atlas
layout.  It can be selected in Display -> Tiles.  The source sheet is kept in
the import staging directory rather than shipped as a second runtime
dependency.

The source pack's change notes, build notes, and included license texts are
retained in the import staging directory for provenance.  Confirm the
upstream audio terms before redistributing a release with playback enabled.
The existing Oryx tile attribution in
`bin/assets/LICENSE.txt` remains applicable to the converted graphical atlas.
