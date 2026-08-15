# Brogue CE Android Port Plan

Status: implementation-ready plan  
Prepared: 2026-08-13  
Brogue CE baseline: `7f52dd9` (`v1.15.1-14-g7f52dd9`)  
Reference UI: `C:\Programming\Repos\IVAN`, branch `codex/android-port-release`

## Goal

Ship a phone-usable Android build of Brogue CE that:

- preserves the existing simulation, seed generation, recordings, save format, desktop controls, and graphical/text modes;
- uses a control scheme modeled on the IVAN Android port: a safe-area-aware viewport, persistent eight-way movement plus wait, action categories, direct map/menu touch, and explicit menu/prompt controls;
- supports portrait and landscape layouts without stretching the 100 by 34 Brogue grid across the whole display;
- stores writable data only in app-private storage and packages read-only content reproducibly;
- survives rotation, background/resume, renderer recreation, and ordinary Android process lifecycle events;
- produces a verifiable APK/AAB with current Android compatibility requirements.

This plan does not treat “the native code compiled” as completion. The final gate is the signed artifact running on a real Android device with touch, rotation, persistence, and framebuffer evidence.

## Android GUI ownership (required correction)

The first Android slice deliberately proved the native host and event seam, but
it still composites the desktop Brogue canvas underneath the mobile controls.
That hybrid is not the target experience: it duplicates controls, leaves
desktop-sized menus and sidebars competing with the mobile layout, and makes
the touch affordances ambiguous.

The Android build must therefore use a single mobile presentation layer:

- keep Brogue's simulation, canonical `screenTiles` data, button metadata, and
  `rogueEvent` contract;
- stop presenting the desktop title/menu/sidebar/prompt chrome on Android;
- render mobile-owned title, gameplay, inventory/action, prompt, help, save,
  and end-of-run states from explicit presentation state;
- expose existing Brogue actions through mobile rows/cards with availability,
  labels, confirmation, and Back behavior;
- retain the desktop SDL/terminal/web presentations unchanged behind
  `BROGUE_ANDROID` guards.

The existing overlay is a host/input proof only, not a playable release UI.
The next implementation slice is the extraction of centralized button/prompt
state followed by removal of the desktop canvas from Android presentation.

## Evidence boundary

This document is based on a source review of both repositories, inspection of IVAN's Android screenshots and Android host, and current SDL/Android documentation. No Brogue Android code, APK, emulator session, or device smoke test exists yet.

The Brogue CE checkout was clean at the baseline above. The IVAN checkout was used read-only because it contained an unrelated tracked modification and user-owned untracked media.

## What is already portable

### Brogue CE seams

- Brogue already separates platform input/rendering through `struct brogueConsole` in `src/platform/platform.h`.
- The SDL implementation in `src/platform/sdl2-platform.c` turns SDL keyboard and mouse events into `rogueEvent` values. Game input then converges at `executeEvent()` and `executeKeystroke()` rather than being scattered through the simulation.
- Eight-way movement, wait, items, search, stairs, exploration, messages, help, saving, and quitting already have stable key commands in `src/brogue/Rogue.h` and a single dispatcher in `src/brogue/IO.c`.
- Existing buttons already support labels without keyboard hotkeys through `setButtonText()`. Main-menu buttons also use wide click areas.
- The canonical display is `screenTiles[ROWS][COLS]` in `src/platform/tiles.c`, so Android can compose a mobile view from the same 100 by 34 output without changing map generation or game rules.
- SDL path support already distinguishes a data directory from the current working save directory, but its startup order and ordinary `fopen()` asset access need Android-specific handling.

### Constraints that prevent a build-only port

- `COLS` is 100 and `ROWS` is 34. The dungeon is 79 by 29 cells, beside a 20-column sidebar and below three message rows. The current renderer stretches that whole grid directly to the SDL window.
- `tiles.png`, `tiles.bin`, and the icon are loaded through normal filesystem paths. Android package assets are not ordinary files, so the present `IMG_Load`, `fopen`, and `fileExists` calls cannot safely point into the APK.
- `loadKeymap()` runs before the SDL game loop changes to the save directory. Android path setup therefore has to happen before keymap loading, not only inside `_gameLoop()`.
- Touch events, app lifecycle events, renderer-reset events, the Android Back key, controller input, and explicit soft-keyboard activation are not handled by the current SDL event adapter.
- The current SDL quit path calls `exit()`. SDL's Android host should return from native `main()` so the Activity can finish normally.
- Desktop “dirty rectangle” assumptions cannot be relied on after Android EGL surface swaps or context loss. Android frames must reconstruct the complete composed presentation.

