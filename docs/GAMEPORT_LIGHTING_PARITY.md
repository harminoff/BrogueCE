# GamePort Lighting/Fog Parity Notes

This note compares CursedBrogue's current SDL_gpu tile lighting with the tile-mode lighting in `C:\Programming\Repos\IdleRoguelike\GamePort`, then lists the concrete changes needed to make Brogue feel closer to GamePort.

## Target Feel

GamePort's tile mode feels calmer because it does not use a broad flashlight cone as the main visibility model. It renders the full tilemap, places a dark fog/lightmap over the map, erases that fog only from visited non-wall floor cells, expands the erase rectangles into neighboring walls, and then adds small soft halos for the player, torches, stairs, and emissive objects.

In the screenshot reference, walls are full RLTiles wall sprites. They look like thin edges because the fog/lightmap never directly clears wall cells; light only bleeds into wall edges from adjacent visible/visited floors.

## GamePort Pipeline

Source paths:

- `C:\Programming\Repos\IdleRoguelike\GamePort\Source\Rendering\MapPresentationBuilder.cs`
- `C:\Programming\Repos\IdleRoguelike\GamePort\Source\Rendering\VisualVision.cs`
- `C:\Programming\Repos\IdleRoguelike\GamePort\Source\Rendering\LightingCalculator.cs`
- `C:\Programming\Repos\IdleRoguelike\GamePort\Source\Rendering\LightmapCalculator.cs`
- `C:\Programming\Repos\IdleRoguelike\GamePort\Source\Rendering\LightmapRenderer.cs`
- `C:\Programming\Repos\IdleRoguelike\GamePort\Game1.cs`
- `C:\Programming\Repos\IdleRoguelike\GamePort\Content\Shaders\tilemap_postprocess.fx`

The important flow:

1. `MapPresentationBuilder.Build(...)` creates a semantic presentation cell for every map tile.
   - Unseen and unvisited cells become a blank dark cell.
   - Walls get biome-colored full wall sprites.
   - Floors/items/enemies/player are selected before any fog overlay is applied.

2. `VisualVision.EffectiveRadius(...)` is small by default.
   - `UnlitRadius = 2`.
   - It only grows to normal game vision when the player has a vision bonus.
   - This is a major difference from our current range-16 flashlight reveal.

3. `LightmapRenderer.Render(...)` creates an overlay texture.
   - It clears the lightmap to transparent.
   - It draws a full dark rectangle: `Color.FromNonPremultiplied(5, 7, 20, 255)`.
   - It uses destination-out blending to erase darkness.
   - It only erases cells where `state.Visited[y, x]` is true.
   - It asks `LightmapCalculator.FogEraseAlpha(...)` for the erase strength.

4. `LightmapCalculator.FogEraseAlpha(...)` refuses to erase walls and void.
   - `'#'` and `' '` return `0`.
   - Non-wall cells erase based on `LightingCalculator.ForCell(...)`.
   - Erase rectangles are expanded by `18%` of cell width, which causes wall-edge bleed.

5. `LightingCalculator.ForCell(...)` determines fog strength.
   - Non-visited and non-visible cells return full fog.
   - Walls return full fog.
   - Hero light is a quadratic falloff with `HeroLightRadius = 4.0`.
   - Torch light has `TorchRadius = 8.0` with subtle flicker.
   - The final fog alpha is `255 * (1 - max(heroLight, torchLight))`.

6. `Game1.DrawLightingOverlay(...)` draws the prepared lightmap, then adds:
   - Per-cell warm tint where torch light exists.
   - Soft torch halos.
   - Soft stair halo.
   - Soft player halo.

7. `tilemap_postprocess.fx` is not the core fog-of-war system.
   - It adds bloom, glow masks, biome grade, subtle scanline/vignette/noise, fog grain, and reactive effects.
   - Its fog mask is lightweight polish, not the main visibility mask.

## Current Brogue Pipeline

Current source paths:

- `src\brogue\Time.c`
- `src\brogue\IO.c`
- `src\platform\tiles.c`

The current Brogue flow differs in several important ways:

1. `src\brogue\Time.c` mutates gameplay visibility with a flashlight.
   - `FLASHLIGHT_REVEAL_RANGE` is `16`.
   - `updateFlashlightFieldOfView()` sets `IN_FIELD_OF_VIEW`, `VISIBLE`, and `DISCOVERED`.
   - This means the flashlight is not just a visual effect; it changes what Brogue considers seen.

