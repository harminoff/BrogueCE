# Android port implementation status

This document records the code that is now implemented from
`ANDROID_PORT_PLAN.md` and the proof still required before calling the port a
release.

## Mobile menu design basis

The menu pass follows Android's current guidance rather than scaling desktop
widgets to fill a phone: actionable cards stay above the 48dp minimum touch
target, spacing follows an 8dp/4dp rhythm, system-bar and cutout insets remain
outside interactive content, and title/context/action groups use containment
and whitespace to make the hierarchy obvious. Color accents are reinforced by
labels, position, rails, and chevrons rather than carrying meaning alone.

The visual treatment also follows game-UI guidance to extend the game's own
identity. Brogue's bitmap type, dungeon geometry, restrained darkness, treasure
gold, magic violet, and danger red are therefore used as the design language
instead of applying a generic Material skin.

The bottom gameplay controller uses `bin/assets/oryx-gui-font.bmp`, a
higher-fidelity 24x36-cell glyph atlas sampled from the first 256 font cells of
the Oryx-tile build. Inventory and item-detail surfaces instead use
`bin/assets/brogue-gui-font.bmp`, generated from BrogueCE's own `tiles.png`, so
those text-led screens retain the game's thin classic type. Its extraction uses
the full Brogue cell and preserves lowercase descenders; the mobile renderer
uses a compact five-unit advance and a separate eleven-unit line height rather
than inheriting Oryx's wider control-label metrics. Both atlases are rendered
with nearest-neighbor scaling and per-label color modulation. The built-in 5x7
alphabet remains only as a fail-safe if a packaged bitmap cannot be loaded.

Research references:

- Android accessibility and 48dp targets:
  <https://developer.android.com/guide/topics/ui/accessibility/views/apps-views>
- Android content structure and containment:
  <https://developer.android.com/design/ui/mobile/guides/layout-and-content/content-structure>
- Android grids and density-independent units:
  <https://developer.android.com/design/ui/mobile/guides/layout-and-content/grids-and-units>
- Android system bars and safe areas:
  <https://developer.android.com/design/ui/mobile/guides/foundations/system-bars>
- Unity game UI and accessibility guidance:
  <https://learn.unity.com/course/practical-game-accessibility/unit/design-and-development/tutorial/user-interfaces-ui?version=2022.3>

## Implemented

The Android presentation is now owned by a single mobile shell. Title and
centralized Brogue button loops render as mobile action lists, gameplay
presents only the dungeon window plus a compact status ledger, top-aligned
transient text, and the mobile action rail, and centralized choices, text
screens, and text-entry prompts have explicit mobile states. The old desktop
sidebar is no longer the gameplay viewport on Android.

- `android/` is a Gradle/AGP 8.8 host targeting API 36, minSdk 26, NDK
  `28.2.13676358`, CMake `3.22.1`, and `arm64-v8a`/`x86_64`.
- SDL2 2.32.10 is vendored and built as a shared library before Brogue's
  `main` library. The native target compiles the existing Brogue core rather
  than a mobile-only simulation.
- `BrogueActivity` subclasses SDLActivity, installs versioned app-private
  content, sets `BROGUE_DATA_DIR`/`BROGUE_USER_DIR` before `loadKeymap()`,
  preserves user data across relaunch, and reports safe-area insets/cutouts to
  native code. PNG assets are converted once to SDL-loadable BMPs.
- `mobile-ui.c` translates Android controller and Back input into existing
  `KEYSTROKE` `rogueEvent` values. The dungeon viewport itself is display-only:
  map presses and releases are consumed without cursor or path movement. The
  IVAN-inspired gameplay
  console places DIRECTIONS, EXPLORE, and ITEMS on its left rail and INFO,
  DISPLAY, and SYSTEM on its right rail. All plan-listed mobile actions remain
  exposed, including Relabel, Autoplay, Discoveries, Feats, graphics,
  color-effects, and stealth-range toggles. The movement center becomes
  Select while Brogue's cursor is active, and movement buttons repeat after a
  hold. In portrait, the two rails consume the full available width around the
  square command grid; only the tabs and command cells are framed, with no
  redundant gameplay group-title strip above them.
