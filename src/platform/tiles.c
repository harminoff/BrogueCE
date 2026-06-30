#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <SDL_image.h>
#include "platform.h"
#include "tiles.h"
#ifdef BROGUE_SDL_GPU
#include "sdl-gpu-renderer.h"
#endif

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
#define G_PLAYER_TILE_INDEX     278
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
#define CHASM_EDGE_RIM_PERCENT         28
#define CHASM_FLOOR_FALLOFF_PERCENT    18
#define CHASM_LIGHT_BLEED_PERCENT      64
#define FOG_ALPHA_HIDDEN             242
#define FOG_ALPHA_REMEMBERED         135
#define FOG_ALPHA_MAGIC_MAPPED       165
#define FOG_ALPHA_VISIBLE              0

#define AMBIENT_PARTICLE_MAX          96
#define AMBIENT_PARTICLE_SPAWN_MS     95
#define AMBIENT_PARTICLE_TRIES         8
#define FLUID_SHIMMER_ALPHA_BASE       6
#define FLUID_SHIMMER_ALPHA_WAVE      14
#define WATER_MOTION_WASH_ALPHA        9
#define WATER_MOTION_RIPPLE_ALPHA     28
#define WATER_MOTION_EDGE_ALPHA       34
#define LIGHT_HALO_MAX_RADIUS          5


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

typedef struct LightHaloSpec {
    boolean active;
    Uint8 red, green, blue;
    Uint8 alpha;
    Uint8 radius;
    Uint8 flicker;
} LightHaloSpec;

static SDL_Window *Win = NULL;      // the SDL window
static SDL_Surface *TilesPNG;       // source PNG
static SDL_Texture *Textures[4];    // textures used by the renderer to draw tiles
#ifdef BROGUE_SDL_GPU
static GPU_Image *GpuTextures[4];   // textures used by the SDL_gpu renderer to draw tiles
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
static uint32_t ambientRandomState = 0x51A7;
static uint32_t nextAmbientParticleId = 1;
static Uint32 lastAmbientParticleSpawnMs = 0;
static short ambientParticleDepth = -1;
static int baseTileWidth = -1;      // width (px) of tiles in the smallest texture (`Textures[0]`)
static int baseTileHeight = -1;     // height (px) of tiles in the smallest texture (`Textures[0]`)


int windowWidth = -1;               // the SDL window's width (in "screen units", not pixels)
int windowHeight = -1;              // the SDL window's height (in "screen units", not pixels)
boolean fullScreen = false;         // true if the window should be full-screen, else false
boolean softwareRendering = false;  // true if hardware acceleration is disabled (by choice or by force)


static boolean tileIndexFillsCell(int tileIndex) {
    switch (tileIndex) {
        case G_WALL_TILE_INDEX:
        case G_BOG_TILE_INDEX:
        case G_LIQUID_TILE_INDEX:
        case G_FLOOR_TILE_INDEX:
        case G_CHASM_TILE_INDEX:
        case G_WALL_TOP_TILE_INDEX:
        case G_FLOOR_ALT_TILE_INDEX:
        case G_GRANITE_TILE_INDEX:
        case G_CARPET_TILE_INDEX:
        case G_BRIDGE_TILE_INDEX:
            return true;
    }

    return (tileIndex >= TERRAIN_FLOOR_FIRST && tileIndex < TERRAIN_FLOOR_FIRST + TERRAIN_FLOOR_COUNT)
        || (tileIndex >= TERRAIN_WALL_FIRST && tileIndex < TERRAIN_WALL_FIRST + TERRAIN_WALL_COUNT);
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
        0, -1, -1, 0, 0, false);
}


void updateTileWithContext(int row, int column, short charIndex,
    short foreRed, short foreGreen, short foreBlue,
    short backRed, short backGreen, short backBlue,
    short terrainCharIndex, short mapX, short mapY, short depth,
    short fogStatus, short uiOverlay)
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


static short spriteUnderlayCharIndex(const ScreenTile *tile, int x, int y) {
    short charIndex = tile->charIndex;
    if (tile->uiOverlay || !screenCellIsDungeonMap(x, y) || charIndex < 256 || tileIndexFillsCell(charIndex)) {
        return 0;
    }

    if (tile->terrainCharIndex >= 256 && tileIndexFillsCell(tile->terrainCharIndex)) {
        int mapX = tile->mapX >= 0 ? tile->mapX : x;
        int mapY = tile->mapY >= 0 ? tile->mapY : y;
        return terrainVariantCharIndex(tile->terrainCharIndex, mapX, mapY, tile->depth);
    }

    return terrainVariantCharIndex(G_FLOOR_TILE_INDEX, x, y, 0);
}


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


