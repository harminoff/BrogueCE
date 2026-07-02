#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL_image.h>
#include "Rogue.h"
#include "GlobalsBase.h"
#include "platform.h"
#include "tiles.h"
#ifdef BROGUE_SDL_GPU
#include "sdl-gpu-renderer.h"
#endif

extern creature player;

#define PI  3.14159265358979323846

#define PNG_WIDTH    2048   // width (px) of the source PNG
#define PNG_HEIGHT   6032   // height (px) of the source PNG
#define TILE_WIDTH    128   // width (px) of a single tile in the source PNG
#define TILE_HEIGHT   232   // height (px) of a single tile in the source PNG
#define TILE_ROWS      26   // number of rows in the source PNG
#define TILE_COLS      16   // number of columns in the source PNG
#define TEXT_X_HEIGHT 100   // height (px) of the 'x' outline
#define TEXT_BASELINE  46   // height (px) of the blank space below the 'x' outline
#define MAX_TILE_SIZE  64   // maximum width or height (px) of screen tiles before we switch to linear interpolation

#define G_WALL_TILE_INDEX       258
#define G_POTION_TILE_INDEX     256
#define G_UP_STAIRS_TILE_INDEX  275
#define G_DOWN_STAIRS_TILE_INDEX 277
#define G_ALTAR_TILE_INDEX      320
#define G_BOG_TILE_INDEX        265
#define G_LIQUID_TILE_INDEX     321
#define G_FLOOR_TILE_INDEX      322
#define G_CHASM_TILE_INDEX      323
#define G_FIRE_TILE_INDEX       325
#define G_AMULET_TILE_INDEX     327
#define G_SCROLL_TILE_INDEX     328
#define G_GOOD_MAGIC_TILE_INDEX 333
#define G_BAD_MAGIC_TILE_INDEX  334
#define G_WALL_TOP_TILE_INDEX   337
#define G_FLOOR_ALT_TILE_INDEX  352
#define G_GRANITE_TILE_INDEX    356
#define G_CARPET_TILE_INDEX     357
#define G_TORCH_TILE_INDEX      360
#define G_CRYSTAL_TILE_INDEX    361
#define G_MAGIC_GLYPH_TILE_INDEX 371
#define G_BRIDGE_TILE_INDEX     372
#define G_BONES_TILE_INDEX      373
#define G_ASHES_TILE_INDEX      375
#define G_PLAYER_TILE_INDEX     278
#define G_GRASS_TILE_INDEX      257
#define G_FOLIAGE_TILE_INDEX    326
#define G_BLOODWORT_STALK_TILE_INDEX 351
#define G_BLOODWORT_POD_TILE_INDEX   377
#define G_VINE_TILE_INDEX       378
#define G_LICHEN_TILE_INDEX     380
#define TERRAIN_FLOOR_FIRST     384
#define TERRAIN_FLOOR_COUNT       3
#define TERRAIN_WALL_FIRST      387
#define TERRAIN_WALL_COUNT        3

#define FOG_STATUS_VISIBLE        0
#define FOG_STATUS_REMEMBERED     1
#define FOG_STATUS_MAGIC_MAPPED   2
#define FOG_STATUS_UNDISCOVERED   3

#define WALL_EDGE_LIGHT_BLEED_PERCENT 9
#define WALL_EDGE_VISIBLE_BLEED_PERCENT 9
#define WALL_EDGE_CENTER_ALPHA        255
#define WALL_EDGE_CENTER_LIGHT_VALUE    8
#define CHASM_FLOOR_FALLOFF_PERCENT    18
#define CHASM_LIGHT_BLEED_PERCENT      64
#define CHASM_OCCLUSION_ALPHA_BASE     20
#define CHASM_OCCLUSION_ALPHA_STEP     12
#define FOG_ALPHA_HIDDEN             242
#define FOG_ALPHA_REMEMBERED          78
#define FOG_ALPHA_MAGIC_MAPPED       104
#define FOG_ALPHA_VISIBLE              0

#define GAMEPORT_MAP_DARK_VALUE        0
#define GAMEPORT_LIGHT_EXPANSION_PERCENT 18
#define GAMEPORT_VISUAL_RADIUS_CELLS   2
#define GAMEPORT_HERO_LIGHT_RADIUS     4.0
#define GAMEPORT_TORCH_LIGHT_RADIUS    8.0
#define GAMEPORT_PLAYER_HALO_RADIUS    1.55
#define GAMEPORT_TORCH_HALO_RADIUS     1.6
#define GAMEPORT_STAIR_HALO_RADIUS     3.0
#define GAMEPORT_SOFT_HALO_LAYERS      4
#define GAMEPORT_SCENE_EXPOSURE        1.32
#define GAMEPORT_GLOW_EXPOSURE         1.80

#define AMBIENT_PARTICLE_MAX          96
#define AMBIENT_PARTICLE_SPAWN_MS     95
#define AMBIENT_PARTICLE_TRIES         8
#define AMBIENT_GPU_PARTICLE_SIZE_SCALE 0.46f
#define AMBIENT_GPU_PARTICLE_MIN_SIZE   3
#define DEATH_PARTICLE_MAX           192
#define DEATH_PARTICLE_BLOOD_COUNT    22
#define DEATH_PARTICLE_DUST_COUNT     16
#define DEATH_PARTICLE_MIN_SIZE        2.0f
#define DEATH_PARTICLE_MAX_SIZE        5.5f
#define DEATH_STAIN_MAX               96
#define DEATH_STAIN_DOT_COUNT          7
#define DEATH_STAIN_DURATION_MS    45000
#define HIT_PARTICLE_MAX             128
#define HIT_PARTICLE_COUNT            10
#define HIT_PARTICLE_MIN_SIZE        1.5f
#define HIT_PARTICLE_MAX_SIZE        4.5f
#define HIT_POPUP_MAX                 32
#define HIT_POPUP_DURATION_MS        520
#define FOOTSTEP_PARTICLE_MAX        160
#define FOOTSTEP_DUST_COUNT            5
#define FOOTSTEP_GRASS_COUNT           7
#define FOOTSTEP_WATER_RIPPLE_COUNT    3
#define FOOTSTEP_STYLE_DUST            0
#define FOOTSTEP_STYLE_WATER           1
#define FOOTSTEP_STYLE_GRASS           2
#define FLUID_SHIMMER_ALPHA_BASE       6
#define FLUID_SHIMMER_ALPHA_WAVE      14
#define WATER_MOTION_WASH_ALPHA        9
#define WATER_MOTION_RIPPLE_ALPHA     28
#define WATER_MOTION_EDGE_ALPHA       34
#define WATER_CAUSTIC_ALPHA_BASE      18
#define WATER_CAUSTIC_BAND_COUNT       3
#define WATER_FOAM_ALPHA_BASE         22
#define VEGETATION_SWAY_ALPHA_BASE    12
#define VEGETATION_GLINT_ALPHA_BASE   18
#define VEGETATION_BAND_COUNT          2
#define LIGHT_HALO_MAX_RADIUS          5
#define FOG_BLUR_CELL_RADIUS_PERCENT  26
#define OCCLUSION_DUNGEON_BASE_LIGHT  38
#define OCCLUSION_EDGE_LIGHT_MIN      48
#define AMBIENT_VISIBLE_LIGHT_MAX       166
#define AMBIENT_VISIBLE_LIGHT_MIN        84
#define FLASHLIGHT_RANGE_CELLS        16
#define FLASHLIGHT_GRID_DIAMETER      (FLASHLIGHT_RANGE_CELLS * 2 + 1)
#define FLASHLIGHT_WIDTH_PERCENT      36
#define FLASHLIGHT_MIN_VALUE          82
#define FLASHLIGHT_SOURCE_HALO_VALUE  34
#define FLASHLIGHT_SOURCE_CORE_VALUE  72
#define FLASHLIGHT_SOURCE_LOBE_VALUE 116
#define FLASHLIGHT_MAX_VALUE         218
#define FLASHLIGHT_DISTANCE_FADE_PERCENT 42
#define FLASHLIGHT_EDGE_FADE_PERCENT     45
#define FLASHLIGHT_INNER_CORE_PERCENT    24
#define FLASHLIGHT_SOFT_EDGE_PERCENT     58
#define FLASHLIGHT_GLOW_MIN_ALPHA     3
#define FLASHLIGHT_GLOW_MAX_ALPHA    18
#define FLASHLIGHT_PLAYER_HALO_ALPHA 14
#define FLASHLIGHT_GLOW_PULSE_SPEED  0.00075
#define FLASHLIGHT_GLOW_PULSE_DEPTH  0.025
#define BOTTOM_BAR_BUTTON_TEXT_LIFT_PERCENT 16
#define GPU_DUNGEON_ZOOM_DEFAULT_PERCENT 140
#define GPU_DUNGEON_ZOOM_MIN_PERCENT     100
#define GPU_DUNGEON_ZOOM_MAX_PERCENT     260
#define GPU_DUNGEON_ZOOM_STEP_PERCENT     20
#define GPU_DUNGEON_TILE_SEAM_OVERLAP     1.0f
#define EMISSIVE_GLOW_ALPHA_SCALE    3.2
#define EMISSIVE_GLOW_RADIUS_PAD     0.85
#define EMISSIVE_GLOW_LAYERS           5


// How each tile should be processed:
//  -  's' = stretch: tile stretches to fill the space
//  -  'f' = fit: preserve aspect ratio (but tile can stretch up to 20%)
//  -  't' = text: characters must line up vertically (max. stretch 40%)
//  -  '#' = symbols: other Unicode characters (max. stretch 40%)
static const char TileProcessing[TILE_ROWS][TILE_COLS+1] = {
    "ffffffffffffffff", "ssssssssssssssss", "#t##########t#t#", "tttttttttttt###t",
    "#ttttttttttttttt", "ttttttttttt#####", "#ttttttttttttttt", "ttttttttttt#####",
    "################", "################", "################", "################",
    "tttttttttttttttt", "ttttttt#tttttttt", "tttttttttttttttt", "ttttttt#tttttttt",
    "ffsfsfsffsssssss", "ssfsfsffffffffff", "fffffffffffffsff", "ffffffffffffffff",
    "fsssfffffffffffs", "fsffffffffffffff", "ffffssssffssffff", "ffffsfffffssssff",
    "ssssssssssssssss", "ssssssssssssssss"
};

typedef struct ScreenTile {
    short foreRed, foreGreen, foreBlue; // foreground color (0..100)
    short backRed, backGreen, backBlue; // background color (0..100)
    short charIndex;    // index of the glyph to draw
    short terrainCharIndex; // terrain glyph below the visible glyph, or 0 if unknown
    short mapX, mapY;   // dungeon map coordinates for variant hashing
    short depth;        // dungeon depth for variant hashing
    short fogStatus;    // 0 visible, 1 remembered, 2 magic-mapped
    short uiOverlay;    // true when a temporary UI surface is drawn over a map cell
    short cursorOverlay; // true when the keyboard/mouse cursor highlights a map cell
    short needsRefresh; // true if the tile has changed since the last screen refresh, else false
} ScreenTile;

typedef struct AmbientParticle {
    boolean active;
    uint32_t id;
    double x, y;
    double vx, vy;
    Uint32 birthMs;
    Uint32 durationMs;
    Uint8 red, green, blue;
    char glyph;
    short depth;
} AmbientParticle;

typedef struct AmbientParticleSpec {
    char glyph;
    Uint32 durationMinMs;
    Uint32 durationMaxMs;
    Uint8 colorCount;
    Uint8 red[2], green[2], blue[2];
} AmbientParticleSpec;

typedef struct DeathParticle {
    boolean active;
    double x, y;
    double vx, vy;
    double size;
    Uint32 birthMs;
    Uint32 durationMs;
    Uint8 red, green, blue;
    short depth;
    short style;
} DeathParticle;

typedef struct DeathStain {
    boolean active;
    double x, y;
    double offsetX[DEATH_STAIN_DOT_COUNT];
    double offsetY[DEATH_STAIN_DOT_COUNT];
    double radius[DEATH_STAIN_DOT_COUNT];
    Uint32 birthMs;
    Uint32 durationMs;
    Uint8 red, green, blue;
    short depth;
    short style;
} DeathStain;

typedef struct HitParticle {
    boolean active;
    double x, y;
    double vx, vy;
    double size;
    Uint32 birthMs;
    Uint32 durationMs;
    Uint8 red, green, blue;
    short depth;
} HitParticle;

typedef struct HitPopup {
    boolean active;
    double x, y;
    short damage;
    Uint32 birthMs;
    Uint32 durationMs;
    Uint8 red, green, blue;
    short depth;
} HitPopup;

typedef struct FootstepParticle {
    boolean active;
    double x, y;
    double vx, vy;
    double radius;
    Uint32 birthMs;
    Uint32 durationMs;
    Uint8 red, green, blue;
    short depth;
    short style;
} FootstepParticle;

typedef struct LightHaloSpec {
    boolean active;
    Uint8 red, green, blue;
    Uint8 alpha;
    Uint8 radius;
    Uint8 flicker;
} LightHaloSpec;

static SDL_Window *Win = NULL;      // the SDL window
static SDL_Surface *TilesPNG;       // source PNG
#ifndef BROGUE_SDL_GPU
static SDL_Texture *Textures[4];    // textures used by the SDL_Renderer fallback
#endif
#ifdef BROGUE_SDL_GPU
static GPU_Image *GpuTextures[4];   // textures used by the SDL_gpu renderer to draw tiles
static GPU_Image *sceneImage = NULL;
static GPU_Image *lightImage = NULL;
static GPU_Image *lightBlurImageA = NULL;
static GPU_Image *lightBlurImageB = NULL;
static GPU_Image *glowImage = NULL;
static GPU_Image *glowBlurImageA = NULL;
static GPU_Image *glowBlurImageB = NULL;
static GPU_Image *waterEffectImage = NULL;
static GPU_Image *vegetationEffectImage = NULL;
static int occlusionTextureWidth = 0;
static int occlusionTextureHeight = 0;
static Uint32 occlusionShaderProgram = 0;
static GPU_ShaderBlock occlusionShaderBlock = { -1, -1, -1, -1 };
static boolean occlusionShaderReady = false;
static int occlusionLightTexLocation = -1;
static int occlusionGlowTexLocation = -1;
static Uint32 lightBlurShaderProgram = 0;
static GPU_ShaderBlock lightBlurShaderBlock = { -1, -1, -1, -1 };
static boolean lightBlurShaderReady = false;
static int lightBlurTexelOffsetLocation = -1;
static Uint32 ambientParticleShaderProgram = 0;
static GPU_ShaderBlock ambientParticleShaderBlock = { -1, -1, -1, -1 };
static boolean ambientParticleShaderReady = false;
static int ambientParticleProgressLocation = -1;
static Uint32 waterEffectShaderProgram = 0;
static GPU_ShaderBlock waterEffectShaderBlock = { -1, -1, -1, -1 };
static boolean waterEffectShaderReady = false;
static int waterEffectTimeLocation = -1;
static int waterEffectCellLocation = -1;
static int waterEffectEdgeMaskLocation = -1;
static Uint32 vegetationEffectShaderProgram = 0;
static GPU_ShaderBlock vegetationEffectShaderBlock = { -1, -1, -1, -1 };
static boolean vegetationEffectShaderReady = false;
static int vegetationEffectTimeLocation = -1;
static int vegetationEffectCellLocation = -1;
static int gpuFlashlightDx = 0;
static int gpuFlashlightDy = -1;
#endif
static int numTextures = 0;         // how many textures are available in `Textures`
static int8_t tilePadding[TILE_ROWS][TILE_COLS];  // how many black lines are at the top/bottom of each tile in the source PNG
static boolean tileEmpty[TILE_ROWS][TILE_COLS];   // true if a tile is completely black in the source PNG, else false

// How much should a corner of a tile be shifted by before its downscaling, to improve its sharpness.
// The first two dimensions are the tile's coordinates (row and column, both zero-based).
// The third dimension is either 0 for shifts along the horizontal axis, or 1 for the vertical axis.
// The fourth dimention is the downscaling operation's target size (width for horizontal axis, height for vertical).
// The last dimension is 0 for top/left, 1 for bottom/right, 2 for center.
// The values stored in tileShifts are signed integers. Unit is 1/10th of a pixel.
static int8_t tileShifts[TILE_ROWS][TILE_COLS][2][MAX_TILE_SIZE][3];

static ScreenTile screenTiles[ROWS][COLS];  // buffer for the expected contents of the screen
static AmbientParticle ambientParticles[AMBIENT_PARTICLE_MAX];
static DeathParticle deathParticles[DEATH_PARTICLE_MAX];
static DeathStain deathStains[DEATH_STAIN_MAX];
static HitParticle hitParticles[HIT_PARTICLE_MAX];
static HitPopup hitPopups[HIT_POPUP_MAX];
static FootstepParticle footstepParticles[FOOTSTEP_PARTICLE_MAX];
static uint32_t ambientRandomState = 0x51A7;
static uint32_t nextAmbientParticleId = 1;
static Uint32 lastAmbientParticleSpawnMs = 0;
static short ambientParticleDepth = -1;
static int baseTileWidth = -1;      // width (px) of tiles in the smallest texture (`Textures[0]`)
static int baseTileHeight = -1;     // height (px) of tiles in the smallest texture (`Textures[0]`)


int windowWidth = -1;               // the SDL window's width (in "screen units", not pixels)
int windowHeight = -1;              // the SDL window's height (in "screen units", not pixels)
boolean fullScreen = false;         // true if the window should be full-screen, else false


static boolean tileIndexFillsCell(int tileIndex) {
    switch (tileIndex) {
        case G_WALL_TILE_INDEX:
        case G_BOG_TILE_INDEX:
        case G_LIQUID_TILE_INDEX:
        case G_FLOOR_TILE_INDEX:
        case G_CHASM_TILE_INDEX:
        case G_WALL_TOP_TILE_INDEX:
        case G_GRANITE_TILE_INDEX:
        case G_CARPET_TILE_INDEX:
        case G_BRIDGE_TILE_INDEX:
            return true;
    }

    return (tileIndex >= TERRAIN_FLOOR_FIRST && tileIndex < TERRAIN_FLOOR_FIRST + TERRAIN_FLOOR_COUNT)
        || (tileIndex >= TERRAIN_WALL_FIRST && tileIndex < TERRAIN_WALL_FIRST + TERRAIN_WALL_COUNT);
}


static boolean tileIndexIsSurfaceDecal(int tileIndex) {
    return tileIndex == G_FLOOR_ALT_TILE_INDEX;
}


static boolean tileIndexIsWall(int tileIndex) {
    return tileIndex == G_WALL_TILE_INDEX
        || tileIndex == G_WALL_TOP_TILE_INDEX
        || tileIndex == G_GRANITE_TILE_INDEX
        || (tileIndex >= TERRAIN_WALL_FIRST && tileIndex < TERRAIN_WALL_FIRST + TERRAIN_WALL_COUNT);
}


/// Prints the fatal error message provided by SDL then closes the app.
static void sdlfatal(char *file, int line) {
    fprintf(stderr, "Fatal SDL error (%s:%d): %s\n", file, line, SDL_GetError());
    exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
}


/// Prints the fatal error message provided by SDL_image then closes the app.
static void imgfatal(char *file, int line) {
    fprintf(stderr, "Fatal SDL_image error (%s:%d): %s\n", file, line, IMG_GetError());
    exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
}


#if !SDL_VERSION_ATLEAST(2, 0, 5)

SDL_Surface *SDL_CreateRGBSurfaceWithFormat(Uint32 flags, int width, int height, int depth, Uint32 format) {
    Uint32 r, g, b, a;
    if (!SDL_PixelFormatEnumToMasks(format, &depth, &r, &g, &b, &a)) sdlfatal(__FILE__, __LINE__);
    return SDL_CreateRGBSurface(flags, width, height, depth, r, g, b, a);
}

#endif


/// Returns the numbers of black lines at the top and bottom of a given glyph in the source PNG.
///
/// For example, if the glyph has 30 black lines at the top and 40 at the bottom, the function
/// returns 30 (the least of the two).
///
/// In case the glyph is very small, the function never returns more than TILE_HEIGHT / 4.
/// This is to avoid drawing the glyph more than twice its size relative to other glyphs
/// when the window's aspect ratio is very large (super wide).
///
static int getPadding(int row, int column) {
    int padding;
    Uint32 *pixels = TilesPNG->pixels; // each pixel is encoded as 0xffRRGGBB
    for (padding = 0; padding < TILE_HEIGHT / 4; padding++) {
        for (int x = 0; x < TILE_WIDTH; x++) {
            int y1 = padding;
            int y2 = TILE_HEIGHT - padding - 1;
            if (pixels[(x + column * TILE_WIDTH) + (y1 + row * TILE_HEIGHT) * PNG_WIDTH] & 0xffffffU ||
                pixels[(x + column * TILE_WIDTH) + (y2 + row * TILE_HEIGHT) * PNG_WIDTH] & 0xffffffU)
            {
                return padding;
            }
        }
    }
    return padding;
}


/// Tells if a tile is completely empty (black) in the source PNG.
static boolean isTileEmpty(int row, int column) {
    Uint32 *pixels = TilesPNG->pixels; // each pixel is encoded as 0xffRRGGBB
    for (int y = 0; y < TILE_HEIGHT; y++) {
        for (int x = 0; x < TILE_WIDTH; x++) {
            if (pixels[(x + column * TILE_WIDTH) + (y + row * TILE_HEIGHT) * PNG_WIDTH] & 0xffffffU) {
                return false;
            }
        }
    }
    return true;
}


/// Downscales a tile to the specified size.
///
/// The downscaling is performed in linear color space, rather than in gamma-compressed space which would cause
/// dimming (average of a black pixel and a white pixel should be 50% grey = 0.5 luminance = 187 sRGB, not 128).
/// To simplify the computation, we assume a gamma of 2.0.
///
/// The tile is logically split into 16 parts (sliced by 3 vertical lines and 3 horizontal ones), so that:
///
///  -  the four corners can be positioned to preserve the tile's aspect ratio,
///     possibly filling the blank spaces at the top and bottom;
///  -  the top, bottom, left, right, and center areas can be independently aligned
///     with output pixels to improve sharpness. This is achieved by adding pre-computed
///     sub-pixel shifts to the target coordinates as we map source pixels to target pixels.
///
/// Some tiles, like walls and doors, always stretch to fill the space regardless of aspect ratio.
/// Other tiles must preserve aspect ratio, but we allow up to 20% stretch for graphic tiles and
/// 40% for text tiles.
///
/// For text tiles (letters, digits, punctuation signs), the characters' x-height and baseline
/// (corresponding to the top and bottom of "x") are pixel-aligned regardless of outlines.
/// This ensures that all letters neatly line up without jumping up and down.
/// We also reduce perceived boldness by applying a custom brightness curve;
/// it makes the text more legible at the smaller sizes.
///
/// Wall tops are diagonal sine waves, approximately 4 pixels apart.
///
/// \param surface the target surface
/// \param tileWidth width (px) of tiles in the target surface
/// \param tileHeight height (px) of tiles in the target surface
/// \param row row (zero-based) on which the tile is located in both the source PNG and the target surface
/// \param column column (zero-based) in which the tile is located in both the source PNG and the target surface
/// \param optimizing pass true when optimizing tiles, else false
/// \return estimated amount of blur in the resulting tile (when optimizing)
///
static double downscaleTile(SDL_Surface *surface, int tileWidth, int tileHeight, int row, int column, boolean optimizing) {
    int8_t noShifts[3] = {0, 0, 0};
    int padding = tilePadding[row][column];         // how much blank spaces there is at the top and bottom of the source tile
    char processing = TileProcessing[row][column];  // how should this tile be processed?

    // Size of the area the glyph must fit into
    int fitWidth = max(1, baseTileWidth);
    int fitHeight = max(1, baseTileHeight);

    // Size of the downscaled glyph
    int glyphWidth, glyphHeight;

    // accumulator for pixel values (linear color space), encoded as
    // 0xCCCCCCCCSSSSSSSS where C is a counter and S is a sum of squares
    uint64_t *values = malloc(tileWidth * tileHeight * sizeof(uint64_t));
    memset(values, 0, tileWidth * tileHeight * sizeof(uint64_t));
    double blur = 0;

    // if the tile is empty, we can skip the downscaling
    if (tileEmpty[row][column]) goto downscaled;

    // decide how large we can draw the glyph
    if (processing == 's' || optimizing) {
        // stretch
        glyphWidth = fitWidth = tileWidth;
        glyphHeight = fitHeight = tileHeight;
    } else if (processing == 'f') {
        // fit
        int hi = fitHeight * TILE_HEIGHT / (TILE_HEIGHT - 2 * padding);
        int lo = max(1, min(fitHeight, round(1.2 * fitWidth * TILE_HEIGHT / TILE_WIDTH)));
        glyphHeight = max(lo, min(hi, round((double)fitWidth * TILE_HEIGHT / TILE_WIDTH)));
        glyphWidth = max(1, min(fitWidth, round(1.2 * glyphHeight * TILE_WIDTH / TILE_HEIGHT)));
    } else {
        // text
        glyphWidth = max(1, min(fitWidth, round(1.4 * fitHeight * TILE_WIDTH / TILE_HEIGHT)));
        glyphHeight = max(1, min(fitHeight, round(1.4 * fitWidth * TILE_HEIGHT / TILE_WIDTH)));
    }

    // map source pixels to target pixels...
    int scaledX[TILE_WIDTH], scaledY[TILE_HEIGHT];
    int stop0, stop1, stop2, stop3, stop4;
    double map0, map1, map2, map3, map4;
    int8_t *shifts;

    // ... horizontally:

    // horizontal coordinates on the source tile for the left border (stop0), 3 taps (stop1, 2, 3), and right border (stop4)
    stop0 = 0;
    stop1 = TILE_WIDTH / 5;   // 20%
    stop2 = TILE_WIDTH / 2;   // 50%
    stop3 = TILE_WIDTH * 4/5; // 80%
    stop4 = TILE_WIDTH;

    // corresponding coordinates on the target tile, taking into account centering and sub-pixel positioning
    shifts = (glyphWidth > MAX_TILE_SIZE ? noShifts : tileShifts[row][column][0][glyphWidth - 1]);
    map0 = (fitWidth - glyphWidth + (shifts[0] + shifts[1] < 0 ? 1 : 0)) / 2;
    map1 = map0 + glyphWidth * (double)(stop1 - stop0) / (stop4 - stop0) + shifts[0] * 0.1;
    map2 = map0 + glyphWidth * (double)(stop2 - stop0) / (stop4 - stop0) + shifts[2] * 0.1;
    map3 = map0 + glyphWidth * (double)(stop3 - stop0) / (stop4 - stop0) + shifts[1] * 0.1;
    map4 = map0 + glyphWidth;

    // now we can interpolate the horizontal coordinates for all pixels
    for (int x = stop0; x < stop1; x++) scaledX[x] = map0 + (map1 - map0) * (x - stop0) / (stop1 - stop0);
    for (int x = stop1; x < stop2; x++) scaledX[x] = map1 + (map2 - map1) * (x - stop1) / (stop2 - stop1);
    for (int x = stop2; x < stop3; x++) scaledX[x] = map2 + (map3 - map2) * (x - stop2) / (stop3 - stop2);
    for (int x = stop3; x < stop4; x++) scaledX[x] = map3 + (map4 - map3) * (x - stop3) / (stop4 - stop3);

    // ... vertically:

    if (processing == 't') {
        // vertical coordinates on the source tile for the top edge (stop0), stem (stop1), "x" (stop2, stop3), and bottom edge (stop4)
        stop4 = TILE_HEIGHT;
        stop3 = stop4 - TEXT_BASELINE;
        stop2 = stop3 - TEXT_X_HEIGHT;
        stop1 = stop2 / 3;
        stop0 = 0;
    } else {
        // vertical coordinates on the source tile for the top edge (stop0), 3 taps (stop1, 2, 3), and bottom edge (stop4)
        stop0 = 0;
        stop1 = TILE_HEIGHT / 5;   // 20%
        stop2 = TILE_HEIGHT / 2;   // 50%
        stop3 = TILE_HEIGHT * 4/5; // 80%
        stop4 = TILE_HEIGHT;
    }

    // corresponding coordinates on the target tile, taking into account centering
    map0 = (fitHeight - glyphHeight) / 2;
    map1 = map0 + glyphHeight * (double)(stop1 - stop0) / (stop4 - stop0);
    map2 = map0 + glyphHeight * (double)(stop2 - stop0) / (stop4 - stop0);
    map3 = map0 + glyphHeight * (double)(stop3 - stop0) / (stop4 - stop0);
    map4 = map0 + glyphHeight;

    // for text tiles, we must exactly align stops #2 and #3 with output pixels
    if (processing == 't') {
        map3 += round(map2) - map2;
        map2 = round(map2);
        map3 = max(map2 + 1, round(map3));
        map1 = map0 + (map2 - map0) / 3;
    }

    // now add sub-pixel positioning (for text tiles, we have shifts[1] == shifts[2] == 0)
    shifts = (glyphHeight > MAX_TILE_SIZE ? noShifts : tileShifts[row][column][1][glyphHeight - 1]);
    map1 += shifts[0] * 0.1;
    map2 += shifts[2] * 0.1;
    map3 += shifts[1] * 0.1;

    // finally we can interpolate the vertical coordinates for all pixels
    for (int y = 0; y < stop0; y++) scaledY[y] = -1; // not mapped (can happen with fitted tiles)
    for (int y = stop0; y < stop1; y++) scaledY[y] = map0 + (map1 - map0) * (y - stop0) / (stop1 - stop0);
    for (int y = stop1; y < stop2; y++) scaledY[y] = map1 + (map2 - map1) * (y - stop1) / (stop2 - stop1);
    for (int y = stop2; y < stop3; y++) scaledY[y] = map2 + (map3 - map2) * (y - stop2) / (stop3 - stop2);
    for (int y = stop3; y < stop4; y++) scaledY[y] = map3 + (map4 - map3) * (y - stop3) / (stop4 - stop3);
    for (int y = stop4; y < TILE_HEIGHT; y++) scaledY[y] = -1; // not mapped (can happen with fitted tiles)

    if (row >= 16) {
        int tileIndex = row * TILE_COLS + column;
        boolean fillsCell = tileIndexFillsCell(tileIndex);
        int drawSize = min(tileWidth, tileHeight);
        int destLeft = fillsCell ? 0 : (tileWidth - drawSize) / 2;
        int destTop = fillsCell ? 0 : (tileHeight - drawSize) / 2;
        int destWidth = fillsCell ? tileWidth : drawSize;
        int destHeight = fillsCell ? tileHeight : drawSize;
        int sourceTop = (TILE_HEIGHT - TILE_WIDTH) / 2;

        for (int y = 0; y < tileHeight; y++) {
            Uint32 *pixel = surface->pixels;
            pixel += (column * tileWidth) + (row * tileHeight + y) * surface->w;
            for (int x = 0; x < tileWidth; x++) {
                if (x < destLeft || x >= destLeft + destWidth || y < destTop || y >= destTop + destHeight) {
                    *pixel++ = 0;
                    continue;
                }

                int sourceX = ((x - destLeft) * TILE_WIDTH / drawSize) % TILE_WIDTH;
                int sourceY = sourceTop + ((y - destTop) * TILE_WIDTH / drawSize) % TILE_WIDTH;
                Uint32 *src = TilesPNG->pixels;
                *pixel++ = src[(column * TILE_WIDTH + sourceX) + (row * TILE_HEIGHT + sourceY) * PNG_WIDTH];
            }
        }

        free(values);
        return 0;
    }

    // downscale source tile to accumulator
    for (int y0 = 0; y0 < TILE_HEIGHT; y0++) {
        int y1 = scaledY[y0];
        if (y1 < 0 || y1 >= tileHeight) continue;
        uint64_t *dst = &values[y1 * tileWidth];
        Uint32 *src = TilesPNG->pixels; // each pixel is encoded as 0xffRRGGBB
        src += (column * TILE_WIDTH) + (row * TILE_HEIGHT + y0) * PNG_WIDTH;
        for (int x0 = 0; x0 < TILE_WIDTH; x0++) {
            uint64_t value = src[x0] & 0xffU;
            dst[scaledX[x0]] += (value * value) | 0x100000000U; // (gamma = 2.0, count = 1)
        }
        // interpolate skipped lines, if any
        if (y1 >= 2 && y0 >= 1 && scaledY[y0 - 1] == y1 - 2) {
            for (int x1 = 0; x1 < tileWidth; x1++) {
                dst[x1 - tileWidth] = dst[x1 - 2*tileWidth] + dst[x1];
            }
        }
    }
    downscaled:

    // The stock Brogue atlas draws procedural diagonal wall tops over these
    // cells. The rltiles atlas provides real wall art, so leave it intact.

    // convert accumulator to image transparency
    for (int y = 0; y < tileHeight; y++) {
        Uint32 *pixel = surface->pixels; // each pixel is encoded as 0xAARRGGBB
        pixel += (column * tileWidth) + (row * tileHeight + y) * surface->w;
        for (int x = 0; x < tileWidth; x++) {
            uint64_t value = values[y * tileWidth + x];

            // average light intensity (linear scale, 0 .. 255*255)
            value = ((value >> 32) ? (value & 0xffffffffU) / (value >> 32) : 0);

            // metric for "blurriness": black (0) and white (255*255) pixels count for 0, gray pixels for 1
            if (optimizing) blur += sin(PI/(255*255) * value);

            // make text look less bold, at the cost of accuracy
            if (processing == 't' || processing == '#') {
                value = (value < 255*255/2 ? value / 2 : value * 3/2 - 255*255/2);
            }

            // opacity (gamma-compressed, 0 .. 255)
            uint32_t alpha = (value == 0 ? 0 : value > 64770 ? 255 : round(sqrt(value)));

            *pixel++ = (alpha << 24) | 0xffffffU;
        }
    }

    free(values);
    return blur; // (used by the optimizer)
}