## IVAN GUI review and what to reuse

The useful IVAN pattern is architectural, not a wholesale code copy:

- portrait stacks stats, map, a transient message/prompt area, a mode label, and a large square controller;
- landscape keeps stats across the top, gives most width to the map, and places the controller/action rail beside it;
- the controller is always a 3 by 3 grid, with eight directions and wait/select in the center;
- action-category tabs sit beside the controller, switch the grid from movement to commands, and dim unavailable groups;
- main menus and prompts have a separate navigation mode with page, direction, Select, and Back controls;
- touch is translated into the existing key/mouse buffer rather than calling gameplay code directly;
- safe insets, display cutouts, density, orientation, map zoom/pan, held-direction repeat, text prompts, and Android Back are all explicit states;
- the native game remains a texture that the mobile console positions and crops.

For Brogue, retain direct tapping on its map and existing buttons. The synthetic control pad is a complement for small screens and keyboard-oriented prompts, not a replacement for working point-and-click behavior.

## Target mobile experience

### Portrait

1. A compact status strip shows HP, depth, strength, armor, gold, stealth, and urgent conditions.
2. The dungeon viewport occupies the largest region and stays centered on the player by default.
3. Recent messages appear as a readable overlay at the bottom of the viewport; holding it opens message history.
4. Below the map is the active group label and the IVAN-style control block.
5. Three category tabs expose Explore, Items, and System commands.

### Landscape

1. The status strip spans the safe top edge.
2. The dungeon viewport occupies the left/content side.
3. The movement/action controller occupies a right or left rail, selectable by a mobile setting.
4. Prompts reserve a readable panel without shrinking the map on every normal message.

### Full-canvas and modal screens

- Title, help, discoveries, feats, inventory details, recordings, file lists, and other 100 by 34 screens use a fitted full-canvas view.
- When a screen enters `buttonInputLoop()`, enabled Brogue buttons are also exposed as large, scrollable mobile rows. Tapping a row emits that button's existing primary hotkey.
- Direct taps on the fitted canvas still map back to Brogue cell coordinates.
- Long text screens can pan vertically; no game text is made smaller merely to fit a phone.
- Text prompts open the Android IME. Numeric prompts may use a dedicated digit pad.

## Control mapping

### Movement mode

| Mobile control | Existing Brogue input |
|---|---|
| NW / N / NE | `y` / `k` / `u` |
| W / Wait / E | `h` / `z` / `l` |
| SW / S / SE | `b` / `j` / `n` |
| Tap dungeon | existing left mouse down/up at the translated Brogue cell |
| Select while using the cursor | `RETURN_KEY` |
| Back/cancel | `ESCAPE_KEY` |
| Physical D-pad/numpad | the same existing movement events |

Direction hold should use one bounded repeat timer, with an initial delay and a slower turn-by-turn repeat. It must cancel on finger-up, focus loss, backgrounding, modal entry, damage/death transitions, or when a new control is pressed. The queue must never accumulate stale movement turns.

### Explore actions

- Auto-explore (`x`)
- Search (`s`)
- Wait (`z`)
- Rest until better (`Z`)
- Go up (`<`)
- Go down (`>`)
- Cursor/look (`RETURN_KEY`)
- Message history (`M`)

### Item actions

- Inventory (`i`)
- Apply (`a`)
- Equip (`e`)
- Remove (`r`)
- Throw (`t`)
- Drop (`d`)
- Re-throw (`T`)
- Call (`c`)
- Relabel (`R`)
- Swap equipment (`w`)

### System actions

- Help (`?`)
- Discoveries (`D`)
- Feats (`F`)
- Graphics mode (`G`)
- Save and exit (`S`)
- Quit and abandon (`Q`), with Brogue's existing confirmation

Actions must carry plain-language labels and current availability. In particular, unavailable item actions, re-throw, stairs, and playback-only actions should be disabled rather than emitting inert input. “Save and exit” and “Quit and abandon” must remain visibly distinct.

