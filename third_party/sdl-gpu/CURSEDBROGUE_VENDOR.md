# CursedBrogue SDL_gpu Vendor Notes

This directory vendors SDL_gpu directly so CursedBrogue can move its tile renderer
toward SDL_gpu/OpenGL shader rendering without requiring users to initialize a
Git submodule.

## Upstream

- Repository: https://github.com/grimfang4/sdl-gpu
- Vendored commit: `cffa79e47e7cf16fac11c3891dc92f5eae8514fd`

## Local Patch

`include/SDL_gpu_RendererImpl.h` was adjusted so the internal
`CopyImageFromSurface` renderer function pointer accepts `const GPU_Rect *`.
The SDL_gpu implementation already uses this const-correct signature in
`src/renderer_GL_common.inl`, and modern MinGW treats the original header
signature mismatch as a compile error.

## Build

From the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\build-sdl-gpu.ps1 -SmokeTest
```

The script builds a static SDL2 SDL_gpu library under
`third_party\sdl-gpu\build\SDL_gpu-MINGW\lib\libSDL2_gpu_s.a` and can compile
and run `tools\sdl_gpu_smoke.c` to verify shader support.