2. `src\brogue\IO.c` converts Brogue map state into renderer context.
   - `terrainGlyphForCell(...)` keeps terrain context for GPU rendering.
   - `fogStatusForCell(...)` maps Brogue flags into visible/remembered/magic/undiscovered.
   - Because the flashlight already changed `VISIBLE` and `DISCOVERED`, the renderer receives a much broader revealed world than GamePort would.

3. `src\platform\tiles.c` has a custom occlusion light texture, but it is not GamePort-style.
   - `renderGpuOcclusionLightMap(...)` starts from an RGB light floor.
   - It writes direct per-cell brightness values.
   - It adds a directional flashlight cone into the light texture.
   - It blurs the light texture and composites it with a shader.
   - It then applies wall interior light masks, chasm effects, and glow maps.

4. Our wall-edge effect is close in spirit but more complex.
   - `renderGpuWallInteriorLightMask(...)` and `gpuWallInteriorMaskRect(...)` manually mask wall interiors.
   - GamePort does not need a separate wall-interior mask because its lightmap never erases wall cells directly.

5. Our lighting is being tuned with many constants.
   - `FOG_ALPHA_*`
   - `OCCLUSION_*`
   - `AMBIENT_VISIBLE_LIGHT_*`
   - `FLASHLIGHT_*`
   - These constants fight each other because renderer light, gameplay visibility, and fog memory are coupled.

## What Needs To Change

### 1. Stop The Flashlight From Mutating Visibility

To match GamePort, the visual light should not mark far cells `VISIBLE` or `DISCOVERED`.

Change target:

- Replace or disable `updateFlashlightFieldOfView()` in `src\brogue\Time.c`.
- Do not call `discoverCell(...)` from the flashlight visual pass.
- Keep normal Brogue `updateLighting()` / `updateFieldOfViewDisplay(...)` as the source of actual game visibility.
- If we still want a facing light later, make it a renderer-only mask, not a pmap mutation.

Expected result:

- Moving the player does not instantly reveal a huge forward cone.
- The renderer can draw a GamePort-like ambient radius and visited fog without fighting gameplay flags.

### 2. Add A Renderer-Only Visual Visibility Model

GamePort separates `Visited` from visible radius. We need a Brogue equivalent in the platform context.

Add a small renderer helper in `tiles.c`:

- `screenTileWasVisited(tile)` from `fogStatus != FOG_STATUS_UNDISCOVERED`.
- `screenTileIsVisuallyNearPlayer(x, y)` using Chebyshev distance from the player screen cell.
- Default GamePort-like unlit radius: `2`.
- Optional future vision radius can map from Brogue status/light, but start with `2`.

Do not use the old range-16 flashlight cone as this model.

### 3. Replace The Occlusion Light Map With A GamePort-Style Fog Erase Mask

Current function to refactor:

- `renderGpuOcclusionLightMap(...)` in `src\platform\tiles.c`.

Target behavior:

1. Clear the light/fog target to full dark map overlay.
2. For each dungeon cell:
   - Skip if not visited.
   - Skip if wall.
   - Skip if void/empty.
   - Compute erase strength from GamePort-like `FogEraseAlpha`.
   - Erase/reduce darkness on an expanded rectangle.
3. Expansion should be `18%` of cell width/height, matching GamePort's `LightExpansion = 0.18`.
4. Do not erase wall cells directly.
5. Let the expanded floor erase bleed into wall edges.

Implementation note:

- SDL_gpu does not need to mimic MonoGame destination-out literally. It can generate a grayscale light texture where white means visible and black means fog, but the logic should match GamePort:
  - full dark base,
  - only non-wall visited cells contribute,
  - expanded erase rects,
  - no direct wall clearing.

### 4. Replace `lightValueForReveal(...)` With GamePort's Falloff

Current Brogue:

- Visible light is distance-based from screen position with a linear falloff.
- Remembered/magic-mapped cells have fixed values.

Target GamePort style:

```c
heroFraction = distance / 4.0;
heroLight = isVisible ? max(0, 1 - heroFraction * heroFraction) : 0;
torchLight = torchIntensity * flicker * 0.88;
light = max(heroLight, torchLight);
fogAlpha = 255 * (1 - light);
eraseAlpha = 255 - fogAlpha;
```

For Brogue:

- `isVisible` should mean within the new renderer visual radius, not necessarily `FOG_STATUS_VISIBLE`.
- `visited` should mean remembered or visible.
- Walls and void return `0` erase.

### 5. Move Torches/Emitters To A GamePort-Style Halo Layer

Current Brogue has glow/emissive/light halo paths, but they are mixed into the same occlusion/glow system.

Target behavior:

