# Brogue CE Android

This is the SDL2 Android host described in `../ANDROID_PORT_PLAN.md`.

## Build

The project targets API 36, supports `arm64-v8a` and `x86_64`, and requires
Android NDK `28.2.13676358` and CMake `3.22.1`. The Gradle wrapper is pinned to
Gradle 8.12 and Android Gradle Plugin 8.8.0. From this directory:

```powershell
.\gradlew.bat :app:assembleDebug
```

The SDL2 source under `vendor/SDL` is built as the `SDL2` shared library before
the Brogue `main` library. Keep SDL's Android Java glue under the same vendor
tree; `BrogueActivity` subclasses `SDLActivity` and returns `SDL2`, `main` from
`getLibraries()`.

## Runtime storage and controls

On first launch the activity copies `assets/` into
`files/data/broguece-2/`, converts the packaged tile atlas and icon PNGs to
app-private BMPs for SDL's built-in loader, and sets `BROGUE_DATA_DIR` and
`BROGUE_USER_DIR`.
Saves, recordings, scores, keymaps, and screenshots stay in `files/user/`.

The native adapter keeps Brogue's existing event contract: the portrait/landscape
overlay emits movement, item, and system key events; taps in the game area emit
canonical `MOUSE_UP` cells; Android Back emits Escape. The activity opts into
edge-to-edge rendering with `LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS`. Visible system
bar insets still protect the whole canvas, while display-cutout rectangles are
passed separately so the landscape action rail can dock on the safe side without
letterboxing the map. Android lifecycle/render-reset events cancel active touches
and rebuild SDL renderer resources.

## Verification gates

`assembleDebug` proves the host and native packaging only. A release claim also
requires a signed APK/AAB, 16 KB page/alignment inspection, and a real-device
portrait/landscape smoke pass covering touch, Back, background/foreground,
save/relaunch, and replay playback on desktop. Those gates are intentionally
not inferred from a Gradle build.