### Menu/prompt controller

Use a 3 by 3 controller when direct list tapping is insufficient:

| Page up | Up | Page down |
|---|---|---|
| Left | Select | Right |
| Tab | Down | Back |

This maps to existing Brogue arrows, page keys, `TAB_KEY`, `RETURN_KEY`, and `ESCAPE_KEY`. Numeric entry replaces this grid with digits, delete, accept, and cancel. Normal text entry uses the system keyboard.

## Technical design

### 1. Android host

Add an isolated `android/` project based on SDL's Android project structure:

- Gradle wrapper and a current stable Android Gradle Plugin/Gradle pair;
- `compileSdk` and `targetSdk` 36, because Google Play begins requiring API 36 for new apps and updates on 2026-08-31;
- initial `minSdk` 26, matching the proven IVAN host while avoiding legacy inset/lifecycle branches;
- NDK r28.2 or later and CMake 3.22.1 or later;
- `arm64-v8a` for devices and `x86_64` for emulators;
- a native shared library named `main`, loaded after shared SDL2 by an `SDLActivity` subclass;
- SDL2 and SDL2_image built from pinned source, with SDL_image limited to PNG and its required dependencies;
- no source or build-tree changes to the existing Make-based desktop targets.

Recommended application ID for this unofficial fork: `io.github.harminoff.broguece`. Freeze the final ID before signing or public testing; changing it later creates a separate Android app and storage sandbox.

### 2. Content and writable storage

Mirror the proven IVAN separation while accounting for Brogue's startup order:

- Gradle packages `bin/assets/tiles.png`, `tiles.bin`, license material, and the default `keymap.txt`.
- `BrogueActivity` copies packaged content to a versioned internal directory such as `files/data/<content-version>/` before calling `super.onCreate()`.
- A separate stable `files/user/` directory holds `LastGame.broguesave`, named saves, recordings, run history, high scores, screenshots, and the user's keymap.
- The Activity sets `BROGUE_DATA_DIR` and `BROGUE_USER_DIR` environment values before SDL starts.
- Factor SDL path setup so native code assigns `dataDirectory` and changes to the user directory before `loadKeymap()`.
- Seed the default keymap only when the user's copy does not exist. Content upgrades must never overwrite saves, recordings, scores, or a customized keymap.
- Request no broad storage permission. A later export/import feature should use Android's Storage Access Framework.

Brogue's permadeath semantics make unrestricted Android Auto Backup undesirable: default to `android:allowBackup="false"` for saves. If cross-device backup is later desired, design explicit recording export rather than silently cloning resumable saves.

### 3. Mobile render composition

Keep `screenTiles[ROWS][COLS]` as the source of truth.

On Android only:

1. Render the complete Brogue canvas to an offscreen target texture with a stable cell aspect ratio.
2. Composite that texture into the mobile layout every frame.
3. In gameplay mode, sample the dungeon source rectangle separately from messages and compact status.
4. Center and clamp the dungeon crop around `player.loc`; support bounded pinch zoom and drag-pan plus a Recenter control.
5. Map destination taps back through the active crop to canonical Brogue window coordinates.
6. Use the existing glyph/tile atlas and color language for mobile labels and frames instead of adding an unrelated UI skin.
7. Recreate the canvas, generated tile textures, and any render targets on SDL renderer/device reset events.

Suggested presentation states:

- `MOBILE_TITLE`
- `MOBILE_GAMEPLAY`
- `MOBILE_BUTTON_LIST`
- `MOBILE_TEXT_PROMPT`
- `MOBILE_NUMERIC_PROMPT`
- `MOBILE_FULL_CANVAS`

Do not infer all of these from pixels. Add small, explicit state hooks at the centralized menu, prompt, and gameplay loops.

### 4. Compact status and messages

The desktop sidebar is too tall to scale into a portrait header. Build a compact status model from existing globals:

- HP and maximum HP;
- depth;
- strength and displayed/estimated armor;
- gold;
- stealth range;
- hunger and urgent timed conditions;
- turn or playback status when relevant.

Keep a full Info view that shows the original sidebar/canvas for monster, item, and detailed status inspection. Recent message text should come from Brogue's existing message state; touching/holding the banner must route to the existing message archive command.

