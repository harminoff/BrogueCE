#ifndef __TILES_H__
#define __TILES_H__

#include <SDL.h>

void initTiles(void);
/* Select the graphical atlas used for tiles.  Pack zero is the current CE
   atlas; pack one is the converted Brogue-AUDIO 174A artwork. */
int getTilePack(void);
const char *getTilePackName(void);
void cycleTilePack(void);
void resizeWindow(int width, int height);
void updateTile(int row, int column, short charIndex,
    short foreRed, short foreGreen, short foreBlue,
    short backRed, short backGreen, short backBlue);
void updateScreen(void);
void resetTiles(void);
SDL_Surface *captureScreen(void);

/* Draw one sprite from the prepared graphical tile atlas.  This is used by
   Android UI elements that need to show the same monster/item tile as the
   dungeon without routing the glyph through the text font atlas. */
int drawTileSprite(SDL_Renderer *renderer, int spriteIndex,
    SDL_Color foreground, const SDL_Rect *destination);

#endif