/// Finds the best possible sub-pixel alignments of tiles for their downscaling at every possible size.
/// Results are recorded into `tileShifts`.
///
/// This is a slow function (takes ~2 minutes) so the results are saved to disk and reloaded when Brogue starts.
/// After you modify the PNG, you should also delete "tiles.bin" and run Brogue so that the new tiles get optimized.
static void optimizeTiles() {
    SDL_Window *window = SDL_CreateWindow("Brogue", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 400, 300, 0);

    for (int row = 0; row < TILE_ROWS; row++) {
        for (int column = 0; column < TILE_COLS; column++) {
            if (tileEmpty[row][column]) continue;
            char processing = TileProcessing[row][column];

            // show what we are doing
            char title[100];
            sprintf(title, "Brogue - Optimizing tile %d / %d ...\n", row * TILE_COLS + column + 1, TILE_ROWS * TILE_COLS);
            SDL_SetWindowTitle(window, title);
            SDL_Surface *winSurface = SDL_GetWindowSurface(window);
            if (!winSurface) sdlfatal(__FILE__, __LINE__);
            if (SDL_BlitSurface(TilesPNG, &(SDL_Rect){.x=column*TILE_WIDTH, .y=row*TILE_HEIGHT, .w=TILE_WIDTH, .h=TILE_HEIGHT},
                    winSurface, &(SDL_Rect){.x=0, .y=0, .w=TILE_WIDTH, .h=TILE_HEIGHT}) < 0) sdlfatal(__FILE__, __LINE__);
            if (SDL_UpdateWindowSurface(window) < 0) sdlfatal(__FILE__, __LINE__);

            // detect closing the window
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_QUIT) {
                    SDL_Quit();
                    fprintf(stderr, "Aborted.\n");
                    exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
                }
            }

            // horizontal shifts
            baseTileHeight = MAX_TILE_SIZE;
            for (baseTileWidth = 5; baseTileWidth <= MAX_TILE_SIZE; baseTileWidth++) {
                int8_t *shifts = tileShifts[row][column][0][baseTileWidth - 1];
                SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, baseTileWidth * TILE_COLS, baseTileHeight * TILE_ROWS, 32, SDL_PIXELFORMAT_ARGB8888);
                if (!surface) sdlfatal(__FILE__, __LINE__);

                for (int i = 0; i < 3; i++) {
                    for (int idx = 0; idx < (processing == 't' || processing == '#' ? 2 : 3); idx++) {
                        double bestResult = 1e20;
                        int8_t bestShift = 0;
                        int8_t midShift = (idx == 2 ? (shifts[0] + shifts[1]) / 2 : 0);
                        for (int8_t shift = midShift - 5; shift <= midShift + 5; shift++) {
                            shifts[idx] = shift;
                            if (processing == 't' || processing == '#') {
                                shifts[2] = (shifts[0] + shifts[1]) / 2;
                            }
                            double blur = downscaleTile(surface, baseTileWidth, baseTileHeight, row, column, true);
                            if (blur < bestResult) {
                                bestResult = blur;
                                bestShift = shift;
                            }
                        }
                        shifts[idx] = bestShift;
                        if (processing == 't' || processing == '#') {
                            shifts[2] = (shifts[0] + shifts[1]) / 2;
                        }
                    }
                }

                SDL_FreeSurface(surface);
            }

            // vertical shifts
            baseTileWidth = MAX_TILE_SIZE;
            for (baseTileHeight = 7; baseTileHeight <= MAX_TILE_SIZE; baseTileHeight++) {
                int8_t *shifts = tileShifts[row][column][1][baseTileHeight - 1];
                SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, baseTileWidth * TILE_COLS, baseTileHeight * TILE_ROWS, 32, SDL_PIXELFORMAT_ARGB8888);
                if (!surface) sdlfatal(__FILE__, __LINE__);

                for (int i = 0; i < 3; i++) {
                    for (int idx = 0; idx < (processing == 't' ? 1 : 3); idx++) {
                        double bestResult = 1e20;
                        int8_t bestShift = 0;
                        int8_t midShift = (idx == 2 ? (shifts[0] + shifts[1]) / 2 : 0);
                        for (int8_t shift = midShift - 5; shift <= midShift + 5; shift++) {
                            shifts[idx] = shift;
                            double blur = downscaleTile(surface, baseTileWidth, baseTileHeight, row, column, true);
                            if (blur < bestResult) {
                                bestResult = blur;
                                bestShift = shift;
                            }
                        }
                        shifts[idx] = bestShift;
                    }
                }

                SDL_FreeSurface(surface);
            }
        }
    }
    SDL_DestroyWindow(window);
}


/// Loads the PNG and analyses it.
void initTiles() {
    char filename[BROGUE_FILENAME_MAX];
    sprintf(filename, "%s/assets/tiles.png", dataDirectory);

    // are we running Brogue from the correct folder to begin with?
    if (!fileExists(filename)) {
        fprintf(stderr, "Error: \"%s\" not found!\n", filename);
        exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
    }

    // load the large PNG
    SDL_Surface *image = IMG_Load(filename);
    if (!image) imgfatal(__FILE__, __LINE__);
    TilesPNG = SDL_ConvertSurfaceFormat(image, SDL_PIXELFORMAT_ARGB8888, 0);
    if (!TilesPNG) sdlfatal(__FILE__, __LINE__);
    SDL_FreeSurface(image);

    // measure padding
    for (int row = 0; row < TILE_ROWS; row++) {
        for (int column = 0; column < TILE_COLS; column++) {
            tileEmpty[row][column] = isTileEmpty(row, column);
            tilePadding[row][column] = (TileProcessing[row][column] == 'f' ? getPadding(row, column) : 0);
        }
    }

    // load shifts
    sprintf(filename, "%s/assets/tiles.bin", dataDirectory);
    FILE *file = fopen(filename, "rb");
    if (file) {
        fread(tileShifts, 1, sizeof(tileShifts), file);
        fclose(file);
    } else {
        fprintf(stderr, "\"%s\" not found. Re-generating it...\n", filename);
        optimizeTiles();
        file = fopen(filename, "wb");
        if (!file) {
            fprintf(stderr, "Error: could not write to \"%s\"\n", filename);
            exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
        }
        fwrite(tileShifts, 1, sizeof(tileShifts), file);
        fclose(file);
    }
}


#ifndef BROGUE_SDL_GPU
/// Creates the textures to fit a specific output size
/// (which is equal to the window size on standard DPI displays, but can be larger on HiDPI).
///
/// We build up to 4 textures, with different tile sizes. Each texture has all the tiles on it.
/// The first texture (`Textures[0]`) is always present, and is always the smallest of the bunch.
///
/// The reason for having tiles of different sizes ready to be drawn on screen is that the window
/// width is usually not a multiple of 100 (the `COLS` constant), and height not a multiple of 34
/// (`ROWS`). Since tiles must have integer dimensions, that means some tiles must be larger by
/// 1 pixel than others, so that we can cover the window without black padding on the sides nor
/// columns/rows of blank pixels between tiles.
///
/// If the window is so large that tiles would have to be over 64x64 pixels, we generate a single, large
/// texture instead of four and use it for all tiles, allowing the renderer to do some linear interpolation.
///
/// To ensure compatibility with older OpenGL drivers, texture dimensions are always powers of 2.
///
/// \param outputWidth renderer's output width
/// \param outputHeight renderer's output height
///
static void createTextures(SDL_Renderer *renderer, int outputWidth, int outputHeight) {

    // choose tile size
    double tileAspectRatio = (double)(outputWidth * ROWS) / (outputHeight * COLS);
    int newBaseTileWidth = max(1, outputWidth / COLS);
    int newBaseTileHeight = max(1, outputHeight / ROWS);
    if (newBaseTileWidth >= MAX_TILE_SIZE || newBaseTileHeight >= MAX_TILE_SIZE) {
        newBaseTileWidth = max(1, min(TILE_WIDTH, round(TILE_HEIGHT * tileAspectRatio)));
        newBaseTileHeight = max(1, min(TILE_HEIGHT, round(TILE_WIDTH / tileAspectRatio)));
    }

    // if tile size has not changed, we don't need to rebuild the tiles
    if (baseTileWidth == newBaseTileWidth && baseTileHeight == newBaseTileHeight) {
        return;
    }

    baseTileWidth = newBaseTileWidth;
    baseTileHeight = newBaseTileHeight;

    // destroy the old textures
    for (int i = 0; i < 4; i++) {
        if (Textures[i]) SDL_DestroyTexture(Textures[i]);
        Textures[i] = NULL;
    }

    // choose the number of textures
    if (baseTileWidth >= MAX_TILE_SIZE || baseTileHeight >= MAX_TILE_SIZE) {
        numTextures = 1;
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    } else {
        numTextures = 4;
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    }

    // The original image will be resized to 4 possible sizes:
    //  -  Textures[0]: tiles are   W   x   H   pixels
    //  -  Textures[1]: tiles are (W+1) x   H   pixels
    //  -  Textures[2]: tiles are   W   x (H+1) pixels
    //  -  Textures[3]: tiles are (W+1) x (H+1) pixels

    for (int i = 0; i < numTextures; i++) {

        // choose dimensions
        int tileWidth = baseTileWidth + (i == 1 || i == 3 ? 1 : 0);
        int tileHeight = baseTileHeight + (i == 2 || i == 3 ? 1 : 0);
        int surfaceWidth = 1, surfaceHeight = 1;
        while (surfaceWidth < tileWidth * TILE_COLS) surfaceWidth *= 2;
        while (surfaceHeight < tileHeight * TILE_ROWS) surfaceHeight *= 2;

        // downscale the tiles
        SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, surfaceWidth, surfaceHeight, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!surface) sdlfatal(__FILE__, __LINE__);
        for (int row = 0; row < TILE_ROWS; row++) {
            for (int column = 0; column < TILE_COLS; column++) {
                downscaleTile(surface, tileWidth, tileHeight, row, column, false);
            }
        }

        // convert to texture
        Textures[i] = SDL_CreateTextureFromSurface(renderer, surface);
        if (!Textures[i]) sdlfatal(__FILE__, __LINE__);
        if (SDL_SetTextureBlendMode(Textures[i], SDL_BLENDMODE_BLEND) < 0) sdlfatal(__FILE__, __LINE__);
        SDL_FreeSurface(surface);
    }
}
#endif


/// Updates the screen buffer.
///
/// \param row row on screen (between 0 and ROWS-1)
/// \param column column on screen (between 0 and COLS-1)
/// \param charIndex glyph number (e.g 48 for "@", 281 for Dragon)
/// \param foreRed red component of the foreground color (0..100)
/// \param foreGreen green component of the foreground color (0..100)
/// \param foreBlue blue component of the foreground color (0..100)
/// \param backRed red component of the background color (0..100)
/// \param backGreen green component of the background color (0..100)
/// \param backBlue blue component of the background color (0..100)
///
void updateTile(int row, int column, short charIndex,
    short foreRed, short foreGreen, short foreBlue,
    short backRed, short backGreen, short backBlue)
{
    updateTileWithContext(row, column, charIndex,
        foreRed, foreGreen, foreBlue,
        backRed, backGreen, backBlue,
        0, -1, -1, 0, 0, false, false);
}


void updateTileWithContext(int row, int column, short charIndex,
    short foreRed, short foreGreen, short foreBlue,
    short backRed, short backGreen, short backBlue,
    short terrainCharIndex, short mapX, short mapY, short depth,
    short fogStatus, short uiOverlay, short cursorOverlay)
{
    screenTiles[row][column] = (ScreenTile){
        .foreRed   = foreRed,
        .foreGreen = foreGreen,
        .foreBlue  = foreBlue,
        .backRed   = backRed,
        .backGreen = backGreen,
        .backBlue  = backBlue,
        .charIndex = charIndex,
        .terrainCharIndex = terrainCharIndex,
        .mapX = mapX,
        .mapY = mapY,
        .depth = depth,
        .fogStatus = fogStatus,
        .uiOverlay = uiOverlay,
        .cursorOverlay = cursorOverlay,
        .needsRefresh = 1
    };
}


static int terrainVariantIndex(int x, int y, int depth, int seed, int count) {
    uint32_t hash = (uint32_t)(x * 19349663)
                  ^ (uint32_t)(y * 83492791)
                  ^ (uint32_t)(depth * 2654435761U)
                  ^ (uint32_t)seed;
    hash ^= hash >> 16;
    hash *= 0x7feb352dU;
    hash ^= hash >> 15;
    return (int)(hash % (uint32_t)count);
}


static double surfaceDecalUnit(int x, int y, int depth, int seed) {
    uint32_t hash = (uint32_t)(x * 1103515245U)
                  ^ (uint32_t)(y * 12345U)
                  ^ (uint32_t)(depth * 2654435761U)
                  ^ (uint32_t)seed;
    hash ^= hash >> 16;
    hash *= 0x7feb352dU;
    hash ^= hash >> 15;
    return (double)(hash & 0x00FFFFFF) / (double)0x01000000;
}


static short terrainVariantCharIndex(short charIndex, int x, int y, int depth) {
    switch (charIndex) {
        case G_FLOOR_TILE_INDEX:
            return TERRAIN_FLOOR_FIRST + terrainVariantIndex(x, y, depth, charIndex, TERRAIN_FLOOR_COUNT);

        case G_WALL_TILE_INDEX:
        case G_WALL_TOP_TILE_INDEX:
        case G_GRANITE_TILE_INDEX:
            return G_WALL_TILE_INDEX;

        default:
            return charIndex;
    }
}


static boolean screenCellIsDungeonMap(int x, int y) {
    return x >= STAT_BAR_WIDTH + 1
        && x < STAT_BAR_WIDTH + 1 + DCOLS
        && y >= MESSAGE_LINES
        && y < MESSAGE_LINES + DROWS;
}


static short foggedVisualCharIndex(const ScreenTile *tile);
static boolean screenTileDrawsDungeonEffectOverlay(const ScreenTile *tile);


static short spriteUnderlayCharIndex(const ScreenTile *tile, int x, int y) {
    short charIndex = tile->charIndex;
    if ((tile->uiOverlay && !screenTileDrawsDungeonEffectOverlay(tile))
        || !screenCellIsDungeonMap(x, y)
        || charIndex < 256
        || tileIndexFillsCell(charIndex)) {
        return 0;
    }

    if (tile->terrainCharIndex >= 256 && tileIndexFillsCell(tile->terrainCharIndex)) {
        int mapX = tile->mapX >= 0 ? tile->mapX : x;
        int mapY = tile->mapY >= 0 ? tile->mapY : y;
        return terrainVariantCharIndex(tile->terrainCharIndex, mapX, mapY, tile->depth);
    }

    return terrainVariantCharIndex(G_FLOOR_TILE_INDEX, x, y, 0);
}


static short dungeonBaseCharIndexForSkippedOverlay(const ScreenTile *tile, int x, int y) {
    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    short terrainIndex = tile->terrainCharIndex;

    if (terrainIndex < 256 || terrainIndex <= ' ') {
        terrainIndex = G_FLOOR_TILE_INDEX;
    }

    return terrainVariantCharIndex(terrainIndex, variantX, variantY, tile->depth);
}


#ifndef BROGUE_SDL_GPU
static void setFullColorTileModMinimum(SDL_Texture *texture, short red, short green, short blue, short minimumBrightness) {
    short brightness = max(red, max(green, blue));
    brightness = max(brightness, minimumBrightness);
    short mod = round(2.55 * brightness);
    if (SDL_SetTextureColorMod(texture, mod, mod, mod) < 0) sdlfatal(__FILE__, __LINE__);
}


static void renderTileIndex(
    SDL_Renderer *renderer,
    SDL_Texture *texture,
    short charIndex,
    SDL_Rect dest,
    int step
) {
    SDL_Rect src;
    src.w = baseTileWidth  + (step == 1 || step == 3 ? 1 : 0);
    src.h = baseTileHeight + (step == 2 || step == 3 ? 1 : 0);
    src.x = src.w * (charIndex % 16);
    src.y = src.h * (charIndex / 16);

    if (SDL_RenderCopy(renderer, texture, &src, &dest) < 0) sdlfatal(__FILE__, __LINE__);
}
#endif


static short foggedVisualCharIndex(const ScreenTile *tile);
static boolean screenCellIsDungeonMap(int x, int y);
static boolean screenTileHasDungeonContext(const ScreenTile *tile);
static boolean screenTileDrawsUiOverlay(const ScreenTile *tile);
static boolean screenTileHasDungeonVisualContent(const ScreenTile *tile);
static boolean screenTileCanRevealFog(const ScreenTile *tile, int x, int y);
static boolean screenTileCanReceiveFlashlight(const ScreenTile *tile, int x, int y);
static boolean screenTileCanReceiveVisualEffect(const ScreenTile *tile, int x, int y);
static boolean screenTileCanReceiveChasmShadow(const ScreenTile *tile, int x, int y);
static boolean screenTileCastsChasmShadow(const ScreenTile *tile, int x, int y);
static boolean screenTileIsWall(const ScreenTile *tile, int x, int y);
static boolean screenTileIsFluidSurface(const ScreenTile *tile, int x, int y);
static boolean screenTileIsVegetationSurface(const ScreenTile *tile, int x, int y);
static boolean screenTileTerrainBlocksFlashlight(const ScreenTile *tile);
static boolean screenTileLooksCoolWater(const ScreenTile *tile);
static boolean screenTileLooksWarmFluid(const ScreenTile *tile);
static boolean screenTileIsBogSurface(const ScreenTile *tile, int x, int y);
static boolean screenTileIsWaterSurface(const ScreenTile *tile, int x, int y);
static boolean screenTileIsChasm(const ScreenTile *tile, int x, int y);
static short screenTileVariantVisualCharIndex(const ScreenTile *tile, int x, int y);
static short screenTileVariantTerrainCharIndex(const ScreenTile *tile, int x, int y);
static int chasmInteriorNeighborCount(int x, int y);
static LightHaloSpec lightHaloSpecForTile(const ScreenTile *tile, int x, int y);
static boolean findGpuPlayerScreenCell(int *playerX, int *playerY);
static Uint8 fogAlphaForReveal(short fogStatus);
static Uint8 lightValueForReveal(short fogStatus, int distanceFromPlayer);
static int wallEdgeBleedPercentForReveal(short fogStatus);
static Uint8 chasmFogAlphaForBand(short fogStatus, int bandIndex);
static boolean ambientTileCanHostParticle(const ScreenTile *tile, int x, int y);
static double ambientParticleAlpha(const AmbientParticle *particle, Uint32 nowMs);
static void updateAmbientParticles(Uint32 nowMs);
static void clipRectTo(SDL_Rect *rect, SDL_Rect clip);
#ifndef BROGUE_SDL_GPU
static SDL_Rect screenCellRect(int x, int y, int outputWidth, int outputHeight);
#endif


#ifdef BROGUE_SDL_GPU

typedef struct GpuMapZoomContext {
    boolean active;
    int outputWidth;
    int outputHeight;
    float mapLeft;
    float mapTop;
    float mapWidth;
    float mapHeight;
    float cellWidth;
    float cellHeight;
    float maxCellWidth;
    float maxCellHeight;
    float originMapX;
    float originMapY;
} GpuMapZoomContext;

static int gpuDungeonZoomPercent = GPU_DUNGEON_ZOOM_DEFAULT_PERCENT;
static GpuMapZoomContext gpuMapZoomContext;
static boolean hasLastGpuPlayerScreenCell = false;
static int lastGpuPlayerScreenX = 0;
static int lastGpuPlayerScreenY = 0;


static float clampFloat(float value, float minimum, float maximum) {
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}


static boolean screenHasAnyDungeonContext(void) {
    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (screenTileHasDungeonContext(tile) && !screenTileDrawsUiOverlay(tile)) {
                return true;
            }
        }
    }

    return false;
}


static void configureGpuMapZoomContext(int outputWidth, int outputHeight) {
    int playerX = STAT_BAR_WIDTH + 1 + DCOLS / 2;
    int playerY = MESSAGE_LINES + DROWS / 2;
    boolean playerFound = findGpuPlayerScreenCell(&playerX, &playerY);
    if (playerFound) {
        ScreenTile *playerTile = &screenTiles[playerY][playerX];
        playerFound = screenTileHasDungeonContext(playerTile) && !screenTileDrawsUiOverlay(playerTile);
        if (playerFound) {
            hasLastGpuPlayerScreenCell = true;
            lastGpuPlayerScreenX = playerX;
            lastGpuPlayerScreenY = playerY;
        }
    }

    if (!playerFound && hasLastGpuPlayerScreenCell) {
        if (screenCellIsDungeonMap(lastGpuPlayerScreenX, lastGpuPlayerScreenY)
            && screenHasAnyDungeonContext()) {
            playerX = lastGpuPlayerScreenX;
            playerY = lastGpuPlayerScreenY;
            playerFound = true;
        } else {
            hasLastGpuPlayerScreenCell = false;
        }
    }

    float mapLeft = (float)((STAT_BAR_WIDTH + 1) * outputWidth / COLS);
    float mapTop = (float)(MESSAGE_LINES * outputHeight / ROWS);
    float mapRight = (float)((STAT_BAR_WIDTH + 1 + DCOLS) * outputWidth / COLS);
    float mapBottom = (float)((MESSAGE_LINES + DROWS) * outputHeight / ROWS);
    float zoom = max(GPU_DUNGEON_ZOOM_MIN_PERCENT, gpuDungeonZoomPercent) / 100.0f;
    float mapWidth = max(1.0f, mapRight - mapLeft);
    float mapHeight = max(1.0f, mapBottom - mapTop);
    float cellWidth = mapWidth * zoom / DCOLS;
    float cellHeight = mapHeight * zoom / DROWS;
    float visibleMapCols = mapWidth / cellWidth;
    float visibleMapRows = mapHeight / cellHeight;
    float playerMapX = (float)(playerX - (STAT_BAR_WIDTH + 1)) + 0.5f;
    float playerMapY = (float)(playerY - MESSAGE_LINES) + 0.5f;
    float maxOriginX = max(0.0f, DCOLS - visibleMapCols);
    float maxOriginY = max(0.0f, DROWS - visibleMapRows);

    gpuMapZoomContext = (GpuMapZoomContext) {
        .active = playerFound,
        .outputWidth = outputWidth,
        .outputHeight = outputHeight,
        .mapLeft = mapLeft,
        .mapTop = mapTop,
        .mapWidth = mapWidth,
        .mapHeight = mapHeight,
        .cellWidth = cellWidth,
        .cellHeight = cellHeight,
        .maxCellWidth = playerFound ? cellWidth : (float)outputWidth / COLS,
        .maxCellHeight = playerFound ? cellHeight : (float)outputHeight / ROWS,
        .originMapX = clampFloat(playerMapX - visibleMapCols / 2.0f, 0.0f, maxOriginX),
        .originMapY = clampFloat(playerMapY - visibleMapRows / 2.0f, 0.0f, maxOriginY)
    };
}


static boolean screenCellCanUseDungeonZoom(int x, int y) {
    if (!gpuMapZoomContext.active || !screenCellIsDungeonMap(x, y)) {
        return false;
    }

    ScreenTile *tile = &screenTiles[y][x];
    return screenTileHasDungeonContext(tile)
        && (screenTileDrawsDungeonEffectOverlay(tile) || !screenTileDrawsUiOverlay(tile));
}


static boolean screenCellShouldSkipDungeonGlyphOverlay(int x, int y) {
    if (!gpuMapZoomContext.active || !screenCellIsDungeonMap(x, y)) {
        return false;
    }

    ScreenTile *tile = &screenTiles[y][x];
    if (tile->uiOverlay && tile->charIndex <= ' ') {
        return screenTileHasDungeonContext(tile);
    }

    if (tile->charIndex < 256) {
        return false;
    }

    if (!screenTileHasDungeonContext(tile)) {
        return true;
    }

    if (screenTileDrawsDungeonEffectOverlay(tile)) {
        return false;
    }

    return tile->cursorOverlay || tile->uiOverlay;
}


static boolean screenCellShouldUseDungeonScaledRect(int x, int y) {
    return screenCellCanUseDungeonZoom(x, y)
        || screenCellShouldSkipDungeonGlyphOverlay(x, y);
}


static boolean screenCellShouldDrawInUiOverlayPass(int x, int y) {
    if (!gpuMapZoomContext.active || !screenCellIsDungeonMap(x, y)) {
        return true;
    }

    return !screenCellShouldSkipDungeonGlyphOverlay(x, y)
        && !screenCellCanUseDungeonZoom(x, y);
}