### 5. Thin touch-to-event adapter

Create touch results such as `NONE`, `KEY`, `MOUSE`, and `REDRAW`. `sdl2-platform.c` consumes these and fills an ordinary `rogueEvent`:

- key controls set `eventType = KEYSTROKE` and existing key/modifier fields;
- map taps set the existing mouse event types and canonical cell coordinates;
- UI-only changes request redraw without entering the simulation;
- no touch handler calls `playerMoves()`, inventory functions, save functions, or other game logic directly.

Register the current button array at entry to `buttonInputLoop()` and clear it on every exit path. Filter disabled/separator rows, strip color escapes and padding for the mobile label, and retain the original hotkey as the action identity.

### 6. Keyboard, Back, and controllers

- Call `SDL_StartTextInput()` for a Brogue text prompt and `SDL_StopTextInput()` on accept, cancel, or prompt teardown.
- Continue accepting physical keyboard input through the existing SDL path.
- Map `SDLK_AC_BACK` to Brogue cancel/Back behavior. Do not let Android kill an active run without the game's confirmation/persistence policy.
- Add SDL game-controller D-pad, A/Select, B/Back, shoulder/page, and optional stick-to-cursor mappings through the same `rogueEvent` adapter.
- Keep mouse support for Chromebooks and external pointing devices.

### 7. Insets, orientation, and window modes

Subclass `SDLActivity`; do not edit SDL's supplied activity directly.

The Activity should:

- run edge-to-edge and report system-bar insets, display-cutout rectangles, and density through a narrow JNI call;
- permit live portrait/landscape rotation (`fullSensor`) and declare the configuration changes SDL handles;
- request a fresh inset/layout pass after focus, rotation, and system-bar changes;
- keep controls outside unsafe regions and ensure the map may extend behind bars only when no interaction is hidden there;
- support multi-window/resize events even if the primary experience is full-screen.

Status-bar visibility and controller handedness can be mobile settings. Start with the status bar visible, matching the reviewed IVAN phone layout, and treat immersive mode as optional rather than a launch blocker.

### 8. Lifecycle and save durability

Handle these SDL events explicitly:

- `SDL_APP_WILLENTERBACKGROUND`: cancel held touches, stop repeat timers, flush the current recording buffer to its app-private file, and stop issuing render work;
- `SDL_APP_DIDENTERBACKGROUND`: remain idle;
- `SDL_APP_WILLENTERFOREGROUND` / `SDL_APP_DIDENTERFOREGROUND`: mark the full canvas dirty, restore/recreate render resources, and resume input;
- `SDL_RENDER_DEVICE_RESET` and `SDL_RENDER_TARGETS_RESET`: destroy and rebuild textures from canonical CPU-side state;
- `SDL_QUIT`: take the normal Brogue exit path and return from native `main()` rather than calling `exit()`.

Background flushing must not rename the run, mark it ended, or create a second save. It only makes the existing deterministic recording durable so an unexpected process kill can recover through Brogue's normal load path.

## Planned file boundaries

### New files

- `android/settings.gradle`
- `android/build.gradle`
- `android/gradle.properties`
- `android/gradlew` and `android/gradlew.bat`
- `android/gradle/wrapper/*`
- `android/app/build.gradle`
- `android/app/proguard-rules.pro`
- `android/app/src/main/AndroidManifest.xml`
- `android/app/src/main/cpp/CMakeLists.txt`
- `android/app/src/main/java/io/github/harminoff/broguece/BrogueActivity.java`
- `android/app/src/main/res/values/strings.xml`
- `android/app/src/main/res/values/styles.xml`
- `android/README.md`
- `ANDROID_PORT_NOTICE.md`
- `THIRD_PARTY_NOTICES.md`
- `src/platform/mobile-ui.c`
- `src/platform/mobile-ui.h`
- `src/platform/android-bridge.c`
- `test/mobile_layout_test.c`

SDL, SDL_image, and required image dependencies should live under an Android-only vendor boundary or be fetched from exact immutable revisions into the Gradle build directory. Do not scatter third-party source through Brogue's own source folders.

### Expected narrow edits

