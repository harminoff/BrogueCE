from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def update_screen_body(text: str) -> str:
    marker = "void updateScreen() {"
    start = text.index(marker)
    next_function = text.index("void resizeWindow", start)
    return text[start:next_function]


def main() -> int:
    config = (ROOT / "config.mk").read_text(encoding="utf-8")
    makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
    build_script = (ROOT / "tools" / "build-windows.ps1").read_text(encoding="utf-8")
    main_c = (ROOT / "src" / "platform" / "main.c").read_text(encoding="utf-8")
    tiles_c = (ROOT / "src" / "platform" / "tiles.c").read_text(encoding="utf-8")
    update_body = update_screen_body(tiles_c)

    checks = {
        "config defaults SDL_GPU to YES": "SDL_GPU := YES" in config,
        "makefile has SDL_gpu build block": "ifeq ($(SDL_GPU),YES)" in makefile,
        "windows build invokes SDL_gpu dependency build": "build-sdl-gpu.ps1" in build_script,
        "windows build passes SDL_GPU=YES": "SDL_GPU=YES" in build_script,
        "no-gpu option removed": "--no-gpu" not in main_c,
        "updateScreen calls SDL_gpu renderer": "updateScreenWithSdlGpu();" in update_body,
        "updateScreen has no active SDL_Renderer fallback": "SDL_GetRenderer(Win)" not in update_body,
        "updateScreen has no software renderer branch": "softwareRendering" not in update_body,
    }

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu is the default build and render path")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