- The SDL adapter uses SDL2's pixel-coordinate primary-pointer stream as the
  single Android touch authority. Physical fingers (`SDL_TOUCH_MOUSEID`),
  desktop-mode, stylus, accessibility, and injected taps all route through the
  same mobile hit tester; duplicate normalized finger events are ignored so a
  command can neither disappear nor fire twice.
- The mobile shell computes separate portrait/landscape layouts, reserves
  insets, draws readable category/action controls, and maps game-area taps back
  to canonical map-window cells. Android gameplay renders the dungeon window
  without the desktop sidebar; portrait uses a player-centered crop so the
  dungeon cells are substantially larger while landscape retains the wider
  view. Title and centralized button loops use mobile action lists with paging
  and disabled-state treatment. Invisible keyboard-navigation buttons are
  filtered from the touch list instead of becoming blank cards.
- Mobile menus now use a density-derived 8dp rhythm and compact 52-58dp action
  cards instead of dividing the entire screen into equal-height slabs. The
  title, context, actions, and paging controls have distinct visual levels;
  landscape menus use a centered maximum content width instead of stretching
  every row across the display.
- The menu theme is Brogue-specific rather than a generic Android skin: a
  quiet dungeon-grid backdrop, deterministic map-route motif, chamfered layered
  surfaces, warm treasure accents, cool navigation accents, explicit danger
  color, leading action rails, press depth, and trailing chevrons. Meaning is
  never carried by color alone.
- Rows without an enabled, actionable hotkey (desktop hints, capacity labels,
  and decorative separators) are omitted from touch lists rather than rendered
  as disabled cards. Mobile context copy retains the instruction the player needs.
- Inventory and item details use a dedicated classic presentation rather than
  the generic action-card skin: slot letters and disclosure arrows are hidden,
  item rows are unboxed text separated by hairlines, descriptions use Brogue's
  native font atlas, and Back/Close remain explicit full-size touch targets
  presented as bracketed text commands.
- Mobile button lists now carry an explicit title and explanatory body. This
  preserves confirmation questions, variant/mode descriptions, item details,
  inventory guidance, action-menu guidance, game stats, and file-picker
  prompts instead of hiding that text behind the touch cards.
- Help, Messages, Feats, Discoveries, and High Scores use a native, safe-area-aware,
  paged text-screen state with a touch continuation footer. Long bodies wrap
  at a readable fixed scale instead of shrinking the desktop canvas to fit.
  Short one-page surfaces now size their content panel to the text and keep the
  close action adjacent; all-caps section headings receive a second typographic
  level and underline without changing Brogue's bitmap-font identity.
- Explore -> Messages formats Brogue's canonical message archive into that
  shared `MESSAGES` text surface. The archive retains Brogue's real folded
  message groups, separates them with classic teal-and-gold hairlines, and uses
  the full history viewport instead of collapsing around a short first page.
  It retains the newest groups if the bounded mobile buffer fills, while the
  desktop animated archive remains unchanged.
- `getInputTextString()` now enters a dedicated mobile prompt state with a
  heading, wrapped question, visible input field, Android IME, and canonical
  Enter/Back result. Numeric seed entry is labeled `ENTER SEED`; other numeric
  entry remains `SELECT QUANTITY`.
- Opening touch releases are ignored until a fresh touch begins on newly
  opened lists and text screens. This prevents a pad command's release from
  immediately dismissing Help or selecting a confirmation card.
- Re-presenting the same animated title/flyout list is now an idempotent redraw
  rather than a new touch surface. This preserves an ordinary human gesture
  when a title animation frame occurs between finger-down and finger-up; the
  regression test exercises exactly that sequence.