static GPU_Rect gpuMapClipRect(int outputWidth, int outputHeight) {
    GPU_Rect rect = {
        (float)((STAT_BAR_WIDTH + 1) * outputWidth / COLS),
        (float)(MESSAGE_LINES * outputHeight / ROWS),
        (float)(((STAT_BAR_WIDTH + 1 + DCOLS) * outputWidth / COLS) - ((STAT_BAR_WIDTH + 1) * outputWidth / COLS)),
        (float)(((MESSAGE_LINES + DROWS) * outputHeight / ROWS) - (MESSAGE_LINES * outputHeight / ROWS))
    };
    return rect;
}


void increaseTileZoom(void) {
    gpuDungeonZoomPercent = min(GPU_DUNGEON_ZOOM_MAX_PERCENT, gpuDungeonZoomPercent + GPU_DUNGEON_ZOOM_STEP_PERCENT);
}


void decreaseTileZoom(void) {
    gpuDungeonZoomPercent = max(GPU_DUNGEON_ZOOM_MIN_PERCENT, gpuDungeonZoomPercent - GPU_DUNGEON_ZOOM_STEP_PERCENT);
}


void setTileFlashlightDirection(short direction) {
#ifdef BROGUE_SDL_GPU
    if (direction >= 0 && direction < DIRECTION_COUNT) {
        gpuFlashlightDx = nbDirs[direction][0];
        gpuFlashlightDy = nbDirs[direction][1];
    }
#else
    (void)direction;
#endif
}


windowpos screenPixelToWindowPos(int pixelX, int pixelY) {
    windowpos position = {
        (short)(windowWidth > 0 ? pixelX * COLS / windowWidth : 0),
        (short)(windowHeight > 0 ? pixelY * ROWS / windowHeight : 0)
    };

    if (windowWidth <= 0 || windowHeight <= 0
        || gpuMapZoomContext.outputWidth <= 0 || gpuMapZoomContext.outputHeight <= 0
        || !gpuMapZoomContext.active
        || gpuDungeonZoomPercent <= GPU_DUNGEON_ZOOM_MIN_PERCENT) {
        return position;
    }

    float outputX = pixelX * (float)gpuMapZoomContext.outputWidth / windowWidth;
    float outputY = pixelY * (float)gpuMapZoomContext.outputHeight / windowHeight;
    if (outputX < gpuMapZoomContext.mapLeft
        || outputX >= gpuMapZoomContext.mapLeft + gpuMapZoomContext.mapWidth
        || outputY < gpuMapZoomContext.mapTop
        || outputY >= gpuMapZoomContext.mapTop + gpuMapZoomContext.mapHeight) {
        return position;
    }

    int mapX = (int)floor((outputX - gpuMapZoomContext.mapLeft) / gpuMapZoomContext.cellWidth + gpuMapZoomContext.originMapX);
    int mapY = (int)floor((outputY - gpuMapZoomContext.mapTop) / gpuMapZoomContext.cellHeight + gpuMapZoomContext.originMapY);
    mapX = max(0, min(DCOLS - 1, mapX));
    mapY = max(0, min(DROWS - 1, mapY));

    position.window_x = (short)(mapX + STAT_BAR_WIDTH + 1);
    position.window_y = (short)(mapY + MESSAGE_LINES);
    return position;
}


static void createGpuTextures(int outputWidth, int outputHeight, float maxCellWidth, float maxCellHeight) {
    double tileAspectRatio = (double)(outputWidth * ROWS) / (outputHeight * COLS);
    int newBaseTileWidth = max(1, (int)ceil(max((double)outputWidth / COLS, maxCellWidth)));
    int newBaseTileHeight = max(1, (int)ceil(max((double)outputHeight / ROWS, maxCellHeight)));
    if (newBaseTileWidth >= MAX_TILE_SIZE || newBaseTileHeight >= MAX_TILE_SIZE) {
        newBaseTileWidth = max(1, min(TILE_WIDTH, round(TILE_HEIGHT * tileAspectRatio)));
        newBaseTileHeight = max(1, min(TILE_HEIGHT, round(TILE_WIDTH / tileAspectRatio)));
    }

    if (baseTileWidth == newBaseTileWidth && baseTileHeight == newBaseTileHeight && GpuTextures[0] != NULL) {
        return;
    }

    baseTileWidth = newBaseTileWidth;
    baseTileHeight = newBaseTileHeight;

    for (int i = 0; i < 4; i++) {
        if (GpuTextures[i]) GPU_FreeImage(GpuTextures[i]);
        GpuTextures[i] = NULL;
    }

    numTextures = (baseTileWidth >= MAX_TILE_SIZE || baseTileHeight >= MAX_TILE_SIZE) ? 1 : 4;

    for (int i = 0; i < numTextures; i++) {
        int tileWidth = baseTileWidth + (i == 1 || i == 3 ? 1 : 0);
        int tileHeight = baseTileHeight + (i == 2 || i == 3 ? 1 : 0);
        int surfaceWidth = 1, surfaceHeight = 1;
        while (surfaceWidth < tileWidth * TILE_COLS) surfaceWidth *= 2;
        while (surfaceHeight < tileHeight * TILE_ROWS) surfaceHeight *= 2;

        SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, surfaceWidth, surfaceHeight, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!surface) sdlfatal(__FILE__, __LINE__);
        for (int row = 0; row < TILE_ROWS; row++) {
            for (int column = 0; column < TILE_COLS; column++) {
                downscaleTile(surface, tileWidth, tileHeight, row, column, false);
            }
        }

        GpuTextures[i] = GPU_CopyImageFromSurface(surface);
        if (!GpuTextures[i]) sdlGpuRendererShutdown(), sdlfatal(__FILE__, __LINE__);
        GPU_SetBlendMode(GpuTextures[i], GPU_BLEND_NORMAL);
        GPU_SetImageFilter(GpuTextures[i], numTextures < 4 ? GPU_FILTER_LINEAR : GPU_FILTER_NEAREST);
        SDL_FreeSurface(surface);
    }
}


static char *gpuShaderSourceWithHeader(const char *body) {
    const char *header = "";
    GPU_Renderer *renderer = GPU_GetCurrentRenderer();

    if (renderer != NULL && renderer->shader_language == GPU_LANGUAGE_GLSL) {
        header = renderer->max_shader_version >= 120 ? "#version 120\n" : "#version 110\n";
    } else if (renderer != NULL && renderer->shader_language == GPU_LANGUAGE_GLSLES) {
        header = "#version 100\nprecision mediump int;\nprecision mediump float;\n";
    }

    size_t headerLength = strlen(header);
    size_t bodyLength = strlen(body);
    char *source = (char *)malloc(headerLength + bodyLength + 1);
    if (source == NULL) {
        return NULL;
    }

    memcpy(source, header, headerLength);
    memcpy(source + headerLength, body, bodyLength + 1);
    return source;
}


static Uint32 compileGpuShaderSource(GPU_ShaderEnum shaderType, const char *body) {
    char *source = gpuShaderSourceWithHeader(body);
    Uint32 shader = 0;

    if (source == NULL) {
        GPU_LogError("Failed to allocate occlusion shader source.\n");
        return 0;
    }

    shader = GPU_CompileShader(shaderType, source);
    free(source);
    if (!shader) {
        GPU_LogError("Failed to compile occlusion shader: %s\n", GPU_GetShaderMessage());
    }
    return shader;
}


static boolean ensureGpuOcclusionShader(void) {
    static const char *vertexShader =
        "attribute vec3 gpu_Vertex;\n"
        "attribute vec2 gpu_TexCoord;\n"
        "attribute vec4 gpu_Color;\n"
        "uniform mat4 gpu_ModelViewProjectionMatrix;\n"
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "void main(void) {\n"
        "    color = gpu_Color;\n"
        "    texCoord = gpu_TexCoord;\n"
        "    gl_Position = gpu_ModelViewProjectionMatrix * vec4(gpu_Vertex, 1.0);\n"
        "}\n";
    static const char *fragmentShader =
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "uniform sampler2D tex;\n"
        "uniform sampler2D light_tex;\n"
        "uniform sampler2D glow_tex;\n"
        "void main(void) {\n"
        "    vec4 scene = texture2D(tex, texCoord) * color;\n"
        "    vec4 light = texture2D(light_tex, texCoord);\n"
        "    vec4 glow = texture2D(glow_tex, texCoord);\n"
        "    float visibility = clamp(light.r, 0.0, 1.0);\n"
        "    vec3 fog = vec3(0.040, 0.045, 0.062);\n"
        "    vec3 exposedScene = scene.rgb * 1.32;\n"
        "    vec3 lit = mix(fog, exposedScene, visibility);\n"
        "    lit += glow.rgb * clamp(visibility * 1.80, 0.0, 1.0);\n"
        "    lit = clamp(lit, 0.0, 1.0);\n"
        "    gl_FragColor = vec4(lit, scene.a);\n"
        "}\n";

    if (occlusionShaderProgram) {
        return occlusionShaderReady;
    }

    Uint32 vertex = compileGpuShaderSource(GPU_VERTEX_SHADER, vertexShader);
    Uint32 fragment = compileGpuShaderSource(GPU_FRAGMENT_SHADER, fragmentShader);
    if (!vertex || !fragment) {
        if (vertex) GPU_FreeShader(vertex);
        if (fragment) GPU_FreeShader(fragment);
        return false;
    }

    occlusionShaderProgram = GPU_LinkShaders(vertex, fragment);
    GPU_FreeShader(vertex);
    GPU_FreeShader(fragment);
    if (!occlusionShaderProgram) {
        GPU_LogError("Failed to link occlusion shader: %s\n", GPU_GetShaderMessage());
        return false;
    }

    occlusionShaderBlock = GPU_LoadShaderBlock(
        occlusionShaderProgram,
        "gpu_Vertex",
        "gpu_TexCoord",
        "gpu_Color",
        "gpu_ModelViewProjectionMatrix");
    occlusionLightTexLocation = GPU_GetUniformLocation(occlusionShaderProgram, "light_tex");
    occlusionGlowTexLocation = GPU_GetUniformLocation(occlusionShaderProgram, "glow_tex");
    occlusionShaderReady = occlusionLightTexLocation >= 0 && occlusionGlowTexLocation >= 0;
    if (!occlusionShaderReady) {
        GPU_LogError("Failed to find occlusion shader light/glow texture uniforms.\n");
    }
    return occlusionShaderReady;
}


static boolean ensureGpuLightBlurShader(void) {
    static const char *vertexShader =
        "attribute vec3 gpu_Vertex;\n"
        "attribute vec2 gpu_TexCoord;\n"
        "attribute vec4 gpu_Color;\n"
        "uniform mat4 gpu_ModelViewProjectionMatrix;\n"
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "void main(void) {\n"
        "    color = gpu_Color;\n"
        "    texCoord = gpu_TexCoord;\n"
        "    gl_Position = gpu_ModelViewProjectionMatrix * vec4(gpu_Vertex, 1.0);\n"
        "}\n";
    static const char *fragmentShader =
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "uniform sampler2D tex;\n"
        "uniform vec2 texelOffset;\n"
        "void main(void) {\n"
        "    vec4 sum = texture2D(tex, texCoord) * 0.227027;\n"
        "    sum += texture2D(tex, texCoord + texelOffset * 1.384615) * 0.316216;\n"
        "    sum += texture2D(tex, texCoord - texelOffset * 1.384615) * 0.316216;\n"
        "    sum += texture2D(tex, texCoord + texelOffset * 3.230769) * 0.070270;\n"
        "    sum += texture2D(tex, texCoord - texelOffset * 3.230769) * 0.070270;\n"
        "    gl_FragColor = sum * color;\n"
        "}\n";

    if (lightBlurShaderProgram) {
        return lightBlurShaderReady;
    }

    Uint32 vertex = compileGpuShaderSource(GPU_VERTEX_SHADER, vertexShader);
    Uint32 fragment = compileGpuShaderSource(GPU_FRAGMENT_SHADER, fragmentShader);
    if (!vertex || !fragment) {
        if (vertex) GPU_FreeShader(vertex);
        if (fragment) GPU_FreeShader(fragment);
        return false;
    }

    lightBlurShaderProgram = GPU_LinkShaders(vertex, fragment);
    GPU_FreeShader(vertex);
    GPU_FreeShader(fragment);
    if (!lightBlurShaderProgram) {
        GPU_LogError("Failed to link light blur shader: %s\n", GPU_GetShaderMessage());
        return false;
    }

    lightBlurShaderBlock = GPU_LoadShaderBlock(
        lightBlurShaderProgram,
        "gpu_Vertex",
        "gpu_TexCoord",
        "gpu_Color",
        "gpu_ModelViewProjectionMatrix");
    lightBlurTexelOffsetLocation = GPU_GetUniformLocation(lightBlurShaderProgram, "texelOffset");
    lightBlurShaderReady = lightBlurTexelOffsetLocation >= 0;
    if (!lightBlurShaderReady) {
        GPU_LogError("Failed to find light blur shader texelOffset uniform.\n");
    }
    return lightBlurShaderReady;
}


static boolean ensureGpuAmbientParticleShader(void) {
    static const char *vertexShader =
        "attribute vec3 gpu_Vertex;\n"
        "attribute vec2 gpu_TexCoord;\n"
        "attribute vec4 gpu_Color;\n"
        "uniform mat4 gpu_ModelViewProjectionMatrix;\n"
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "void main(void) {\n"
        "    color = gpu_Color;\n"
        "    texCoord = gpu_TexCoord;\n"
        "    gl_Position = gpu_ModelViewProjectionMatrix * vec4(gpu_Vertex, 1.0);\n"
        "}\n";
    static const char *fragmentShader =
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "uniform sampler2D tex;\n"
        "uniform float particleProgress;\n"
        "void main(void) {\n"
        "    vec4 glyph = texture2D(tex, texCoord) * color;\n"
        "    float pulse = 0.78 + 0.22 * sin(particleProgress * 6.2831853);\n"
        "    vec3 glow = color.rgb * glyph.a * (0.30 + 0.25 * pulse);\n"
        "    float alpha = glyph.a * color.a * pulse;\n"
        "    gl_FragColor = vec4(clamp(glyph.rgb + glow, 0.0, 1.0), alpha);\n"
        "}\n";

    if (ambientParticleShaderProgram) {
        return ambientParticleShaderReady;
    }

    Uint32 vertex = compileGpuShaderSource(GPU_VERTEX_SHADER, vertexShader);
    Uint32 fragment = compileGpuShaderSource(GPU_FRAGMENT_SHADER, fragmentShader);
    if (!vertex || !fragment) {
        if (vertex) GPU_FreeShader(vertex);
        if (fragment) GPU_FreeShader(fragment);
        return false;
    }

    ambientParticleShaderProgram = GPU_LinkShaders(vertex, fragment);
    GPU_FreeShader(vertex);
    GPU_FreeShader(fragment);
    if (!ambientParticleShaderProgram) {
        GPU_LogError("Failed to link ambient particle shader: %s\n", GPU_GetShaderMessage());
        return false;
    }

    ambientParticleShaderBlock = GPU_LoadShaderBlock(
        ambientParticleShaderProgram,
        "gpu_Vertex",
        "gpu_TexCoord",
        "gpu_Color",
        "gpu_ModelViewProjectionMatrix");
    ambientParticleProgressLocation = GPU_GetUniformLocation(ambientParticleShaderProgram, "particleProgress");
    ambientParticleShaderReady = ambientParticleProgressLocation >= 0;
    if (!ambientParticleShaderReady) {
        GPU_LogError("Failed to find ambient particle shader progress uniform.\n");
    }
    return ambientParticleShaderReady;
}


static boolean ensureGpuEffectImage(GPU_Image **image) {
    if (*image != NULL) {
        return true;
    }

    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, 1, 1, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        return false;
    }

    Uint32 white = SDL_MapRGBA(surface->format, 255, 255, 255, 255);
    if (SDL_FillRect(surface, NULL, white) < 0) {
        SDL_FreeSurface(surface);
        return false;
    }

    *image = GPU_CopyImageFromSurface(surface);
    SDL_FreeSurface(surface);
    if (*image == NULL) {
        return false;
    }

    GPU_SetImageFilter(*image, GPU_FILTER_LINEAR);
    GPU_SetBlendMode(*image, GPU_BLEND_ADD);
    return true;
}


static boolean ensureGpuWaterEffectShader(void) {
    static const char *vertexShader =
        "attribute vec3 gpu_Vertex;\n"
        "attribute vec2 gpu_TexCoord;\n"
        "attribute vec4 gpu_Color;\n"
        "uniform mat4 gpu_ModelViewProjectionMatrix;\n"
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "void main(void) {\n"
        "    color = gpu_Color;\n"
        "    texCoord = gpu_TexCoord;\n"
        "    gl_Position = gpu_ModelViewProjectionMatrix * vec4(gpu_Vertex, 1.0);\n"
        "}\n";
    static const char *fragmentShader =
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "uniform sampler2D tex;\n"
        "uniform float waterTime;\n"
        "uniform vec2 waterCell;\n"
        "uniform vec4 waterEdgeMask;\n"
        "float causticLine(float value, float center, float width) {\n"
        "    float dist = abs(fract(value - center + 0.5) - 0.5);\n"
        "    return 1.0 - smoothstep(width, width * 2.4, dist);\n"
        "}\n"
        "void main(void) {\n"
        "    vec4 base = texture2D(tex, texCoord) * color;\n"
        "    float drift = waterTime * 0.72 + waterCell.x * 0.37 + waterCell.y * 0.61;\n"
        "    float diagonal = texCoord.x * 0.75 + texCoord.y * 1.12 + drift;\n"
        "    float counter = texCoord.x * -0.58 + texCoord.y * 0.86 - drift * 0.63;\n"
        "    float caustic = causticLine(diagonal, 0.16, 0.026)\n"
        "        + causticLine(diagonal, 0.52, 0.018)\n"
        "        + causticLine(counter, 0.33, 0.020);\n"
        "    float sparkleNoise = sin((waterCell.x * 12.9898 + waterCell.y * 78.233 + waterTime * 5.2));\n"
        "    float sparkle = smoothstep(0.78, 0.98, 0.5 + 0.5 * sparkleNoise)\n"
        "        * smoothstep(0.22, 0.36, texCoord.x) * (1.0 - smoothstep(0.68, 0.84, texCoord.x))\n"
        "        * smoothstep(0.18, 0.32, texCoord.y) * (1.0 - smoothstep(0.58, 0.78, texCoord.y));\n"
        "    float leftFoam = waterEdgeMask.x * (1.0 - smoothstep(0.00, 0.14, texCoord.x));\n"
        "    float rightFoam = waterEdgeMask.y * smoothstep(0.86, 1.00, texCoord.x);\n"
        "    float topFoam = waterEdgeMask.z * (1.0 - smoothstep(0.00, 0.14, texCoord.y));\n"
        "    float bottomFoam = waterEdgeMask.w * smoothstep(0.86, 1.00, texCoord.y);\n"
        "    float foam = max(max(leftFoam, rightFoam), max(topFoam, bottomFoam));\n"
        "    vec3 tint = vec3(0.30, 0.88, 1.00) * caustic * 0.20\n"
        "        + vec3(0.82, 0.98, 1.00) * sparkle * 0.22\n"
        "        + vec3(0.55, 0.94, 1.00) * foam * 0.18;\n"
        "    float alpha = clamp(caustic * 0.15 + sparkle * 0.18 + foam * 0.20, 0.0, 0.36);\n"
        "    gl_FragColor = vec4(tint * base.a, alpha * base.a);\n"
        "}\n";

    if (waterEffectShaderProgram) {
        return waterEffectShaderReady && ensureGpuEffectImage(&waterEffectImage);
    }

    Uint32 vertex = compileGpuShaderSource(GPU_VERTEX_SHADER, vertexShader);
    Uint32 fragment = compileGpuShaderSource(GPU_FRAGMENT_SHADER, fragmentShader);
    if (!vertex || !fragment) {
        if (vertex) GPU_FreeShader(vertex);
        if (fragment) GPU_FreeShader(fragment);
        return false;
    }

    waterEffectShaderProgram = GPU_LinkShaders(vertex, fragment);
    GPU_FreeShader(vertex);
    GPU_FreeShader(fragment);
    if (!waterEffectShaderProgram) {
        GPU_LogError("Failed to link water effect shader: %s\n", GPU_GetShaderMessage());
        return false;
    }

    waterEffectShaderBlock = GPU_LoadShaderBlock(
        waterEffectShaderProgram,
        "gpu_Vertex",
        "gpu_TexCoord",
        "gpu_Color",
        "gpu_ModelViewProjectionMatrix");
    waterEffectTimeLocation = GPU_GetUniformLocation(waterEffectShaderProgram, "waterTime");
    waterEffectCellLocation = GPU_GetUniformLocation(waterEffectShaderProgram, "waterCell");
    waterEffectEdgeMaskLocation = GPU_GetUniformLocation(waterEffectShaderProgram, "waterEdgeMask");
    waterEffectShaderReady = waterEffectTimeLocation >= 0
        && waterEffectCellLocation >= 0
        && waterEffectEdgeMaskLocation >= 0
        && ensureGpuEffectImage(&waterEffectImage);
    if (!waterEffectShaderReady) {
        GPU_LogError("Failed to initialize water effect shader uniforms or image.\n");
    }
    return waterEffectShaderReady;
}


static boolean ensureGpuVegetationEffectShader(void) {
    static const char *vertexShader =
        "attribute vec3 gpu_Vertex;\n"
        "attribute vec2 gpu_TexCoord;\n"
        "attribute vec4 gpu_Color;\n"
        "uniform mat4 gpu_ModelViewProjectionMatrix;\n"
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "void main(void) {\n"
        "    color = gpu_Color;\n"
        "    texCoord = gpu_TexCoord;\n"
        "    gl_Position = gpu_ModelViewProjectionMatrix * vec4(gpu_Vertex, 1.0);\n"
        "}\n";
    static const char *fragmentShader =
        "varying vec4 color;\n"
        "varying vec2 texCoord;\n"
        "uniform sampler2D tex;\n"
        "uniform float vegetationTime;\n"
        "uniform vec2 vegetationCell;\n"
        "float windBand(float y, float center) {\n"
        "    return 1.0 - smoothstep(0.025, 0.105, abs(y - center));\n"
        "}\n"
        "float leafGlint(vec2 uv, vec2 pos) {\n"
        "    vec2 d = abs(uv - pos);\n"
        "    return (1.0 - smoothstep(0.02, 0.12, max(d.x, d.y)));\n"
        "}\n"
        "void main(void) {\n"
        "    vec4 base = texture2D(tex, texCoord) * color;\n"
        "    float wind = 0.5 + 0.5 * sin(vegetationTime * 1.35 + vegetationCell.x * 0.53 + vegetationCell.y * 0.31);\n"
        "    float leaf = 0.5 + 0.5 * sin(vegetationTime * 3.10 + vegetationCell.x * 1.11 - vegetationCell.y * 0.77);\n"
        "    float offset = (wind - 0.5) * 0.16;\n"
        "    float bandA = windBand(texCoord.y, 0.30 + offset);\n"
        "    float bandB = windBand(texCoord.y, 0.66 - offset * 0.65);\n"
        "    float stripe = (bandA + bandB) * smoothstep(0.08, 0.22, texCoord.x) * (1.0 - smoothstep(0.78, 0.96, texCoord.x));\n"
        "    vec2 glintPos = vec2(fract(leaf + vegetationCell.x * 0.17), fract(leaf * 0.73 + vegetationCell.y * 0.29));\n"
        "    float glintPulse = smoothstep(0.58, 0.94, leaf);\n"
        "    float glint = leafGlint(texCoord, glintPos) * glintPulse;\n"
        "    vec3 tint = vec3(0.28, 0.88, 0.32) * stripe * 0.16 + vec3(0.72, 1.00, 0.38) * glint * 0.22;\n"
        "    float alpha = clamp(stripe * 0.13 + glint * 0.20, 0.0, 0.30);\n"
        "    gl_FragColor = vec4(tint * base.a, alpha * base.a);\n"
        "}\n";

    if (vegetationEffectShaderProgram) {
        return vegetationEffectShaderReady && ensureGpuEffectImage(&vegetationEffectImage);
    }

    Uint32 vertex = compileGpuShaderSource(GPU_VERTEX_SHADER, vertexShader);
    Uint32 fragment = compileGpuShaderSource(GPU_FRAGMENT_SHADER, fragmentShader);
    if (!vertex || !fragment) {
        if (vertex) GPU_FreeShader(vertex);
        if (fragment) GPU_FreeShader(fragment);
        return false;
    }

    vegetationEffectShaderProgram = GPU_LinkShaders(vertex, fragment);
    GPU_FreeShader(vertex);
    GPU_FreeShader(fragment);
    if (!vegetationEffectShaderProgram) {
        GPU_LogError("Failed to link vegetation effect shader: %s\n", GPU_GetShaderMessage());
        return false;
    }

    vegetationEffectShaderBlock = GPU_LoadShaderBlock(
        vegetationEffectShaderProgram,
        "gpu_Vertex",
        "gpu_TexCoord",
        "gpu_Color",
        "gpu_ModelViewProjectionMatrix");
    vegetationEffectTimeLocation = GPU_GetUniformLocation(vegetationEffectShaderProgram, "vegetationTime");
    vegetationEffectCellLocation = GPU_GetUniformLocation(vegetationEffectShaderProgram, "vegetationCell");
    vegetationEffectShaderReady = vegetationEffectTimeLocation >= 0
        && vegetationEffectCellLocation >= 0
        && ensureGpuEffectImage(&vegetationEffectImage);
    if (!vegetationEffectShaderReady) {
        GPU_LogError("Failed to initialize vegetation effect shader uniforms or image.\n");
    }
    return vegetationEffectShaderReady;
}


static boolean ensureGpuOcclusionResources(int outputWidth, int outputHeight) {
    if (outputWidth <= 0 || outputHeight <= 0) {
        return false;
    }

    if (occlusionTextureWidth != outputWidth || occlusionTextureHeight != outputHeight) {
        if (sceneImage != NULL) {
            GPU_FreeImage(sceneImage);
            sceneImage = NULL;
        }
        if (lightImage != NULL) {
            GPU_FreeImage(lightImage);
            lightImage = NULL;
        }
        if (lightBlurImageA != NULL) {
            GPU_FreeImage(lightBlurImageA);
            lightBlurImageA = NULL;
        }
        if (lightBlurImageB != NULL) {
            GPU_FreeImage(lightBlurImageB);
            lightBlurImageB = NULL;
        }
        if (glowImage != NULL) {
            GPU_FreeImage(glowImage);
            glowImage = NULL;
        }
        if (glowBlurImageA != NULL) {
            GPU_FreeImage(glowBlurImageA);
            glowBlurImageA = NULL;
        }
        if (glowBlurImageB != NULL) {
            GPU_FreeImage(glowBlurImageB);
            glowBlurImageB = NULL;
        }
        occlusionTextureWidth = 0;
        occlusionTextureHeight = 0;
    }

    if (sceneImage == NULL) {
        sceneImage = GPU_CreateImage((Uint16)outputWidth, (Uint16)outputHeight, GPU_FORMAT_RGBA);
        if (sceneImage == NULL || GPU_LoadTarget(sceneImage) == NULL) {
            GPU_LogError("Failed to create SDL_gpu scene render target.\n");
            return false;
        }
    }

    if (lightImage == NULL) {
        lightImage = GPU_CreateImage((Uint16)outputWidth, (Uint16)outputHeight, GPU_FORMAT_RGBA);
        if (lightImage == NULL || GPU_LoadTarget(lightImage) == NULL) {
            GPU_LogError("Failed to create SDL_gpu occlusion light target.\n");
            return false;
        }
        GPU_SetImageFilter(lightImage, GPU_FILTER_LINEAR);
    }

    if (lightBlurImageA == NULL) {
        lightBlurImageA = GPU_CreateImage((Uint16)outputWidth, (Uint16)outputHeight, GPU_FORMAT_RGBA);
        if (lightBlurImageA == NULL || GPU_LoadTarget(lightBlurImageA) == NULL) {
            GPU_LogError("Failed to create SDL_gpu horizontal light blur target.\n");
            return false;
        }
        GPU_SetImageFilter(lightBlurImageA, GPU_FILTER_LINEAR);
    }

    if (lightBlurImageB == NULL) {
        lightBlurImageB = GPU_CreateImage((Uint16)outputWidth, (Uint16)outputHeight, GPU_FORMAT_RGBA);
        if (lightBlurImageB == NULL || GPU_LoadTarget(lightBlurImageB) == NULL) {
            GPU_LogError("Failed to create SDL_gpu vertical light blur target.\n");
            return false;
        }
        GPU_SetImageFilter(lightBlurImageB, GPU_FILTER_LINEAR);
    }

    if (glowImage == NULL) {
        glowImage = GPU_CreateImage((Uint16)outputWidth, (Uint16)outputHeight, GPU_FORMAT_RGBA);
        if (glowImage == NULL || GPU_LoadTarget(glowImage) == NULL) {
            GPU_LogError("Failed to create SDL_gpu emissive glow target.\n");
            return false;
        }
        GPU_SetImageFilter(glowImage, GPU_FILTER_LINEAR);
        GPU_SetBlendMode(glowImage, GPU_BLEND_ADD);
    }

    if (glowBlurImageA == NULL) {
        glowBlurImageA = GPU_CreateImage((Uint16)outputWidth, (Uint16)outputHeight, GPU_FORMAT_RGBA);
        if (glowBlurImageA == NULL || GPU_LoadTarget(glowBlurImageA) == NULL) {
            GPU_LogError("Failed to create SDL_gpu horizontal glow blur target.\n");
            return false;
        }
        GPU_SetImageFilter(glowBlurImageA, GPU_FILTER_LINEAR);
        GPU_SetBlendMode(glowBlurImageA, GPU_BLEND_ADD);
    }

    if (glowBlurImageB == NULL) {
        glowBlurImageB = GPU_CreateImage((Uint16)outputWidth, (Uint16)outputHeight, GPU_FORMAT_RGBA);
        if (glowBlurImageB == NULL || GPU_LoadTarget(glowBlurImageB) == NULL) {
            GPU_LogError("Failed to create SDL_gpu vertical glow blur target.\n");
            return false;
        }
        GPU_SetImageFilter(glowBlurImageB, GPU_FILTER_LINEAR);
        GPU_SetBlendMode(glowBlurImageB, GPU_BLEND_ADD);
    }

    occlusionTextureWidth = outputWidth;
    occlusionTextureHeight = outputHeight;
    return ensureGpuOcclusionShader() && ensureGpuLightBlurShader();
}


