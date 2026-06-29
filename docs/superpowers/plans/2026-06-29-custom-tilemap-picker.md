# Custom Tilemap Picker Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let the static tile picker load arbitrary tilemap PNGs, assign those tiles to Brogue glyphs, export a portable embedded profile, and build Brogue's `bin/assets/tiles.png` from that profile.

**Architecture:** Keep the existing RLTiles picker path intact, then add a second custom tilemap source in the browser. The browser exports a profile containing a data URL for the uploaded PNG plus per-glyph tile indices, and a Python builder decodes the profile into the same atlas format Brogue already loads.

**Tech Stack:** Static HTML/JavaScript, Python 3, Pillow, existing `tools/build_rltiles_atlas.py` helpers, existing Brogue `make RELEASE=YES bin/brogue` build.

---

### Task 1: Builder Tests

**Files:**
- Create: `tools/test_custom_tilemap_atlas.py`
- Later create: `tools/build_custom_tilemap_atlas.py`

- [ ] **Step 1: Write failing tests**

Create tests that build a tiny embedded tilemap profile, run the custom atlas builder, and assert the selected Brogue atlas cells contain the expected source colors.

- [ ] **Step 2: Run tests and verify RED**

Run: `python tools/test_custom_tilemap_atlas.py`

Expected: fail because `tools.build_custom_tilemap_atlas` does not exist.

### Task 2: Custom Profile Builder

**Files:**
- Create: `tools/build_custom_tilemap_atlas.py`

- [ ] **Step 1: Implement profile decoding**

Support embedded PNG `data:image/png;base64,...`, source tile dimensions, columns, and per-glyph assignments by tile index.

- [ ] **Step 2: Reuse existing atlas helpers**

Reuse font generation, glyph parsing, fill-cell policy, terrain variants, and cache handling from `tools/build_rltiles_atlas.py`.

- [ ] **Step 3: Run tests and verify GREEN**

Run: `python tools/test_custom_tilemap_atlas.py`

Expected: pass.

### Task 3: Picker UI

**Files:**
- Modify: `tile_picker/index.html`

- [ ] **Step 1: Add custom tilemap controls**

Add file input, tile width/height inputs, optional manifest input, and source selector.

- [ ] **Step 2: Add source-aware catalog state**

Keep RLTiles catalog as built-in source and add custom catalog entries with generated names like `tile_0000`.

- [ ] **Step 3: Add custom profile export**

Export `brogue_tilemap_profile.generated.json` with embedded PNG data and all Brogue glyph assignments.

### Task 4: Verification

**Files:**
- Modified files from prior tasks

- [ ] **Step 1: Regenerate picker data**

Run: `python tile_picker/build_picker.py`

- [ ] **Step 2: Run builder tests**

Run: `python tools/test_custom_tilemap_atlas.py`

- [ ] **Step 3: Build current RLTiles atlas**

Run: `python tools/build_rltiles_atlas.py`

- [ ] **Step 4: Build Brogue**

Run: `wsl -d kali-linux --cd /mnt/c/Programming/Repos/BrogueRLTiles -e make RELEASE=YES bin/brogue`
