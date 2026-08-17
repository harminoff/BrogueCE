#ifndef BROGUE_MOBILE_UI_H
#define BROGUE_MOBILE_UI_H

#include "Rogue.h"

#ifdef BROGUE_ANDROID
#include <SDL.h>

#define MOBILE_CATEGORY_COUNT 8
#define MOBILE_DEFAULT_CATEGORY_COUNT 6
#define MOBILE_STATUS_KEY 0x1F
#define MOBILE_ZOOM_KEY 0x1E
#define MOBILE_SWAP_KEY 0x1D
#define MOBILE_CONTROLLER_SETTINGS_KEY 0x1C
#define MOBILE_LAYOUT_EDITOR_KEY 0x1B
#define MOBILE_LAYOUT_RENAME_KEY 0x1A
#define MOBILE_ENEMY_FEED_KEY 0x19
#define MOBILE_INSPECTION_DIM_KEY 0x18
#define MOBILE_MUSIC_KEY 0x16
#define MOBILE_SFX_KEY 0x15
#define MOBILE_AUDIO_SETTINGS_KEY 0x14
#define MOBILE_ENEMY_FEED_OPACITY_KEY 0x13
#define MOBILE_CATEGORY_NAME_LENGTH 24

/*
 * The mobile UI is deliberately a platform adapter.  It never calls into the
 * game directly; a touch is translated into the same rogueEvent values used
 * by a keyboard or mouse on desktop.  Keeping this contract here makes the
 * controls safe to use while a modal menu, inventory screen, or text prompt
 * owns the normal Brogue input loop.
 */
typedef struct mobileUiLayout {
    SDL_Rect safeArea;
    SDL_Rect gameArea;
    SDL_Rect mapWindow;
    SDL_Rect controlArea;
    SDL_Rect modalTitle;
    SDL_Rect modalBody;
    SDL_Rect modalFooter;
    SDL_Rect category[MOBILE_CATEGORY_COUNT];
    SDL_Rect pad[9];
    SDL_Rect listRows[8];
    SDL_Rect listPrevious;
    SDL_Rect listCancel;
    SDL_Rect listNext;
    short listRowCount;
    boolean portrait;
} mobileUiLayout;

void mobileUiSetInsets(int left, int top, int right, int bottom);
/* Display-cutout rectangles are kept separate from global system-bar insets.
 * This lets the landscape console avoid a notch locally while the game map
 * still uses the full edge-to-edge canvas.  Each rectangle is left, top,
 * right, bottom in window coordinates. */
void mobileUiSetCutouts(const int *rects, int rectCount);
void mobileUiUpdateLayout(int width, int height);
const mobileUiLayout *mobileUiGetLayout(void);
const SDL_Rect *mobileUiGetMapWindow(void);
void mobileUiBeginButtonList(brogueButton *buttons, short buttonCount);
void mobileUiEndButtonList(void);
boolean mobileUiButtonListActive(void);
void mobileUiSetNextButtonListContext(const char *title, const char *body);
void mobileUiSetButtonListContext(const char *title, const char *body);
void mobileUiBeginTextScreen(const char *title, const char *body);
void mobileUiEndTextScreen(void);
boolean mobileUiTextScreenActive(void);
void mobileUiBeginTextPrompt(const char *title, const char *prompt, const char *input,
                             boolean numeric);
void mobileUiUpdateTextPrompt(const char *input);
void mobileUiGetPendingCategoryName(char *destination, short size);
void mobileUiCompleteCategoryRename(const char *name);
void mobileUiEndTextPrompt(void);
boolean mobileUiTextPromptActive(void);
boolean mobileUiNumericPromptActive(void);
void mobileUiBeginAcknowledgment(void);
void mobileUiEndAcknowledgment(void);
boolean mobileUiAcknowledgmentActive(void);
void mobileUiBeginInspection(void);
void mobileUiEndInspection(void);
void mobileUiSetInspectionText(const char *text);
int mobileUiGetInspectionDimPercent(void);
void mobileUiSetInspectionDimPercent(int percent);
int mobileUiGetEnemyFeedTransparencyPercent(void);
void mobileUiSetEnemyFeedTransparencyPercent(int percent);
void mobileUiBeginPlaybackProgress(unsigned long current, unsigned long total);
void mobileUiUpdatePlaybackProgress(unsigned long current, unsigned long total);
void mobileUiEndPlaybackProgress(void);
void mobileUiBeginTargeting(const char *action);
void mobileUiEndTargeting(void);
boolean mobileUiTargetingActive(void);
boolean mobileUiHandleTouchDown(float normalizedX, float normalizedY, rogueEvent *event);
boolean mobileUiHandleTouchUp(float normalizedX, float normalizedY, rogueEvent *event);
boolean mobileUiHandleControllerEvent(const SDL_Event *source, rogueEvent *event);
boolean mobileUiPollRepeat(rogueEvent *event);
boolean mobileUiHandleBack(rogueEvent *event);
void mobileUiCancelTouches(void);
void mobileUiReleaseRendererResources(void);
void mobileUiDraw(SDL_Renderer *renderer);

#endif /* BROGUE_ANDROID */

#endif /* BROGUE_MOBILE_UI_H */