- Each title/flyout input cycle clears the preceding navigation event before
  waiting again. This prevents the `p`/`v` event that opened a flyout from
  continuously rebuilding its button array and racing the Android renderer.
- Graphics switching remains on `Display -> Graphics`, where it sends
  Brogue's existing `GRAPHICS_KEY` and cycles `TEXT`/`TILES`/`HYBRID` without
  changing tile assets or simulation state. The duplicate top-right HUD button
  has been removed, and the whole status strip safely consumes non-action taps.
- Portrait gameplay uses a tighter second-stage player-centered crop (about
  1.35x beyond the original phone viewport); landscape remains wide.
- The gameplay status panel is now a full-width classic Brogue ledger: the
  native thin font, aligned three-column metrics, restrained vertical rules,
  gold depth/currency accents, and a centered condition line replace the boxed
  blue desktop-style panel. It retains HP/depth/weakness-adjusted strength,
  armor/gold/stealth range, and up to three urgent conditions (or `STATUS OK`),
  including hunger/weak/faint nutrition alerts.
- When Brogue enters cursor/inspection mode, the active tab changes to `EXIT`;
  tapping any category sends the canonical Escape event, returns to normal
  controls, and selects that category without requiring a hardware keyboard.
- The Explore page now follows IVAN's command-to-prompt pattern: tapping
  `Inspect` emits Brogue's native Return-to-cursor command, replaces the action
  grid with eight cursor directions plus `Select`, and exposes `Exit` on the
  active rail. Plain wrapped text immediately below the stats follows the
  cursor and presents Brogue's native location description without a panel;
  undiscovered cells remain spoiler-safe. `Auto` retains Brogue's separate
  automatic-exploration command.
- Normal gameplay messages now share that top-of-map position beneath the stat
  ledger. They render as centered free text with a small glyph shadow instead
  of occupying a boxed banner immediately above the controller.
- Android action menus omit the desktop/debug-only Easy mode, Create
  item/monster, and dungeon-seed entries; save/load, help, playback, and
  contextual item buttons continue to use their existing Brogue button paths.
- UI-only rail, category, and pagination touches are consumed as harmless
  cursor-hover events so they never surface Brogue's `Event error!` message.
- Brogue's `REQUIRE_ACKNOWLEDGMENT` waits now enter an explicit mobile modal
  state. The controller is replaced by a full-width `CONTINUE` action, a fresh
  tap anywhere emits the canonical Space key, Android Back remains Escape, and
  the desktop-only `Press space or click` recovery prompt is not shown.
- SDL lifecycle/render-reset events flush an active recording, cancel active
  touches, stop text input, drop renderer resources, and rebuild them on the
  next frame. Android native main returns instead of calling `exit()` after
  `rogueMain()`.
- `test/mobile_layout_test.c` covers safe-area layout, orientation branches,
  Back-to-Escape translation, deterministic game-over actions, ordinary escape
  and mastery end-run pages, and playback progress state. The Android NDK
  syntax-check passes for the standalone fixture.
- The current mobile slice adds Android-owned game-over actions, end-run pages,
  playback controls/help/annotation/error/progress surfaces, directional
  targeting with cursor descriptions, a full Status info page, and a custom
  numeric keypad that keeps the Android IME out of numeric prompts. The focused
  test now covers numeric Enter and targeting state transitions; the Android
  compiler syntax-checks the standalone test. Wizard mode also exposes its
  item/monster conjurer through a mobile-only `Create` control, while normal
  touch play keeps that debug command hidden.
- The current debug artifact is
  `android/app/build/outputs/apk/debug/app-debug.apk`, 13,269,497 bytes, with
  SHA-256 `F32C46D89B8A80E3C99B653947A8F12BB66E19261A768BF8018B8027E2003448`.
  It is installed and launched on the repeatable API 36 x86_64 emulator AVD
  `broguece-api36-legacy` as
  `io.github.harminoff.broguece/.BrogueActivity`. The exact APK passes
  `apksigner verify` and 16 KB `zipalign` checks.

