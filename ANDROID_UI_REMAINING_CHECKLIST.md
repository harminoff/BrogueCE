# BrogueCE Android UI Remaining Checklist

This is the source-of-truth checklist for desktop-owned screens and interaction
states that still need an Android presentation. Keep Brogue's existing
`rogueEvent` commands and game logic; the Android shell should only translate
touch UI into those existing events.

## P0 - Player can become blocked

- [x] Port the death and initial game-over acknowledgment to an Android-owned surface.
  - Source: `src/brogue/RogueMain.c`, death flow beginning near `gameOver()`'s
    `"You die..."` message and its custom `nextBrogueEvent()` loop.
  - [x] Show the death message in the Brogue-themed Android presentation.
  - [x] Provide visible `Continue` and `Inventory` actions.
  - [x] Make a normal fresh touch activate `Continue`; do not require Android Back.
  - [x] Preserve posthumous inventory inspection.
  - [x] Verify death -> inventory -> back -> continue on the stable API 36
    emulator during a real run. The run was ended by the jackal after a bounded
    wait smoke, then exercised through `Inventory`, Android Back, `Continue`,
    the run-summary acknowledgment, and return to the title menu; captures are
    `broguece-emulator-death-smoke-620.png`,
    `broguece-emulator-death-inventory.png`, and
    `broguece-emulator-death-complete.png`.

## P1 - Reachable desktop screen families

- [x] Port the complete victory/end-run sequence.
  - Source: `src/brogue/RogueMain.c`, `victory()`.
  - [x] Congratulations/escape or mastery message.
  - [x] Treasure and inventory valuation summary.
  - [x] Achievement summary.
  - [x] High-score and recording-save continuation.
  - [x] Provide a visible Android `Continue`/`Back` action on every page.
  - [x] Verify both ordinary victory and mastery presentation flows with the
    deterministic Android end-run fixtures in `test/mobile_layout_test.c` and
    the exact rebuilt APK's wizard-mode stair/portal smoke captures
    `broguece-emulator-wizard-escape.png` and
    `broguece-emulator-wizard-mastery.png`. A normal-mode 26-floor run remains
    an optional release smoke test.

- [x] Replace recording playback's desktop UI with a mobile playback mode.
  - Sources: `src/brogue/Recordings.c` and the `NG_VIEW_RECORDING` flow in
    `src/brogue/MainMenu.c`.
  - [x] Add persistent mobile controls for pause/play, speed up/down,
    previous/next level, turn seek, inspect, omniscience, and exit.
  - [x] Replace the keyboard-oriented playback help screen.
  - [x] Restyle playback annotations as Android text surfaces.
  - [x] Restyle the out-of-sync error and guarantee an obvious exit path.
  - [x] Restyle loading/seek progress for the mobile viewport.
  - [x] Until this is usable, consider hiding `View Recording` on Android
    rather than exposing a partly desktop-only workflow.
  - [x] Verify open -> play/pause -> seek -> inspect -> exit on the stable
    API 36 emulator (`broguece-api36-legacy`).

- [x] Add a dedicated Android targeting mode for throws, staffs, wands, and bolts.
  - Source: `src/brogue/Items.c`, `chooseTarget()` and `moveCursor()`.
  - [x] Switch automatically to directional targeting controls.
  - [x] Show the action being targeted and the current tile/creature description.
  - [x] Provide persistent `Select`, `Next target`, and `Cancel` actions.
  - [x] Restore the previously selected controller category when targeting ends.
  - [x] Verify target selection, retargeting, cancellation, and an empty-cell
    target on the stable API 36 emulator. Selection, retargeting, cancellation,
    and selecting a non-creature stone-wall cell are captured by
    `broguece-emulator-targeting*.png` and
    `broguece-emulator-target-empty-selected.png`.

- [x] Replace desktop inspection detail boxes with nonblocking Android panels.
  - Source: `src/brogue/IO.c`, `printMonsterDetails()` and
    `printFloorItemDetails()`.
  - [x] Full monster description and relevant combat/status information.
  - [x] Full ground-item description.
  - [x] Detailed player/status Info view to replace the missing full sidebar view.
  - [x] Keep directional inspection active while the information changes.
  - [x] Ensure long descriptions wrap or scroll without covering the controller.
  - [x] Verify monster, item, terrain, player, and unseen/unknown tile cases on
    the stable API 36 emulator. Captures include the monster description in
    `broguece-emulator-inspection-monster2.png`, plus the terrain, item, player,
    and spoiler-safe unseen/unknown cases.

## P2 - Input and polish

- [x] Add an Android numeric-entry presentation.
  - The generic text prompt is currently functional, so this is not a blocker.
  - [x] Use a numeric keyboard/keypad for seed, replay-turn, and other numeric prompts.
  - [x] Preserve validation, default values, accept, cancel, and Android Back behavior.

## Already migrated baseline

- [x] Title menu and nested Play/View button lists.
- [x] Save/load file selection and ordinary confirmation lists.
- [x] Inventory list and carried-item detail/action screen.
- [x] General text entry and Android IME integration.
- [x] Shared acknowledgment/Continue state for ordinary acknowledged messages.
- [x] Help, Messages, Feats, Discoveries, High Scores, and Game Stats text screens.
- [x] Top gameplay statistics and recent/inspection message presentation.
- [x] Direct map-touch movement disabled; movement uses the Android controller.

## Completion gate for every item

- [x] Existing desktop behavior remains unchanged outside `BROGUE_ANDROID`.
- [x] Android UI emits existing Brogue events instead of calling gameplay logic directly.
- [x] Fresh-touch protection prevents the opening touch from activating a control.
- [x] Android Back has an intentional result and cannot strand the player.
- [x] Portrait, landscape, and safe-area layouts are checked.
- [x] `test/mobile_layout_test.c` is extended for the new state where practical.
- [x] Debug APK builds successfully.
- [x] The exact built APK is installed and the death/victory/playback/targeting
  flows are verified on the emulator. Death, ordinary/mastery end-run,
  playback, targeting, and inspection are complete on the exact rebuilt APK;
  a normal-mode 26-floor run remains an optional release smoke test.
- [x] APK hash and current device evidence are recorded in `ANDROID_PORT_IMPLEMENTATION.md`.

## Emulator verification status

The API 36 x86_64 emulator is configured and is now the repeatable test target.
The exact debug APK and framebuffer evidence are recorded in
`ANDROID_PORT_IMPLEMENTATION.md`. Reachable gameplay, inspection, targeting,
playback, death, and ordinary/mastery end-run surfaces have been exercised on
that exact artifact. The remaining optional release smoke is a normal-mode
26-floor run.