- `src/platform/sdl2-platform.c`: early Android paths, lifecycle, touch/controller input, Back/IME handling, and mobile composition calls.
- `src/platform/tiles.c` / `tiles.h`: render-to-texture support, source-region composition helpers, texture reset, and full-frame redraw.
- `src/platform/platform.h`: only the small capability/state surface needed by the SDL console.
- `src/platform/main.c`: initialize Android data/user paths before `loadKeymap()` and return cleanly from the native entrypoint.
- `src/brogue/Rogue.h`: make keyboard-label presentation platform-capable while keeping desktop true.
- `src/brogue/Buttons.c`: register and clear centralized button-list metadata for mobile presentation.
- `src/brogue/IO.c`: explicit gameplay/prompt/status/message hooks and text-input teardown.
- `src/brogue/MainMenu.c`: title/full-canvas state only if the centralized button hook is insufficient.
- `src/brogue/Recordings.c`: expose or reuse a non-ending recording-buffer flush for background durability; do not alter replay semantics.
- `.github/workflows/build.yml`: add an Android artifact job after local Android proof exists.

Avoid broad rewrites of `IO.c`, `MainMenu.c`, or the simulation. Android behavior should be guarded by `BROGUE_ANDROID` or optional console hooks so terminal, SDL desktop, null, and web platforms retain their current contracts.

## Implementation phases and gates

### Phase 0 - Freeze the baseline

Work:

- record the exact Brogue commit, compiler/tool versions, and clean status;
- build the current desktop SDL target;
- run the three replay suites and three seed-catalog comparisons from `.github/workflows/test.yml`;
- capture one desktop keyboard/mouse smoke run.

Gate:

- all existing replay and seed-catalog checks pass before Android changes;
- any pre-existing failure is recorded and not attributed to the port.

### Phase 1 - Produce a minimal Android host

Work:

- add Gradle, manifest, `SDLActivity` subclass, CMake, pinned SDL2/SDL2_image, and `libmain.so`;
- package copied assets and establish data/user directories before native startup;
- build `arm64-v8a` and `x86_64` debug variants.

Gate:

- `lintDebug`, native compile, and `assembleDebug` pass;
- a clean install cold-launches to the Brogue title screen on an emulator/device;
- `logcat` contains no missing-asset, writable-path, or native-loader error;
- creating a run writes only below the app user directory.

### Phase 2 - Prove event parity before mobile polish

Work:

- map finger events, Android Back, physical keyboard, and controller input to `rogueEvent`;
- keep the full Brogue canvas fitted temporarily;
- activate/deactivate the Android IME for text entry.

Gate:

- all eight directions, wait, Select, Back, map tap, main-menu selection, inventory selection, a confirmation, a numeric seed, and a text filename work through existing event handlers;
- no touch code directly mutates game state;
- desktop keyboard/mouse smoke still passes.

### Phase 3 - Add responsive portrait and landscape composition

Work:

- implement offscreen canonical canvas, mobile layout solver, compact status, messages, map crop/zoom/pan, controller rail, button-list overlay, and recenter;
- send safe insets/cutouts/density from Java;
- add deterministic layout and coordinate-mapping tests for representative phone, tablet, cutout, and multi-window dimensions.

Gate:

- no interactive target overlaps unsafe insets;
- every touch rectangle maps to the expected Brogue cell/key in both orientations;
- the player and nearby dungeon are readable without stretching cells;
- rotating during title, gameplay, inventory, prompt, and help preserves the active state and produces a complete frame;
- direct tapping and the controller can operate all modal screens.

### Phase 4 - Complete action availability and lifecycle

Work:

- populate Explore, Items, and System categories with availability rules;
- add bounded hold-repeat, log hold, haptic UI feedback, controller handedness, and optional status-bar setting;
- flush the live recording on background; handle renderer reset and clean SDL return.

Gate:

- no stale movement remains after finger-up, damage/interruption, modal entry, rotation, background, or focus loss;
- background, force-stop, relaunch, and normal load recover the latest flushed turn without duplicating or invalidating the run;
- save-and-exit and quit-and-abandon remain semantically distinct;
- renderer loss/recreation yields a complete, current frame.

### Phase 5 - Regression and deterministic cross-platform proof

Work:

- rerun all desktop replay and seed-catalog tests;
- add Android layout/input unit tests to CI;
- create a deterministic seeded Android run, pull its debug save/recording with `run-as`, and load/replay it with the same desktop build;
- smoke normal, Rapid Brogue, and Bullet Brogue variants.