static void setGpuFullColorTileModMinimum(GPU_Image *image, short red, short green, short blue, short minimumBrightness) {
    short brightness = max(red, max(green, blue));
    brightness = max(brightness, minimumBrightness);
    Uint8 mod = round(2.55 * brightness);
    GPU_SetRGB(image, mod, mod, mod);
}


static void renderGpuTileIndex(
    GPU_Target *target,
    GPU_Image *image,
    short charIndex,
    GPU_Rect dest,
    int step
) {
    GPU_Rect src;
    src.w = baseTileWidth  + (step == 1 || step == 3 ? 1 : 0);
    src.h = baseTileHeight + (step == 2 || step == 3 ? 1 : 0);
    src.x = src.w * (charIndex % 16);
    src.y = src.h * (charIndex / 16);

    GPU_BlitRect(image, &src, target, &dest);
}


static void adjustGpuBottomBarButtonDest(GPU_Rect *dest, int x, int y, short charIndex) {
    if (charIndex >= 256 || y != ROWS - 1 || x < STAT_BAR_WIDTH + 1) {
        return;
    }

    dest->y -= max(1.0f, round(dest->h * BOTTOM_BAR_BUTTON_TEXT_LIFT_PERCENT / 100.0f));
}


static SDL_Color gpuColor(short red, short green, short blue, Uint8 alpha) {
    SDL_Color color = {
        (Uint8)round(2.55 * red),
        (Uint8)round(2.55 * green),
        (Uint8)round(2.55 * blue),
        alpha
    };
    return color;
}


static SDL_Color gpuByteColor(Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
    SDL_Color color = { red, green, blue, alpha };
    return color;
}


static GPU_Rect gpuUnzoomedScreenCellRect(int x, int y, int outputWidth, int outputHeight) {
    GPU_Rect rect;
    rect.x = (float)(x * outputWidth / COLS);
    rect.y = (float)(y * outputHeight / ROWS);
    rect.w = (float)(((x+1) * outputWidth / COLS) - (int)rect.x);
    rect.h = (float)(((y+1) * outputHeight / ROWS) - (int)rect.y);
    return rect;
}


static GPU_Rect gpuPixelSnappedRect(GPU_Rect rect) {
    float right = ceilf(rect.x + rect.w);
    float bottom = ceilf(rect.y + rect.h);
    rect.x = floorf(rect.x);
    rect.y = floorf(rect.y);
    rect.w = max(1.0f, right - rect.x);
    rect.h = max(1.0f, bottom - rect.y);
    return rect;
}


static GPU_Rect gpuZoomedMapCellRect(int x, int y, int outputWidth, int outputHeight) {
    if (!screenCellShouldUseDungeonScaledRect(x, y)
        || gpuMapZoomContext.outputWidth != outputWidth
        || gpuMapZoomContext.outputHeight != outputHeight) {
        return gpuUnzoomedScreenCellRect(x, y, outputWidth, outputHeight);
    }

    float mapX = (float)(x - (STAT_BAR_WIDTH + 1));
    float mapY = (float)(y - MESSAGE_LINES);
    GPU_Rect rect = {
        gpuMapZoomContext.mapLeft + (mapX - gpuMapZoomContext.originMapX) * gpuMapZoomContext.cellWidth,
        gpuMapZoomContext.mapTop + (mapY - gpuMapZoomContext.originMapY) * gpuMapZoomContext.cellHeight,
        gpuMapZoomContext.cellWidth,
        gpuMapZoomContext.cellHeight
    };
    return gpuPixelSnappedRect(rect);
}


static GPU_Rect gpuScreenCellRect(int x, int y, int outputWidth, int outputHeight) {
    if (screenCellShouldUseDungeonScaledRect(x, y)) {
        return gpuZoomedMapCellRect(x, y, outputWidth, outputHeight);
    }

    return gpuUnzoomedScreenCellRect(x, y, outputWidth, outputHeight);
}


static GPU_Rect gpuDungeonTerrainSeamlessDest(GPU_Rect dest, int x, int y, short charIndex) {
    if (!screenCellCanUseDungeonZoom(x, y) || charIndex < 256 || !tileIndexFillsCell(charIndex)) {
        return dest;
    }

    dest.x -= GPU_DUNGEON_TILE_SEAM_OVERLAP;
    dest.y -= GPU_DUNGEON_TILE_SEAM_OVERLAP;
    dest.w += GPU_DUNGEON_TILE_SEAM_OVERLAP * 2.0f;
    dest.h += GPU_DUNGEON_TILE_SEAM_OVERLAP * 2.0f;
    return dest;
}


static void renderGpuSurfaceDecal(GPU_Target *target, GPU_Rect dest, const ScreenTile *tile, int x, int y, short charIndex) {
    if (!tileIndexIsSurfaceDecal(charIndex)) {
        return;
    }

    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    Uint8 red = (Uint8)max(10, min(255, round(2.55 * tile->foreRed)));
    Uint8 green = (Uint8)max(0, min(255, round(2.55 * tile->foreGreen)));
    Uint8 blue = (Uint8)max(0, min(255, round(2.55 * tile->foreBlue)));
    Uint8 alpha = (Uint8)(tile->fogStatus == FOG_STATUS_VISIBLE ? 92 : 52);
    float cellSize = min(dest.w, dest.h);

    GPU_SetShapeBlending(true);
    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);

    for (int i = 0; i < 5; i++) {
        double angle = surfaceDecalUnit(variantX, variantY, tile->depth, charIndex + i * 17) * PI * 2.0;
        double spread = surfaceDecalUnit(variantX, variantY, tile->depth, charIndex + i * 31) * 0.24;
        double radiusUnit = surfaceDecalUnit(variantX, variantY, tile->depth, charIndex + i * 47);
        float centerX = dest.x + dest.w * (0.5f + (float)(cos(angle) * spread));
        float centerY = dest.y + dest.h * (0.55f + (float)(sin(angle) * spread * 0.62));
        float radius = max(1.5f, cellSize * (0.055f + (float)radiusUnit * 0.045f));
        GPU_CircleFilled(target, centerX, centerY, radius, gpuByteColor(red, green, blue, alpha));
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static GPU_Rect gpuRectFromSdlRect(SDL_Rect rect) {
    GPU_Rect gpuRect = {
        (float)rect.x,
        (float)rect.y,
        (float)rect.w,
        (float)rect.h
    };
    return gpuRect;
}


static void renderGpuEffectRect(GPU_Target *target, GPU_Image *image, GPU_Rect dest) {
    GPU_Rect src = { 0, 0, 1, 1 };
    GPU_BlitRect(image, &src, target, &dest);
}


static void renderGpuVegetationSway(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (!ensureGpuVegetationEffectShader()) {
        return;
    }

    GPU_ActivateShaderProgram(vegetationEffectShaderProgram, &vegetationEffectShaderBlock);
    GPU_SetUniformf(vegetationEffectTimeLocation, nowMs / 1000.0f);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanReceiveVisualEffect(tile, x, y)
                || !screenTileIsVegetationSurface(tile, x, y)) {
                continue;
            }

            GPU_Rect rect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
            if (rect.w <= 0 || rect.h <= 0) {
                continue;
            }

            float cell[2] = {
                (float)(tile->mapX >= 0 ? tile->mapX : x),
                (float)(tile->mapY >= 0 ? tile->mapY : y)
            };
            GPU_SetUniformfv(vegetationEffectCellLocation, 2, 1, cell);
            renderGpuEffectRect(target, vegetationEffectImage, rect);
        }
    }

    GPU_ActivateShaderProgram(0, NULL);
}


static void renderGpuWaterCaustics(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    static const int dirs[4][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 }
    };

    if (!ensureGpuWaterEffectShader()) {
        return;
    }

    GPU_ActivateShaderProgram(waterEffectShaderProgram, &waterEffectShaderBlock);
    GPU_SetUniformf(waterEffectTimeLocation, nowMs / 1000.0f);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanReceiveVisualEffect(tile, x, y)
                || !screenTileIsWaterSurface(tile, x, y)) {
                continue;
            }

            GPU_Rect rect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
            if (rect.w <= 0 || rect.h <= 0) {
                continue;
            }

            float cell[2] = {
                (float)(tile->mapX >= 0 ? tile->mapX : x),
                (float)(tile->mapY >= 0 ? tile->mapY : y)
            };
            float edgeMask[4] = { 0, 0, 0, 0 };
            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                boolean neighborIsWater = false;
                if (screenCellIsDungeonMap(neighborX, neighborY)) {
                    ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                    neighborIsWater = screenTileCanReceiveVisualEffect(neighbor, neighborX, neighborY)
                        && screenTileIsWaterSurface(neighbor, neighborX, neighborY);
                }
                if (!neighborIsWater) {
                    if (dirs[i][0] < 0) edgeMask[0] = 1;
                    if (dirs[i][0] > 0) edgeMask[1] = 1;
                    if (dirs[i][1] < 0) edgeMask[2] = 1;
                    if (dirs[i][1] > 0) edgeMask[3] = 1;
                }
            }
            GPU_SetUniformfv(waterEffectCellLocation, 2, 1, cell);
            GPU_SetUniformfv(waterEffectEdgeMaskLocation, 4, 1, edgeMask);
            renderGpuEffectRect(target, waterEffectImage, rect);
        }
    }

    GPU_ActivateShaderProgram(0, NULL);
}


static void renderGpuFluidShimmer(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    static const int dirs[4][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 }
    };

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
    GPU_SetShapeBlending(true);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanReceiveVisualEffect(tile, x, y)
                || !screenTileIsFluidSurface(tile, x, y)) {
                continue;
            }

            GPU_Rect rect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
            if (rect.w <= 0 || rect.h <= 0) {
                continue;
            }

            boolean warmFluid = screenTileLooksWarmFluid(tile);
            boolean bogFluid = screenTileIsBogSurface(tile, x, y);
            boolean waterFluid = screenTileIsWaterSurface(tile, x, y);
            if (!warmFluid && !bogFluid && !waterFluid) {
                continue;
            }

            Uint8 red = warmFluid ? 255 : (bogFluid ? 76 : 34);
            Uint8 green = warmFluid ? 98 : (bogFluid ? 128 : 188);
            Uint8 blue = warmFluid ? 30 : (bogFluid ? 104 : 226);
            double phase = (sin(nowMs * 0.005 + tile->mapX * 0.83 + tile->mapY * 0.47) + 1.0) * 0.5;
            Uint8 washAlpha = waterFluid
                ? WATER_MOTION_WASH_ALPHA + (Uint8)round(phase * 5)
                : FLUID_SHIMMER_ALPHA_BASE + (Uint8)round(phase * 4);
            Uint8 waveAlpha = waterFluid
                ? WATER_MOTION_RIPPLE_ALPHA + (Uint8)round(phase * 12)
                : FLUID_SHIMMER_ALPHA_WAVE + (Uint8)round(phase * 10);

            GPU_RectangleFilled2(target, rect, gpuByteColor(red, green, blue, washAlpha));

            GPU_Rect wave = rect;
            wave.h = max(1, rect.h / (waterFluid ? 7 : 5));
            wave.y += max(0, min(rect.h - wave.h, (int)round((rect.h - wave.h) * phase)));
            GPU_RectangleFilled2(target, wave,
                gpuByteColor(min(255, red + 28), min(255, green + 28), min(255, blue + 28), waveAlpha));

            if (!waterFluid) {
                continue;
            }

            double crossPhase = (sin(nowMs * 0.0035 + tile->mapX * 0.29 - tile->mapY * 0.71) + 1.0) * 0.5;
            GPU_Rect crossWave = rect;
            crossWave.h = max(1, rect.h / 9);
            crossWave.y += max(0, min(rect.h - crossWave.h, (int)round((rect.h - crossWave.h) * crossPhase)));
            GPU_RectangleFilled2(target, crossWave, gpuByteColor(78, 210, 248, (Uint8)round(waveAlpha * 0.65)));

            double verticalPhase = (sin(nowMs * 0.004 + tile->mapX * 0.61 + tile->mapY * 0.23) + 1.0) * 0.5;
            GPU_Rect verticalWave = rect;
            verticalWave.w = max(1, rect.w / 9);
            verticalWave.x += max(0, min(rect.w - verticalWave.w, (int)round((rect.w - verticalWave.w) * verticalPhase)));
            GPU_RectangleFilled2(target, verticalWave, gpuByteColor(14, 118, 220, (Uint8)round(waveAlpha * 0.35)));

            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                boolean neighborIsWater = false;
                if (screenCellIsDungeonMap(neighborX, neighborY)) {
                    ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                    neighborIsWater = screenTileCanReceiveVisualEffect(neighbor, neighborX, neighborY)
                        && screenTileIsWaterSurface(neighbor, neighborX, neighborY);
                }
                if (neighborIsWater) {
                    continue;
                }

                GPU_Rect edge = rect;
                int bandX = max(1, rect.w / 7);
                int bandY = max(1, rect.h / 7);
                if (dirs[i][0] < 0) {
                    edge.w = bandX;
                } else if (dirs[i][0] > 0) {
                    edge.x += rect.w - bandX;
                    edge.w = bandX;
                } else if (dirs[i][1] < 0) {
                    edge.h = bandY;
                } else {
                    edge.y += rect.h - bandY;
                    edge.h = bandY;
                }

                Uint8 edgeAlpha = (Uint8)round((WATER_MOTION_EDGE_ALPHA + 10 * phase) * 0.75);
                GPU_RectangleFilled2(target, edge, gpuByteColor(104, 225, 255, edgeAlpha));
            }
        }
    }
}


static void renderGpuEmissiveGlowMap(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (target == NULL) {
        return;
    }

    GPU_ClearRGBA(target, 0, 0, 0, 0);
    GPU_SetShapeBlendMode(GPU_BLEND_ADD);
    GPU_SetShapeBlending(true);

    for (int sourceX = STAT_BAR_WIDTH + 1; sourceX < STAT_BAR_WIDTH + 1 + DCOLS; sourceX++) {
        for (int sourceY = MESSAGE_LINES; sourceY < MESSAGE_LINES + DROWS; sourceY++) {
            ScreenTile *sourceTile = &screenTiles[sourceY][sourceX];
            if (!screenTileCanReceiveVisualEffect(sourceTile, sourceX, sourceY)) {
                continue;
            }

            LightHaloSpec spec = lightHaloSpecForTile(sourceTile, sourceX, sourceY);
            if (!spec.active || spec.radius == 0) {
                continue;
            }

            GPU_Rect sourceRect = gpuScreenCellRect(sourceX, sourceY, outputWidth, outputHeight);
            if (sourceRect.w <= 0 || sourceRect.h <= 0) {
                continue;
            }

            double flicker = 1.0 + (spec.flicker / 100.0) * sin(nowMs * 0.012 + sourceX * 1.37 + sourceY * 0.91);
            float centerX = sourceRect.x + sourceRect.w * 0.5f;
            float centerY = sourceRect.y + sourceRect.h * 0.5f;
            float cellSize = max(sourceRect.w, sourceRect.h);
            float radiusPixels = cellSize * (min(spec.radius, LIGHT_HALO_MAX_RADIUS) + EMISSIVE_GLOW_RADIUS_PAD);

            for (int layer = EMISSIVE_GLOW_LAYERS; layer >= 1; layer--) {
                float layerT = layer / (float)EMISSIVE_GLOW_LAYERS;
                float radius = max(1.0f, radiusPixels * layerT);
                double layerStrength = 0.20 + (1.0 - layerT) * 0.75;
                Uint8 alpha = (Uint8)min(255, max(0, round(spec.alpha * EMISSIVE_GLOW_ALPHA_SCALE * flicker * layerStrength)));
                if (alpha == 0) {
                    continue;
                }

                GPU_CircleFilled(target, centerX, centerY, radius, gpuByteColor(spec.red, spec.green, spec.blue, alpha));
            }
        }
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static void renderGpuChasmFogLightBleed(GPU_Target *target, GPU_Rect chasmRect, int dx, int dy, short fogStatus) {
    int depth = max(3, round((dx ? chasmRect.w : chasmRect.h) * CHASM_LIGHT_BLEED_PERCENT / 100.0));
    int band = max(1, (depth + 2) / 3);

    for (int i = 0; i < 3; i++) {
        GPU_Rect edge = chasmRect;
        if (dx < 0) {
            edge.x = chasmRect.x + i * band;
            edge.w = min(band, chasmRect.x + depth - edge.x);
        } else if (dx > 0) {
            edge.x = chasmRect.x + chasmRect.w - (i + 1) * band;
            edge.w = min(band, chasmRect.x + chasmRect.w - edge.x);
        } else if (dy < 0) {
            edge.y = chasmRect.y + i * band;
            edge.h = min(band, chasmRect.y + depth - edge.y);
        } else if (dy > 0) {
            edge.y = chasmRect.y + chasmRect.h - (i + 1) * band;
            edge.h = min(band, chasmRect.y + chasmRect.h - edge.y);
        }

        if (edge.w <= 0 || edge.h <= 0) {
            continue;
        }

        GPU_RectangleFilled2(target, edge, gpuColor(2, 3, 5, chasmFogAlphaForBand(fogStatus, i)));
    }
}


static void renderGpuChasmOcclusionLightBleed(GPU_Target *target, GPU_Rect chasmRect, int dx, int dy, short fogStatus) {
    int depth = max(3, round((dx ? chasmRect.w : chasmRect.h) * CHASM_LIGHT_BLEED_PERCENT / 100.0));
    int band = max(1, (depth + 2) / 3);
    Uint8 base = lightValueForReveal(fogStatus, 0);

    for (int i = 0; i < 3; i++) {
        GPU_Rect edge = chasmRect;
        if (dx < 0) {
            edge.x = chasmRect.x + i * band;
            edge.w = min(band, chasmRect.x + depth - edge.x);
        } else if (dx > 0) {
            edge.x = chasmRect.x + chasmRect.w - (i + 1) * band;
            edge.w = min(band, chasmRect.x + chasmRect.w - edge.x);
        } else if (dy < 0) {
            edge.y = chasmRect.y + i * band;
            edge.h = min(band, chasmRect.y + depth - edge.y);
        } else if (dy > 0) {
            edge.y = chasmRect.y + chasmRect.h - (i + 1) * band;
            edge.h = min(band, chasmRect.y + chasmRect.h - edge.y);
        }

        if (edge.w <= 0 || edge.h <= 0) {
            continue;
        }

        Uint8 value = (Uint8)max(10, base - 86 - i * 42);
        GPU_RectangleFilled2(target, edge, gpuByteColor(value, value, value, 255));
    }
}


static void renderGpuChasmDepthOcclusion(GPU_Target *target, int outputWidth, int outputHeight) {
    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
    GPU_SetShapeBlending(true);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCastsChasmShadow(tile, x, y)) {
                continue;
            }

            GPU_Rect rect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
            if (rect.w <= 0 || rect.h <= 0) {
                continue;
            }

            int neighborCount = chasmInteriorNeighborCount(x, y);
            Uint8 alpha = (Uint8)min(150, CHASM_OCCLUSION_ALPHA_BASE + neighborCount * CHASM_OCCLUSION_ALPHA_STEP);
            GPU_RectangleFilled2(target, rect, gpuByteColor(0, 1, 5, alpha));
        }
    }
}


static void renderGpuChasmFloorFalloffBand(GPU_Target *target, GPU_Rect tileRect, int dx, int dy) {
    int depth = max(2, round((dx ? tileRect.w : tileRect.h) * CHASM_FLOOR_FALLOFF_PERCENT / 100.0));
    int band = max(1, (depth + 2) / 3);
    const Uint8 alpha[3] = {48, 22, 8};

    for (int i = 0; i < 3; i++) {
        GPU_Rect shadow = tileRect;
        if (dx < 0) {
            shadow.x = tileRect.x + i * band;
            shadow.w = min((float)band, tileRect.x + depth - shadow.x);
        } else if (dx > 0) {
            shadow.x = tileRect.x + tileRect.w - (i + 1) * band;
            shadow.w = min((float)band, tileRect.x + tileRect.w - shadow.x);
        } else if (dy < 0) {
            shadow.y = tileRect.y + i * band;
            shadow.h = min((float)band, tileRect.y + depth - shadow.y);
        } else if (dy > 0) {
            shadow.y = tileRect.y + tileRect.h - (i + 1) * band;
            shadow.h = min((float)band, tileRect.y + tileRect.h - shadow.y);
        }

        if (shadow.w <= 0 || shadow.h <= 0) {
            continue;
        }

        GPU_RectangleFilled2(target, shadow, gpuByteColor(0, 0, 0, alpha[i]));
    }
}


static void renderGpuChasmEdgeShadows(GPU_Target *target, int outputWidth, int outputHeight) {
    static const int dirs[4][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 }
    };

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
    GPU_SetShapeBlending(true);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCastsChasmShadow(tile, x, y)) {
                continue;
            }

            GPU_Rect tileRect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
            if (tileRect.w <= 0 || tileRect.h <= 0) {
                continue;
            }

            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                if (!screenCellIsDungeonMap(neighborX, neighborY)) {
                    continue;
                }

                ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                if (screenTileCanReceiveChasmShadow(neighbor, neighborX, neighborY)) {
                    renderGpuChasmFloorFalloffBand(
                        target,
                        gpuScreenCellRect(neighborX, neighborY, outputWidth, outputHeight),
                        -dirs[i][0],
                        -dirs[i][1]);
                }
            }
        }
    }
}


static GPU_Rect gpuWallInteriorMaskRect(GPU_Rect tileRect, int x, int y) {
    boolean revealLeft = false;
    boolean revealRight = false;
    boolean revealUp = false;
    boolean revealDown = false;
    int bleedPercent = WALL_EDGE_VISIBLE_BLEED_PERCENT;

    if (screenCellIsDungeonMap(x - 1, y)) {
        ScreenTile *neighbor = &screenTiles[y][x - 1];
        if (screenTileCanRevealFog(neighbor, x - 1, y)) {
            revealLeft = true;
            bleedPercent = max(bleedPercent, wallEdgeBleedPercentForReveal(neighbor->fogStatus));
        }
    }
    if (screenCellIsDungeonMap(x + 1, y)) {
        ScreenTile *neighbor = &screenTiles[y][x + 1];
        if (screenTileCanRevealFog(neighbor, x + 1, y)) {
            revealRight = true;
            bleedPercent = max(bleedPercent, wallEdgeBleedPercentForReveal(neighbor->fogStatus));
        }
    }
    if (screenCellIsDungeonMap(x, y - 1)) {
        ScreenTile *neighbor = &screenTiles[y - 1][x];
        if (screenTileCanRevealFog(neighbor, x, y - 1)) {
            revealUp = true;
            bleedPercent = max(bleedPercent, wallEdgeBleedPercentForReveal(neighbor->fogStatus));
        }
    }
    if (screenCellIsDungeonMap(x, y + 1)) {
        ScreenTile *neighbor = &screenTiles[y + 1][x];
        if (screenTileCanRevealFog(neighbor, x, y + 1)) {
            revealDown = true;
            bleedPercent = max(bleedPercent, wallEdgeBleedPercentForReveal(neighbor->fogStatus));
        }
    }

    float bleedX = max(1, round(tileRect.w * bleedPercent / 100.0));
    float bleedY = max(1, round(tileRect.h * bleedPercent / 100.0));
    float left = revealLeft ? bleedX : 0;
    float right = revealRight ? bleedX : 0;
    float top = revealUp ? bleedY : 0;
    float bottom = revealDown ? bleedY : 0;

    GPU_Rect maskRect = tileRect;
    maskRect.x += left;
    maskRect.y += top;
    maskRect.w -= left + right;
    maskRect.h -= top + bottom;
    return maskRect;
}


static void renderGpuWallFogMask(GPU_Target *target, GPU_Rect tileRect, int x, int y) {
    GPU_Rect maskRect = gpuWallInteriorMaskRect(tileRect, x, y);
    if (maskRect.w > 0 && maskRect.h > 0) {
        GPU_RectangleFilled2(target, maskRect, gpuByteColor(2, 3, 5, WALL_EDGE_CENTER_ALPHA));
    }
}


static void renderGpuWallInteriorLightMask(GPU_Target *target, int outputWidth, int outputHeight) {
    if (target == NULL) {
        return;
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
    GPU_SetShapeBlending(true);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileHasDungeonContext(tile)
                || screenTileDrawsUiOverlay(tile)
                || !screenTileHasDungeonVisualContent(tile)
                || !screenTileIsWall(tile, x, y)) {
                continue;
            }

            GPU_Rect maskRect = gpuWallInteriorMaskRect(gpuScreenCellRect(x, y, outputWidth, outputHeight), x, y);
            if (maskRect.w > 0 && maskRect.h > 0) {
                GPU_RectangleFilled2(target, maskRect, gpuByteColor(
                    WALL_EDGE_CENTER_LIGHT_VALUE,
                    WALL_EDGE_CENTER_LIGHT_VALUE,
                    WALL_EDGE_CENTER_LIGHT_VALUE,
                    255));
            }
        }
    }
}


static void renderGpuFogLightOverlay(GPU_Target *target, int outputWidth, int outputHeight) {
    static const int dirs[4][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 }
    };

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
    GPU_SetShapeBlending(true);

    SDL_Rect mapRect;
    mapRect.x = (STAT_BAR_WIDTH + 1) * outputWidth / COLS;
    mapRect.y = MESSAGE_LINES * outputHeight / ROWS;
    mapRect.w = ((STAT_BAR_WIDTH + 1 + DCOLS) * outputWidth / COLS) - mapRect.x;
    mapRect.h = ((MESSAGE_LINES + DROWS) * outputHeight / ROWS) - mapRect.y;

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileHasDungeonContext(tile)
                || !screenTileHasDungeonVisualContent(tile)
                || screenTileDrawsUiOverlay(tile)) {
                continue;
            }

            GPU_Rect tileRect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
            if (tileRect.w <= 0 || tileRect.h <= 0) {
                continue;
            }

            if (screenTileIsWall(tile, x, y)) {
                renderGpuWallFogMask(target, tileRect, x, y);
                continue;
            }

            Uint8 fogAlpha = fogAlphaForReveal(tile->fogStatus);
            if (fogAlpha == 0) {
                continue;
            }
            GPU_RectangleFilled2(target, tileRect, gpuColor(2, 3, 5, fogAlpha));
        }
    }

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        int tileWidth = ((x+1) * outputWidth / COLS) - (x * outputWidth / COLS);
        if (tileWidth == 0) continue;

        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            int tileHeight = ((y+1) * outputHeight / ROWS) - (y * outputHeight / ROWS);
            if (tileHeight == 0) continue;

            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanRevealFog(tile, x, y)) {
                continue;
            }

            int bleedPercent = wallEdgeBleedPercentForReveal(tile->fogStatus);
            int bleedX = max(1, round(tileWidth * bleedPercent / 100.0));
            int bleedY = max(1, round(tileHeight * bleedPercent / 100.0));
            SDL_Rect reveal;
            reveal.x = x * outputWidth / COLS - bleedX;
            reveal.y = y * outputHeight / ROWS - bleedY;
            reveal.w = tileWidth + 2 * bleedX;
            reveal.h = tileHeight + 2 * bleedY;
            clipRectTo(&reveal, mapRect);
            if (reveal.w <= 0 || reveal.h <= 0) {
                continue;
            }

            GPU_Rect revealRect = gpuRectFromSdlRect(reveal);
            Uint8 fogAlpha = fogAlphaForReveal(tile->fogStatus);
            if (fogAlpha > 0) {
                GPU_RectangleFilled2(target, revealRect, gpuColor(2, 3, 5, fogAlpha));
            }

            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                if (!screenCellIsDungeonMap(neighborX, neighborY)) {
                    continue;
                }

                ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                if (!screenTileHasDungeonContext(neighbor)
                    || screenTileDrawsUiOverlay(neighbor)
                    || neighbor->fogStatus == FOG_STATUS_UNDISCOVERED
                    || !screenTileIsChasm(neighbor, neighborX, neighborY)) {
                    continue;
                }

                GPU_Rect chasmRect = gpuScreenCellRect(neighborX, neighborY, outputWidth, outputHeight);
                renderGpuChasmFogLightBleed(target, chasmRect, -dirs[i][0], -dirs[i][1], tile->fogStatus);
            }
        }
    }
}


