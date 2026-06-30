# SDL_gpu Renderer Seam Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add the first compile-safe SDL_gpu renderer path for CursedBrogue tile rendering.

**Architecture:** Keep the current `SDL_Renderer` path as the default while adding an opt-in `SDL_GPU=YES` backend that builds a new `src/platform/sdl-gpu-renderer.c` module. The new module owns SDL_gpu initialization and will become the home for atlas images, render targets, shaders, and tile blits in later slices.

**Tech Stack:** C99, SDL2, SDL2_image, vendored `third_party/sdl-gpu`, MSYS2/MinGW, PowerShell build helpers.

---

### Task 1: Build-Graph Test

**Files:**
- Create: `tools/test_sdl_gpu_makefile.py`

- [ ] **Step 1: Add a failing test that checks the opt-in SDL_gpu build graph**

Create `tools/test_sdl_gpu_makefile.py`:

```python
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAKEFILE = ROOT / "Makefile"


def main() -> int:
    text = MAKEFILE.read_text(encoding="utf-8")
    checks = {
        "SDL_GPU option block": "ifeq ($(SDL_GPU),YES)" in text,
        "SDL_gpu renderer source": "sdl-gpu-renderer.c" in text,
        "SDL_gpu include path": "third_party/sdl-gpu/include" in text,
        "SDL_gpu library path": "third_party/sdl-gpu/build/SDL_gpu-MINGW/lib" in text,
        "SDL_gpu static library": "-lSDL2_gpu_s" in text,
        "BROGUE_SDL_GPU define": "-DBROGUE_SDL_GPU" in text,
    }
    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1
    print("SDL_gpu Makefile wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
```

- [ ] **Step 2: Run the test and verify it fails**

Run:

```powershell
python .\tools\test_sdl_gpu_makefile.py
```

Expected: exit 1 with missing SDL_gpu wiring messages.

### Task 2: Renderer Module Skeleton

**Files:**
- Create: `src/platform/sdl-gpu-renderer.h`
- Create: `src/platform/sdl-gpu-renderer.c`

- [ ] **Step 1: Add the SDL_gpu renderer interface**

Create `src/platform/sdl-gpu-renderer.h` with:

```c
#ifndef __SDL_GPU_RENDERER_H__
#define __SDL_GPU_RENDERER_H__

#include <SDL.h>

boolean sdlGpuRendererAvailable(void);
void sdlGpuRendererInit(int width, int height);
void sdlGpuRendererResize(int width, int height);
void sdlGpuRendererPresent(void);
void sdlGpuRendererShutdown(void);

#endif
```

- [ ] **Step 2: Add the minimal SDL_gpu implementation**

Create `src/platform/sdl-gpu-renderer.c` with:

```c
#include "platform.h"
#include "sdl-gpu-renderer.h"
#include "SDL_gpu.h"

static GPU_Target *screenTarget = NULL;

boolean sdlGpuRendererAvailable(void) {
    return true;
}

void sdlGpuRendererInit(int width, int height) {
    if (screenTarget != NULL) return;
    screenTarget = GPU_Init((Uint16)width, (Uint16)height, GPU_DEFAULT_INIT_FLAGS);
    if (screenTarget == NULL) {
        fprintf(stderr, "Fatal SDL_gpu error: failed to initialize renderer\n");
        exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
    }
    GPU_SetVirtualResolution(screenTarget, (Uint16)width, (Uint16)height);
}

void sdlGpuRendererResize(int width, int height) {
    if (screenTarget == NULL) {
        sdlGpuRendererInit(width, height);
        return;
    }
    GPU_SetWindowResolution((Uint16)width, (Uint16)height);
    GPU_SetVirtualResolution(screenTarget, (Uint16)width, (Uint16)height);
}

void sdlGpuRendererPresent(void) {
    if (screenTarget == NULL) return;
    GPU_ClearRGB(screenTarget, 0, 0, 0);
    GPU_Flip(screenTarget);
}

void sdlGpuRendererShutdown(void) {
    if (screenTarget != NULL) {
        GPU_Quit();
        screenTarget = NULL;
    }
}
```

### Task 3: Opt-In Makefile Wiring

**Files:**
- Modify: `Makefile`

- [ ] **Step 1: Add SDL_gpu build settings only when `SDL_GPU=YES`**

In the `GRAPHICS=YES` block, include `sdl-gpu-renderer.c` only for the new backend, add the vendored include path, define `BROGUE_SDL_GPU`, and link the vendored static library plus OpenGL.

- [ ] **Step 2: Run the Makefile wiring test and verify it passes**

Run:

```powershell
python .\tools\test_sdl_gpu_makefile.py
```

Expected: exit 0 with `SDL_gpu Makefile wiring present`.

### Task 4: Build Verification

**Files:**
- Existing build outputs only.

- [ ] **Step 1: Rebuild SDL_gpu and smoke test shaders**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\build-sdl-gpu.ps1 -SmokeTest
```

Expected: exit 0 and `SDL_gpu shader smoke test passed. Renderer: OpenGL 4`.

- [ ] **Step 2: Build the current game path**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\build-windows.ps1
```

Expected: exit 0.

- [ ] **Step 3: Build the opt-in SDL_gpu path**

Run:

```powershell
make SYSTEM=WINDOWS GRAPHICS=YES SDL_GPU=YES CC=gcc CFLAGS=-pipe SDL_CONFIG=/mingw64/bin/sdl2-config bin/brogue.exe
```

Expected: exit 0 and link against `libSDL2_gpu_s.a`.