- Keep tilemap draw first.
- Draw the fog/light erase mask.
- Add soft additive halos after fog/light:
  - torches/fire/lava,
  - stairs,
  - player halo.
- Use a radial texture or the existing GPU glow target, but keep it separate from fog-of-war visibility.

GamePort values to copy as a starting point:

- Torch halo radius around `1.6` cells, pulsing.
- Player halo radius around `1.55` cells, subtle alpha.
- Torch light influence radius around `8` cells for fog erase/warmth.

### 6. Remove Or Hide The Forward Flashlight Cone For Parity

The current cone can remain behind a debug or experimental toggle, but GamePort parity should not use it as the default.

Specific items to disable for the parity path:

- `renderGpuPlayerFlashlightCone(...)`
- `renderGpuPlayerFlashlightGlow(...)`
- `setTileFlashlightDirection(...)` as a visual dependency
- `FLASHLIGHT_REVEAL_RANGE` pmap mutation in `Time.c`

If we want "flashlight flavor" later, use a very small additive cone in the halo layer only. It should not reveal or discover tiles.

### 7. Simplify Wall Edge Rendering

Once the lightmap follows GamePort:

- `renderGpuWallInteriorLightMask(...)` should become unnecessary or much weaker.
- `renderGpuWallFogMask(...)` should be reviewed.
- The wall edge should come from expanded floor erase rectangles, not from manual wall cropping.

Expected outcome:

- Full wall sprites remain full in the tilemap.
- Fog hides most of each wall.
- Only the edge near visible/visited floors is revealed.

### 8. Keep Shader Polish Optional And Post-Composite

GamePort's shader is polish over the map, not the fog authority. Brogue should follow that order:

1. Draw tilemap scene target.
2. Draw GamePort-style fog/light mask.
3. Composite scene with fog/light.
4. Add optional shader polish:
   - bloom/glow,
   - fog grain,
   - subtle vignette/noise,
   - biome tint.
5. Draw UI panels outside the map effect pass.

This is important because recent bugs came from map zoom/effects bleeding into UI and temporary overlays.

## Suggested Implementation Plan

### Phase 1: Parity Mode Toggle

Add a compile/runtime constant in `tiles.c`:

```c
#define GAMEPORT_LIGHTING_PARITY 1
```

Use it to switch between the current experimental flashlight path and the GamePort-style path while we verify screenshots.

Tests:

- Static test that `updateFlashlightFieldOfView()` is not called when parity mode is enabled.
- Static test that the GPU lightmap has an 18% expanded erase rectangle.
- Static test that wall cells do not directly erase fog.

### Phase 2: Renderer-Only Lightmap

Implement:

- `gameportVisualRadius()`
- `gameportFogEraseValue(...)`
- `renderGpuGamePortLightMap(...)`

Wire `renderGpuOcclusionLightMap(...)` to call the new path when parity mode is enabled.

### Phase 3: Disable Gameplay Flashlight Reveal

Remove the call to `updateFlashlightFieldOfView()` from `updateVision(...)` under parity mode.

Important: normal Brogue visibility should still work. This phase should not remove `updateLighting()` or normal `IN_FIELD_OF_VIEW`.

### Phase 4: Soft Halos

Keep or adapt existing glow target code:

- Add a small player halo.
- Add torch/fire halos based on terrain/tile semantic checks.
- Add stair/exit halo.
- Do not use halos to discover cells.

### Phase 5: Wall/Chasm Cleanup

After parity lightmap works:

- Remove or reduce `renderGpuWallInteriorLightMask(...)`.
- Remove chasm stripe/block effects from the default path.
- Rebuild chasm as a floor-like dark surface plus fog/halo falloff, not a separate banded effect.

## Acceptance Criteria

The result should match GamePort's tile-mode feel:

- The player has a small readable radius, not a huge cone.
- Previously visited rooms remain dim but legible.
- Unvisited cells are dark/blank without abrupt bright blocks.
- Walls are drawn full-size but mostly hidden by fog, leaving readable edges.
- Torches and stairs glow softly.
- UI panels and popups are not affected by map fog/zoom/effects.

## Why Constant Tweaks Are Not Enough

Raising `AMBIENT_VISIBLE_LIGHT_*` or lowering `FOG_ALPHA_*` only changes one layer. The current renderer also has:

- gameplay flashlight discovery,
- renderer light values,
- fog alpha overlay,
- blurred occlusion texture,
- wall interior masks,
- chasm overlays,
- glow maps.

These layers can cancel or amplify each other. GamePort works because its lighting model is simpler and has clear ownership: gameplay visited state decides eligibility, the lightmap decides fog erase, and halos/shaders add polish afterward.
