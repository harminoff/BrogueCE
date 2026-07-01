# CursedBrogue Info

CursedBrogue is a visual fork of Brogue: Community Edition focused on RLTiles-style art, stronger fog and wall-edge presentation, and more readable modernized menus while preserving Brogue's core gameplay.

## What Is Included

- RLTiles-based replacement atlas for Brogue graphical glyphs.
- Monogram-based UI text treatment.
- Fog of war and wall-edge rendering changes inspired by the GamePort reference.
- Chasm edge shading and tile-effect passes for a softer dungeon presentation.
- Modernized popups, item details, inventory, bottom bar, help, discoveries, feats, message archive, main menu, and title treatment.
- A local tile manager for mapping Brogue glyphs to RLTiles or custom tilemaps.
- Windows packaging that bundles the game, SDL runtime DLLs, assets, and tile manager.
- Vendored SDL_gpu/OpenGL tile renderer with shader support verified through a smoke test.

## Tile Manager Goals

The tile manager exists so artists and designers can test tile replacements without manually editing the atlas scripts.

It can:

- Review every Brogue graphical glyph.
- Search source tiles by name or index.
- Load a new tilemap as the active source catalog.
- Append multiple tilemaps into one catalog.
- Hide blank source tiles.
- Save and reload tilemap configurations.
- Apply a mapping to rebuild `bin/assets/tiles.png`.
- Launch the game after applying a mapping.

## Credits

CursedBrogue is based on:

- [Brogue: Community Edition](https://github.com/tmewett/BrogueCE)
- [RLTiles](https://github.com/statico/rltiles)
- [SDL_gpu](https://github.com/grimfang4/sdl-gpu)
- The Monogram font included under `third_party/monogram`

Please keep the upstream BrogueCE, RLTiles, SDL_gpu, and Monogram license notices when distributing builds.

## Compatibility Notes

The current packaged release target is Windows. Source builds use the normal BrogueCE make system with MSYS2/MinGW on Windows, with SDL_gpu enabled by default through `config.mk`.

The renderer is tile-first SDL_gpu/OpenGL rendering. The old SDL_Renderer tile fallback is no longer the supported graphics path.

The packaged tile manager can rebuild tile atlases from bundled assets and custom tilemap profiles. Rebuilding the game executable itself still requires developer tooling.