static Uint8 lightValueForReveal(short fogStatus, int distanceFromPlayer) {
    switch (fogStatus) {
        case FOG_STATUS_VISIBLE: {
            int falloff = max(0, distanceFromPlayer - 1) * 10;
            return (Uint8)max(AMBIENT_VISIBLE_LIGHT_MIN, AMBIENT_VISIBLE_LIGHT_MAX - falloff);
        }
        case FOG_STATUS_REMEMBERED:
            return 76;
        case FOG_STATUS_MAGIC_MAPPED:
            return 66;
        default:
            return 22;
    }
}


static boolean findGpuPlayerScreenCell(int *playerX, int *playerY) {
    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (tile->mapX == player.loc.x
                && tile->mapY == player.loc.y
                && screenTileHasDungeonContext(tile)) {
                *playerX = x;
                *playerY = y;
                return true;
            }
        }
    }

    return false;
}


static void renderGpuLightRect(GPU_Target *target, GPU_Rect rect, Uint8 value) {
    if (rect.w <= 0 || rect.h <= 0) {
        return;
    }
    GPU_RectangleFilled2(target, rect, gpuByteColor(value, value, value, 255));
}


static boolean gpuFlashlightCellBlocksLight(int x, int y) {
    if (!screenCellIsDungeonMap(x, y)) {
        return true;
    }

    ScreenTile *tile = &screenTiles[y][x];
    if (!screenTileHasDungeonContext(tile) || screenTileDrawsUiOverlay(tile)) {
        return true;
    }

    return screenTileTerrainBlocksFlashlight(tile)
        || screenTileIsWall(tile, x, y)
        || screenTileIsChasm(tile, x, y);
}


static boolean gpuFlashlightHasLineOfSight(int playerX, int playerY, int targetX, int targetY) {
    int steps = max(abs(targetX - playerX), abs(targetY - playerY)) * 3;
    if (steps <= 3) {
        return true;
    }

    int lastX = playerX;
    int lastY = playerY;
    for (int step = 1; step < steps; step++) {
        int x = playerX + round((targetX - playerX) * (step / (double)steps));
        int y = playerY + round((targetY - playerY) * (step / (double)steps));
        if ((x == lastX && y == lastY)
            || (x == playerX && y == playerY)
            || (x == targetX && y == targetY)) {
            continue;
        }
        lastX = x;
        lastY = y;

        if (gpuFlashlightCellBlocksLight(x, y)) {
            return false;
        }
    }

    return true;
}


static boolean gpuFlashlightOffsetInBounds(int dx, int dy) {
    return dx >= -FLASHLIGHT_RANGE_CELLS
        && dx <= FLASHLIGHT_RANGE_CELLS
        && dy >= -FLASHLIGHT_RANGE_CELLS
        && dy <= FLASHLIGHT_RANGE_CELLS;
}


static int gpuFlashlightReachableIndex(int dx, int dy) {
    return (dy + FLASHLIGHT_RANGE_CELLS) * FLASHLIGHT_GRID_DIAMETER + (dx + FLASHLIGHT_RANGE_CELLS);
}


static boolean gpuFlashlightCellIsReachable(const boolean *reachableCells, int dx, int dy) {
    if (!gpuFlashlightOffsetInBounds(dx, dy)) {
        return false;
    }

    return reachableCells[gpuFlashlightReachableIndex(dx, dy)];
}


static boolean gpuFlashlightConeContainsCell(int dx, int dy, double directionX, double directionY, double *projectionOut, double *perpendicularOut, double *coneHalfWidthOut) {
    double projection = dx * directionX + dy * directionY;
    if (projection <= 0.0 || projection > FLASHLIGHT_RANGE_CELLS) {
        return false;
    }

    double distanceSquared = dx * dx + dy * dy;
    double perpendicularSquared = max(0.0, distanceSquared - projection * projection);
    double perpendicular = sqrt(perpendicularSquared);
    double coneHalfWidth = 0.30 + projection * FLASHLIGHT_WIDTH_PERCENT / 100.0;
    if (perpendicular > coneHalfWidth) {
        return false;
    }

    if (projectionOut != NULL) {
        *projectionOut = projection;
    }
    if (perpendicularOut != NULL) {
        *perpendicularOut = perpendicular;
    }
    if (coneHalfWidthOut != NULL) {
        *coneHalfWidthOut = coneHalfWidth;
    }
    return true;
}


static void computeGpuFlashlightReachableCells(boolean *reachableCells, int playerX, int playerY, double directionX, double directionY) {
    static const int dirs[8][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 },
        { -1, -1 },
        { -1, 1 },
        { 1, -1 },
        { 1, 1 }
    };
    int queueDx[FLASHLIGHT_GRID_DIAMETER * FLASHLIGHT_GRID_DIAMETER];
    int queueDy[FLASHLIGHT_GRID_DIAMETER * FLASHLIGHT_GRID_DIAMETER];
    int head = 0;
    int tail = 0;

    for (int i = 0; i < FLASHLIGHT_GRID_DIAMETER * FLASHLIGHT_GRID_DIAMETER; i++) {
        reachableCells[i] = false;
    }

    reachableCells[gpuFlashlightReachableIndex(0, 0)] = true;
    queueDx[tail] = 0;
    queueDy[tail] = 0;
    tail++;

    while (head < tail) {
        int dx = queueDx[head];
        int dy = queueDy[head];
        head++;

        for (int i = 0; i < 8; i++) {
            int nextDx = dx + dirs[i][0];
            int nextDy = dy + dirs[i][1];
            if (!gpuFlashlightOffsetInBounds(nextDx, nextDy)
                || gpuFlashlightCellIsReachable(reachableCells, nextDx, nextDy)
                || !gpuFlashlightConeContainsCell(nextDx, nextDy, directionX, directionY, NULL, NULL, NULL)) {
                continue;
            }

            int x = playerX + nextDx;
            int y = playerY + nextDy;
            if (gpuFlashlightCellBlocksLight(x, y)
                || !gpuFlashlightHasLineOfSight(playerX, playerY, x, y)) {
                continue;
            }

            reachableCells[gpuFlashlightReachableIndex(nextDx, nextDy)] = true;
            queueDx[tail] = nextDx;
            queueDy[tail] = nextDy;
            tail++;
        }
    }
}


static Uint8 gpuFlashlightValueForCell(double projection, double perpendicular, double coneHalfWidth) {
    double distanceFade = projection / FLASHLIGHT_RANGE_CELLS;
    double edgeRatio = coneHalfWidth <= 0.0 ? 1.0 : min(1.0, perpendicular / coneHalfWidth);
    double innerCore = FLASHLIGHT_INNER_CORE_PERCENT / 100.0;
    double softEdge = max(0.01, FLASHLIGHT_SOFT_EDGE_PERCENT / 100.0);
    double edgeFade = max(0.0, min(1.0, (edgeRatio - innerCore) / softEdge));
    int value = round(FLASHLIGHT_MAX_VALUE
        * (1.0 - distanceFade * FLASHLIGHT_DISTANCE_FADE_PERCENT / 100.0)
        * (1.0 - edgeFade * FLASHLIGHT_EDGE_FADE_PERCENT / 100.0));
    return (Uint8)max(FLASHLIGHT_MIN_VALUE, min(FLASHLIGHT_MAX_VALUE, value));
}


static Uint8 gpuFlashlightGlowAlpha(double strength, double pulse) {
    strength = max(0.0, min(1.0, strength));
    int alpha = round((FLASHLIGHT_GLOW_MIN_ALPHA
        + (FLASHLIGHT_GLOW_MAX_ALPHA - FLASHLIGHT_GLOW_MIN_ALPHA) * strength) * pulse);
    return (Uint8)max(FLASHLIGHT_GLOW_MIN_ALPHA, min(FLASHLIGHT_GLOW_MAX_ALPHA, alpha));
}


static double gpuFlashlightGlowPulse(Uint32 nowMs) {
    return 1.0 + FLASHLIGHT_GLOW_PULSE_DEPTH * sin(nowMs * FLASHLIGHT_GLOW_PULSE_SPEED);
}


static void renderGpuFlashlightPlayerHalo(
    GPU_Target *target,
    GPU_Rect rect,
    double pulse)
{
    Uint8 alpha = (Uint8)max(FLASHLIGHT_GLOW_MIN_ALPHA, min(FLASHLIGHT_PLAYER_HALO_ALPHA, round(FLASHLIGHT_PLAYER_HALO_ALPHA * pulse)));
    GPU_EllipseFilled(
        target,
        rect.x + rect.w * 0.5f,
        rect.y + rect.h * 0.5f,
        rect.w * 0.78f,
        rect.h * 0.66f,
        0.0f,
        gpuByteColor(198, 224, 255, alpha));
}


static int gpuFlashlightCenterlineReach(int playerX, int playerY, double directionX, double directionY, boolean *reachableCells) {
    int reach = 0;

    for (int sample = 1; sample <= FLASHLIGHT_RANGE_CELLS; sample++) {
        int dx = (int)round(directionX * sample);
        int dy = (int)round(directionY * sample);
        if ((dx == 0 && dy == 0) || !gpuFlashlightCellIsReachable(reachableCells, dx, dy)) {
            break;
        }

        int x = playerX + dx;
        int y = playerY + dy;
        if (!screenCellIsDungeonMap(x, y)) {
            break;
        }

        ScreenTile *tile = &screenTiles[y][x];
        if (!screenTileCanReceiveFlashlight(tile, x, y)) {
            break;
        }

        reach = sample;
    }

    return reach;
}


static void renderGpuFlashlightConeGlow(
    GPU_Target *target,
    GPU_Rect playerRect,
    double directionX,
    double directionY,
    int reach,
    double pulse)
{
    if (reach <= 0) {
        return;
    }

    float centerX = playerRect.x + playerRect.w * 0.5f;
    float centerY = playerRect.y + playerRect.h * 0.5f;
    float dirX = (float)(directionX * playerRect.w);
    float dirY = (float)(directionY * playerRect.h);
    float dirLength = sqrtf(dirX * dirX + dirY * dirY);
    if (dirLength <= 0.0f) {
        return;
    }

    dirX /= dirLength;
    dirY /= dirLength;
    float perpendicularX = -dirY;
    float perpendicularY = dirX;
    float cellSize = (playerRect.w + playerRect.h) * 0.5f;
    float nearHalfWidth = cellSize * 0.08f;
    float farHalfWidth = cellSize * (0.62f + reach * 0.13f);
    float nearX = centerX;
    float nearY = centerY;
    float farX = centerX + dirX * cellSize * (reach + 0.45f);
    float farY = centerY + dirY * cellSize * (reach + 0.45f);
    float vertices[8] = {
        nearX + perpendicularX * nearHalfWidth,
        nearY + perpendicularY * nearHalfWidth,
        farX + perpendicularX * farHalfWidth,
        farY + perpendicularY * farHalfWidth,
        farX - perpendicularX * farHalfWidth,
        farY - perpendicularY * farHalfWidth,
        nearX - perpendicularX * nearHalfWidth,
        nearY - perpendicularY * nearHalfWidth,
    };

    double reachStrength = min(1.0, max(0.0, reach / (double)FLASHLIGHT_RANGE_CELLS));
    Uint8 alpha = gpuFlashlightGlowAlpha(0.38 + reachStrength * 0.24, pulse);
    GPU_PolygonFilled(target, 4, vertices, gpuByteColor(190, 218, 255, alpha));
}


static void renderGpuFlashlightSourceLight(
    GPU_Target *target,
    GPU_Rect playerRect,
    double directionX,
    double directionY)
{
    float centerX = playerRect.x + playerRect.w * 0.5f;
    float centerY = playerRect.y + playerRect.h * 0.5f;
    float dirX = (float)(directionX * playerRect.w);
    float dirY = (float)(directionY * playerRect.h);
    float dirLength = sqrtf(dirX * dirX + dirY * dirY);
    if (dirLength <= 0.0f) {
        return;
    }

    dirX /= dirLength;
    dirY /= dirLength;
    float cellSize = (playerRect.w + playerRect.h) * 0.5f;
    float angle = (float)(atan2(directionY, directionX) * 180.0 / PI);

    GPU_CircleFilled(
        target,
        centerX,
        centerY,
        cellSize * 0.36f,
        gpuByteColor(FLASHLIGHT_SOURCE_HALO_VALUE, FLASHLIGHT_SOURCE_HALO_VALUE, FLASHLIGHT_SOURCE_HALO_VALUE, 255));
    GPU_CircleFilled(
        target,
        centerX,
        centerY,
        cellSize * 0.15f,
        gpuByteColor(FLASHLIGHT_SOURCE_CORE_VALUE, FLASHLIGHT_SOURCE_CORE_VALUE, FLASHLIGHT_SOURCE_CORE_VALUE, 255));
    GPU_EllipseFilled(
        target,
        centerX + dirX * cellSize * 0.54f,
        centerY + dirY * cellSize * 0.54f,
        cellSize * 0.64f,
        cellSize * 0.24f,
        angle,
        gpuByteColor(FLASHLIGHT_SOURCE_LOBE_VALUE, FLASHLIGHT_SOURCE_LOBE_VALUE, FLASHLIGHT_SOURCE_LOBE_VALUE, 255));
}


static void renderGpuPlayerFlashlightCone(
    GPU_Target *target,
    int outputWidth,
    int outputHeight,
    boolean hasPlayer,
    int playerX,
    int playerY)
{
    if (!hasPlayer || (gpuFlashlightDx == 0 && gpuFlashlightDy == 0)) {
        return;
    }

    double directionLength = sqrt(gpuFlashlightDx * gpuFlashlightDx + gpuFlashlightDy * gpuFlashlightDy);
    if (directionLength <= 0.0) {
        return;
    }

    double directionX = gpuFlashlightDx / directionLength;
    double directionY = gpuFlashlightDy / directionLength;
    boolean reachableCells[FLASHLIGHT_GRID_DIAMETER * FLASHLIGHT_GRID_DIAMETER];
    computeGpuFlashlightReachableCells(reachableCells, playerX, playerY, directionX, directionY);

    GPU_SetShapeBlendMode(GPU_BLEND_ADD);
    GPU_SetShapeBlending(true);
    renderGpuFlashlightSourceLight(target, gpuScreenCellRect(playerX, playerY, outputWidth, outputHeight), directionX, directionY);

    for (int dx = -FLASHLIGHT_RANGE_CELLS; dx <= FLASHLIGHT_RANGE_CELLS; dx++) {
        for (int dy = -FLASHLIGHT_RANGE_CELLS; dy <= FLASHLIGHT_RANGE_CELLS; dy++) {
            if (dx == 0 && dy == 0) {
                continue;
            }

            int x = playerX + dx;
            int y = playerY + dy;
            if (!screenCellIsDungeonMap(x, y)) {
                continue;
            }

            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanReceiveFlashlight(tile, x, y)) {
                continue;
            }

            if (!gpuFlashlightCellIsReachable(reachableCells, dx, dy)) {
                continue;
            }

            double projection;
            double perpendicular;
            double coneHalfWidth;
            if (!gpuFlashlightConeContainsCell(dx, dy, directionX, directionY, &projection, &perpendicular, &coneHalfWidth)) {
                continue;
            }

            GPU_Rect rect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
            renderGpuLightRect(target, rect, gpuFlashlightValueForCell(projection, perpendicular, coneHalfWidth));
        }
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static void renderGpuPlayerFlashlightGlow(
    GPU_Target *target,
    int outputWidth,
    int outputHeight,
    boolean hasPlayer,
    int playerX,
    int playerY,
    Uint32 nowMs)
{
    if (!hasPlayer || target == NULL || (gpuFlashlightDx == 0 && gpuFlashlightDy == 0)) {
        return;
    }

    double directionLength = sqrt(gpuFlashlightDx * gpuFlashlightDx + gpuFlashlightDy * gpuFlashlightDy);
    if (directionLength <= 0.0) {
        return;
    }

    double directionX = gpuFlashlightDx / directionLength;
    double directionY = gpuFlashlightDy / directionLength;
    boolean reachableCells[FLASHLIGHT_GRID_DIAMETER * FLASHLIGHT_GRID_DIAMETER];
    computeGpuFlashlightReachableCells(reachableCells, playerX, playerY, directionX, directionY);

    GPU_SetShapeBlendMode(GPU_BLEND_ADD);
    GPU_SetShapeBlending(true);

    double pulse = gpuFlashlightGlowPulse(nowMs);
    GPU_Rect playerRect = gpuScreenCellRect(playerX, playerY, outputWidth, outputHeight);
    renderGpuFlashlightPlayerHalo(target, playerRect, pulse);
    renderGpuFlashlightConeGlow(
        target,
        playerRect,
        directionX,
        directionY,
        gpuFlashlightCenterlineReach(playerX, playerY, directionX, directionY, reachableCells),
        pulse);

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static GPU_Rect clipGpuRectTo(GPU_Rect rect, GPU_Rect clip) {
    float right = min(rect.x + rect.w, clip.x + clip.w);
    float bottom = min(rect.y + rect.h, clip.y + clip.h);
    rect.x = max(rect.x, clip.x);
    rect.y = max(rect.y, clip.y);
    rect.w = max(0.0f, right - rect.x);
    rect.h = max(0.0f, bottom - rect.y);
    return rect;
}


static GPU_Rect gamePortExpandedEraseRect(int x, int y, int outputWidth, int outputHeight, GPU_Rect mapRect) {
    GPU_Rect cellRect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
    float bleedX = max(1.0f, round(cellRect.w * GAMEPORT_LIGHT_EXPANSION_PERCENT / 100.0f));
    float bleedY = max(1.0f, round(cellRect.h * GAMEPORT_LIGHT_EXPANSION_PERCENT / 100.0f));

    GPU_Rect reveal = {
        cellRect.x - bleedX,
        cellRect.y - bleedY,
        cellRect.w + 2.0f * bleedX,
        cellRect.h + 2.0f * bleedY
    };
    return clipGpuRectTo(reveal, mapRect);
}


static double gamePortHeroLightForCell(int distanceFromPlayer) {
    if (distanceFromPlayer > GAMEPORT_VISUAL_RADIUS_CELLS) {
        return 0.0;
    }

    double radiusRatio = distanceFromPlayer / GAMEPORT_HERO_LIGHT_RADIUS;
    return max(0.0, min(1.0, 1.0 - radiusRatio * radiusRatio));
}


static double gamePortRememberedLightForCell(short fogStatus) {
    switch (fogStatus) {
        case FOG_STATUS_VISIBLE:
            return 0.24;
        case FOG_STATUS_MAGIC_MAPPED:
            return 0.18;
        case FOG_STATUS_REMEMBERED:
            return 0.14;
        default:
            return 0.0;
    }
}


static double gamePortTorchLightAt(int x, int y, Uint32 nowMs) {
    double strongest = 0.0;

    for (int sourceX = STAT_BAR_WIDTH + 1; sourceX < STAT_BAR_WIDTH + 1 + DCOLS; sourceX++) {
        for (int sourceY = MESSAGE_LINES; sourceY < MESSAGE_LINES + DROWS; sourceY++) {
            ScreenTile *sourceTile = &screenTiles[sourceY][sourceX];
            if (!screenTileHasDungeonContext(sourceTile)
                || screenTileDrawsUiOverlay(sourceTile)
                || sourceTile->fogStatus == FOG_STATUS_UNDISCOVERED) {
                continue;
            }

            LightHaloSpec spec = lightHaloSpecForTile(sourceTile, sourceX, sourceY);
            if (!spec.active || spec.radius == 0) {
                continue;
            }

            int distance = max(abs(sourceX - x), abs(sourceY - y));
            if (distance > GAMEPORT_TORCH_LIGHT_RADIUS) {
                continue;
            }

            double falloff = 1.0 - distance / GAMEPORT_TORCH_LIGHT_RADIUS;
            double flicker = 0.88 + (spec.flicker / 100.0) * 0.35 * sin(nowMs * 0.004 + sourceX * 1.37 + sourceY * 0.91);
            strongest = max(strongest, falloff * max(0.45, flicker));
        }
    }

    return min(1.0, strongest);
}


static Uint8 gamePortFogEraseValue(
    const ScreenTile *tile,
    int x,
    int y,
    boolean hasPlayer,
    int playerX,
    int playerY,
    Uint32 nowMs)
{
    if (tile->fogStatus == FOG_STATUS_UNDISCOVERED) {
        return 0;
    }

    int distance = hasPlayer ? max(abs(x - playerX), abs(y - playerY)) : GAMEPORT_VISUAL_RADIUS_CELLS + 1;
    double heroLight = gamePortHeroLightForCell(distance);
    double torchLight = gamePortTorchLightAt(x, y, nowMs);
    double rememberedLight = gamePortRememberedLightForCell(tile->fogStatus);
    double light = max(rememberedLight, max(heroLight, torchLight));

    return (Uint8)max(0, min(255, round(light * 255.0)));
}


static void renderGpuGamePortLightMap(GPU_Target *target, int outputWidth, int outputHeight) {
    int playerX = 0;
    int playerY = 0;
    boolean hasPlayer = findGpuPlayerScreenCell(&playerX, &playerY);
    Uint32 nowMs = SDL_GetTicks();

    GPU_Rect mapRect = gpuMapClipRect(outputWidth, outputHeight);

    GPU_ClearRGBA(target, 255, 255, 255, 255);
    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
    GPU_SetShapeBlending(true);
    renderGpuLightRect(target, mapRect, GAMEPORT_MAP_DARK_VALUE);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileHasDungeonContext(tile)
                || screenTileDrawsUiOverlay(tile)
                || !screenCellIsDungeonMap(x, y)
                || tile->fogStatus == FOG_STATUS_UNDISCOVERED
                || screenTileIsWall(tile, x, y)
                || screenTileIsChasm(tile, x, y)
                || !screenTileHasDungeonVisualContent(tile)) {
                continue;
            }

            Uint8 value = gamePortFogEraseValue(tile, x, y, hasPlayer, playerX, playerY, nowMs);
            if (value == 0) {
                continue;
            }

            GPU_Rect reveal = gamePortExpandedEraseRect(x, y, outputWidth, outputHeight, mapRect);
            renderGpuLightRect(target, reveal, value);
        }
    }
}


static boolean gamePortTileUsesStairHalo(const ScreenTile *tile, int x, int y) {
    short visualIndex = screenTileVariantVisualCharIndex(tile, x, y);
    short terrainIndex = screenTileVariantTerrainCharIndex(tile, x, y);
    return visualIndex == G_UP_STAIRS_TILE_INDEX
        || visualIndex == G_DOWN_STAIRS_TILE_INDEX
        || terrainIndex == G_UP_STAIRS_TILE_INDEX
        || terrainIndex == G_DOWN_STAIRS_TILE_INDEX;
}


static void renderGpuGamePortSoftHalo(
    GPU_Target *target,
    float centerX,
    float centerY,
    float cellSize,
    double radiusCells,
    Uint8 red,
    Uint8 green,
    Uint8 blue,
    Uint8 alpha)
{
    for (int layer = GAMEPORT_SOFT_HALO_LAYERS; layer >= 1; layer--) {
        float layerT = layer / (float)GAMEPORT_SOFT_HALO_LAYERS;
        float radius = max(1.0f, (float)(cellSize * radiusCells * layerT));
        double layerStrength = 0.18 + (1.0 - layerT) * 0.72;
        Uint8 layerAlpha = (Uint8)max(0, min(255, round(alpha * layerStrength)));
        if (layerAlpha == 0) {
            continue;
        }

        GPU_CircleFilled(target, centerX, centerY, radius, gpuByteColor(red, green, blue, layerAlpha));
    }
}


static void renderGpuGamePortSoftHalos(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (target == NULL) {
        return;
    }

    GPU_SetShapeBlendMode(GPU_BLEND_ADD);
    GPU_SetShapeBlending(true);

    int playerX = 0;
    int playerY = 0;
    if (findGpuPlayerScreenCell(&playerX, &playerY)) {
        GPU_Rect playerRect = gpuScreenCellRect(playerX, playerY, outputWidth, outputHeight);
        float cellSize = max(playerRect.w, playerRect.h);
        double pulse = 0.95 + 0.05 * sin(nowMs * 0.0018);
        renderGpuGamePortSoftHalo(
            target,
            playerRect.x + playerRect.w * 0.5f,
            playerRect.y + playerRect.h * 0.5f,
            cellSize,
            GAMEPORT_PLAYER_HALO_RADIUS,
            174,
            210,
            224,
            (Uint8)round(52 * pulse));
    }

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanReceiveVisualEffect(tile, x, y)) {
                continue;
            }

            LightHaloSpec spec = lightHaloSpecForTile(tile, x, y);
            if (!spec.active || spec.radius == 0) {
                continue;
            }

            GPU_Rect rect = gpuScreenCellRect(x, y, outputWidth, outputHeight);
            float cellSize = max(rect.w, rect.h);
            double flicker = 0.92 + (spec.flicker / 100.0) * 0.24 * sin(nowMs * 0.006 + x * 1.37 + y * 0.91);
            double radius = gamePortTileUsesStairHalo(tile, x, y)
                ? GAMEPORT_STAIR_HALO_RADIUS
                : GAMEPORT_TORCH_HALO_RADIUS;
            renderGpuGamePortSoftHalo(
                target,
                rect.x + rect.w * 0.5f,
                rect.y + rect.h * 0.5f,
                cellSize,
                radius,
                spec.red,
                spec.green,
                spec.blue,
                (Uint8)min(160, round(spec.alpha * 1.85 * flicker)));
        }
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static void renderGpuOcclusionLightMap(GPU_Target *target, int outputWidth, int outputHeight) {
#if GAMEPORT_LIGHTING_PARITY
    renderGpuGamePortLightMap(target, outputWidth, outputHeight);
#else
    static const int dirs[4][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 }
    };

    int playerX = 0;
    int playerY = 0;
    boolean hasPlayer = findGpuPlayerScreenCell(&playerX, &playerY);

    SDL_Rect mapRect;
    mapRect.x = (STAT_BAR_WIDTH + 1) * outputWidth / COLS;
    mapRect.y = MESSAGE_LINES * outputHeight / ROWS;
    mapRect.w = ((STAT_BAR_WIDTH + 1 + DCOLS) * outputWidth / COLS) - mapRect.x;
    mapRect.h = ((MESSAGE_LINES + DROWS) * outputHeight / ROWS) - mapRect.y;

    GPU_ClearRGBA(target, 255, 255, 255, 255);
    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
    GPU_SetShapeBlending(true);
    renderGpuLightRect(target, gpuRectFromSdlRect(mapRect), OCCLUSION_DUNGEON_BASE_LIGHT);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (screenTileHasDungeonContext(tile)
                && !screenTileDrawsUiOverlay(tile)
                && (tile->terrainCharIndex >= 256 || tile->fogStatus != FOG_STATUS_VISIBLE)) {
                continue;
            }

            renderGpuLightRect(target, gpuScreenCellRect(x, y, outputWidth, outputHeight), 255);
        }
    }

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        int tileWidth = ((x+1) * outputWidth / COLS) - (x * outputWidth / COLS);
        if (tileWidth == 0) continue;

        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            int tileHeight = ((y+1) * outputHeight / ROWS) - (y * outputHeight / ROWS);
            if (tileHeight == 0) continue;

            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanRevealFog(tile, x, y)) {
                continue;
            }

            int distance = hasPlayer ? max(abs(x - playerX), abs(y - playerY)) : 0;
            Uint8 value = lightValueForReveal(tile->fogStatus, distance);
            int bleedPercent = wallEdgeBleedPercentForReveal(tile->fogStatus) + 6;
            int bleedX = max(1, round(tileWidth * bleedPercent / 100.0));
            int bleedY = max(1, round(tileHeight * bleedPercent / 100.0));
            SDL_Rect reveal;
            reveal.x = x * outputWidth / COLS - bleedX;
            reveal.y = y * outputHeight / ROWS - bleedY;
            reveal.w = tileWidth + 2 * bleedX;
            reveal.h = tileHeight + 2 * bleedY;
            clipRectTo(&reveal, mapRect);

            Uint8 edgeValue = (Uint8)max(OCCLUSION_EDGE_LIGHT_MIN, value - 58);
            renderGpuLightRect(target, gpuRectFromSdlRect(reveal), edgeValue);
            renderGpuLightRect(target, gpuScreenCellRect(x, y, outputWidth, outputHeight), value);

            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                if (!screenCellIsDungeonMap(neighborX, neighborY)) {
                    continue;
                }

                ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                if (!screenTileHasDungeonContext(neighbor)
                    || screenTileDrawsUiOverlay(neighbor)
                    || neighbor->fogStatus == FOG_STATUS_UNDISCOVERED
                    || !screenTileIsChasm(neighbor, neighborX, neighborY)) {
                    continue;
                }

                GPU_Rect chasmRect = gpuScreenCellRect(neighborX, neighborY, outputWidth, outputHeight);
                renderGpuChasmOcclusionLightBleed(target, chasmRect, -dirs[i][0], -dirs[i][1], tile->fogStatus);
            }
        }
    }

    renderGpuPlayerFlashlightCone(target, outputWidth, outputHeight, hasPlayer, playerX, playerY);
#endif
}