Gate:

- existing replays and seed catalogs remain unchanged;
- the Android-created recording replays without out-of-sync failure on desktop;
- desktop graphical, text, terminal (where available), keyboard, mouse, resize, and screenshot paths remain functional;
- Android user data survives an in-place APK update.

### Phase 6 - Release artifact

Work:

- target API 36 and build with NDK r28+ and AGP 8.5.1+ or newer compatible versions;
- build a release APK and AAB using a backed-up release key;
- add CI artifact production without putting signing secrets in the repository;
- verify notices, app identity, versioning, and an unofficial-port statement.

Gate:

- all packaged native libraries are 16 KB page-size compatible and the bundle reports 16 KB page alignment;
- `apksigner verify --print-certs`, manifest/badging inspection, SHA-256 capture, and clean install/update checks pass;
- a real device demonstrates cold launch, touch, both orientations, cutout/system-bar safety, IME, inventory/actions, map interaction, background/resume, save/load, and relaunch;
- final portrait and landscape screenshots come from the signed candidate itself;
- public-release claims name the exact artifact, version, commit, hash, certificate, tested device/API, and any remaining limitations.

## Required verification commands

Exact Gradle/SDK paths should be recorded when implementation begins. The intended proof set is:

```powershell
# Existing desktop deterministic checks (run in a suitable build environment)
make -j3 bin/brogue
python test/run_regression_tests.py --num_processes=3 test/regression_test_ce_v1_14/
python test/run_regression_tests.py --num_processes=3 --extra_args "--variant rapid_brogue" test/regression_test_rb_v1_6/
python test/run_regression_tests.py --num_processes=3 --extra_args "--variant bullet_brogue" test/regression_test_bb_v1_1/
python test/compare_seed_catalog.py test/seed_catalogs/seed_catalog_brogue.txt 40
python test/compare_seed_catalog.py --extra_args "--variant rapid_brogue" test/seed_catalogs/seed_catalog_rapid_brogue.txt 10
python test/compare_seed_catalog.py --extra_args "--variant bullet_brogue" test/seed_catalogs/seed_catalog_bullet_brogue.txt 5

# Android build
android\gradlew.bat :app:lintDebug :app:assembleDebug :app:assembleRelease :app:bundleRelease

# Literal device/artifact proof
adb install -r android\app\build\outputs\apk\debug\app-debug.apk
adb shell am start -n io.github.harminoff.broguece/.BrogueActivity
adb logcat
apksigner verify --verbose --print-certs <release-apk>
Get-FileHash <release-apk> -Algorithm SHA256
```

Also inspect every packaged `.so` with Android Studio APK Analyzer or ELF tooling, and validate the AAB's page alignment with `bundletool`.

## Explicit non-goals for the first release

- no gameplay-rule, procedural-generation, balance, save-format, or recording-format changes;
- no SDL3 migration in the same branch as the Android port;
- no cloud saves, account system, ads, analytics, or network permission;
- no broad external-storage permission;
- no replacement of Brogue's visual identity with a generic mobile UI toolkit;
- no Play publication until a signed candidate has literal device and lifecycle proof.

## Current documentation used by the plan

- [SDL2 Android project and lifecycle guidance](https://wiki.libsdl.org/SDL2/README-android)
- [SDL2 Android build walkthrough](https://wiki.libsdl.org/SDL2/Android)
- [Android native CMake integration](https://developer.android.com/studio/projects/configure-cmake)
- [Google Play target API requirements](https://developer.android.com/google/play/requirements/target-sdk)
- [Android 16 KB page-size requirements and verification](https://developer.android.com/guide/practices/page-sizes)

## Definition of done

The port is complete only when the same signed candidate:

1. passes the desktop deterministic/regression gates;
2. passes Android build, lint, packaging, signing, and 16 KB checks;
3. is installed and exercised on a real device in portrait and landscape;
4. proves every core control and modal input path without an attached keyboard;
5. survives rotation, background/resume, force-stop/relaunch, and in-place update without losing or duplicating a run;
6. produces a valid Brogue save/recording that the same-version desktop build can load or replay;
7. has final screenshots and hashes captured from the exact release artifact.