static short foggedVisualCharIndex(const ScreenTile *tile);
static boolean screenCellIsDungeonMap(int x, int y);
static boolean screenTileHasDungeonContext(const ScreenTile *tile);
static boolean screenTileDrawsUiOverlay(const ScreenTile *tile);
static boolean screenTileHasDungeonVisualContent(const ScreenTile *tile);
static boolean screenTileCanRevealFog(const ScreenTile *tile, int x, int y);
static boolean screenTileCanReceiveVisualEffect(const ScreenTile *tile, int x, int y);
static boolean screenTileCanReceiveChasmShadow(const ScreenTile *tile, int x, int y);
static boolean screenTileCastsChasmShadow(const ScreenTile *tile, int x, int y);
static boolean screenTileIsWall(const ScreenTile *tile, int x, int y);
static boolean screenTileIsFluidSurface(const ScreenTile *tile, int x, int y);
static boolean screenTileLooksWarmFluid(const ScreenTile *tile);
static boolean screenTileIsBogSurface(const ScreenTile *tile, int x, int y);
static boolean screenTileIsWaterSurface(const ScreenTile *tile, int x, int y);
static boolean screenTileIsChasm(const ScreenTile *tile, int x, int y);
static LightHaloSpec lightHaloSpecForTile(const ScreenTile *tile, int x, int y);
static Uint8 fogAlphaForReveal(short fogStatus);
static int wallEdgeBleedPercentForReveal(short fogStatus);
static Uint8 chasmFogAlphaForBand(short fogStatus, int bandIndex);
static void clipRectTo(SDL_Rect *rect, SDL_Rect clip);


#ifdef BROGUE_SDL_GPU

static void createGpuTextures(int outputWidth, int outputHeight) {
    double tileAspectRatio = (double)(outputWidth * ROWS) / (outputHeight * COLS);
    int newBaseTileWidth = max(1, outputWidth / COLS);
    int newBaseTileHeight = max(1, outputHeight / ROWS);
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


static GPU_Rect gpuScreenCellRect(int x, int y, int outputWidth, int outputHeight) {
    GPU_Rect rect;
    rect.x = (float)(x * outputWidth / COLS);
    rect.y = (float)(y * outputHeight / ROWS);
    rect.w = (float)(((x+1) * outputWidth / COLS) - (int)rect.x);
    rect.h = (float)(((y+1) * outputHeight / ROWS) - (int)rect.y);
    return rect;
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


static void renderGpuLightHalos(GPU_Target *target, int outputWidth, int outputHeight, Uint32 nowMs) {
    GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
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

                    GPU_Rect rect = gpuScreenCellRect(targetX, targetY, outputWidth, outputHeight);
                    if (rect.w <= 0 || rect.h <= 0) {
                        continue;
                    }

                    GPU_RectangleFilled2(target, rect, gpuByteColor(spec.red, spec.green, spec.blue, alpha));
                }
            }
        }
    }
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