static void renderGpuLightBlurPass(GPU_Image *sourceImage, GPU_Target *target, float offsetX, float offsetY, int outputWidth, int outputHeight, Uint8 clearRed, Uint8 clearGreen, Uint8 clearBlue, Uint8 clearAlpha) {
    GPU_Rect dest = { 0, 0, (float)outputWidth, (float)outputHeight };
    float texelOffset[2] = { offsetX, offsetY };

    if (!lightBlurShaderReady || sourceImage == NULL || target == NULL) {
        return;
    }

    GPU_ClearRGBA(target, clearRed, clearGreen, clearBlue, clearAlpha);
    GPU_ActivateShaderProgram(lightBlurShaderProgram, &lightBlurShaderBlock);
    GPU_SetUniformfv(lightBlurTexelOffsetLocation, 2, 1, texelOffset);
    GPU_BlitRect(sourceImage, NULL, target, &dest);
    GPU_ActivateShaderProgram(0, NULL);
}


static float gpuFogBlurRadiusPixels(int outputExtent, int cellCount) {
    if (outputExtent <= 0 || cellCount <= 0) {
        return 1.0f;
    }

    return max(2, round((outputExtent / (float)cellCount) * FOG_BLUR_CELL_RADIUS_PERCENT / 100.0f));
}


static void maskGpuBlurredUiMargins(GPU_Target *target, int outputWidth, int outputHeight, Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
    if (target == NULL || outputWidth <= 0 || outputHeight <= 0) {
        return;
    }

    GPU_Rect mapRect = gpuMapClipRect(outputWidth, outputHeight);
    GPU_SetShapeBlendMode(GPU_BLEND_SET);
    GPU_SetShapeBlending(true);

    GPU_Rect top = { 0, 0, (float)outputWidth, mapRect.y };
    GPU_Rect left = { 0, mapRect.y, mapRect.x, mapRect.h };
    GPU_Rect right = {
        mapRect.x + mapRect.w,
        mapRect.y,
        max(0.0f, outputWidth - (mapRect.x + mapRect.w)),
        mapRect.h
    };
    GPU_Rect bottom = {
        0,
        mapRect.y + mapRect.h,
        (float)outputWidth,
        max(0.0f, outputHeight - (mapRect.y + mapRect.h))
    };

    SDL_Color color = gpuByteColor(red, green, blue, alpha);
    if (top.w > 0 && top.h > 0) {
        GPU_RectangleFilled2(target, top, color);
    }
    if (left.w > 0 && left.h > 0) {
        GPU_RectangleFilled2(target, left, color);
    }
    if (right.w > 0 && right.h > 0) {
        GPU_RectangleFilled2(target, right, color);
    }
    if (bottom.w > 0 && bottom.h > 0) {
        GPU_RectangleFilled2(target, bottom, color);
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static GPU_Image *renderGpuBlurredLightMap(int outputWidth, int outputHeight) {
    if (!lightBlurShaderReady
        || lightImage == NULL
        || lightBlurImageA == NULL
        || lightBlurImageB == NULL
        || lightBlurImageA->target == NULL
        || lightBlurImageB->target == NULL) {
        return lightImage;
    }

    float blurRadiusX = gpuFogBlurRadiusPixels(outputWidth, COLS);
    float blurRadiusY = gpuFogBlurRadiusPixels(outputHeight, ROWS);
    renderGpuLightBlurPass(lightImage, lightBlurImageA->target, blurRadiusX / outputWidth, 0.0f, outputWidth, outputHeight, 8, 8, 8, 255);
    renderGpuLightBlurPass(lightBlurImageA, lightBlurImageB->target, 0.0f, blurRadiusY / outputHeight, outputWidth, outputHeight, 8, 8, 8, 255);
    maskGpuBlurredUiMargins(lightBlurImageB->target, outputWidth, outputHeight, 255, 255, 255, 255);
    return lightBlurImageB;
}


static GPU_Image *renderGpuBlurredGlowMap(int outputWidth, int outputHeight) {
    if (!lightBlurShaderReady
        || glowImage == NULL
        || glowBlurImageA == NULL
        || glowBlurImageB == NULL
        || glowBlurImageA->target == NULL
        || glowBlurImageB->target == NULL) {
        return glowImage;
    }

    float blurRadiusX = gpuFogBlurRadiusPixels(outputWidth, COLS);
    float blurRadiusY = gpuFogBlurRadiusPixels(outputHeight, ROWS);
    renderGpuLightBlurPass(glowImage, glowBlurImageA->target, blurRadiusX / outputWidth, 0.0f, outputWidth, outputHeight, 0, 0, 0, 0);
    renderGpuLightBlurPass(glowBlurImageA, glowBlurImageB->target, 0.0f, blurRadiusY / outputHeight, outputWidth, outputHeight, 0, 0, 0, 0);
    maskGpuBlurredUiMargins(glowBlurImageB->target, outputWidth, outputHeight, 0, 0, 0, 0);
    return glowBlurImageB;
}


static void renderGpuAmbientParticles(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (target == NULL || GpuTextures[0] == NULL || !ensureGpuAmbientParticleShader()) {
        return;
    }

    GPU_SetShapeBlendMode(GPU_BLEND_ADD);
    GPU_SetShapeBlending(true);

    for (int i = 0; i < AMBIENT_PARTICLE_MAX; i++) {
        AmbientParticle *particle = &ambientParticles[i];
        if (!particle->active) {
            continue;
        }

        double alpha = ambientParticleAlpha(particle, nowMs);
        if (alpha <= 0) {
            continue;
        }

        double elapsed = (double)(nowMs - particle->birthMs);
        double progress = particle->durationMs == 0 ? 1.0 : min(1.0, max(0.0, elapsed / particle->durationMs));
        double tileX = particle->x + particle->vx * elapsed;
        double tileY = particle->y + particle->vy * elapsed;
        int cellX = (int)floor(tileX);
        int cellY = (int)floor(tileY);
        if (cellX < 0 || cellX >= COLS || cellY < 0 || cellY >= ROWS
            || !ambientTileCanHostParticle(&screenTiles[cellY][cellX], cellX, cellY)) {
            continue;
        }

        double screenX = tileX * outputWidth / COLS;
        double screenY = tileY * outputHeight / ROWS;
        int cellWidth = max(1, outputWidth / COLS);
        int cellHeight = max(1, outputHeight / ROWS);
        int size = max(AMBIENT_GPU_PARTICLE_MIN_SIZE, round(min(cellWidth, cellHeight) * AMBIENT_GPU_PARTICLE_SIZE_SCALE));
        Uint8 red = max(particle->red, 110);
        Uint8 green = max(particle->green, 105);
        Uint8 blue = max(particle->blue, 130);
        Uint8 alphaByte = (Uint8)max(0, min(255, round(alpha * 255)));

        GPU_Rect dest;
        dest.w = (float)size;
        dest.h = (float)size;
        dest.x = (float)round(screenX - size * 0.50);
        dest.y = (float)round(screenY - size * 0.50);

        GPU_SetRGBA(GpuTextures[0], red, green, blue, alphaByte);
        GPU_ActivateShaderProgram(ambientParticleShaderProgram, &ambientParticleShaderBlock);
        GPU_SetUniformf(ambientParticleProgressLocation, (float)progress);
        renderGpuTileIndex(target, GpuTextures[0], particle->glyph, dest, 0);
        GPU_ActivateShaderProgram(0, NULL);
    }

    GPU_SetRGBA(GpuTextures[0], 255, 255, 255, 255);
    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static double deathParticleAlpha(const DeathParticle *particle, Uint32 nowMs) {
    double elapsed = (double)(nowMs - particle->birthMs);
    if (elapsed < 0 || elapsed >= particle->durationMs) {
        return 0;
    }

    double progress = elapsed / particle->durationMs;
    double fadeIn = min(1, elapsed / 45.0);
    double fadeOut = 1.0 - progress;
    return max(0, min(1, fadeIn * fadeOut * fadeOut));
}


static boolean gpuMapPointToScreen(double mapX, double mapY,
                                   int outputWidth, int outputHeight,
                                   float *screenX, float *screenY,
                                   float *cellSize) {
    if (gpuMapZoomContext.active
        && gpuMapZoomContext.outputWidth == outputWidth
        && gpuMapZoomContext.outputHeight == outputHeight) {
        *screenX = gpuMapZoomContext.mapLeft
            + (float)(mapX - gpuMapZoomContext.originMapX) * gpuMapZoomContext.cellWidth;
        *screenY = gpuMapZoomContext.mapTop
            + (float)(mapY - gpuMapZoomContext.originMapY) * gpuMapZoomContext.cellHeight;
        *cellSize = min(gpuMapZoomContext.cellWidth, gpuMapZoomContext.cellHeight);
        return true;
    }

    *screenX = (float)((STAT_BAR_WIDTH + 1 + mapX) * outputWidth / COLS);
    *screenY = (float)((MESSAGE_LINES + mapY) * outputHeight / ROWS);
    *cellSize = min((float)outputWidth / COLS, (float)outputHeight / ROWS);
    return true;
}


static double deathStainAlpha(const DeathStain *stain, Uint32 nowMs) {
    double elapsed = (double)(nowMs - stain->birthMs);
    if (elapsed < 0 || elapsed >= stain->durationMs) {
        return 0;
    }

    double progress = elapsed / stain->durationMs;
    if (progress < 0.72) {
        return 1.0;
    }
    return max(0, (1.0 - progress) / 0.28);
}


static void renderGpuDeathStains(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (target == NULL) {
        return;
    }

    GPU_SetShapeBlending(true);
    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);

    for (int i = 0; i < DEATH_STAIN_MAX; i++) {
        DeathStain *stain = &deathStains[i];
        if (!stain->active) {
            continue;
        }
        if (nowMs - stain->birthMs >= stain->durationMs) {
            stain->active = false;
            continue;
        }
        if (stain->depth != rogue.depthLevel) {
            continue;
        }

        float baseScreenX, baseScreenY, cellSize;
        if (!gpuMapPointToScreen(stain->x, stain->y, outputWidth, outputHeight,
                                 &baseScreenX, &baseScreenY, &cellSize)) {
            continue;
        }

        double alpha = deathStainAlpha(stain, nowMs);
        Uint8 stainAlpha = (Uint8)max(0, min(120, round(alpha * (stain->style == DEATH_VISUAL_DUST ? 62 : 94))));
        Uint8 darkRed = stain->style == DEATH_VISUAL_DUST ? stain->red : max(28, stain->red / 2);
        Uint8 darkGreen = stain->style == DEATH_VISUAL_DUST ? stain->green : max(8, stain->green / 3);
        Uint8 darkBlue = stain->style == DEATH_VISUAL_DUST ? stain->blue : max(12, stain->blue / 3);

        for (int dot = 0; dot < DEATH_STAIN_DOT_COUNT; dot++) {
            float screenX = baseScreenX + (float)(stain->offsetX[dot] * cellSize);
            float screenY = baseScreenY + (float)(stain->offsetY[dot] * cellSize);
            float radius = (float)max(1.5, stain->radius[dot] * cellSize);
            GPU_CircleFilled(target, screenX, screenY, radius,
                gpuByteColor(darkRed, darkGreen, darkBlue, stainAlpha));
        }
    }
}


static double hitParticleAlpha(const HitParticle *particle, Uint32 nowMs) {
    double elapsed = (double)(nowMs - particle->birthMs);
    if (elapsed < 0 || elapsed >= particle->durationMs) {
        return 0;
    }

    double progress = elapsed / particle->durationMs;
    double fadeIn = min(1, elapsed / 32.0);
    return max(0, min(1, fadeIn * (1.0 - progress) * (1.0 - progress)));
}


static void renderGpuCombatHitParticles(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (target == NULL) {
        return;
    }

    GPU_SetShapeBlending(true);
    GPU_SetShapeBlendMode(GPU_BLEND_ADD);

    for (int i = 0; i < HIT_PARTICLE_MAX; i++) {
        HitParticle *particle = &hitParticles[i];
        if (!particle->active) {
            continue;
        }
        if (nowMs < particle->birthMs) {
            continue;
        }
        if (nowMs - particle->birthMs >= particle->durationMs) {
            particle->active = false;
            continue;
        }
        if (particle->depth != rogue.depthLevel) {
            continue;
        }

        double alpha = hitParticleAlpha(particle, nowMs);
        if (alpha <= 0) {
            continue;
        }

        double elapsed = (double)(nowMs - particle->birthMs);
        double mapX = particle->x + particle->vx * elapsed;
        double mapY = particle->y + particle->vy * elapsed;
        float screenX, screenY, cellSize;
        if (!gpuMapPointToScreen(mapX, mapY, outputWidth, outputHeight, &screenX, &screenY, &cellSize)) {
            continue;
        }

        double progress = elapsed / particle->durationMs;
        float radius = (float)max(HIT_PARTICLE_MIN_SIZE,
            min(HIT_PARTICLE_MAX_SIZE, particle->size * cellSize * (1.0 - progress * 0.45)));
        Uint8 alphaByte = (Uint8)max(0, min(210, round(alpha * 210)));
        GPU_CircleFilled(target, screenX, screenY, radius,
            gpuByteColor(particle->red, particle->green, particle->blue, alphaByte));
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static double hitPopupAlpha(const HitPopup *popup, Uint32 nowMs) {
    double elapsed = (double)(nowMs - popup->birthMs);
    if (elapsed < 0 || elapsed >= popup->durationMs) {
        return 0;
    }

    double progress = elapsed / popup->durationMs;
    if (progress < 0.78) {
        return 1.0;
    }
    return max(0, (1.0 - progress) / 0.22);
}


static short footstepStyleForLoc(short mapX, short mapY) {
    pos loc = { mapX, mapY };
    if (!coordinatesAreInMap(mapX, mapY)
        || cellHasTerrainFlag(loc, T_OBSTRUCTS_PASSABILITY | T_AUTO_DESCENT | T_LAVA_INSTA_DEATH)) {
        return -1;
    }

    if (cellHasTerrainFlag(loc, T_IS_DEEP_WATER)
        || cellHasTerrainType(loc, SHALLOW_WATER)
        || cellHasTerrainType(loc, PUDDLE)
        || cellHasTerrainType(loc, FLOOD_WATER_DEEP)) {
        return FOOTSTEP_STYLE_WATER;
    }

    if (cellHasTerrainType(loc, GRASS)
        || cellHasTerrainType(loc, DEAD_GRASS)
        || cellHasTerrainType(loc, GRAY_FUNGUS)
        || cellHasTerrainType(loc, LUMINESCENT_FUNGUS)
        || cellHasTerrainType(loc, FOLIAGE)
        || cellHasTerrainType(loc, DEAD_FOLIAGE)
        || cellHasTerrainType(loc, TRAMPLED_FOLIAGE)
        || cellHasTerrainType(loc, FUNGUS_FOREST)
        || cellHasTerrainType(loc, TRAMPLED_FUNGUS_FOREST)
        || cellHasTerrainType(loc, ANCIENT_SPIRIT_GRASS)) {
        return FOOTSTEP_STYLE_GRASS;
    }

    return FOOTSTEP_STYLE_DUST;
}


static double footstepAlpha(const FootstepParticle *particle, Uint32 nowMs) {
    double elapsed = (double)(nowMs - particle->birthMs);
    if (elapsed < 0 || elapsed >= particle->durationMs) {
        return 0;
    }

    double progress = elapsed / particle->durationMs;
    return max(0, min(1, (1.0 - progress) * (1.0 - progress)));
}


static void renderGpuFootstepEffects(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (target == NULL) {
        return;
    }

    GPU_SetShapeBlending(true);

    for (int i = 0; i < FOOTSTEP_PARTICLE_MAX; i++) {
        FootstepParticle *particle = &footstepParticles[i];
        if (!particle->active) {
            continue;
        }
        if (nowMs < particle->birthMs) {
            continue;
        }
        if (nowMs - particle->birthMs >= particle->durationMs) {
            particle->active = false;
            continue;
        }
        if (particle->depth != rogue.depthLevel) {
            continue;
        }

        double alpha = footstepAlpha(particle, nowMs);
        if (alpha <= 0) {
            continue;
        }

        double elapsed = (double)(nowMs - particle->birthMs);
        double progress = elapsed / particle->durationMs;
        double mapX = particle->x + particle->vx * elapsed;
        double mapY = particle->y + particle->vy * elapsed;
        float screenX, screenY, cellSize;
        if (!gpuMapPointToScreen(mapX, mapY, outputWidth, outputHeight, &screenX, &screenY, &cellSize)) {
            continue;
        }

        if (particle->style == FOOTSTEP_STYLE_WATER) {
            GPU_SetShapeBlendMode(GPU_BLEND_ADD);
            float radius = (float)max(1.0, particle->radius * cellSize * (0.35 + progress * 1.55));
            Uint8 alphaByte = (Uint8)max(0, min(170, round(alpha * 155)));
            GPU_Circle(target, screenX, screenY, radius,
                gpuByteColor(particle->red, particle->green, particle->blue, alphaByte));
        } else {
            GPU_SetShapeBlendMode(particle->style == FOOTSTEP_STYLE_GRASS ? GPU_BLEND_ADD : GPU_BLEND_NORMAL);
            float radius = (float)max(1.0, particle->radius * cellSize * (1.0 - progress * 0.25));
            Uint8 alphaByte = (Uint8)max(0, min(190,
                round(alpha * (particle->style == FOOTSTEP_STYLE_GRASS ? 175 : 135))));
            GPU_CircleFilled(target, screenX, screenY, radius,
                gpuByteColor(particle->red, particle->green, particle->blue, alphaByte));
        }
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static void renderGpuHitPopupText(GPU_Target *target, const char *text,
                                  float centerX, float centerY, float glyphSize,
                                  Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
    if (GpuTextures[0] == NULL || text[0] == '\0') {
        return;
    }

    int length = (int)strlen(text);
    float totalWidth = glyphSize * length * 0.62f;
    float startX = centerX - totalWidth * 0.5f;

    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0) {
            GPU_SetRGBA(GpuTextures[0], 7, 7, 12, (Uint8)max(0, min(180, alpha * 2 / 3)));
        } else {
            GPU_SetRGBA(GpuTextures[0], red, green, blue, alpha);
        }

        for (int i = 0; i < length; i++) {
            GPU_Rect dest = {
                startX + i * glyphSize * 0.62f + (pass == 0 ? glyphSize * 0.06f : 0.0f),
                centerY + (pass == 0 ? glyphSize * 0.06f : 0.0f),
                glyphSize,
                glyphSize
            };
            renderGpuTileIndex(target, GpuTextures[0], (short)text[i], dest, 0);
        }
    }

    GPU_SetRGBA(GpuTextures[0], 255, 255, 255, 255);
}


static void renderGpuHitPopups(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (target == NULL || GpuTextures[0] == NULL) {
        return;
    }

    for (int i = 0; i < HIT_POPUP_MAX; i++) {
        HitPopup *popup = &hitPopups[i];
        if (!popup->active) {
            continue;
        }
        if (nowMs - popup->birthMs >= popup->durationMs) {
            popup->active = false;
            continue;
        }
        if (popup->depth != rogue.depthLevel) {
            continue;
        }

        double alpha = hitPopupAlpha(popup, nowMs);
        if (alpha <= 0) {
            continue;
        }

        double elapsed = (double)(nowMs - popup->birthMs);
        double progress = elapsed / popup->durationMs;
        float screenX, screenY, cellSize;
        if (!gpuMapPointToScreen(popup->x, popup->y - 0.46 * progress,
                                 outputWidth, outputHeight,
                                 &screenX, &screenY, &cellSize)) {
            continue;
        }

        char text[8];
        snprintf(text, sizeof(text), "%d", max(0, min(999, popup->damage)));
        float glyphSize = (float)max(7.0, min(cellSize * 0.52, 22.0));
        Uint8 alphaByte = (Uint8)max(0, min(255, round(alpha * 235)));
        renderGpuHitPopupText(target, text, screenX, screenY,
                              glyphSize, popup->red, popup->green, popup->blue, alphaByte);
    }
}


static void renderGpuDeathParticles(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (target == NULL) {
        return;
    }

    GPU_SetShapeBlending(true);
    GPU_SetShapeBlendMode(GPU_BLEND_ADD);

    for (int i = 0; i < DEATH_PARTICLE_MAX; i++) {
        DeathParticle *particle = &deathParticles[i];
        if (!particle->active) {
            continue;
        }
        if (nowMs - particle->birthMs >= particle->durationMs) {
            particle->active = false;
            continue;
        }
        if (particle->depth != rogue.depthLevel) {
            continue;
        }

        double alpha = deathParticleAlpha(particle, nowMs);
        if (alpha <= 0) {
            continue;
        }

        double elapsed = (double)(nowMs - particle->birthMs);
        double mapX = particle->x + particle->vx * elapsed;
        double mapY = particle->y + particle->vy * elapsed;
        float screenX, screenY, cellSize;
        if (!gpuMapPointToScreen(mapX, mapY, outputWidth, outputHeight, &screenX, &screenY, &cellSize)) {
            continue;
        }

        double progress = (double)(nowMs - particle->birthMs) / particle->durationMs;
        float radius = (float)max(DEATH_PARTICLE_MIN_SIZE,
            min(DEATH_PARTICLE_MAX_SIZE, particle->size * cellSize * (1.0 - progress * 0.35)));
        Uint8 alphaByte = (Uint8)max(0, min(230, round(alpha * (particle->style == DEATH_VISUAL_DUST ? 145 : 210))));
        Uint8 red = particle->red;
        Uint8 green = particle->green;
        Uint8 blue = particle->blue;

        GPU_CircleFilled(target, screenX, screenY, radius,
            gpuByteColor(red, green, blue, alphaByte));
        if (particle->style == DEATH_VISUAL_BLOOD && radius > 2.0f) {
            GPU_CircleFilled(target, screenX, screenY, radius * 0.45f,
                gpuByteColor(min(255, red + 20), max(0, green - 45), max(0, blue - 45), alphaByte));
        }
    }

    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
}


static void renderGpuSceneWithOcclusionShader(GPU_Target *target, int outputWidth, int outputHeight, GPU_Image *lightSourceImage, GPU_Image *glowSourceImage) {
    GPU_Rect dest = { 0, 0, (float)outputWidth, (float)outputHeight };

    GPU_ClearRGB(target, 0, 0, 0);
    if (sceneImage == NULL) {
        return;
    }

    if (occlusionShaderReady && lightSourceImage != NULL && glowSourceImage != NULL) {
        GPU_ActivateShaderProgram(occlusionShaderProgram, &occlusionShaderBlock);
        GPU_SetShaderImage(lightSourceImage, occlusionLightTexLocation, 1);
        GPU_SetShaderImage(glowSourceImage, occlusionGlowTexLocation, 2);
        GPU_BlitRect(sceneImage, NULL, target, &dest);
        GPU_ActivateShaderProgram(0, NULL);
        return;
    }

    GPU_BlitRect(sceneImage, NULL, target, &dest);
}


static void renderGpuScreenCellStep(GPU_Target *target, int x, int y, int step, int outputWidth, int outputHeight) {
    ScreenTile *tile = &screenTiles[y][x];
    boolean hideDungeonGlyphOverlay = screenCellShouldSkipDungeonGlyphOverlay(x, y);
    short visualCharIndex = hideDungeonGlyphOverlay
        ? dungeonBaseCharIndexForSkippedOverlay(tile, x, y)
        : foggedVisualCharIndex(tile);
    boolean foggedBlankCell = !hideDungeonGlyphOverlay
        && !tile->uiOverlay
        && tile->fogStatus != FOG_STATUS_VISIBLE
        && visualCharIndex <= ' '
        && tile->terrainCharIndex < 256;

    GPU_Rect dest = gpuScreenCellRect(x, y, outputWidth, outputHeight);
    int tileWidth = (int)round(dest.w);
    int tileHeight = (int)round(dest.h);
    if (tileWidth <= 0 || tileHeight <= 0) {
        return;
    }

    if (step < 0) {
        if (hideDungeonGlyphOverlay) {
            return;
        }

        if (foggedBlankCell || (tile->backRed == 0 && tile->backGreen == 0 && tile->backBlue == 0)) {
            return;
        }

        GPU_RectangleFilled(target,
            dest.x, dest.y,
            dest.x + dest.w, dest.y + dest.h,
            gpuColor(tile->backRed, tile->backGreen, tile->backBlue, 255));
        return;
    }

    int textureIndex = (numTextures < 4 ? 0 : (tileWidth > baseTileWidth ? 1 : 0) + (tileHeight > baseTileHeight ? 2 : 0));
    if (step != textureIndex) {
        return;
    }

    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    short charIndex = terrainVariantCharIndex(visualCharIndex, variantX, variantY, tile->depth);
    short underlayCharIndex = hideDungeonGlyphOverlay ? 0 : spriteUnderlayCharIndex(tile, x, y);
    int tileRow = charIndex / 16;
    int tileColumn = charIndex % 16;

    if (tileEmpty[tileRow][tileColumn] && underlayCharIndex == 0) {
        return;
    }

    if (underlayCharIndex > 0) {
        int underlayRow = underlayCharIndex / 16;
        int underlayColumn = underlayCharIndex % 16;
        if (!tileEmpty[underlayRow][underlayColumn]) {
            short underlayMinimum = charIndex == G_PLAYER_TILE_INDEX ? 70 : 42;
            GPU_Rect underlayDest = gpuDungeonTerrainSeamlessDest(dest, x, y, underlayCharIndex);
            setGpuFullColorTileModMinimum(GpuTextures[step], tile->backRed, tile->backGreen, tile->backBlue, underlayMinimum);
            renderGpuTileIndex(target, GpuTextures[step], underlayCharIndex, underlayDest, step);
        }
    }

    if (tileIndexIsSurfaceDecal(charIndex)) {
        renderGpuSurfaceDecal(target, dest, tile, x, y, charIndex);
        return;
    }

    if (charIndex == G_PLAYER_TILE_INDEX) {
        int sourceSize = min(baseTileWidth + (step == 1 || step == 3 ? 1 : 0),
                             baseTileHeight + (step == 2 || step == 3 ? 1 : 0));
        int playerSize = min(tileHeight, max(tileWidth, round(tileWidth * 1.9)));
        dest.x += (tileWidth - playerSize) / 2;
        dest.y += (tileHeight - playerSize) / 2;
        dest.w = playerSize;
        dest.h = playerSize;
        (void)sourceSize;
    }

    if (charIndex >= 256) {
        if (hideDungeonGlyphOverlay) {
            setGpuFullColorTileModMinimum(GpuTextures[step], 100, 100, 100, 42);
        } else {
            setGpuFullColorTileModMinimum(GpuTextures[step], tile->foreRed, tile->foreGreen, tile->foreBlue, 42);
        }
    } else {
        GPU_SetRGB(GpuTextures[step],
            round(2.55 * tile->foreRed),
            round(2.55 * tile->foreGreen),
            round(2.55 * tile->foreBlue));
    }
    adjustGpuBottomBarButtonDest(&dest, x, y, charIndex);
    dest = gpuDungeonTerrainSeamlessDest(dest, x, y, charIndex);
    renderGpuTileIndex(target, GpuTextures[step], charIndex, dest, step);
}


static void renderGpuScreenCellForegroundStep(GPU_Target *target, int x, int y, int step, int outputWidth, int outputHeight) {
    if (!screenCellIsDungeonMap(x, y) || screenCellShouldSkipDungeonGlyphOverlay(x, y)) {
        return;
    }

    ScreenTile *tile = &screenTiles[y][x];
    if (!screenTileHasDungeonContext(tile)
        || (tile->uiOverlay && !screenTileDrawsDungeonEffectOverlay(tile))) {
        return;
    }

    short visualCharIndex = foggedVisualCharIndex(tile);
    if (visualCharIndex < 256 || spriteUnderlayCharIndex(tile, x, y) <= 0) {
        return;
    }

    GPU_Rect dest = gpuScreenCellRect(x, y, outputWidth, outputHeight);
    int tileWidth = (int)round(dest.w);
    int tileHeight = (int)round(dest.h);
    if (tileWidth <= 0 || tileHeight <= 0) {
        return;
    }

    int textureIndex = (numTextures < 4 ? 0 : (tileWidth > baseTileWidth ? 1 : 0) + (tileHeight > baseTileHeight ? 2 : 0));
    if (step != textureIndex) {
        return;
    }

    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    short charIndex = terrainVariantCharIndex(visualCharIndex, variantX, variantY, tile->depth);
    if (tileIndexFillsCell(charIndex) || tileIndexIsSurfaceDecal(charIndex)) {
        return;
    }

    int tileRow = charIndex / 16;
    int tileColumn = charIndex % 16;
    if (tileEmpty[tileRow][tileColumn]) {
        return;
    }

    if (charIndex == G_PLAYER_TILE_INDEX) {
        int playerSize = min(tileHeight, max(tileWidth, round(tileWidth * 1.9)));
        dest.x += (tileWidth - playerSize) / 2;
        dest.y += (tileHeight - playerSize) / 2;
        dest.w = playerSize;
        dest.h = playerSize;
    }

    setGpuFullColorTileModMinimum(GpuTextures[step], tile->foreRed, tile->foreGreen, tile->foreBlue, 42);
    dest = gpuDungeonTerrainSeamlessDest(dest, x, y, charIndex);
    renderGpuTileIndex(target, GpuTextures[step], charIndex, dest, step);
}


static void renderGpuDungeonForegroundPass(GPU_Target *target, int outputWidth, int outputHeight) {
    for (int step = 0; step < numTextures; step++) {
        for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
            for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
                renderGpuScreenCellForegroundStep(target, x, y, step, outputWidth, outputHeight);
            }
        }
    }

    for (int step = 0; step < numTextures; step++) {
        if (GpuTextures[step] != NULL) {
            GPU_SetRGBA(GpuTextures[step], 255, 255, 255, 255);
        }
    }
}


static void renderGpuUiOverlayPass(GPU_Target *target, int outputWidth, int outputHeight) {
    for (int step = -1; step < numTextures; step++) {
        for (int x = 0; x < COLS; x++) {
            for (int y = 0; y < ROWS; y++) {
                if (screenCellShouldDrawInUiOverlayPass(x, y)) {
                    renderGpuScreenCellStep(target, x, y, step, outputWidth, outputHeight);
                }
            }
        }
    }
}


static void updateScreenWithSdlGpu(void) {
    int outputWidth, outputHeight;
    SDL_GL_GetDrawableSize(Win, &outputWidth, &outputHeight);
    if (outputWidth == 0 || outputHeight == 0) {
        SDL_GetWindowSize(Win, &outputWidth, &outputHeight);
    }
    if (outputWidth == 0 || outputHeight == 0) return;

    sdlGpuRendererInit(Win, outputWidth, outputHeight);
    sdlGpuRendererResize(outputWidth, outputHeight);
    GPU_Target *target = sdlGpuRendererTarget();
    if (target == NULL) return;

    configureGpuMapZoomContext(outputWidth, outputHeight);
    createGpuTextures(outputWidth, outputHeight, gpuMapZoomContext.maxCellWidth, gpuMapZoomContext.maxCellHeight);
    boolean useOcclusionShader = ensureGpuOcclusionResources(outputWidth, outputHeight);
    GPU_Target *windowTarget = target;
    GPU_Target *sceneTarget = useOcclusionShader ? sceneImage->target : target;
    target = sceneTarget;

    Uint32 nowMs = SDL_GetTicks();
    updateAmbientParticles(nowMs);
    GPU_ClearRGB(target, 0, 0, 0);

    for (int step = -1; step < numTextures; step++) {
        boolean mapClipEnabled = false;
        for (int x = 0; x < COLS; x++) {
            for (int y = 0; y < ROWS; y++) {
                boolean dungeonMapCell = screenCellShouldUseDungeonScaledRect(x, y);
                if (dungeonMapCell && !mapClipEnabled) {
                    GPU_SetClipRect(target, gpuMapClipRect(outputWidth, outputHeight));
                    mapClipEnabled = true;
                } else if (!dungeonMapCell && mapClipEnabled) {
                    GPU_UnsetClip(target);
                    mapClipEnabled = false;
                }

                renderGpuScreenCellStep(target, x, y, step, outputWidth, outputHeight);
            }
        }
        if (mapClipEnabled) {
            GPU_UnsetClip(target);
        }
    }

    GPU_SetClipRect(target, gpuMapClipRect(outputWidth, outputHeight));
    renderGpuVegetationSway(target, outputWidth, outputHeight, nowMs);
    renderGpuWaterCaustics(target, outputWidth, outputHeight, nowMs);
    renderGpuFluidShimmer(target, outputWidth, outputHeight, nowMs);
#if !GAMEPORT_LIGHTING_PARITY
    renderGpuChasmDepthOcclusion(target, outputWidth, outputHeight);
    renderGpuChasmEdgeShadows(target, outputWidth, outputHeight);
#endif
    renderGpuAmbientParticles(target, outputWidth, outputHeight, nowMs);
    renderGpuFootstepEffects(target, outputWidth, outputHeight, nowMs);
    renderGpuDeathStains(target, outputWidth, outputHeight, nowMs);
    renderGpuDungeonForegroundPass(target, outputWidth, outputHeight);
    renderGpuCombatHitParticles(target, outputWidth, outputHeight, nowMs);
    renderGpuHitPopups(target, outputWidth, outputHeight, nowMs);
    renderGpuDeathParticles(target, outputWidth, outputHeight, nowMs);
    GPU_UnsetClip(target);

    if (useOcclusionShader) {
        renderGpuOcclusionLightMap(lightImage->target, outputWidth, outputHeight);
        renderGpuEmissiveGlowMap(glowImage->target, outputWidth, outputHeight, nowMs);
#if GAMEPORT_LIGHTING_PARITY
        renderGpuGamePortSoftHalos(glowImage->target, outputWidth, outputHeight, nowMs);
#else
        int glowPlayerX = 0;
        int glowPlayerY = 0;
        boolean glowHasPlayer = findGpuPlayerScreenCell(&glowPlayerX, &glowPlayerY);
        renderGpuPlayerFlashlightGlow(glowImage->target, outputWidth, outputHeight, glowHasPlayer, glowPlayerX, glowPlayerY, nowMs);
#endif
#if GAMEPORT_LIGHTING_PARITY
        GPU_Image *blurredLightImage = lightImage;
#else
        GPU_Image *blurredLightImage = renderGpuBlurredLightMap(outputWidth, outputHeight);
#endif
        GPU_Image *blurredGlowImage = renderGpuBlurredGlowMap(outputWidth, outputHeight);
#if !GAMEPORT_LIGHTING_PARITY
        GPU_SetClipRect(blurredLightImage->target, gpuMapClipRect(outputWidth, outputHeight));
        renderGpuWallInteriorLightMask(blurredLightImage->target, outputWidth, outputHeight);
        GPU_UnsetClip(blurredLightImage->target);
#endif
        target = windowTarget;
        renderGpuSceneWithOcclusionShader(target, outputWidth, outputHeight, blurredLightImage, blurredGlowImage);
    } else {
#if !GAMEPORT_LIGHTING_PARITY
        renderGpuFogLightOverlay(target, outputWidth, outputHeight);
#endif
    }

#if !GAMEPORT_LIGHTING_PARITY
    renderGpuAmbientParticles(target, outputWidth, outputHeight, nowMs);
#endif
    renderGpuUiOverlayPass(target, outputWidth, outputHeight);
    GPU_Flip(target);

    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            screenTiles[y][x].needsRefresh = 0;
        }
    }
}