## Emulator scenario evidence

The remaining checklist runs use `emulator-5554`, AVD
`broguece-api36-legacy`, Google Play API 36 x86_64, 1080x1920 portrait, and
the ANGLE renderer. The API 36.1 Play image was discarded because its
SurfaceFlinger `GoldfishMapper` RegionSampling thread repeatedly aborted and
made Android's package/activity services disappear; this is why the stable
API 36 image is the test target. The emulator is accelerated with WHPX and
uses the sandbox ADB key directory when started from this workspace.

Verified on the emulator with fresh framebuffer captures from the exact
SHA-256 `F32C46D89B8A80E3C99B653947A8F12BB66E19261A768BF8018B8027E2003448`
debug APK:

- Title, new game, gameplay status ledger, and full-width controller:
  `android/build/broguece-emulator-current-playback-quit-confirm.png` and
  `android/build/broguece-emulator-current-newgame.png`.
- Explore -> Inspect with a live terrain description:
  `android/build/broguece-emulator-current-inspection.png`.
- Real death -> posthumous inventory -> Android Back -> Continue:
  `android/build/broguece-emulator-current-death.png`,
  `android/build/broguece-emulator-current-death-inventory.png`, and
  `android/build/broguece-emulator-current-after-continue.png`.
- Inventory -> Throw -> directional targeting, retarget, and cancellation:
  `android/build/broguece-emulator-current-targeting2.png`,
  `android/build/broguece-emulator-current-targeting-retarget.png`, and
  `android/build/broguece-emulator-current-targeting-cancel.png`. The earlier
  stable-emulator capture `broguece-emulator-target-empty-selected.png` also
  records the accepted non-creature stone-wall target.
- Wizard-mode accelerated end-run smoke on the exact rebuilt APK: an ordinary
  escape through the real depth/stair path and a mastery portal run, with the
  Android-owned end-run acknowledgments visible in
  `android/build/broguece-emulator-current-ordinary-victory.png`,
  `android/build/broguece-emulator-wizard-escape.png`, and
  `android/build/broguece-emulator-wizard-mastery.png`.
- View -> View Recording -> LastRecording, playback controls, seek, inspect,
  inventory inspection, and System -> Quit back to the title menu:
  `android/build/broguece-emulator-current-playback-controls.png`,
  `android/build/broguece-emulator-current-playback-seek.png`,
  `android/build/broguece-emulator-current-playback-inspection-mode.png`,
  `android/build/broguece-emulator-current-playback-inventory.png`, and
  `android/build/broguece-emulator-current-playback-quit-confirm.png`.

The emulator run includes a real depth-1 death transition, all posthumous
continuation surfaces, and both ordinary escape and mastery end-run surfaces.
The end-run smoke uses wizard mode's existing invulnerability/stair controls to
make the 26/40-floor route repeatable; deterministic Android layout fixtures in
`test/mobile_layout_test.c` cover the same ordinary/mastery pages without
requiring a long normal-mode run.
- `apksigner verify --verbose` passes with APK Signature Scheme v2, and
  `zipalign -c -P 16 -v 4` passes for the same artifact. The captured gameplay
  frame shows the enlarged Oryx-font controller, full-width status ledger,
  player-centered tile viewport, and map-touch-safe command surface.

## Verification completed

- Desktop Windows SDL build succeeds with MSYS2 (`make -B ...
  SYSTEM=WINDOWS ... bin/brogue.exe`); existing compiler warnings remain.
- The deterministic Brogue seed catalog matches the checked-in fixture for 25
  seeds through depth 40.
- The Android CMake/Ninja native target configures and links `libmain.so` with
  the installed NDK; the Android Java glue and `BrogueActivity` compile with
  the installed Android 36 SDK/JDK 21.
- The standalone mobile layout/input fixture syntax-checks with the Android
  NDK compiler; its deterministic game-over, end-run, and playback-progress
  assertions are documented above.