static void renderGpuChasmRimBand(GPU_Target *target, GPU_Rect tileRect, int dx, int dy) {
    int depth = max(2, round((dx ? tileRect.w : tileRect.h) * CHASM_EDGE_RIM_PERCENT / 100.0));
    int band = max(1, (depth + 2) / 3);
    const Uint8 alpha[3] = {105, 54, 22};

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

        GPU_RectangleFilled2(target, shadow, gpuByteColor(9, 12, 24, alpha[i]));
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
                    renderGpuChasmRimBand(target, tileRect, dirs[i][0], dirs[i][1]);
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


static void renderGpuWallFogMask(GPU_Target *target, GPU_Rect tileRect, int x, int y) {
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
    if (maskRect.w > 0 && maskRect.h > 0) {
        GPU_RectangleFilled2(target, maskRect, gpuByteColor(2, 3, 5, WALL_EDGE_CENTER_ALPHA));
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

    createGpuTextures(outputWidth, outputHeight);
    Uint32 nowMs = SDL_GetTicks();
    GPU_ClearRGB(target, 0, 0, 0);

    for (int step = -1; step < numTextures; step++) {
        for (int x = 0; x < COLS; x++) {
            int tileWidth = ((x+1) * outputWidth / COLS) - (x * outputWidth / COLS);
            if (tileWidth == 0) continue;

            for (int y = 0; y < ROWS; y++) {
                int tileHeight = ((y+1) * outputHeight / ROWS) - (y * outputHeight / ROWS);
                if (tileHeight == 0) continue;

                ScreenTile *tile = &screenTiles[y][x];
                short visualCharIndex = foggedVisualCharIndex(tile);
                boolean foggedBlankCell = !tile->uiOverlay
                    && tile->fogStatus != FOG_STATUS_VISIBLE
                    && visualCharIndex <= ' '
                    && tile->terrainCharIndex < 256;

                GPU_Rect dest = {
                    (float)(x * outputWidth / COLS),
                    (float)(y * outputHeight / ROWS),
                    (float)tileWidth,
                    (float)tileHeight
                };

                if (step < 0) {
                    if (foggedBlankCell || (tile->backRed == 0 && tile->backGreen == 0 && tile->backBlue == 0)) {
                        continue;
                    }

                    GPU_RectangleFilled(target,
                        dest.x, dest.y,
                        dest.x + dest.w, dest.y + dest.h,
                        gpuColor(tile->backRed, tile->backGreen, tile->backBlue, 255));
                    continue;
                }

                int textureIndex = (numTextures < 4 ? 0 : (tileWidth > baseTileWidth ? 1 : 0) + (tileHeight > baseTileHeight ? 2 : 0));
                if (step != textureIndex) {
                    continue;
                }

                int variantX = tile->mapX >= 0 ? tile->mapX : x;
                int variantY = tile->mapY >= 0 ? tile->mapY : y;
                short charIndex = terrainVariantCharIndex(visualCharIndex, variantX, variantY, tile->depth);
                short underlayCharIndex = spriteUnderlayCharIndex(tile, x, y);
                int tileRow = charIndex / 16;
                int tileColumn = charIndex % 16;

                if (tileEmpty[tileRow][tileColumn] && underlayCharIndex == 0) {
                    continue;
                }

                if (underlayCharIndex > 0) {
                    int underlayRow = underlayCharIndex / 16;
                    int underlayColumn = underlayCharIndex % 16;
                    if (!tileEmpty[underlayRow][underlayColumn]) {
                        short underlayMinimum = charIndex == G_PLAYER_TILE_INDEX ? 70 : 42;
                        setGpuFullColorTileModMinimum(GpuTextures[step], tile->backRed, tile->backGreen, tile->backBlue, underlayMinimum);
                        renderGpuTileIndex(target, GpuTextures[step], underlayCharIndex, dest, step);
                    }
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
                    setGpuFullColorTileModMinimum(GpuTextures[step], tile->foreRed, tile->foreGreen, tile->foreBlue, 42);
                } else {
                    GPU_SetRGB(GpuTextures[step],
                        round(2.55 * tile->foreRed),
                        round(2.55 * tile->foreGreen),
                        round(2.55 * tile->foreBlue));
                }
                renderGpuTileIndex(target, GpuTextures[step], charIndex, dest, step);
            }
        }
    }

    renderGpuFluidShimmer(target, outputWidth, outputHeight, nowMs);
    renderGpuChasmEdgeShadows(target, outputWidth, outputHeight);
    renderGpuFogLightOverlay(target, outputWidth, outputHeight);
    renderGpuLightHalos(target, outputWidth, outputHeight, nowMs);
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


static boolean screenTileDrawsUiOverlay(const ScreenTile *tile) {
    return tile->uiOverlay || (tile->charIndex > ' ' && tile->charIndex < 256);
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


static void renderChasmRimBand(SDL_Renderer *renderer, SDL_Rect tileRect, int dx, int dy) {
    int depth = max(2, round((dx ? tileRect.w : tileRect.h) * CHASM_EDGE_RIM_PERCENT / 100.0));
    int band = max(1, (depth + 2) / 3);
    const Uint8 alpha[3] = {105, 54, 22};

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

        if (SDL_SetRenderDrawColor(renderer, 9, 12, 24, alpha[i]) < 0) sdlfatal(__FILE__, __LINE__);
        if (SDL_RenderFillRect(renderer, &shadow) < 0) sdlfatal(__FILE__, __LINE__);
    }
}


static SDL_Rect screenCellRect(int x, int y, int outputWidth, int outputHeight) {
    SDL_Rect rect;
    rect.x = x * outputWidth / COLS;
    rect.y = y * outputHeight / ROWS;
    rect.w = ((x+1) * outputWidth / COLS) - rect.x;
    rect.h = ((y+1) * outputHeight / ROWS) - rect.y;
    return rect;
}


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

            SDL_Rect tileRect;
            tileRect.x = x * outputWidth / COLS;
            tileRect.y = y * outputHeight / ROWS;
            tileRect.w = tileWidth;
            tileRect.h = tileHeight;

            for (int i = 0; i < 4; i++) {
                int neighborX = x + dirs[i][0];
                int neighborY = y + dirs[i][1];
                if (!screenCellIsDungeonMap(neighborX, neighborY)) {
                    continue;
                }

                ScreenTile *neighbor = &screenTiles[neighborY][neighborX];
                if (screenTileCanReceiveChasmShadow(neighbor, neighborX, neighborY)) {
                    renderChasmRimBand(renderer, tileRect, dirs[i][0], dirs[i][1]);
                    SDL_Rect neighborRect = screenCellRect(neighborX, neighborY, outputWidth, outputHeight);
                    renderChasmFloorFalloffBand(renderer, neighborRect, -dirs[i][0], -dirs[i][1]);
                }
            }
        }
    }

    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);
}