#endif


static short foggedVisualCharIndex(const ScreenTile *tile) {
    if (!tile->uiOverlay
        && tile->fogStatus != FOG_STATUS_VISIBLE
        && tile->charIndex <= ' '
        && tile->terrainCharIndex >= 256
        && tileIndexFillsCell(tile->terrainCharIndex)) {
        return tile->terrainCharIndex;
    }

    return tile->charIndex;
}


static boolean screenTileIsWall(const ScreenTile *tile, int x, int y) {
    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    short terrainIndex = tile->terrainCharIndex >= 256
        ? tile->terrainCharIndex
        : foggedVisualCharIndex(tile);

    if (terrainIndex < 256) {
        return false;
    }

    return tileIndexIsWall(terrainVariantCharIndex(terrainIndex, variantX, variantY, tile->depth));
}


static boolean screenTileIsChasm(const ScreenTile *tile, int x, int y) {
    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    short terrainIndex = tile->terrainCharIndex >= 256
        ? tile->terrainCharIndex
        : foggedVisualCharIndex(tile);

    if (terrainIndex < 256) {
        return false;
    }

    return terrainVariantCharIndex(terrainIndex, variantX, variantY, tile->depth) == G_CHASM_TILE_INDEX;
}


static boolean screenTileHasDungeonContext(const ScreenTile *tile) {
    return tile->mapX >= 0 && tile->mapY >= 0;
}


static boolean screenTileDrawsDungeonEffectOverlay(const ScreenTile *tile) {
    return tile->uiOverlay
        && !tile->cursorOverlay
        && screenTileHasDungeonContext(tile)
        && tile->charIndex >= 256
        && !tileIndexFillsCell(tile->charIndex);
}


static boolean screenTileDrawsUiOverlay(const ScreenTile *tile) {
    return (tile->uiOverlay && !screenTileDrawsDungeonEffectOverlay(tile))
        || (tile->charIndex > ' ' && tile->charIndex < 256);
}


static boolean screenTileHasDungeonVisualContent(const ScreenTile *tile) {
    return tile->terrainCharIndex >= 256 || foggedVisualCharIndex(tile) > ' ';
}


static boolean screenTileCanRevealFog(const ScreenTile *tile, int x, int y) {
    if (!screenTileHasDungeonContext(tile)
        || screenTileDrawsUiOverlay(tile)
        || !screenCellIsDungeonMap(x, y)
        || tile->fogStatus == FOG_STATUS_UNDISCOVERED
        || screenTileIsWall(tile, x, y)
        || screenTileIsChasm(tile, x, y)) {
        return false;
    }

    return screenTileHasDungeonVisualContent(tile);
}


static boolean screenTileCanReceiveFlashlight(const ScreenTile *tile, int x, int y) {
    return screenTileHasDungeonContext(tile)
        && !screenTileDrawsUiOverlay(tile)
        && screenCellIsDungeonMap(x, y)
        && screenTileHasDungeonVisualContent(tile)
        && !screenTileIsWall(tile, x, y)
        && !screenTileIsChasm(tile, x, y);
}


static boolean screenTileCanReceiveVisualEffect(const ScreenTile *tile, int x, int y) {
    return screenTileHasDungeonContext(tile)
        && !screenTileDrawsUiOverlay(tile)
        && screenCellIsDungeonMap(x, y)
        && tile->fogStatus == FOG_STATUS_VISIBLE
        && (foggedVisualCharIndex(tile) > ' ' || tile->terrainCharIndex >= 256);
}


static short screenTileVariantVisualCharIndex(const ScreenTile *tile, int x, int y) {
    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    return terrainVariantCharIndex(foggedVisualCharIndex(tile), variantX, variantY, tile->depth);
}


static short screenTileVariantTerrainCharIndex(const ScreenTile *tile, int x, int y) {
    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    short terrainIndex = tile->terrainCharIndex >= 256
        ? tile->terrainCharIndex
        : foggedVisualCharIndex(tile);
    return terrainVariantCharIndex(terrainIndex, variantX, variantY, tile->depth);
}


static boolean screenTileIsFluidSurface(const ScreenTile *tile, int x, int y) {
    short visualIndex = screenTileVariantVisualCharIndex(tile, x, y);
    short terrainIndex = screenTileVariantTerrainCharIndex(tile, x, y);
    return visualIndex == G_LIQUID_TILE_INDEX
        || visualIndex == G_BOG_TILE_INDEX
        || terrainIndex == G_LIQUID_TILE_INDEX
        || terrainIndex == G_BOG_TILE_INDEX;
}


static boolean tileIndexIsVegetation(short tileIndex) {
    switch (tileIndex) {
        case G_GRASS_TILE_INDEX:
        case G_FOLIAGE_TILE_INDEX:
        case G_BLOODWORT_STALK_TILE_INDEX:
        case G_BLOODWORT_POD_TILE_INDEX:
        case G_VINE_TILE_INDEX:
        case G_LICHEN_TILE_INDEX:
            return true;
        default:
            return false;
    }
}


static boolean screenTileIsVegetationSurface(const ScreenTile *tile, int x, int y) {
    return tileIndexIsVegetation(screenTileVariantVisualCharIndex(tile, x, y))
        || tileIndexIsVegetation(screenTileVariantTerrainCharIndex(tile, x, y));
}


static boolean screenTileTerrainBlocksFlashlight(const ScreenTile *tile) {
    if (!screenTileHasDungeonContext(tile)) {
        return true;
    }

    pos loc = { tile->mapX, tile->mapY };
    enum tileType dungeonTile = pmapAt(loc)->layers[DUNGEON];
    switch (dungeonTile) {
        case DOOR:
        case SECRET_DOOR:
        case LOCKED_DOOR:
        case MUD_DOORWAY:
            return true;
        default:
            break;
    }

    return cellHasTerrainFlag(loc, T_OBSTRUCTS_PASSABILITY)
        || cellHasTerrainFlag(loc, T_LAVA_INSTA_DEATH)
        || cellHasTerrainFlag(loc, T_AUTO_DESCENT);
}


static boolean screenTileLooksCoolWater(const ScreenTile *tile) {
    return (tile->foreBlue > tile->foreRed + 10 && tile->foreBlue >= tile->foreGreen + 4)
        || (tile->backBlue > tile->backRed + 10 && tile->backBlue >= tile->backGreen + 4);
}


static boolean screenTileLooksWarmFluid(const ScreenTile *tile) {
    return (tile->foreRed > tile->foreBlue + 18 && tile->foreRed > tile->foreGreen + 8)
        || (tile->backRed > tile->backBlue + 18 && tile->backRed > tile->backGreen + 8);
}


static boolean screenTileIsBogSurface(const ScreenTile *tile, int x, int y) {
    return screenTileVariantVisualCharIndex(tile, x, y) == G_BOG_TILE_INDEX
        || screenTileVariantTerrainCharIndex(tile, x, y) == G_BOG_TILE_INDEX;
}


static boolean screenTileIsWaterSurface(const ScreenTile *tile, int x, int y) {
    return screenTileIsFluidSurface(tile, x, y)
        && screenTileLooksCoolWater(tile)
        && !screenTileIsBogSurface(tile, x, y)
        && !screenTileLooksWarmFluid(tile);
}


static LightHaloSpec lightHaloSpecForIndex(short tileIndex) {
    switch (tileIndex) {
        case G_FIRE_TILE_INDEX:
            return (LightHaloSpec){ true, 255, 110, 38, 58, 4, 18 };
        case G_TORCH_TILE_INDEX:
            return (LightHaloSpec){ true, 255, 152, 62, 46, 3, 14 };
        case G_CRYSTAL_TILE_INDEX:
            return (LightHaloSpec){ true, 100, 196, 255, 36, 3, 10 };
        case G_MAGIC_GLYPH_TILE_INDEX:
        case G_GOOD_MAGIC_TILE_INDEX:
            return (LightHaloSpec){ true, 126, 116, 255, 34, 3, 12 };
        case G_BAD_MAGIC_TILE_INDEX:
            return (LightHaloSpec){ true, 200, 70, 255, 38, 3, 14 };
        case G_AMULET_TILE_INDEX:
            return (LightHaloSpec){ true, 255, 214, 80, 36, 3, 8 };
        case G_ALTAR_TILE_INDEX:
        case G_UP_STAIRS_TILE_INDEX:
        case G_DOWN_STAIRS_TILE_INDEX:
            return (LightHaloSpec){ true, 176, 154, 255, 22, 2, 6 };
        case G_POTION_TILE_INDEX:
        case G_SCROLL_TILE_INDEX:
            return (LightHaloSpec){ true, 255, 244, 130, 20, 1, 5 };
    }

    return (LightHaloSpec){ false, 0, 0, 0, 0, 0, 0 };
}


static LightHaloSpec lightHaloSpecForTile(const ScreenTile *tile, int x, int y) {
    LightHaloSpec visualSpec = lightHaloSpecForIndex(screenTileVariantVisualCharIndex(tile, x, y));
    if (visualSpec.active) {
        return visualSpec;
    }

    return lightHaloSpecForIndex(screenTileVariantTerrainCharIndex(tile, x, y));
}


static Uint8 fogAlphaForReveal(short fogStatus) {
    switch (fogStatus) {
        case FOG_STATUS_VISIBLE:
            return FOG_ALPHA_VISIBLE;
        case FOG_STATUS_REMEMBERED:
            return FOG_ALPHA_REMEMBERED;
        case FOG_STATUS_MAGIC_MAPPED:
            return FOG_ALPHA_MAGIC_MAPPED;
        default:
            return FOG_ALPHA_HIDDEN;
    }
}


static int wallEdgeBleedPercentForReveal(short fogStatus) {
    return fogStatus == FOG_STATUS_VISIBLE
        ? WALL_EDGE_VISIBLE_BLEED_PERCENT
        : WALL_EDGE_LIGHT_BLEED_PERCENT;
}


static Uint8 chasmFogAlphaForBand(short fogStatus, int bandIndex) {
    static const Uint8 visible[3] = {78, 138, 205};
    static const Uint8 remembered[3] = {178, 212, 235};
    static const Uint8 magicMapped[3] = {192, 220, 238};

    if (bandIndex < 0) {
        bandIndex = 0;
    } else if (bandIndex > 2) {
        bandIndex = 2;
    }
    switch (fogStatus) {
        case FOG_STATUS_VISIBLE:
            return visible[bandIndex];
        case FOG_STATUS_REMEMBERED:
            return remembered[bandIndex];
        case FOG_STATUS_MAGIC_MAPPED:
            return magicMapped[bandIndex];
        default:
            return FOG_ALPHA_HIDDEN;
    }
}


static void clipRectTo(SDL_Rect *rect, SDL_Rect clip) {
    int right = min(rect->x + rect->w, clip.x + clip.w);
    int bottom = min(rect->y + rect->h, clip.y + clip.h);
    rect->x = max(rect->x, clip.x);
    rect->y = max(rect->y, clip.y);
    rect->w = max(0, right - rect->x);
    rect->h = max(0, bottom - rect->y);
}


static uint32_t ambientRandom(void) {
    ambientRandomState = ambientRandomState * 1664525U + 1013904223U;
    return ambientRandomState;
}


static double ambientRandomUnit(void) {
    return (double)(ambientRandom() & 0x00FFFFFF) / (double)0x01000000;
}


static void spawnDeathStain(short mapX, short mapY, short depth,
                            short red, short green, short blue, short style,
                            Uint32 nowMs) {
    int slot = -1;
    for (int i = 0; i < DEATH_STAIN_MAX; i++) {
        if (!deathStains[i].active
            || nowMs - deathStains[i].birthMs >= deathStains[i].durationMs) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        slot = (int)(ambientRandom() % DEATH_STAIN_MAX);
    }

    DeathStain stain;
    memset(&stain, 0, sizeof(stain));
    stain.active = true;
    stain.x = mapX + 0.5;
    stain.y = mapY + 0.58;
    stain.birthMs = nowMs;
    stain.durationMs = DEATH_STAIN_DURATION_MS + (Uint32)(ambientRandomUnit() * 12000);
    stain.red = (Uint8)max(0, min(255, red));
    stain.green = (Uint8)max(0, min(255, green));
    stain.blue = (Uint8)max(0, min(255, blue));
    stain.depth = depth;
    stain.style = style;

    for (int dot = 0; dot < DEATH_STAIN_DOT_COUNT; dot++) {
        double angle = ambientRandomUnit() * PI * 2.0;
        double spread = ambientRandomUnit() * (style == DEATH_VISUAL_DUST ? 0.20 : 0.26);
        stain.offsetX[dot] = cos(angle) * spread;
        stain.offsetY[dot] = sin(angle) * spread * 0.62;
        stain.radius[dot] = (style == DEATH_VISUAL_DUST ? 0.030 : 0.045) + ambientRandomUnit() * 0.035;
    }

    deathStains[slot] = stain;
}


void spawnTileDeathEffect(short mapX, short mapY, short depth,
                          short red, short green, short blue, short style) {
#ifdef BROGUE_SDL_GPU
    if (mapX < 0 || mapX >= DCOLS || mapY < 0 || mapY >= DROWS) {
        return;
    }

    Uint32 nowMs = SDL_GetTicks();
    spawnDeathStain(mapX, mapY, depth, red, green, blue, style, nowMs);

    int count = style == DEATH_VISUAL_DUST ? DEATH_PARTICLE_DUST_COUNT : DEATH_PARTICLE_BLOOD_COUNT;
    int spawned = 0;

    for (int slot = 0; slot < DEATH_PARTICLE_MAX && spawned < count; slot++) {
        if (deathParticles[slot].active
            && nowMs - deathParticles[slot].birthMs < deathParticles[slot].durationMs) {
            continue;
        }

        double angle = ambientRandomUnit() * PI * 2.0;
        double outward = style == DEATH_VISUAL_DUST
            ? (0.00035 + ambientRandomUnit() * 0.00050)
            : (0.00065 + ambientRandomUnit() * 0.00105);
        double jitterX = (ambientRandomUnit() - 0.5) * 0.22;
        double jitterY = (ambientRandomUnit() - 0.5) * 0.22;

        deathParticles[slot] = (DeathParticle){
            .active = true,
            .x = mapX + 0.5 + jitterX,
            .y = mapY + 0.5 + jitterY,
            .vx = cos(angle) * outward,
            .vy = sin(angle) * outward - (style == DEATH_VISUAL_DUST ? 0.00006 : 0.00002),
            .size = (style == DEATH_VISUAL_DUST ? 0.07 : 0.095) + ambientRandomUnit() * 0.07,
            .birthMs = nowMs,
            .durationMs = (style == DEATH_VISUAL_DUST ? 520 : 430) + (Uint32)(ambientRandomUnit() * 260),
            .red = (Uint8)max(0, min(255, red)),
            .green = (Uint8)max(0, min(255, green)),
            .blue = (Uint8)max(0, min(255, blue)),
            .depth = depth,
            .style = style
        };
        spawned++;
    }
#else
    (void)mapX;
    (void)mapY;
    (void)depth;
    (void)red;
    (void)green;
    (void)blue;
    (void)style;
#endif
}


void spawnTileCombatHitEffect(short mapX, short mapY,
                              short sourceMapX, short sourceMapY,
                              short depth, short damage,
                              short red, short green, short blue) {
#ifdef BROGUE_SDL_GPU
    if (mapX < 0 || mapX >= DCOLS || mapY < 0 || mapY >= DROWS) {
        return;
    }

    Uint32 nowMs = SDL_GetTicks();
    double dx = (double)(mapX - sourceMapX);
    double dy = (double)(mapY - sourceMapY);
    double magnitude = sqrt(dx * dx + dy * dy);
    if (magnitude < 0.01) {
        dx = 0.0;
        dy = -1.0;
        magnitude = 1.0;
    }
    dx /= magnitude;
    dy /= magnitude;
    double px = -dy;
    double py = dx;

    Uint8 sparkRed = (Uint8)max(40, min(255, red));
    Uint8 sparkGreen = (Uint8)max(35, min(255, green));
    Uint8 sparkBlue = (Uint8)max(35, min(255, blue));
    int count = min(18, HIT_PARTICLE_COUNT + max(0, damage) / 4);
    int spawned = 0;

    for (int slot = 0; slot < HIT_PARTICLE_MAX && spawned < count; slot++) {
        if (hitParticles[slot].active
            && nowMs - hitParticles[slot].birthMs < hitParticles[slot].durationMs) {
            continue;
        }

        double side = (ambientRandomUnit() - 0.5) * 2.0;
        double back = ambientRandomUnit() * 0.18;
        double speed = 0.00055 + ambientRandomUnit() * 0.00095;
        double spray = 0.35 + ambientRandomUnit() * 0.75;
        double jitterX = (ambientRandomUnit() - 0.5) * 0.14;
        double jitterY = (ambientRandomUnit() - 0.5) * 0.14;

        hitParticles[slot] = (HitParticle){
            .active = true,
            .x = mapX + 0.5 - dx * back + jitterX,
            .y = mapY + 0.5 - dy * back + jitterY,
            .vx = (dx * spray + px * side * 0.55) * speed,
            .vy = (dy * spray + py * side * 0.55) * speed,
            .size = 0.045 + ambientRandomUnit() * 0.055,
            .birthMs = nowMs,
            .durationMs = 150 + (Uint32)(ambientRandomUnit() * 150),
            .red = sparkRed,
            .green = sparkGreen,
            .blue = sparkBlue,
            .depth = depth
        };
        spawned++;
    }

    int popupSlot = -1;
    for (int i = 0; i < HIT_POPUP_MAX; i++) {
        if (!hitPopups[i].active
            || nowMs - hitPopups[i].birthMs >= hitPopups[i].durationMs) {
            popupSlot = i;
            break;
        }
    }
    if (popupSlot >= 0 && damage > 0) {
        hitPopups[popupSlot] = (HitPopup){
            .active = true,
            .x = mapX + 0.5,
            .y = mapY + 0.18,
            .damage = damage,
            .birthMs = nowMs,
            .durationMs = HIT_POPUP_DURATION_MS,
            .red = sparkRed,
            .green = sparkGreen,
            .blue = sparkBlue,
            .depth = depth
        };
    }
#else
    (void)mapX;
    (void)mapY;
    (void)sourceMapX;
    (void)sourceMapY;
    (void)depth;
    (void)damage;
    (void)red;
    (void)green;
    (void)blue;
#endif
}


void spawnTileFootstepEffect(short mapX, short mapY,
                             short sourceMapX, short sourceMapY,
                             short depth) {
#ifdef BROGUE_SDL_GPU
    short style = footstepStyleForLoc(mapX, mapY);
    if (style < 0) {
        return;
    }

    Uint32 nowMs = SDL_GetTicks();
    double dx = (double)(mapX - sourceMapX);
    double dy = (double)(mapY - sourceMapY);
    double magnitude = sqrt(dx * dx + dy * dy);
    if (magnitude < 0.01) {
        dx = 0.0;
        dy = 1.0;
        magnitude = 1.0;
    }
    dx /= magnitude;
    dy /= magnitude;
    double px = -dy;
    double py = dx;

    int count = style == FOOTSTEP_STYLE_WATER
        ? FOOTSTEP_WATER_RIPPLE_COUNT
        : (style == FOOTSTEP_STYLE_GRASS ? FOOTSTEP_GRASS_COUNT : FOOTSTEP_DUST_COUNT);
    int spawned = 0;

    for (int slot = 0; slot < FOOTSTEP_PARTICLE_MAX && spawned < count; slot++) {
        if (footstepParticles[slot].active
            && nowMs - footstepParticles[slot].birthMs < footstepParticles[slot].durationMs) {
            continue;
        }

        double side = (ambientRandomUnit() - 0.5) * 0.46;
        double back = ambientRandomUnit() * 0.30;
        double rise = style == FOOTSTEP_STYLE_DUST ? -0.00012 : 0.0;
        Uint8 red = 114;
        Uint8 green = 118;
        Uint8 blue = 125;
        Uint32 duration = 360 + (Uint32)(ambientRandomUnit() * 180);
        double radius = 0.055 + ambientRandomUnit() * 0.030;
        double speed = 0.00016 + ambientRandomUnit() * 0.00022;

        if (style == FOOTSTEP_STYLE_WATER) {
            red = 92;
            green = 196;
            blue = 245;
            duration = 560 + (Uint32)(ambientRandomUnit() * 220);
            radius = 0.18 + spawned * 0.070 + ambientRandomUnit() * 0.035;
            speed = 0.0;
            back *= 0.25;
        } else if (style == FOOTSTEP_STYLE_GRASS) {
            red = 92;
            green = 238;
            blue = 82;
            duration = 300 + (Uint32)(ambientRandomUnit() * 160);
            radius = 0.055 + ambientRandomUnit() * 0.040;
            speed = 0.00018 + ambientRandomUnit() * 0.00030;
        }

        footstepParticles[slot] = (FootstepParticle){
            .active = true,
            .x = mapX + 0.5 - dx * back + px * side,
            .y = mapY + 0.58 - dy * back + py * side,
            .vx = -dx * speed * (0.6 + ambientRandomUnit() * 0.6) + px * side * speed + rise * px,
            .vy = -dy * speed * (0.6 + ambientRandomUnit() * 0.6) + py * side * speed + rise,
            .radius = radius,
            .birthMs = nowMs,
            .durationMs = duration,
            .red = red,
            .green = green,
            .blue = blue,
            .depth = depth,
            .style = style
        };
        spawned++;
    }
#else
    (void)mapX;
    (void)mapY;
    (void)sourceMapX;
    (void)sourceMapY;
    (void)depth;
#endif
}


static AmbientParticleSpec ambientSpecForDepth(short depth) {
    AmbientParticleSpec spec;

    if (depth <= 3) {
        spec = (AmbientParticleSpec){
            '.', 2000, 3500, 1,
            {80, 0}, {72, 0}, {120, 0}
        };
    } else if (depth <= 7) {
        spec = (AmbientParticleSpec){
            '.', 1800, 3000, 2,
            {51, 85}, {102, 136}, {51, 68}
        };
    } else if (depth <= 12) {
        spec = (AmbientParticleSpec){
            '*', 500, 1000, 2,
            {255, 204}, {102, 51}, {34, 0}
        };
    } else if (depth <= 18) {
        spec = (AmbientParticleSpec){
            '\'', 2200, 3200, 1,
            {153, 0}, {136, 0}, {102, 0}
        };
    } else {
        spec = (AmbientParticleSpec){
            '.', 1500, 3000, 2,
            {119, 85}, {34, 17}, {204, 170}
        };
    }

    return spec;
}


static void ambientVelocityForDepth(short depth, double *vx, double *vy) {
    if (depth <= 3) {
        *vx = (ambientRandomUnit() - 0.5) * 0.00025;
        *vy = -0.00008 - ambientRandomUnit() * 0.00015;
    } else if (depth <= 7) {
        *vx = (ambientRandomUnit() - 0.5) * 0.00030;
        *vy = (ambientRandomUnit() - 0.5) * 0.00020;
    } else if (depth <= 12) {
        *vx = (ambientRandomUnit() - 0.5) * 0.00030;
        *vy = -0.00070 - ambientRandomUnit() * 0.00080;
    } else if (depth <= 18) {
        *vx = (ambientRandomUnit() - 0.5) * 0.00040;
        *vy = 0.00015 + ambientRandomUnit() * 0.00020;
    } else {
        *vx = (ambientRandomUnit() - 0.5) * 0.00050;
        *vy = (ambientRandomUnit() - 0.5) * 0.00040;
    }
}