- Gradle 8.12 was downloaded into the project-local wrapper cache and
  `:app:assembleDebug` produced `android/app/build/outputs/apk/debug/app-debug.apk`.
- The debug APK passes `apksigner verify` (APK Signature Scheme v2) and
  `zipalign -c -P 16 -v 4`. The corrected mobile-owned APK installed
  successfully on the reattached Pixel 9 Pro XL and produced a fresh portrait
  framebuffer.
- Fixed mobile action-list labels dropping the first character after Brogue's
  four-byte color escapes (`PLAY`/`VIEW`/`QUIT` now remain intact). The rebuilt
  debug APK is signed/aligned and ready for reinstall.
- The final portrait framebuffer shows a separated `BROGUE` title and readable
  `NEW GAME`, `PLAY`, `VIEW`, and `QUIT` cards without the prior clipped title
  fragment.
- A fresh portrait gameplay framebuffer on the reattached Pixel 9 Pro XL shows
  the player-centered dungeon crop, status strip, mobile action rail, and
  readable enlarged cells in the built APK.
- Fresh Pixel 9 Pro XL frames also verified the mobile `PLAY` flyout, the
  context-bearing `CHOOSE VARIANT` dialog, the native High Scores text screen,
  and the dedicated seed-entry prompt. The ordinary menu no longer opens the
  IME, while the actual entry prompt does.
- The menu redesign builds successfully, installs in place, and has historical
  fresh Pixel 9 Pro XL framebuffer proof for the title menu, gameplay return,
  compact Help screen, confirmation dialog, inventory list, and item-details
  action popup. The inventory capture also verified that desktop-only
  hint/separator rows no longer become touch cards. Human-duration touchscreen
  presses (250 ms, spanning several title animation frames) verified New
  Game, Play, View, High Scores, and Quit on the earlier physical artifact;
  current `apksigner` v2 verification and 16 KB `zipalign` checks pass for the
  exact emulator artifact recorded above.
- The current artifact was installed on the stable `broguece-api36-legacy`
  emulator and exercised through title, gameplay, inspection, targeting,
  recording playback, inventory inspection during playback, continuation, and
  exit. The current framebuffer captures listed above are from this exact
  SHA-256 `F32C46D89B8A80E3C99B653947A8F12BB66E19261A768BF8018B8027E2003448`
  APK; the older non-creature target screenshot is retained as historical
  stable-emulator evidence.
- A fresh Pixel 9 Pro XL framebuffer verifies that Messages uses the tall
  archive viewport, semantic group dividers, and a non-overlapping Close
  control on the exact installed APK above.
- The acknowledgment regression test verifies that a stale opening release is
  ignored and a fresh touch produces `ACKNOWLEDGE_KEY`. The rebuilt APK was
  installed byte-for-byte on the Pixel 9 Pro XL. The affected save resumed
  after paralysis, so that already-completed notice was not available for a
  second physical-device acknowledgment gesture.

## Remaining release gates

- The mobile-owned debug APK now has repeatable emulator framebuffer proof.
  Assemble and sign a release APK/AAB and install that candidate on the
  emulator and, before public release, a physical Android device. Verify
  portrait/landscape, safe-area cutouts, movement hold-repeat, map-tap
  suppression, modal menus, Android Back, text-entry/IME, background/foreground,
  renderer recreation, save/relaunch, and screenshot output.
- Run the plan's replay round-trip and release checks (APK signing continuity,
  16 KB alignment, artifact hash, and real-device framebuffer evidence). The
  source checkout currently contains seed catalogs but no replay fixture
  directory, so that fixture must be supplied before claiming replay parity.
- A later mobile-UX slice can add pinch zoom/pan/recenter and broader
  recording/end-run fixture coverage. Numeric entry and nonblocking
  monster/floor-item inspection panels are now implemented; a normal-mode
  26-floor run remains an optional release smoke beyond the repeatable wizard
  and deterministic fixture evidence.
