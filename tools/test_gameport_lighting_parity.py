from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
ROGUE_H = ROOT / "src" / "brogue" / "Rogue.h"
TIME_C = ROOT / "src" / "brogue" / "Time.c"
TILES_C = ROOT / "src" / "platform" / "tiles.c"
IO_C = ROOT / "src" / "brogue" / "IO.c"


def _slice(text: str, start_marker: str, end_marker: str) -> str:
    start = text.find(start_marker)
    if start < 0:
        return ""
    end = text.find(end_marker, start + len(start_marker))
    if end < 0:
        return text[start:]
    return text[start:end]


def main() -> int:
    rogue_text = ROGUE_H.read_text(encoding="utf-8")
    time_text = TIME_C.read_text(encoding="utf-8")
    tiles_text = TILES_C.read_text(encoding="utf-8")
    io_text = IO_C.read_text(encoding="utf-8")

    flashlight_section = _slice(time_text, "#if !GAMEPORT_LIGHTING_PARITY\nstatic boolean flashlightRevealConeContainsCell", "void updateVision")
    flashlight_body = _slice(time_text, "static void updateFlashlightFieldOfView", "void updateVision")
    update_vision_body = _slice(time_text, "void updateVision", "void applyScent")
    gameport_lightmap_body = _slice(tiles_text, "static void renderGpuGamePortLightMap", "static void renderGpuOcclusionLightMap")
    occlusion_body = _slice(tiles_text, "static void renderGpuOcclusionLightMap", "static void renderGpuLightBlurPass")
    update_screen_body = _slice(tiles_text, "static void updateScreenWithSdlGpu", "static short foggedVisualCharIndex")
    terrain_glyph_body = _slice(io_text, "static enum displayGlyph terrainGlyphForCell", "static short fogStatusForCell")
    fog_status_body = _slice(io_text, "static short fogStatusForCell", "static enum monsterTypes randomAnimateMonster")

    checks = {
        "GamePort parity flag is enabled by default": re.search(r"#define\s+GAMEPORT_LIGHTING_PARITY\s+1\b", rogue_text) is not None,
        "flashlight reveal mutation is compiled out in parity": "#if !GAMEPORT_LIGHTING_PARITY" in flashlight_section
            and "pmap[i][j].flags |= IN_FIELD_OF_VIEW | VISIBLE;" in flashlight_body
            and "discoverCell(i, j);" in flashlight_body,
        "vision update only calls flashlight reveal in legacy mode": "#if !GAMEPORT_LIGHTING_PARITY" in update_vision_body
            and "updateFlashlightFieldOfView();" in update_vision_body,
        "GamePort light constants are present": re.search(r"#define\s+GAMEPORT_LIGHT_EXPANSION_PERCENT\s+18\b", tiles_text) is not None
            and re.search(r"#define\s+GAMEPORT_VISUAL_RADIUS_CELLS\s+2\b", tiles_text) is not None
            and re.search(r"#define\s+GAMEPORT_HERO_LIGHT_RADIUS\s+4\.0\b", tiles_text) is not None
            and re.search(r"#define\s+GAMEPORT_TORCH_LIGHT_RADIUS\s+8\.0\b", tiles_text) is not None,
        "GamePort lightmap exists": "static void renderGpuGamePortLightMap" in tiles_text,
        "GamePort fog erase expands by eighteen percent": "GAMEPORT_LIGHT_EXPANSION_PERCENT / 100.0" in tiles_text
            and "gamePortExpandedEraseRect" in gameport_lightmap_body,
        "GamePort fog erase follows zoomed dungeon cells": "GPU_Rect gamePortExpandedEraseRect" in tiles_text
            and "GPU_Rect cellRect = gpuScreenCellRect(x, y, outputWidth, outputHeight);" in tiles_text
            and "clipGpuRectTo(reveal, mapRect)" in tiles_text
            and "x * outputWidth / COLS" not in _slice(tiles_text, "static GPU_Rect gamePortExpandedEraseRect", "static double gamePortHeroLightForCell"),
        "GamePort lightmap does not directly erase walls": "screenTileIsWall(tile, x, y)" in gameport_lightmap_body
            and "continue;" in _slice(gameport_lightmap_body, "screenTileIsWall(tile, x, y)", "Uint8 value = gamePortFogEraseValue"),
        "GamePort lightmap does not directly erase chasms": "screenTileIsChasm(tile, x, y)" in gameport_lightmap_body
            and "continue;" in _slice(gameport_lightmap_body, "screenTileIsChasm(tile, x, y)", "Uint8 value = gamePortFogEraseValue"),
        "GamePort lightmap omits the flashlight cone": "renderGpuPlayerFlashlightCone" not in gameport_lightmap_body,
        "GamePort lightmap does not brighten the full Brogue FOV": "tile->fogStatus == FOG_STATUS_VISIBLE ? 0.54" not in tiles_text
            and "gamePortRememberedLightForCell(tile->fogStatus)" in tiles_text
            and "max(heroLight, torchLight)" in tiles_text,
        "GamePort revealed tiles use brighter scene exposure": "#define GAMEPORT_SCENE_EXPOSURE        1.32" in tiles_text
            and "vec3 exposedScene = scene.rgb * 1.32;" in tiles_text
            and "visibility * 1.80" in tiles_text
            and "round(52 * pulse)" in tiles_text
            and "spec.alpha * 1.85" in tiles_text,
        "GamePort keeps never-seen cells truly hidden": "#if GAMEPORT_LIGHTING_PARITY" in terrain_glyph_body
            and "return ' ';" in terrain_glyph_body
            and "return FOG_STATUS_UNDISCOVERED;" in fog_status_body
            and "return FOG_STATUS_REMEMBERED;" in _slice(fog_status_body, "#else", "#endif"),
        "occlusion routes to GamePort path in parity": "#if GAMEPORT_LIGHTING_PARITY" in occlusion_body
            and "renderGpuGamePortLightMap(target, outputWidth, outputHeight);" in occlusion_body
            and "#else" in occlusion_body,
        "default glow uses soft halos instead of flashlight glow": "renderGpuGamePortSoftHalos(glowImage->target" in update_screen_body
            and "#if GAMEPORT_LIGHTING_PARITY" in update_screen_body
            and "renderGpuPlayerFlashlightGlow(glowImage->target" in update_screen_body
            and "#else" in _slice(update_screen_body, "renderGpuGamePortSoftHalos", "GPU_Image *blurredLightImage"),
        "GamePort parity does not blur fog mask": "#if GAMEPORT_LIGHTING_PARITY" in _slice(update_screen_body, "renderGpuGamePortSoftHalos", "GPU_Image *blurredGlowImage")
            and "GPU_Image *blurredLightImage = lightImage;" in update_screen_body
            and "renderGpuBlurredLightMap(outputWidth, outputHeight)" in _slice(update_screen_body, "#else", "GPU_Image *blurredGlowImage"),
        "GamePort particles are fogged with scene": "renderGpuAmbientParticles(target, outputWidth, outputHeight, nowMs);" in _slice(update_screen_body, "renderGpuFluidShimmer", "if (useOcclusionShader)")
            and "#if !GAMEPORT_LIGHTING_PARITY" in _slice(update_screen_body, "renderGpuSceneWithOcclusionShader", "renderGpuUiOverlayPass"),
        "UI stays outside map post-process": "GPU_SetClipRect(target, gpuMapClipRect(outputWidth, outputHeight));" in update_screen_body
            and "renderGpuUiOverlayPass(target, outputWidth, outputHeight);" in update_screen_body
            and "renderGpuUiOverlayPass" not in _slice(update_screen_body, "if (useOcclusionShader)", "renderGpuAmbientParticles"),
        "legacy wall/chasm polish is skipped in parity": "#if !GAMEPORT_LIGHTING_PARITY" in update_screen_body
            and "renderGpuChasmDepthOcclusion" in update_screen_body
            and "renderGpuWallInteriorLightMask" in update_screen_body,
        "legacy fog overlay is not doubled over parity shader": "#if !GAMEPORT_LIGHTING_PARITY" in _slice(update_screen_body, "renderGpuSceneWithOcclusionShader", "renderGpuAmbientParticles")
            and "renderGpuFogLightOverlay(target, outputWidth, outputHeight);" in update_screen_body,
    }

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("GamePort lighting parity path is locked")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
