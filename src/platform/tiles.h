#ifndef __TILES_H__
#define __TILES_H__

#include <SDL.h>
#include "Rogue.h"

void initTiles(void);
void resizeWindow(int width, int height);
void increaseTileZoom(void);
void decreaseTileZoom(void);
void setTileFlashlightDirection(short direction);
void spawnTileDeathEffect(short mapX, short mapY, short depth,
    short red, short green, short blue, short style);
void spawnTileCombatHitEffect(short mapX, short mapY,
    short sourceMapX, short sourceMapY,
    short depth, short damage,
    short red, short green, short blue);
void spawnTileFootstepEffect(short mapX, short mapY,
    short sourceMapX, short sourceMapY,
    short depth);
windowpos screenPixelToWindowPos(int pixelX, int pixelY);
void updateTile(int row, int column, short charIndex,
    short foreRed, short foreGreen, short foreBlue,
    short backRed, short backGreen, short backBlue);
void updateTileWithContext(int row, int column, short charIndex,
    short foreRed, short foreGreen, short foreBlue,
    short backRed, short backGreen, short backBlue,
    short terrainCharIndex, short mapX, short mapY, short depth,
    short fogStatus, short uiOverlay, short cursorOverlay);
void updateScreen(void);
SDL_Surface *captureScreen(void);

#endif