static void resetAmbientParticles(short depth) {
    memset(ambientParticles, 0, sizeof(ambientParticles));
    ambientParticleDepth = depth;
    lastAmbientParticleSpawnMs = 0;
}


static boolean ambientTileCanHostParticle(const ScreenTile *tile, int x, int y) {
    if (!screenTileCanRevealFog(tile, x, y) || tile->fogStatus != FOG_STATUS_VISIBLE) {
        return false;
    }

    int variantX = tile->mapX >= 0 ? tile->mapX : x;
    int variantY = tile->mapY >= 0 ? tile->mapY : y;
    short terrainIndex = tile->terrainCharIndex >= 256
        ? tile->terrainCharIndex
        : foggedVisualCharIndex(tile);

    terrainIndex = terrainVariantCharIndex(terrainIndex, variantX, variantY, tile->depth);
    return terrainIndex != G_CHASM_TILE_INDEX;
}


static void pruneAmbientParticles(Uint32 nowMs) {
    for (int i = 0; i < AMBIENT_PARTICLE_MAX; i++) {
        AmbientParticle *particle = &ambientParticles[i];
        if (particle->active && nowMs - particle->birthMs >= particle->durationMs) {
            particle->active = false;
        }
    }
}


static boolean spawnAmbientParticle(Uint32 nowMs) {
    int slot = -1;
    for (int i = 0; i < AMBIENT_PARTICLE_MAX; i++) {
        if (!ambientParticles[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return false;
    }

    for (int tries = 0; tries < AMBIENT_PARTICLE_TRIES; tries++) {
        int x = STAT_BAR_WIDTH + 1 + (int)(ambientRandom() % DCOLS);
        int y = MESSAGE_LINES + (int)(ambientRandom() % DROWS);
        ScreenTile *tile = &screenTiles[y][x];
        if (!ambientTileCanHostParticle(tile, x, y)) {
            continue;
        }

        if (ambientParticleDepth != tile->depth) {
            resetAmbientParticles(tile->depth);
            slot = 0;
        }

        AmbientParticleSpec spec = ambientSpecForDepth(tile->depth);
        int colorIndex = (int)(ambientRandom() % spec.colorCount);
        double vx, vy;
        ambientVelocityForDepth(tile->depth, &vx, &vy);

        ambientParticles[slot] = (AmbientParticle){
            .active = true,
            .id = nextAmbientParticleId++,
            .x = x + ambientRandomUnit() * 0.7 + 0.15,
            .y = y + ambientRandomUnit() * 0.7 + 0.15,
            .vx = vx,
            .vy = vy,
            .birthMs = nowMs,
            .durationMs = spec.durationMinMs + (Uint32)(ambientRandomUnit() * (spec.durationMaxMs - spec.durationMinMs)),
            .red = spec.red[colorIndex],
            .green = spec.green[colorIndex],
            .blue = spec.blue[colorIndex],
            .glyph = spec.glyph,
            .depth = tile->depth
        };
        return true;
    }

    return false;
}


static double ambientParticleAlpha(const AmbientParticle *particle, Uint32 nowMs) {
    double elapsed = (double)(nowMs - particle->birthMs);
    if (elapsed < 0 || elapsed >= particle->durationMs) {
        return 0;
    }

    double progress = elapsed / particle->durationMs;
    double fadeIn = min(1, elapsed / 300.0);
    double fadeOut = 1 - max(0, (progress - 0.6) / 0.4);
    return min(fadeIn, fadeOut) * 0.75;
}


static void updateAmbientParticles(Uint32 nowMs) {
    pruneAmbientParticles(nowMs);
    if (nowMs - lastAmbientParticleSpawnMs >= AMBIENT_PARTICLE_SPAWN_MS) {
        if (spawnAmbientParticle(nowMs)) {
            lastAmbientParticleSpawnMs = nowMs;
        }
    }
}


#ifndef BROGUE_SDL_GPU
static void renderChasmFogLightBleed(SDL_Renderer *renderer, SDL_Rect chasmRect, int dx, int dy, short fogStatus) {
    int depth = max(3, round((dx ? chasmRect.w : chasmRect.h) * CHASM_LIGHT_BLEED_PERCENT / 100.0));
    int band = max(1, (depth + 2) / 3);

    for (int i = 0; i < 3; i++) {
        SDL_Rect edge = chasmRect;
        if (dx < 0) {
            edge.x = chasmRect.x + i * band;
            edge.w = min(band, chasmRect.x + depth - edge.x);
        } else if (dx > 0) {
            edge.x = chasmRect.x + chasmRect.w - (i + 1) * band;
            edge.w = min(band, chasmRect.x + chasmRect.w - edge.x);
        } else if (dy < 0) {
            edge.y = chasmRect.y + i * band;
            edge.h = min(band, chasmRect.y + depth - edge.y);
        } else if (dy > 0) {
            edge.y = chasmRect.y + chasmRect.h - (i + 1) * band;
            edge.h = min(band, chasmRect.y + chasmRect.h - edge.y);
        }

        if (edge.w <= 0 || edge.h <= 0) {
            continue;
        }

        if (SDL_SetRenderDrawColor(renderer, 4, 6, 12, chasmFogAlphaForBand(fogStatus, i)) < 0) sdlfatal(__FILE__, __LINE__);
        if (SDL_RenderFillRect(renderer, &edge) < 0) sdlfatal(__FILE__, __LINE__);
    }
}


static void renderChasmDepthOcclusion(SDL_Renderer *renderer, int outputWidth, int outputHeight) {
    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) < 0) sdlfatal(__FILE__, __LINE__);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCastsChasmShadow(tile, x, y)) {
                continue;
            }

            SDL_Rect rect = screenCellRect(x, y, outputWidth, outputHeight);
            if (rect.w <= 0 || rect.h <= 0) {
                continue;
            }

            int neighborCount = chasmInteriorNeighborCount(x, y);
            Uint8 alpha = (Uint8)min(150, CHASM_OCCLUSION_ALPHA_BASE + neighborCount * CHASM_OCCLUSION_ALPHA_STEP);
            if (SDL_SetRenderDrawColor(renderer, 0, 1, 5, alpha) < 0) sdlfatal(__FILE__, __LINE__);
            if (SDL_RenderFillRect(renderer, &rect) < 0) sdlfatal(__FILE__, __LINE__);
        }
    }

    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);
}


static void renderAmbientParticles(SDL_Renderer *renderer, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (!Textures[0]) {
        return;
    }

    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) < 0) sdlfatal(__FILE__, __LINE__);

    for (int i = 0; i < AMBIENT_PARTICLE_MAX; i++) {
        AmbientParticle *particle = &ambientParticles[i];
        if (!particle->active) {
            continue;
        }

        double alpha = ambientParticleAlpha(particle, nowMs);
        if (alpha <= 0) {
            continue;
        }

        double elapsed = (double)(nowMs - particle->birthMs);
        double tileX = particle->x + particle->vx * elapsed;
        double tileY = particle->y + particle->vy * elapsed;
        int cellX = (int)floor(tileX);
        int cellY = (int)floor(tileY);
        if (cellX < 0 || cellX >= COLS || cellY < 0 || cellY >= ROWS
            || !ambientTileCanHostParticle(&screenTiles[cellY][cellX], cellX, cellY)) {
            continue;
        }

        double screenX = tileX * outputWidth / COLS;
        double screenY = tileY * outputHeight / ROWS;
        int cellWidth = max(1, outputWidth / COLS);
        int cellHeight = max(1, outputHeight / ROWS);
        int size = max(5, round(min(cellWidth, cellHeight) * 0.90));
        Uint8 red = max(particle->red, 110);
        Uint8 green = max(particle->green, 105);
        Uint8 blue = max(particle->blue, 130);

        SDL_Rect src;
        src.w = baseTileWidth;
        src.h = baseTileHeight;
        src.x = src.w * (particle->glyph % 16);
        src.y = src.h * (particle->glyph / 16);

        SDL_Rect dest;
        dest.w = size;
        dest.h = size;
        dest.x = round(screenX - size * 0.18);
        dest.y = round(screenY - size * 0.40);

        int moteSize = max(2, size / 5);
        SDL_Rect mote;
        mote.w = moteSize;
        mote.h = moteSize;
        mote.x = round(screenX - moteSize / 2.0);
        mote.y = round(screenY - moteSize / 2.0);
        if (SDL_SetRenderDrawColor(renderer, red, green, blue, (Uint8)round(alpha * 210)) < 0) sdlfatal(__FILE__, __LINE__);
        if (SDL_RenderFillRect(renderer, &mote) < 0) sdlfatal(__FILE__, __LINE__);

        if (SDL_SetTextureColorMod(Textures[0], red, green, blue) < 0) sdlfatal(__FILE__, __LINE__);
        if (SDL_SetTextureAlphaMod(Textures[0], (Uint8)round(alpha * 255)) < 0) sdlfatal(__FILE__, __LINE__);
        if (SDL_RenderCopy(renderer, Textures[0], &src, &dest) < 0) sdlfatal(__FILE__, __LINE__);
    }

    if (SDL_SetTextureAlphaMod(Textures[0], 255) < 0) sdlfatal(__FILE__, __LINE__);
    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);
}


static void renderFogLightOverlay(SDL_Renderer *renderer, int outputWidth, int outputHeight) {
    static const int dirs[4][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 }
    };

    SDL_Texture *overlay = SDL_CreateTexture(renderer,
        SDL_PIXELFORMAT_RGBA8888,
        SDL_TEXTUREACCESS_TARGET,
        outputWidth,
        outputHeight);
    if (!overlay) sdlfatal(__FILE__, __LINE__);
    if (SDL_SetTextureBlendMode(overlay, SDL_BLENDMODE_BLEND) < 0) sdlfatal(__FILE__, __LINE__);

    SDL_Texture *previousTarget = SDL_GetRenderTarget(renderer);
    if (SDL_SetRenderTarget(renderer, overlay) < 0) sdlfatal(__FILE__, __LINE__);
    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);

    if (SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0) < 0) sdlfatal(__FILE__, __LINE__);
    if (SDL_RenderClear(renderer) < 0) sdlfatal(__FILE__, __LINE__);

    SDL_Rect mapRect;
    mapRect.x = (STAT_BAR_WIDTH + 1) * outputWidth / COLS;
    mapRect.y = MESSAGE_LINES * outputHeight / ROWS;
    mapRect.w = ((STAT_BAR_WIDTH + 1 + DCOLS) * outputWidth / COLS) - mapRect.x;
    mapRect.h = ((MESSAGE_LINES + DROWS) * outputHeight / ROWS) - mapRect.y;

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        int tileWidth = ((x+1) * outputWidth / COLS) - (x * outputWidth / COLS);
        if (tileWidth == 0) continue;

        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            int tileHeight = ((y+1) * outputHeight / ROWS) - (y * outputHeight / ROWS);
            if (tileHeight == 0) continue;

            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileHasDungeonContext(tile) || screenTileDrawsUiOverlay(tile)) {
                continue;
            }

            SDL_Rect tileRect;
            tileRect.x = x * outputWidth / COLS;
            tileRect.y = y * outputHeight / ROWS;
            tileRect.w = tileWidth;
            tileRect.h = tileHeight;
            if (SDL_SetRenderDrawColor(renderer, 4, 6, 12, FOG_ALPHA_HIDDEN) < 0) sdlfatal(__FILE__, __LINE__);
            if (SDL_RenderFillRect(renderer, &tileRect) < 0) sdlfatal(__FILE__, __LINE__);
        }
    }

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        int tileWidth = ((x+1) * outputWidth / COLS) - (x * outputWidth / COLS);
        if (tileWidth == 0) continue;

        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            int tileHeight = ((y+1) * outputHeight / ROWS) - (y * outputHeight / ROWS);
            if (tileHeight == 0) continue;

            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanRevealFog(tile, x, y)) {
                continue;
            }

            int bleedPercent = wallEdgeBleedPercentForReveal(tile->fogStatus);
            int bleedX = max(1, round(tileWidth * bleedPercent / 100.0));
            int bleedY = max(1, round(tileHeight * bleedPercent / 100.0));
            SDL_Rect reveal;
            reveal.x = x * outputWidth / COLS - bleedX;
            reveal.y = y * outputHeight / ROWS - bleedY;
            reveal.w = tileWidth + 2 * bleedX;
            reveal.h = tileHeight + 2 * bleedY;
            clipRectTo(&reveal, mapRect);
            if (reveal.w <= 0 || reveal.h <= 0) {
                continue;
            }

            if (SDL_SetRenderDrawColor(renderer, 4, 6, 12, fogAlphaForReveal(tile->fogStatus)) < 0) sdlfatal(__FILE__, __LINE__);
            if (SDL_RenderFillRect(renderer, &reveal) < 0) sdlfatal(__FILE__, __LINE__);

            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                if (!screenCellIsDungeonMap(neighborX, neighborY)) {
                    continue;
                }

                ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                if (!screenTileHasDungeonContext(neighbor)
                    || screenTileDrawsUiOverlay(neighbor)
                    || neighbor->fogStatus == FOG_STATUS_UNDISCOVERED
                    || !screenTileIsChasm(neighbor, neighborX, neighborY)) {
                    continue;
                }

                SDL_Rect chasmRect;
                chasmRect.x = neighborX * outputWidth / COLS;
                chasmRect.y = neighborY * outputHeight / ROWS;
                chasmRect.w = ((neighborX+1) * outputWidth / COLS) - chasmRect.x;
                chasmRect.h = ((neighborY+1) * outputHeight / ROWS) - chasmRect.y;
                renderChasmFogLightBleed(renderer, chasmRect, -dirs[i][0], -dirs[i][1], tile->fogStatus);
            }
        }
    }

    if (SDL_SetRenderTarget(renderer, previousTarget) < 0) sdlfatal(__FILE__, __LINE__);
    if (SDL_RenderCopy(renderer, overlay, NULL, NULL) < 0) sdlfatal(__FILE__, __LINE__);
    SDL_DestroyTexture(overlay);
    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);
}
#endif


static boolean screenTileCanReceiveChasmShadow(const ScreenTile *tile, int x, int y) {
    return screenTileHasDungeonContext(tile)
        && !screenTileDrawsUiOverlay(tile)
        && screenCellIsDungeonMap(x, y)
        && tile->fogStatus != FOG_STATUS_UNDISCOVERED
        && !screenTileIsChasm(tile, x, y);
}


static boolean screenTileCastsChasmShadow(const ScreenTile *tile, int x, int y) {
    return screenTileHasDungeonContext(tile)
        && !screenTileDrawsUiOverlay(tile)
        && screenCellIsDungeonMap(x, y)
        && tile->fogStatus != FOG_STATUS_UNDISCOVERED
        && screenTileIsChasm(tile, x, y);
}


static int chasmInteriorNeighborCount(int x, int y) {
    static const int dirs[8][2] = {
        { -1, -1 },
        {  0, -1 },
        {  1, -1 },
        { -1,  0 },
        {  1,  0 },
        { -1,  1 },
        {  0,  1 },
        {  1,  1 }
    };
    int count = 0;

    for (int i = 0; i < 8; i++) {
        int neighborX = x + dirs[i][0];
        int neighborY = y + dirs[i][1];
        if (!screenCellIsDungeonMap(neighborX, neighborY)) {
            continue;
        }

        ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
        if (screenTileCastsChasmShadow(neighbor, neighborX, neighborY)) {
            count++;
        }
    }

    return count;
}


#ifndef BROGUE_SDL_GPU
static SDL_Rect screenCellRect(int x, int y, int outputWidth, int outputHeight) {
    SDL_Rect rect;
    rect.x = x * outputWidth / COLS;
    rect.y = y * outputHeight / ROWS;
    rect.w = ((x+1) * outputWidth / COLS) - rect.x;
    rect.h = ((y+1) * outputHeight / ROWS) - rect.y;
    return rect;
}
#endif


#ifndef BROGUE_SDL_GPU
static void renderFluidShimmer(SDL_Renderer *renderer, int outputWidth, int outputHeight, Uint32 nowMs) {
    static const int dirs[4][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 }
    };

    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) < 0) sdlfatal(__FILE__, __LINE__);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCanReceiveVisualEffect(tile, x, y)
                || !screenTileIsFluidSurface(tile, x, y)) {
                continue;
            }

            SDL_Rect rect = screenCellRect(x, y, outputWidth, outputHeight);
            if (rect.w <= 0 || rect.h <= 0) {
                continue;
            }

            boolean warmFluid = screenTileLooksWarmFluid(tile);
            boolean bogFluid = screenTileIsBogSurface(tile, x, y);
            boolean waterFluid = screenTileIsWaterSurface(tile, x, y);
            if (!warmFluid && !bogFluid && !waterFluid) {
                continue;
            }

            Uint8 red = warmFluid ? 255 : (bogFluid ? 76 : 34);
            Uint8 green = warmFluid ? 98 : (bogFluid ? 128 : 188);
            Uint8 blue = warmFluid ? 30 : (bogFluid ? 104 : 226);
            double phase = (sin(nowMs * 0.005 + tile->mapX * 0.83 + tile->mapY * 0.47) + 1.0) * 0.5;
            Uint8 washAlpha = waterFluid
                ? WATER_MOTION_WASH_ALPHA + (Uint8)round(phase * 5)
                : FLUID_SHIMMER_ALPHA_BASE + (Uint8)round(phase * 4);
            Uint8 waveAlpha = waterFluid
                ? WATER_MOTION_RIPPLE_ALPHA + (Uint8)round(phase * 12)
                : FLUID_SHIMMER_ALPHA_WAVE + (Uint8)round(phase * 10);

            if (SDL_SetRenderDrawColor(renderer, red, green, blue, washAlpha) < 0) sdlfatal(__FILE__, __LINE__);
            if (SDL_RenderFillRect(renderer, &rect) < 0) sdlfatal(__FILE__, __LINE__);

            SDL_Rect wave = rect;
            wave.h = max(1, rect.h / (waterFluid ? 7 : 5));
            wave.y += max(0, min(rect.h - wave.h, (int)round((rect.h - wave.h) * phase)));
            if (SDL_SetRenderDrawColor(renderer, min(255, red + 28), min(255, green + 28), min(255, blue + 28), waveAlpha) < 0) sdlfatal(__FILE__, __LINE__);
            if (SDL_RenderFillRect(renderer, &wave) < 0) sdlfatal(__FILE__, __LINE__);

            if (!waterFluid) {
                continue;
            }

            double crossPhase = (sin(nowMs * 0.0035 + tile->mapX * 0.29 - tile->mapY * 0.71) + 1.0) * 0.5;
            SDL_Rect crossWave = rect;
            crossWave.h = max(1, rect.h / 9);
            crossWave.y += max(0, min(rect.h - crossWave.h, (int)round((rect.h - crossWave.h) * crossPhase)));
            if (SDL_SetRenderDrawColor(renderer, 78, 210, 248, (Uint8)round(waveAlpha * 0.65)) < 0) sdlfatal(__FILE__, __LINE__);
            if (SDL_RenderFillRect(renderer, &crossWave) < 0) sdlfatal(__FILE__, __LINE__);

            double verticalPhase = (sin(nowMs * 0.004 + tile->mapX * 0.61 + tile->mapY * 0.23) + 1.0) * 0.5;
            SDL_Rect verticalWave = rect;
            verticalWave.w = max(1, rect.w / 9);
            verticalWave.x += max(0, min(rect.w - verticalWave.w, (int)round((rect.w - verticalWave.w) * verticalPhase)));
            if (SDL_SetRenderDrawColor(renderer, 14, 118, 220, (Uint8)round(waveAlpha * 0.35)) < 0) sdlfatal(__FILE__, __LINE__);
            if (SDL_RenderFillRect(renderer, &verticalWave) < 0) sdlfatal(__FILE__, __LINE__);

            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                boolean neighborIsWater = false;
                if (screenCellIsDungeonMap(neighborX, neighborY)) {
                    ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                    neighborIsWater = screenTileCanReceiveVisualEffect(neighbor, neighborX, neighborY)
                        && screenTileIsWaterSurface(neighbor, neighborX, neighborY);
                }
                if (neighborIsWater) {
                    continue;
                }

                SDL_Rect edge = rect;
                int bandX = max(1, rect.w / 7);
                int bandY = max(1, rect.h / 7);
                if (dirs[i][0] < 0) {
                    edge.w = bandX;
                } else if (dirs[i][0] > 0) {
                    edge.x += rect.w - bandX;
                    edge.w = bandX;
                } else if (dirs[i][1] < 0) {
                    edge.h = bandY;
                } else {
                    edge.y += rect.h - bandY;
                    edge.h = bandY;
                }

                Uint8 edgeAlpha = (Uint8)round((WATER_MOTION_EDGE_ALPHA + 10 * phase) * 0.75);
                if (SDL_SetRenderDrawColor(renderer, 104, 225, 255, edgeAlpha) < 0) sdlfatal(__FILE__, __LINE__);
                if (SDL_RenderFillRect(renderer, &edge) < 0) sdlfatal(__FILE__, __LINE__);
            }
        }
    }

    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);
}


static void renderLightHalos(SDL_Renderer *renderer, int outputWidth, int outputHeight, Uint32 nowMs) {
    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) < 0) sdlfatal(__FILE__, __LINE__);

    for (int sourceX = STAT_BAR_WIDTH + 1; sourceX < STAT_BAR_WIDTH + 1 + DCOLS; sourceX++) {
        for (int sourceY = MESSAGE_LINES; sourceY < MESSAGE_LINES + DROWS; sourceY++) {
            ScreenTile *sourceTile = &screenTiles[sourceY][sourceX];
            if (!screenTileCanReceiveVisualEffect(sourceTile, sourceX, sourceY)) {
                continue;
            }

            LightHaloSpec spec = lightHaloSpecForTile(sourceTile, sourceX, sourceY);
            if (!spec.active || spec.radius == 0) {
                continue;
            }

            double flicker = 1.0 + (spec.flicker / 100.0) * sin(nowMs * 0.012 + sourceX * 1.37 + sourceY * 0.91);
            int radius = min(spec.radius, LIGHT_HALO_MAX_RADIUS);

            for (int dy = -radius; dy <= radius; dy++) {
                for (int dx = -radius; dx <= radius; dx++) {
                    int targetX = sourceX + dx;
                    int targetY = sourceY + dy;
                    int distance = abs(dx) + abs(dy);
                    if (distance > radius || !screenCellIsDungeonMap(targetX, targetY)) {
                        continue;
                    }

                    ScreenTile *targetTile = &screenTiles[targetY][targetX];
                    if (!screenTileCanReceiveVisualEffect(targetTile, targetX, targetY)
                        || screenTileIsChasm(targetTile, targetX, targetY)) {
                        continue;
                    }

                    double falloff = 1.0 - ((double)distance / (radius + 1));
                    Uint8 alpha = (Uint8)min(255, max(0, round(spec.alpha * flicker * falloff)));
                    if (alpha == 0) {
                        continue;
                    }

                    SDL_Rect rect = screenCellRect(targetX, targetY, outputWidth, outputHeight);
                    if (rect.w <= 0 || rect.h <= 0) {
                        continue;
                    }

                    if (SDL_SetRenderDrawColor(renderer, spec.red, spec.green, spec.blue, alpha) < 0) sdlfatal(__FILE__, __LINE__);
                    if (SDL_RenderFillRect(renderer, &rect) < 0) sdlfatal(__FILE__, __LINE__);
                }
            }
        }
    }

    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);
}


static void renderChasmFloorFalloffBand(SDL_Renderer *renderer, SDL_Rect tileRect, int dx, int dy) {
    int depth = max(2, round((dx ? tileRect.w : tileRect.h) * CHASM_FLOOR_FALLOFF_PERCENT / 100.0));
    int band = max(1, (depth + 2) / 3);
    const Uint8 alpha[3] = {48, 22, 8};

    for (int i = 0; i < 3; i++) {
        SDL_Rect shadow = tileRect;
        if (dx < 0) {
            shadow.x = tileRect.x + i * band;
            shadow.w = min(band, tileRect.x + depth - shadow.x);
        } else if (dx > 0) {
            shadow.x = tileRect.x + tileRect.w - (i + 1) * band;
            shadow.w = min(band, tileRect.x + tileRect.w - shadow.x);
        } else if (dy < 0) {
            shadow.y = tileRect.y + i * band;
            shadow.h = min(band, tileRect.y + depth - shadow.y);
        } else if (dy > 0) {
            shadow.y = tileRect.y + tileRect.h - (i + 1) * band;
            shadow.h = min(band, tileRect.y + tileRect.h - shadow.y);
        }

        if (shadow.w <= 0 || shadow.h <= 0) {
            continue;
        }

        if (SDL_SetRenderDrawColor(renderer, 0, 0, 0, alpha[i]) < 0) sdlfatal(__FILE__, __LINE__);
        if (SDL_RenderFillRect(renderer, &shadow) < 0) sdlfatal(__FILE__, __LINE__);
    }
}


static void renderChasmEdgeShadows(SDL_Renderer *renderer, int outputWidth, int outputHeight) {
    static const int dirs[4][2] = {
        { 0, -1 },
        { 1,  0 },
        { 0,  1 },
        { -1, 0 }
    };

    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) < 0) sdlfatal(__FILE__, __LINE__);

    for (int x = STAT_BAR_WIDTH + 1; x < STAT_BAR_WIDTH + 1 + DCOLS; x++) {
        int tileWidth = ((x+1) * outputWidth / COLS) - (x * outputWidth / COLS);
        if (tileWidth == 0) continue;

        for (int y = MESSAGE_LINES; y < MESSAGE_LINES + DROWS; y++) {
            int tileHeight = ((y+1) * outputHeight / ROWS) - (y * outputHeight / ROWS);
            if (tileHeight == 0) continue;

            ScreenTile *tile = &screenTiles[y][x];
            if (!screenTileCastsChasmShadow(tile, x, y)) {
                continue;
            }

            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                if (!screenCellIsDungeonMap(neighborX, neighborY)) {
                    continue;
                }

                ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                if (screenTileCanReceiveChasmShadow(neighbor, neighborX, neighborY)) {
                    SDL_Rect neighborRect = screenCellRect(neighborX, neighborY, outputWidth, outputHeight);
                    renderChasmFloorFalloffBand(renderer, neighborRect, -dirs[i][0], -dirs[i][1]);
                }
            }
        }
    }

    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);
}
#endif


/// Draws everything on screen through the SDL_gpu tile renderer.
void updateScreen() {
    if (!Win) return;

    updateScreenWithSdlGpu();
}


/*
Creates or resizes the game window with the currently loaded font.
*/
void resizeWindow(int width, int height) {

    SDL_DisplayMode mode;
    if (SDL_GetCurrentDisplayMode(0, &mode) < 0) sdlfatal(__FILE__, __LINE__);

    // By default the window will have an aspect ratio of 16:10
    // and either 80% of monitor width or 80% of monitor height, whichever is smaller
    if (width < 0) width = min(mode.w * 8/10, mode.h * 8*16/(10*10));
    if (height < 0) height = width * 10/16;

    // go to fullscreen mode if the window is as big as the screen
    if (width >= mode.w && height >= mode.h) fullScreen = true;

    if (Win == NULL) {
        // create the window
        Uint32 windowFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (fullScreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
#ifdef BROGUE_SDL_GPU
        windowFlags |= SDL_WINDOW_OPENGL;
#endif
        Win = SDL_CreateWindow("Brogue",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height,
            windowFlags);
        if (!Win) sdlfatal(__FILE__, __LINE__);

        // set its icon
        char filename[BROGUE_FILENAME_MAX];
        sprintf(filename, "%s/assets/icon.png", dataDirectory);
        SDL_Surface *icon = IMG_Load(filename);
        if (!icon) imgfatal(__FILE__, __LINE__);
        SDL_SetWindowIcon(Win, icon);
        SDL_FreeSurface(icon);
    }

    if (fullScreen) {
        if (!(SDL_GetWindowFlags(Win) & SDL_WINDOW_FULLSCREEN_DESKTOP)) {
            // switch to fullscreen mode
            if (SDL_SetWindowFullscreen(Win, SDL_WINDOW_FULLSCREEN_DESKTOP) < 0) sdlfatal(__FILE__, __LINE__);
        }
    } else {
        if (SDL_GetWindowFlags(Win) & SDL_WINDOW_FULLSCREEN_DESKTOP) {
            // switch to windowed mode
            if (SDL_SetWindowFullscreen(Win, 0) < 0) sdlfatal(__FILE__, __LINE__);
        } else {
            // what is the current size?
            SDL_GetWindowSize(Win, &windowWidth, &windowHeight);
            if (windowWidth != width || windowHeight != height) {
                // resize the window
                SDL_SetWindowSize(Win, width, height);
                SDL_RestoreWindow(Win);
            }
        }
    }

    SDL_GetWindowSize(Win, &windowWidth, &windowHeight);
    refreshScreen();
    updateScreen();
}


SDL_Surface *captureScreen() {
    if (!Win) return NULL;

    GPU_Target *target = sdlGpuRendererTarget();
    if (!target) return NULL;

    SDL_Surface *screenshot = GPU_CopySurfaceFromTarget(target);
    if (!screenshot) sdlfatal(__FILE__, __LINE__);
    return screenshot;
}