/// Draws everything on screen.
///
/// OpenGL drivers don't like alternating between different textures too much, so we
/// first draw the background colors then do 4 passes over the tiles, one pass per texture.
///
/// Some video drivers are quite inefficient, notably in virtual machines, so
/// there is a new `--no-gpu` command-line parameter to disable hardware acceleration.
/// The software renderer does not support HiDPI, though.
///
/// To improve performance of the software renderer, we don't redraw the whole screen but
/// only the tiles that have changed recently (which is tracked with ScreenTile::needsRefresh).
/// This works because, unlike the accelerated renderers, the software renderer draws on a
/// single surface and doesn't do double-buffering.
///
void updateScreen() {
    if (!Win) return;

#ifdef BROGUE_SDL_GPU
    updateScreenWithSdlGpu();
    return;
#endif

    SDL_Renderer *renderer = SDL_GetRenderer(Win);
    if (!renderer) {
        renderer = SDL_CreateRenderer(Win, -1, (softwareRendering ? SDL_RENDERER_SOFTWARE : 0));
        if (!renderer) sdlfatal(__FILE__, __LINE__);

        if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) < 0) sdlfatal(__FILE__, __LINE__);

        // see if we ended up using the software renderer or not
        SDL_RendererInfo info;
        if (SDL_GetRendererInfo(renderer, &info) < 0) sdlfatal(__FILE__, __LINE__);
        softwareRendering = (strcmp(info.name, "software") == 0);
    }

    int outputWidth, outputHeight;
    if (SDL_GetRendererOutputSize(renderer, &outputWidth, &outputHeight) < 0) sdlfatal(__FILE__, __LINE__);
    if (outputWidth == 0 || outputHeight == 0) return;

    createTextures(renderer, outputWidth, outputHeight);

    if (!softwareRendering) {
        // black out the frame (double-buffering invalidated it)
        if (SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0) < 0) sdlfatal(__FILE__, __LINE__);
        if (SDL_RenderClear(renderer) < 0) sdlfatal(__FILE__, __LINE__);
    }

    // To please the OpenGL renderer, we'll proceed in 5 steps:
    //  -1. background colors
    //  0.  Textures[0]
    //  1.  Textures[1]
    //  2.  Textures[2]
    //  3.  Textures[3]

    for (int step = -1; step < numTextures; step++) {

        for (int x = 0; x < COLS; x++) {
            int tileWidth = ((x+1) * outputWidth / COLS) - (x * outputWidth / COLS);
            if (tileWidth == 0) continue;

            for (int y = 0; y < ROWS; y++) {
                int tileHeight = ((y+1) * outputHeight / ROWS) - (y * outputHeight / ROWS);
                if (tileHeight == 0) continue;

                ScreenTile *tile = &screenTiles[y][x];
                short visualCharIndex = foggedVisualCharIndex(tile);
                boolean foggedBlankCell = !tile->uiOverlay
                    && tile->fogStatus != FOG_STATUS_VISIBLE
                    && visualCharIndex <= ' '
                    && tile->terrainCharIndex < 256;

                if (step < 0) {
                    if (foggedBlankCell) {
                        continue;
                    }

                    if (!softwareRendering && tile->backRed == 0 && tile->backGreen == 0 && tile->backBlue == 0) {
                        continue; // SDL_RenderClear already painted everything black
                    }

                    SDL_Rect dest;
                    dest.w = tileWidth;
                    dest.h = tileHeight;
                    dest.x = x * outputWidth / COLS;
                    dest.y = y * outputHeight / ROWS;

                    // paint the background
                    if (SDL_SetRenderDrawColor(renderer,
                        round(2.55 * tile->backRed),
                        round(2.55 * tile->backGreen),
                        round(2.55 * tile->backBlue), 255) < 0) sdlfatal(__FILE__, __LINE__);
                    if (SDL_RenderFillRect(renderer, &dest) < 0) sdlfatal(__FILE__, __LINE__);

                } else {
                    int textureIndex = (numTextures < 4 ? 0 : (tileWidth > baseTileWidth ? 1 : 0) + (tileHeight > baseTileHeight ? 2 : 0));
                    if (step != textureIndex) {
                        continue; // this tile uses another texture and gets painted at another step
                    }

                    int variantX = tile->mapX >= 0 ? tile->mapX : x;
                    int variantY = tile->mapY >= 0 ? tile->mapY : y;
                    short charIndex = terrainVariantCharIndex(visualCharIndex, variantX, variantY, tile->depth);
                    short underlayCharIndex = spriteUnderlayCharIndex(tile, x, y);
                    int tileRow    = charIndex / 16;
                    int tileColumn = charIndex % 16;

                    if (tileEmpty[tileRow][tileColumn] && underlayCharIndex == 0) {
                        continue; // there is nothing to draw
                    }

                    SDL_Rect src;
                    src.w = baseTileWidth  + (step == 1 || step == 3 ? 1 : 0);
                    src.h = baseTileHeight + (step == 2 || step == 3 ? 1 : 0);
                    src.x = src.w * tileColumn;
                    src.y = src.h * tileRow;

                    SDL_Rect dest;
                    dest.w = tileWidth;
                    dest.h = tileHeight;
                    dest.x = x * outputWidth / COLS;
                    dest.y = y * outputHeight / ROWS;

                    if (underlayCharIndex > 0) {
                        int underlayRow = underlayCharIndex / 16;
                        int underlayColumn = underlayCharIndex % 16;
                        if (!tileEmpty[underlayRow][underlayColumn]) {
                            short underlayMinimum = charIndex == G_PLAYER_TILE_INDEX ? 70 : 42;
                            setFullColorTileModMinimum(Textures[step], tile->backRed, tile->backGreen, tile->backBlue, underlayMinimum);
                            renderTileIndex(renderer, Textures[step], underlayCharIndex, dest, step);
                        }
                    }

                    if (charIndex == G_PLAYER_TILE_INDEX) {
                        int sourceSize = min(src.w, src.h);
                        int playerSize = min(tileHeight, max(tileWidth, round(tileWidth * 1.9)));
                        src.y += (src.h - sourceSize) / 2;
                        src.w = sourceSize;
                        src.h = sourceSize;
                        dest.x += (tileWidth - playerSize) / 2;
                        dest.y += (tileHeight - playerSize) / 2;
                        dest.w = playerSize;
                        dest.h = playerSize;
                    }

                    // Blend text with its foreground color. Full-color game tiles keep their
                    // source hue and use the foreground only as a neutral brightness level.
                    if (charIndex >= 256) {
                        setFullColorTileModMinimum(Textures[step], tile->foreRed, tile->foreGreen, tile->foreBlue, 42);
                    } else if (SDL_SetTextureColorMod(Textures[step],
                            round(2.55 * tile->foreRed),
                            round(2.55 * tile->foreGreen),
                            round(2.55 * tile->foreBlue)) < 0) sdlfatal(__FILE__, __LINE__);
                    if (SDL_RenderCopy(renderer, Textures[step], &src, &dest) < 0) sdlfatal(__FILE__, __LINE__);
                }
            }
        }
    }

    Uint32 nowMs = SDL_GetTicks();
    updateAmbientParticles(nowMs);
    renderFluidShimmer(renderer, outputWidth, outputHeight, nowMs);
    renderChasmEdgeShadows(renderer, outputWidth, outputHeight);
    renderFogLightOverlay(renderer, outputWidth, outputHeight);
    renderLightHalos(renderer, outputWidth, outputHeight, nowMs);
    renderAmbientParticles(renderer, outputWidth, outputHeight, nowMs);
    SDL_RenderPresent(renderer);

    // the screen is now up to date
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            screenTiles[y][x].needsRefresh = 0;
        }
    }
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

    // get the renderer
    SDL_Renderer *renderer = SDL_GetRenderer(Win);
    if (!renderer) return NULL;

    // get its size
    int outputWidth, outputHeight;
    if (SDL_GetRendererOutputSize(renderer, &outputWidth, &outputHeight) < 0) sdlfatal(__FILE__, __LINE__);
    if (outputWidth == 0 || outputHeight == 0) return NULL;

    // take a screenshot
    SDL_Surface *screenshot = SDL_CreateRGBSurfaceWithFormat(0, outputWidth, outputHeight, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!screenshot) sdlfatal(__FILE__, __LINE__);
    if (SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, screenshot->pixels, outputWidth * 4) < 0) sdlfatal(__FILE__, __LINE__);
    return screenshot;
}
