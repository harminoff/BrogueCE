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
