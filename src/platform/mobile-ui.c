#include "mobile-ui.h"

#ifdef BROGUE_ANDROID

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "GlobalsBase.h"
#include "platform.h"

static mobileUiLayout layout;
static int insetLeft, insetTop, insetRight, insetBottom;
static int activeCategory;
static boolean repeatActive;
static char repeatKey;
static Uint32 repeatAt;
static brogueButton *buttonList;
static short buttonListCount;
static short buttonListPage;
static short buttonListPressed;
static boolean buttonListCancelPressed;
static boolean buttonListActive;
static char buttonListTitle[64];
static char buttonListBody[TEXT_MAX_LENGTH];
static char nextButtonListTitle[64];
static char nextButtonListBody[TEXT_MAX_LENGTH];
static boolean nextButtonListContext;
static boolean buttonListAwaitingFreshTouch;
static boolean textScreenActive;
static char textScreenTitle[64];
static char textScreenBody[TEXT_MAX_LENGTH * 4];
static short textScreenPage;
static short textScreenPages = 1;
static boolean textScreenAwaitingFreshTouch;
static boolean acknowledgmentActive;
static boolean textPromptActive;
static boolean numericPromptActive;
static char textPromptTitle[64];
static char textPromptBody[TEXT_MAX_LENGTH];
static char textPromptInput[TEXT_MAX_LENGTH];
static boolean inspectionMode;
/* Monster descriptions can contain the same long-form combat explanation as
 * the desktop info panel.  Keep the complete text here; the renderer is
 * responsible for wrapping it into the available mobile surface. */
static char inspectionText[TEXT_MAX_LENGTH * 4];
static pos inspectionTextLoc = { -1, -1 };
static boolean targetingMode;
static char targetingAction[64];
static int targetingPreviousCategory;
static boolean playbackProgressActive;
static unsigned long playbackProgressCurrent;
static unsigned long playbackProgressTotal;
static boolean uiTouchActive;
static short padPressed = -1;
static short categoryPressed = -1;
static SDL_Texture *mobileFontTexture;
static SDL_Texture *mobileClassicFontTexture;
static SDL_Renderer *mobileFontRenderer;
static boolean mobileUseClassicFont;
static short mobileMapCropX = -1;
static short mobileMapCropY = -1;
static short mobileMapCropWidth = -1;
static short mobileMapCropHeight = -1;

/* Controller input is kept in this adapter so it can feed the same
 * rogueEvent contract as touch and keyboard input.  The left stick previews
 * a cell first; the confirm button then commits the move. */
static SDL_GameController *controllerHandle;
static SDL_JoystickID controllerInstance = -1;
static boolean controllerNavigationActive;
static boolean controllerStickEngaged;
static char controllerDirectionKey;
static char controllerPendingKey;
static Sint16 controllerAxisX;
static Sint16 controllerAxisY;
static boolean controllerConfirmHeld;
static boolean controllerMoveHoldActive;
static Uint32 controllerConfirmAt;
static Uint32 controllerMoveRepeatAt;
static short controllerPadFocus = 4;
static boolean controllerPadFocusArmed;
static short controllerButtonFocus;
static short controllerPromptFocus = 11;

#define MOBILE_CONTROLLER_DEADZONE 9000
#define MOBILE_CONTROLLER_HOLD_DELAY 350
#define MOBILE_CONTROLLER_REPEAT 85

#define MOBILE_BUTTON_ROWS 8

/* The Oryx tile sheet uses 128 x 232 pixel cells.  Keep the viewport math
   tied to that source aspect instead of a rounded visual estimate. */
#define MOBILE_TILE_ASPECT (128.0f / 232.0f)

/* Display -> Zoom cycles these values without changing the tile aspect. The
   middle value preserves the current 1.25x presentation in both portrait and
   landscape; keeping the setting shared prevents orientation changes from
   silently resetting the player's chosen map scale. */
static const float mobileZoomLevels[] = { 1.00f, 1.15f, 1.25f, 1.40f, 1.55f };
static unsigned int mobileZoomIndex = 2;
static boolean mobileLandscapeControllerLeft;
#define MOBILE_ZOOM_LEVEL_COUNT \
    (sizeof(mobileZoomLevels) / sizeof(mobileZoomLevels[0]))

static void trimButtonLabel(const char *source, char *destination, size_t size);
static short buttonListVisibleCount(void);
static int clampInt(int value, int low, int high);
static int wrappedTextLineCount(const char *source, const SDL_Rect *rect,
                                boolean classicFont, int *scaleOut);
static float mobileZoomFactor(void);
static void mobileUiCycleZoom(void);
static void mobileUiToggleControllerSide(void);
static void setKeyEvent(rogueEvent *event, long key);
static void setUiConsumedEvent(rogueEvent *event);
static boolean mobileUiControllerModalActive(void);
static char controllerDirectionKeyForVector(int dx, int dy);
static boolean controllerAxisDirection(Sint16 rawX, Sint16 rawY,
                                       int *dx, int *dy);
static void controllerResetHold(void);
static void controllerSetButtonFocus(void);
static boolean controllerMoveButtonFocus(int dx, int dy, rogueEvent *event);
static boolean controllerMoveTextScreen(int dx, int dy, rogueEvent *event);
static boolean controllerMoveNumericPrompt(int dx, int dy, rogueEvent *event);
static boolean controllerMovePadFocus(int dx, int dy, rogueEvent *event);
static boolean controllerActivatePad(rogueEvent *event);
static boolean controllerActivateButtonList(rogueEvent *event);
static boolean controllerCycleCategory(int delta, rogueEvent *event);
static void controllerBeginCursor(rogueEvent *event, char initialKey);

static boolean mainMenuPresentation(void) {
    return buttonListActive && !rogue.gameInProgress
        && strcmp(buttonListTitle, "BROGUE") == 0
        && buttonListVisibleCount() == 4;
}

static boolean inventoryPresentation(void) {
    return buttonListActive && strcmp(buttonListTitle, "INVENTORY") == 0;
}

static boolean itemDetailsPresentation(void) {
    return buttonListActive && strcmp(buttonListTitle, "ITEM DETAILS") == 0;
}

static boolean messageArchivePresentation(void) {
    return textScreenActive && strcmp(textScreenTitle, "MESSAGES") == 0;
}

static boolean buttonListHasCancel(void) {
    return inventoryPresentation() || itemDetailsPresentation();
}

static const char *buttonListCancelLabel(void) {
    if (itemDetailsPresentation()) return "BACK";
    return strstr(buttonListBody, "Choose an item") ? "CANCEL" : "CLOSE";
}

/* SDL gives this renderer physical pixels, while Android design guidance is
 * expressed in density-independent pixels. Derive a conservative density from
 * the safe viewport so the same 48-56dp interaction rhythm survives phones,
 * tablets, portrait, and landscape without adding a Java-side layout system. */
static int mobileDensity10(int width, int height) {
    return clampInt(min(width * 10 / 360, height * 10 / 720), 10, 40);
}

static int mobileDp(int dp, int density10) {
    return max(1, dp * density10 / 10);
}

static void copyMobileText(char *destination, size_t size, const char *source) {
    if (!destination || size == 0) return;
    snprintf(destination, size, "%s", source ? source : "");
}

static boolean isYesNoList(brogueButton *buttons, short buttonCount) {
    if (!buttons || buttonCount != 2) return false;
    char first[BUTTON_TEXT_SIZE], second[BUTTON_TEXT_SIZE];
    trimButtonLabel(buttons[0].text, first, sizeof(first));
    trimButtonLabel(buttons[1].text, second, sizeof(second));
    for (size_t i = 0; first[i]; i++) first[i] = (char)toupper((unsigned char)first[i]);
    for (size_t i = 0; second[i]; i++) second[i] = (char)toupper((unsigned char)second[i]);
    return strstr(first, "YES") && strstr(second, "NO");
}

/* Six focused groups mirror IVAN's thumb-friendly side rails while keeping
 * every command on Brogue's existing keyboard/event path. Zeroes are
 * intentional disabled cells; they provide spacing without inventing input. */
static const char categoryKeys[MOBILE_CATEGORY_COUNT][9] = {
    {
        UPLEFT_KEY, UP_KEY, UPRIGHT_KEY,
        LEFT_KEY, REST_KEY, RIGHT_KEY,
        DOWNLEFT_KEY, DOWN_KEY, DOWNRIGHT_KEY
    },
    {
        RETURN_KEY, SEARCH_KEY, REST_KEY,
        AUTO_REST_KEY, ASCEND_KEY, DESCEND_KEY,
        MESSAGE_ARCHIVE_KEY, AUTOPLAY_KEY, EXPLORE_KEY
    },
    {
        INVENTORY_KEY, APPLY_KEY, EQUIP_KEY,
        UNEQUIP_KEY, THROW_KEY, DROP_KEY,
        RETHROW_KEY, CALL_KEY, SWAP_KEY
    },
    {
        MOBILE_STATUS_KEY, DISCOVERIES_KEY, FEATS_KEY,
        0, BROGUE_HELP_KEY, 0,
        0, 0, 0
    },
    {
        TRUE_COLORS_KEY, STEALTH_RANGE_KEY, GRAPHICS_KEY,
        MOBILE_ZOOM_KEY, 0, 0,
        0, 0, 0
    },
    {
        RELABEL_KEY, CREATE_ITEM_MONSTER_KEY, 0,
        MOBILE_SWAP_KEY, SAVE_GAME_KEY, 0,
        0, 0, QUIT_KEY
    }
};

static const char *categoryShortLabels[MOBILE_CATEGORY_COUNT] = {
    "Move", "Explore", "Items", "Info", "Display", "System"
};

static const char *padLabels[MOBILE_CATEGORY_COUNT][9] = {
    { "NW", "Up", "NE", "Left", "Wait", "Right", "SW", "Down", "SE" },
    { "Inspect", "Search", "Wait", "Rest", "Up", "Down", "Messages", "Autoplay", "Auto" },
    { "Inv", "Apply", "Equip", "Remove", "Throw", "Drop", "Rethrow", "Call", "Swap" },
    { "Status", "Discover", "Feats", "", "Help", "", "", "", "" },
    { "Colors", "Stealth", "Graphics", "Zoom", "", "", "", "", "" },
    { "Relabel", "Create", "", "Swap", "Save", "", "", "", "Quit" }
};

static int clampInt(int value, int low, int high) {
    return value < low ? low : (value > high ? high : value);
}

static float mobileZoomFactor(void) {
    return mobileZoomLevels[clampInt((int)mobileZoomIndex, 0,
                                     (int)MOBILE_ZOOM_LEVEL_COUNT - 1)];
}

static void mobileUiCycleZoom(void) {
    mobileZoomIndex = (mobileZoomIndex + 1) % MOBILE_ZOOM_LEVEL_COUNT;
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

static void mobileUiToggleControllerSide(void) {
    mobileLandscapeControllerLeft = !mobileLandscapeControllerLeft;
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

static boolean inRect(const SDL_Rect *rect, int x, int y) {
    return x >= rect->x && y >= rect->y
        && x < rect->x + rect->w && y < rect->y + rect->h;
}

static void clearEvent(rogueEvent *event) {
    if (!event) return;
    event->eventType = EVENT_ERROR;
    event->param1 = -1;
    event->param2 = -1;
    event->controlKey = false;
    event->shiftKey = false;
}

void mobileUiBeginButtonList(brogueButton *buttons, short buttonCount) {
    short nextCount = max(0, buttonCount);
    /* The animated title loop can present the same button array again between
       a human finger-down and finger-up. Treat that as a redraw, not a new
       modal: resetting the fresh-touch guard here makes ordinary-duration
       taps look like stale releases. A queued context marks a genuinely new
       surface and must still take the full initialization path. */
    if (buttonListActive && buttonList == buttons
        && buttonListCount == nextCount && !nextButtonListContext) {
        return;
    }
    buttonList = buttons;
    buttonListCount = nextCount;
    buttonListPage = 0;
    buttonListPressed = -1;
    buttonListCancelPressed = false;
    buttonListActive = true;
    buttonListAwaitingFreshTouch = true;
    if (nextButtonListContext) {
        copyMobileText(buttonListTitle, sizeof(buttonListTitle), nextButtonListTitle);
        copyMobileText(buttonListBody, sizeof(buttonListBody), nextButtonListBody);
    } else {
        buttonListTitle[0] = '\0';
        buttonListBody[0] = '\0';
    }
    if (!buttonListTitle[0]) {
        const char *automaticTitle = rogue.gameInProgress ? "CHOOSE ACTION" : "BROGUE";
        if (buttonListBody[0]) {
            automaticTitle = isYesNoList(buttons, buttonCount) ? "CONFIRM"
                : (buttonListVisibleCount() == 1 ? "NOTICE" : "CHOOSE");
        }
        copyMobileText(buttonListTitle, sizeof(buttonListTitle), automaticTitle);
    }
    nextButtonListContext = false;
    nextButtonListTitle[0] = '\0';
    nextButtonListBody[0] = '\0';
    textScreenActive = false;
    textPromptActive = false;
    padPressed = -1;
    categoryPressed = -1;
    uiTouchActive = false;
    repeatActive = false;
    controllerButtonFocus = 0;
    controllerPadFocus = 4;
    controllerPadFocusArmed = false;
    controllerPendingKey = 0;
    controllerResetHold();
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

void mobileUiEndButtonList(void) {
    buttonList = NULL;
    buttonListCount = 0;
    buttonListPage = 0;
    buttonListPressed = -1;
    buttonListCancelPressed = false;
    buttonListActive = false;
    buttonListAwaitingFreshTouch = false;
    buttonListTitle[0] = '\0';
    buttonListBody[0] = '\0';
    padPressed = -1;
    categoryPressed = -1;
    uiTouchActive = false;
    repeatActive = false;
    controllerButtonFocus = 0;
    controllerPadFocusArmed = false;
    controllerPendingKey = 0;
    controllerResetHold();
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

void mobileUiBeginInspection(void) {
    inspectionText[0] = '\0';
    inspectionTextLoc = INVALID_POS;
    inspectionMode = true;
}

void mobileUiEndInspection(void) {
    inspectionMode = false;
    inspectionText[0] = '\0';
    inspectionTextLoc = INVALID_POS;
}

void mobileUiSetInspectionText(const char *text) {
    copyMobileText(inspectionText, sizeof(inspectionText), text);
    inspectionTextLoc = rogue.cursorLoc;
}

void mobileUiBeginPlaybackProgress(unsigned long current, unsigned long total) {
    playbackProgressActive = true;
    playbackProgressCurrent = current;
    playbackProgressTotal = max(1UL, total);
    mobileUiCancelTouches();
}

void mobileUiUpdatePlaybackProgress(unsigned long current, unsigned long total) {
    playbackProgressCurrent = current;
    playbackProgressTotal = max(1UL, total);
}

void mobileUiEndPlaybackProgress(void) {
    playbackProgressActive = false;
    playbackProgressCurrent = 0;
    playbackProgressTotal = 0;
}

void mobileUiBeginTargeting(const char *action) {
    targetingPreviousCategory = activeCategory;
    targetingMode = true;
    copyMobileText(targetingAction, sizeof(targetingAction), action && action[0] ? action : "TARGET");
    inspectionMode = false;
    inspectionText[0] = '\0';
    inspectionTextLoc = INVALID_POS;
    activeCategory = 0;
    mobileUiCancelTouches();
}

void mobileUiEndTargeting(void) {
    targetingMode = false;
    targetingAction[0] = '\0';
    activeCategory = clampInt(targetingPreviousCategory, 0, MOBILE_CATEGORY_COUNT - 1);
    mobileUiCancelTouches();
}

boolean mobileUiTargetingActive(void) {
    return targetingMode;
}

boolean mobileUiButtonListActive(void) {
    return buttonListActive && buttonList && buttonListCount > 0;
}

void mobileUiSetNextButtonListContext(const char *title, const char *body) {
    if (!nextButtonListContext || title) {
        copyMobileText(nextButtonListTitle, sizeof(nextButtonListTitle), title);
    }
    if (!nextButtonListContext || body) {
        copyMobileText(nextButtonListBody, sizeof(nextButtonListBody), body);
    }
    nextButtonListContext = true;
}

void mobileUiSetButtonListContext(const char *title, const char *body) {
    if (!buttonListActive) {
        mobileUiSetNextButtonListContext(title, body);
        return;
    }
    if (title) copyMobileText(buttonListTitle, sizeof(buttonListTitle), title);
    if (body) copyMobileText(buttonListBody, sizeof(buttonListBody), body);
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

void mobileUiBeginTextScreen(const char *title, const char *body) {
    textScreenActive = true;
    textPromptActive = false;
    buttonListActive = false;
    copyMobileText(textScreenTitle, sizeof(textScreenTitle), title && title[0] ? title : "INFORMATION");
    copyMobileText(textScreenBody, sizeof(textScreenBody), body);
    textScreenPage = 0;
    textScreenPages = 1;
    textScreenAwaitingFreshTouch = true;
    controllerResetHold();
    mobileUiCancelTouches();
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

void mobileUiEndTextScreen(void) {
    textScreenActive = false;
    textScreenBody[0] = '\0';
    textScreenPage = 0;
    textScreenPages = 1;
    textScreenAwaitingFreshTouch = false;
    mobileUiCancelTouches();
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

boolean mobileUiTextScreenActive(void) {
    return textScreenActive;
}

void mobileUiBeginAcknowledgment(void) {
    acknowledgmentActive = true;
    /* Do not let the release from the command that caused the notice dismiss
     * it. A complete, fresh tap is required to emit Brogue's Space key. */
    mobileUiCancelTouches();
}

void mobileUiEndAcknowledgment(void) {
    acknowledgmentActive = false;
    mobileUiCancelTouches();
}

boolean mobileUiAcknowledgmentActive(void) {
    return acknowledgmentActive;
}

void mobileUiBeginTextPrompt(const char *title, const char *prompt, const char *input,
                             boolean numeric) {
    textPromptActive = true;
    numericPromptActive = numeric;
    textScreenActive = false;
    buttonListActive = false;
    copyMobileText(textPromptTitle, sizeof(textPromptTitle), title && title[0] ? title : "ENTER TEXT");
    copyMobileText(textPromptBody, sizeof(textPromptBody), prompt);
    copyMobileText(textPromptInput, sizeof(textPromptInput), input);
    controllerPromptFocus = numeric ? 11 : 0;
    controllerResetHold();
    mobileUiCancelTouches();
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

void mobileUiUpdateTextPrompt(const char *input) {
    copyMobileText(textPromptInput, sizeof(textPromptInput), input);
}

void mobileUiEndTextPrompt(void) {
    textPromptActive = false;
    numericPromptActive = false;
    textPromptBody[0] = '\0';
    textPromptInput[0] = '\0';
    mobileUiCancelTouches();
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
}

boolean mobileUiTextPromptActive(void) {
    return textPromptActive;
}

boolean mobileUiNumericPromptActive(void) {
    return textPromptActive && numericPromptActive;
}

static short buttonListPageCount(void) {
    short visibleCount = 0;
    for (short i = 0; i < buttonListCount; i++) {
        if ((buttonList[i].flags & B_DRAW)
            && (buttonList[i].flags & B_ENABLED)
            && buttonList[i].hotkey[0] != 0) {
            visibleCount++;
        }
    }
    return max(1, (visibleCount + MOBILE_BUTTON_ROWS - 1) / MOBILE_BUTTON_ROWS);
}

static short buttonListPageStart(void) {
    return buttonListPage * MOBILE_BUTTON_ROWS;
}

static short buttonListVisibleCount(void) {
    short count = 0;
    for (short i = 0; i < buttonListCount; i++) {
        if ((buttonList[i].flags & B_DRAW)
            && (buttonList[i].flags & B_ENABLED)
            && buttonList[i].hotkey[0] != 0) {
            count++;
        }
    }
    return count;
}

static short buttonListIndexForVisiblePosition(short visiblePosition) {
    short position = 0;
    for (short i = 0; i < buttonListCount; i++) {
        if (!(buttonList[i].flags & B_DRAW)
            || !(buttonList[i].flags & B_ENABLED)
            || buttonList[i].hotkey[0] == 0) {
            continue;
        }
        if (position == visiblePosition) return i;
        position++;
    }
    return -1;
}

static boolean buttonListRowEnabled(short index) {
    return index >= 0 && index < buttonListCount
        && (buttonList[index].flags & B_DRAW)
        && (buttonList[index].flags & B_ENABLED)
        && buttonList[index].hotkey[0] != 0;
}

static short buttonListRowAt(int x, int y) {
    if (!mobileUiButtonListActive()) return -1;
    for (short i = 0; i < layout.listRowCount; i++) {
        if (inRect(&layout.listRows[i], x, y)) {
            return buttonListIndexForVisiblePosition((short)(buttonListPageStart() + i));
        }
    }
    return -1;
}

static void trimButtonLabel(const char *source, char *destination, size_t size) {
    size_t out = 0;
    boolean inEscape = false;
    int escapeBytes = 0;
    if (!source || !destination || size == 0) return;
    for (size_t i = 0; source[i] && out + 1 < size; i++) {
        unsigned char c = (unsigned char)source[i];
        if (inEscape) {
            /* Encoded color components are arbitrary bytes and may equal the
             * escape marker themselves, so finish the current escape before
             * looking for the beginning of another one. */
            if (--escapeBytes == 0) inEscape = false;
            continue;
        }
        if (c == COLOR_ESCAPE) {
            inEscape = true;
            escapeBytes = 3;
            continue;
        }
        if (c == '*') c = ' ';
        destination[out++] = (char)c;
    }
    destination[out] = '\0';
    while (out > 0 && isspace((unsigned char)destination[out - 1])) {
        destination[--out] = '\0';
    }
}

static boolean mobileInspectionActive(void) {
    /* inspectionMode bridges the frame between the touch command and
       Brogue consuming Return. Once the canonical cursor is live it becomes
       the sole source of truth, so finishing/selecting cannot leave the
       mobile shell stuck in its directional presentation. */
    if (inspectionMode && rogue.cursorMode) inspectionMode = false;
    return rogue.cursorMode || inspectionMode;
}

static char keyForPad(int index) {
    if (targetingMode) {
        return index == 4 ? RETURN_KEY : categoryKeys[0][clampInt(index, 0, 8)];
    }
    if (rogue.playbackMode && activeCategory == 0) {
        static const char playbackKeys[9] = {
            ASCEND_KEY, UP_KEY, DESCEND_KEY,
            LEFT_KEY, ACKNOWLEDGE_KEY, RIGHT_KEY,
            INVENTORY_KEY, DOWN_KEY, BROGUE_HELP_KEY
        };
        return playbackKeys[clampInt(index, 0, 8)];
    }
    if (mobileInspectionActive()) {
        return index == 4 ? RETURN_KEY : categoryKeys[0][clampInt(index, 0, 8)];
    }
    char key = categoryKeys[clampInt(activeCategory, 0, MOBILE_CATEGORY_COUNT - 1)]
                   [clampInt(index, 0, 8)];
    if (activeCategory == 5 && index == 1 && !WIZARD_MODE) return 0;
    return key;
}

static boolean mobileUiControllerModalActive(void) {
    return buttonListActive || textScreenActive || textPromptActive
        || acknowledgmentActive || playbackProgressActive;
}

static char controllerDirectionKeyForVector(int dx, int dy) {
    if (dx < 0 && dy < 0) return UPLEFT_KEY;
    if (dx == 0 && dy < 0) return UP_KEY;
    if (dx > 0 && dy < 0) return UPRIGHT_KEY;
    if (dx < 0 && dy == 0) return LEFT_KEY;
    if (dx > 0 && dy == 0) return RIGHT_KEY;
    if (dx < 0 && dy > 0) return DOWNLEFT_KEY;
    if (dx == 0 && dy > 0) return DOWN_KEY;
    if (dx > 0 && dy > 0) return DOWNRIGHT_KEY;
    return 0;
}

static boolean controllerAxisDirection(Sint16 rawX, Sint16 rawY,
                                       int *dx, int *dy) {
    int x = (int)rawX;
    int y = (int)rawY;
    int ax = abs(x), ay = abs(y);
    if (max(ax, ay) < MOBILE_CONTROLLER_DEADZONE) {
        if (dx) *dx = 0;
        if (dy) *dy = 0;
        return false;
    }

    if (ax > ay * 2) {
        if (dx) *dx = x < 0 ? -1 : 1;
        if (dy) *dy = 0;
    } else if (ay > ax * 2) {
        if (dx) *dx = 0;
        if (dy) *dy = y < 0 ? -1 : 1;
    } else {
        if (dx) *dx = x < 0 ? -1 : 1;
        if (dy) *dy = y < 0 ? -1 : 1;
    }
    return true;
}

static void controllerResetHold(void) {
    controllerConfirmHeld = false;
    controllerMoveHoldActive = false;
    controllerConfirmAt = 0;
    controllerMoveRepeatAt = 0;
}

static void controllerSetButtonFocus(void) {
    short visibleCount = buttonListVisibleCount();
    if (visibleCount <= 0) {
        controllerButtonFocus = -1;
        return;
    }
    controllerButtonFocus = (short)clampInt(controllerButtonFocus, 0,
                                            visibleCount - 1);
}

static boolean controllerMoveButtonFocus(int dx, int dy, rogueEvent *event) {
    if (!mobileUiButtonListActive()) return false;
    controllerSetButtonFocus();
    short visibleCount = buttonListVisibleCount();
    if (visibleCount <= 0) {
        setUiConsumedEvent(event);
        return true;
    }

    int delta = dy;
    if (dx != 0 && buttonListPageCount() > 1) {
        delta = dx > 0 ? MOBILE_BUTTON_ROWS : -MOBILE_BUTTON_ROWS;
    }
    if (delta == 0) {
        setUiConsumedEvent(event);
        return true;
    }

    controllerButtonFocus = (short)clampInt(controllerButtonFocus + delta,
                                            0, visibleCount - 1);
    buttonListPage = (short)clampInt(controllerButtonFocus / MOBILE_BUTTON_ROWS,
                                     0, buttonListPageCount() - 1);
    mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                         layout.safeArea.h + insetTop + insetBottom);
    setUiConsumedEvent(event);
    return true;
}

static boolean controllerMoveTextScreen(int dx, int dy, rogueEvent *event) {
    if (!mobileUiTextScreenActive()) return false;
    if (dx < 0 && textScreenPage > 0) textScreenPage--;
    else if (dx > 0 && textScreenPage + 1 < textScreenPages) textScreenPage++;
    (void)dy;
    setUiConsumedEvent(event);
    return true;
}

static boolean controllerMoveNumericPrompt(int dx, int dy, rogueEvent *event) {
    if (!mobileUiNumericPromptActive()) return false;
    short row = controllerPromptFocus / 3;
    short col = controllerPromptFocus % 3;
    if (dx) col = (short)clampInt(col + (dx > 0 ? 1 : -1), 0, 2);
    if (dy) row = (short)clampInt(row + (dy > 0 ? 1 : -1), 0, 3);
    controllerPromptFocus = (short)(row * 3 + col);
    setUiConsumedEvent(event);
    return true;
}

static boolean controllerMovePadFocus(int dx, int dy, rogueEvent *event) {
    if (!rogue.gameInProgress || targetingMode || mobileInspectionActive()) return false;
    short row = controllerPadFocus / 3;
    short col = controllerPadFocus % 3;
    if (dx) col = (short)clampInt(col + (dx > 0 ? 1 : -1), 0, 2);
    if (dy) row = (short)clampInt(row + (dy > 0 ? 1 : -1), 0, 2);

    short candidate = (short)(row * 3 + col);
    if (keyForPad(candidate) == 0) {
        /* Disabled cells are deliberate spacing in the mobile grid. Keep a
           controller focus on a real command by searching along the same
           direction before giving up. */
        int searchRow = row, searchCol = col;
        for (int step = 0; step < 3 && keyForPad(candidate) == 0; step++) {
            searchRow = clampInt(searchRow + dy, 0, 2);
            searchCol = clampInt(searchCol + dx, 0, 2);
            candidate = (short)(searchRow * 3 + searchCol);
        }
    }
    if (keyForPad(candidate) != 0) {
        controllerPadFocus = candidate;
        controllerPadFocusArmed = true;
    }
    setUiConsumedEvent(event);
    return true;
}

static boolean controllerActivateButtonList(rogueEvent *event) {
    if (!mobileUiButtonListActive()) return false;
    controllerSetButtonFocus();
    short index = buttonListIndexForVisiblePosition(controllerButtonFocus);
    if (buttonListRowEnabled(index)) setKeyEvent(event, buttonList[index].hotkey[0]);
    else setUiConsumedEvent(event);
    return true;
}

static boolean controllerActivatePad(rogueEvent *event) {
    char key = keyForPad(controllerPadFocus);
    if (key == MOBILE_ZOOM_KEY) {
        mobileUiCycleZoom();
        setUiConsumedEvent(event);
    } else if (key == MOBILE_SWAP_KEY) {
        mobileUiToggleControllerSide();
        setUiConsumedEvent(event);
    } else if (key) {
        setKeyEvent(event, key);
    } else {
        setUiConsumedEvent(event);
    }
    return true;
}

static boolean controllerCycleCategory(int delta, rogueEvent *event) {
    if (targetingMode || mobileInspectionActive()) return false;
    activeCategory = (activeCategory + delta + MOBILE_CATEGORY_COUNT)
        % MOBILE_CATEGORY_COUNT;
    controllerPadFocus = 4;
    setUiConsumedEvent(event);
    return true;
}

static void controllerBeginCursor(rogueEvent *event, char initialKey) {
    /* Reuse Brogue's native mouse-inspection path.  A bare Return only toggles
       cursorMode; the mouse path also enters mainInputLoop, where directional
       events are interpreted as cursor steps and Return confirms the target. */
    inspectionMode = true;
    inspectionText[0] = '\0';
    inspectionTextLoc = INVALID_POS;
    controllerPendingKey = initialKey;
    repeatActive = false;
    clearEvent(event);
    event->eventType = MOUSE_UP;
    event->param1 = mapToWindowX(player.loc.x);
    event->param2 = mapToWindowY(player.loc.y);
}

static const char *mobileUrgentStatusLabel(int status) {
    switch (status) {
        case STATUS_WEAKENED: return "WEAKENED";
        case STATUS_HALLUCINATING: return "HALLUCINATING";
        case STATUS_SLOWED: return "SLOWED";
        case STATUS_CONFUSED: return "CONFUSED";
        case STATUS_BURNING: return "BURNING";
        case STATUS_PARALYZED: return "PARALYZED";
        case STATUS_POISONED: return "POISONED";
        case STATUS_STUCK: return "STUCK";
        case STATUS_NAUSEOUS: return "NAUSEOUS";
        case STATUS_DISCORDANT: return "DISCORDANT";
        case STATUS_MAGICAL_FEAR: return "FRIGHTENED";
        case STATUS_ENTRANCED: return "ENTRANCED";
        case STATUS_DARKNESS: return "DARKENED";
        default: return NULL;
    }
}

static void setKeyEvent(rogueEvent *event, long key) {
    clearEvent(event);
    event->eventType = KEYSTROKE;
    event->param1 = key;
}

/* A category change, page turn, or touch release is consumed by the mobile
 * shell rather than Brogue's simulation.  Leave the event as EVENT_ERROR so
 * pollBrogueEvent keeps polling instead of returning a fabricated game event;
 * the Android SDL bridge explicitly treats this value as "handled, no event". */
static void setUiConsumedEvent(rogueEvent *event) {
    clearEvent(event);
}

static int numericPromptKeyAt(int x, int y) {
    int density10 = mobileDensity10(layout.safeArea.w, layout.safeArea.h);
    int gap = mobileDp(6, density10);
    int promptHeight = max(80, layout.modalBody.h * 28 / 100);
    int fieldHeight = clampInt(layout.modalBody.h / 7,
                               mobileDp(48, density10), mobileDp(68, density10));
    int fieldY = layout.modalBody.y + promptHeight + mobileDp(12, density10);
    int keypadY = fieldY + fieldHeight + mobileDp(10, density10);
    int keypadHeight = max(1, layout.modalBody.y + layout.modalBody.h - keypadY);
    int keyWidth = max(1, (layout.modalBody.w - 2 * gap) / 3);
    int keyHeight = max(1, (keypadHeight - 3 * gap) / 4);
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 3; col++) {
            SDL_Rect key = {
                layout.modalBody.x + col * (keyWidth + gap),
                keypadY + row * (keyHeight + gap),
                keyWidth, keyHeight
            };
            if (inRect(&key, x, y)) return row * 3 + col;
        }
    }
    return -1;
}

static void numericPromptKeyRect(int index, SDL_Rect *key) {
    int density10 = mobileDensity10(layout.safeArea.w, layout.safeArea.h);
    int gap = mobileDp(6, density10);
    int promptHeight = max(80, layout.modalBody.h * 28 / 100);
    int fieldHeight = clampInt(layout.modalBody.h / 7,
                               mobileDp(48, density10), mobileDp(68, density10));
    int fieldY = layout.modalBody.y + promptHeight + mobileDp(12, density10);
    int keypadY = fieldY + fieldHeight + mobileDp(10, density10);
    int keypadHeight = max(1, layout.modalBody.y + layout.modalBody.h - keypadY);
    int keyWidth = max(1, (layout.modalBody.w - 2 * gap) / 3);
    int keyHeight = max(1, (keypadHeight - 3 * gap) / 4);
    int row = index / 3;
    int col = index % 3;
    *key = (SDL_Rect){
        layout.modalBody.x + col * (keyWidth + gap),
        keypadY + row * (keyHeight + gap),
        keyWidth, keyHeight
    };
}

void mobileUiSetInsets(int left, int top, int right, int bottom) {
    insetLeft = max(0, left);
    insetTop = max(0, top);
    insetRight = max(0, right);
    insetBottom = max(0, bottom);
    if (layout.safeArea.w > 0 && layout.safeArea.h > 0) {
        mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                             layout.safeArea.h + insetTop + insetBottom);
    }
}

void mobileUiUpdateLayout(int width, int height) {
    memset(&layout, 0, sizeof(layout));
    int safeWidth = max(1, width - insetLeft - insetRight);
    int safeHeight = max(1, height - insetTop - insetBottom);
    int margin = max(8, min(24, min(safeWidth, safeHeight) / 45));
    layout.safeArea = (SDL_Rect){ insetLeft, insetTop, safeWidth, safeHeight };
    layout.portrait = safeHeight >= safeWidth * 11 / 10;
    int density10 = mobileDensity10(safeWidth, safeHeight);
    int uiMargin = mobileDp(16, density10);
    int uiGap = mobileDp(8, density10);
    /* The canonical canvas is a 79x29 grid whose glyph cells are narrower
       than they are tall.  Keep the full dungeon on wide screens, but use a
       player-centered window on portrait phones so each visible cell remains
       comfortably tappable/readable. */
    layout.mapWindow = (SDL_Rect){ STAT_BAR_WIDTH + 1, MESSAGE_LINES, DCOLS, DROWS };

    if (mobileUiTextScreenActive() || mobileUiTextPromptActive()) {
        int contentWidth = layout.portrait
            ? safeWidth - 2 * uiMargin
            : min(safeWidth - 2 * uiMargin, safeHeight * 6 / 5);
        int contentX = insetLeft + (safeWidth - contentWidth) / 2;
        int titleHeight = clampInt(safeHeight / 12,
                                   mobileDp(56, density10), mobileDp(76, density10));
        int footerHeight = mobileUiTextScreenActive()
            ? mobileDp(56, density10) : mobileDp(64, density10);
        layout.controlArea = layout.safeArea;
        layout.gameArea = (SDL_Rect){ 0, 0, 0, 0 };
        layout.modalTitle = (SDL_Rect){
            contentX, insetTop + uiMargin,
            contentWidth, titleHeight
        };
        layout.modalBody = (SDL_Rect){
            contentX + uiMargin,
            layout.modalTitle.y + layout.modalTitle.h + uiGap + uiMargin,
            contentWidth - 2 * uiMargin,
            safeHeight - titleHeight - footerHeight - 3 * uiMargin - 2 * uiGap
        };
        layout.modalFooter = (SDL_Rect){
            contentX,
            insetTop + safeHeight - footerHeight - uiMargin,
            contentWidth, footerHeight
        };
        if (mobileUiTextScreenActive()) {
            int pageLabelWidth = min(mobileDp(88, density10), layout.modalFooter.w / 4);
            int buttonWidth = max(1, (layout.modalFooter.w - pageLabelWidth - 2 * uiGap) / 2);
            layout.listPrevious = (SDL_Rect){
                layout.modalFooter.x, layout.modalFooter.y,
                buttonWidth, layout.modalFooter.h
            };
            layout.listNext = (SDL_Rect){
                layout.modalFooter.x + layout.modalFooter.w - buttonWidth,
                layout.modalFooter.y, buttonWidth, layout.modalFooter.h
            };
        }
        return;
    }

    if (mobileUiButtonListActive()) {
        boolean mainMenu = mainMenuPresentation();
        boolean inventory = inventoryPresentation();
        boolean itemDetails = itemDetailsPresentation();
        boolean hasCancel = buttonListHasCancel();
        int pageCount = buttonListPageCount();
        buttonListPage = clampInt(buttonListPage, 0, pageCount - 1);
        int pageStart = buttonListPageStart();
        int pageItems = min(MOBILE_BUTTON_ROWS, buttonListVisibleCount() - pageStart);
        int contentWidth = layout.portrait
            ? safeWidth - 2 * (mainMenu ? mobileDp(24, density10) : uiMargin)
            : min(safeWidth - 2 * uiMargin, safeHeight * (mainMenu ? 11 : 6) / 5);
        int contentX = insetLeft + (safeWidth - contentWidth) / 2;
        int footerHeight = hasCancel ? mobileDp(46, density10)
            : (pageCount > 1 ? mobileDp(52, density10) : 0);
        int titleHeight = mainMenu
            ? clampInt(safeHeight / 8, mobileDp(88, density10), mobileDp(120, density10))
            : ((inventory || itemDetails)
                ? clampInt(safeHeight / 16, mobileDp(44, density10), mobileDp(60, density10))
                : clampInt(safeHeight / 14, mobileDp(52, density10), mobileDp(72, density10)));
        int bodyHeight = 0;
        if (buttonListBody[0]) {
            boolean compactBody = strlen(buttonListBody) < 140 && !strchr(buttonListBody, '\n');
            SDL_Rect measureRect = {
                0, 0, max(1, contentWidth - 2 * uiMargin), safeHeight
            };
            int textScale = 1;
            boolean classicFont = inventory || itemDetails;
            int textLines = wrappedTextLineCount(buttonListBody, &measureRect,
                                                 classicFont, &textScale);
            int lineHeight = (classicFont ? 11 : 9) * textScale;
            int measuredHeight = textLines * lineHeight + mobileDp(8, density10);
            if (mainMenu) {
                bodyHeight = mobileDp(58, density10);
            } else if (inventory) {
                bodyHeight = max(mobileDp(22, density10), measuredHeight);
            } else if (itemDetails) {
                bodyHeight = clampInt(measuredHeight,
                                      mobileDp(70, density10), safeHeight * 28 / 100);
            } else {
                bodyHeight = compactBody
                    ? mobileDp(72, density10)
                    : clampInt(safeHeight * 30 / 100, mobileDp(120, density10),
                               safeHeight * 38 / 100);
            }
        }
        int top = insetTop + uiMargin + titleHeight + (bodyHeight ? uiGap + bodyHeight : uiGap);
        int bottom = insetTop + safeHeight - uiMargin
            - (footerHeight ? footerHeight + uiGap : 0);
        int rowGap = mainMenu ? mobileDp(10, density10)
            : mobileDp(inventory ? 4 : 8, density10);
        int targetRowHeight = mobileDp(mainMenu ? 58
            : (inventory ? 44 : (itemDetails ? 46 : 52)), density10);
        int availableHeight = max(1, bottom - top);
        int visualRows = itemDetails ? (pageItems + 1) / 2 : pageItems;
        int rowsHeight = visualRows * targetRowHeight + max(0, visualRows - 1) * rowGap;
        int rowHeight = targetRowHeight;
        if (rowsHeight > availableHeight && visualRows > 0) {
            rowHeight = max(mobileDp(40, density10),
                            (availableHeight - max(0, visualRows - 1) * rowGap) / visualRows);
            rowsHeight = visualRows * rowHeight + max(0, visualRows - 1) * rowGap;
        }
        int rowTop = top;
        if (mainMenu && rowsHeight < availableHeight) {
            rowTop += (availableHeight - rowsHeight) / 2;
        } else if (!inventory && !itemDetails && rowsHeight < availableHeight) {
            rowTop += min(mobileDp(12, density10), (availableHeight - rowsHeight) / 4);
        }

        layout.controlArea = layout.safeArea;
        layout.gameArea = (SDL_Rect){ 0, 0, 0, 0 };
        layout.modalTitle = (SDL_Rect){
            contentX, insetTop + uiMargin,
            contentWidth, titleHeight
        };
        if (bodyHeight > 0) {
            layout.modalBody = (SDL_Rect){
                contentX + uiMargin,
                layout.modalTitle.y + layout.modalTitle.h + uiGap,
                contentWidth - 2 * uiMargin, bodyHeight
            };
        }
        layout.listRowCount = (short)max(0, pageItems);
        for (short i = 0; i < layout.listRowCount; i++) {
            if (itemDetails) {
                int columnGap = uiGap;
                int columnWidth = max(1, (contentWidth - columnGap) / 2);
                layout.listRows[i] = (SDL_Rect){
                    contentX + (i % 2) * (columnWidth + columnGap),
                    rowTop + (i / 2) * (rowHeight + rowGap),
                    columnWidth, rowHeight
                };
            } else {
                layout.listRows[i] = (SDL_Rect){
                    contentX,
                    rowTop + i * (rowHeight + rowGap),
                    contentWidth,
                    rowHeight
                };
            }
        }
        if (footerHeight > 0) {
            int footerY = insetTop + safeHeight - uiMargin - footerHeight;
            if (hasCancel && rowsHeight > 0) {
                footerY = min(footerY,
                              rowTop + rowsHeight + mobileDp(14, density10));
            }
            layout.modalFooter = (SDL_Rect){
                contentX, footerY, contentWidth, footerHeight
            };
            if (hasCancel) {
                if (pageCount > 1) {
                    int buttonWidth = max(1, (contentWidth - 2 * uiGap) / 3);
                    layout.listPrevious = (SDL_Rect){
                        contentX, layout.modalFooter.y, buttonWidth, footerHeight
                    };
                    layout.listCancel = (SDL_Rect){
                        contentX + buttonWidth + uiGap, layout.modalFooter.y,
                        buttonWidth, footerHeight
                    };
                    layout.listNext = (SDL_Rect){
                        contentX + 2 * (buttonWidth + uiGap), layout.modalFooter.y,
                        buttonWidth, footerHeight
                    };
                } else {
                    int cancelWidth = min(contentWidth, mobileDp(184, density10));
                    layout.listCancel = (SDL_Rect){
                        contentX + (contentWidth - cancelWidth) / 2,
                        layout.modalFooter.y, cancelWidth, footerHeight
                    };
                }
            } else if (pageCount > 1) {
                int pageLabelWidth = min(mobileDp(88, density10), contentWidth / 4);
                int buttonWidth = max(1, (contentWidth - pageLabelWidth - 2 * uiGap) / 2);
                layout.listPrevious = (SDL_Rect){
                    contentX, layout.modalFooter.y, buttonWidth, footerHeight
                };
                layout.listNext = (SDL_Rect){
                    contentX + contentWidth - buttonWidth, layout.modalFooter.y,
                    buttonWidth, footerHeight
                };
            }
        }
        return;
    }

    int controlGap = max(5, margin / 2);
    int gridSize;
    int sideTabWidth;
    if (layout.portrait) {
        int edgeMargin = max(8, margin / 2);
        gridSize = min(safeWidth * 63 / 100, safeHeight * 30 / 100);
        int minimumTabWidth = clampInt(gridSize / 6, 72, 110);
        gridSize = min(gridSize,
                       safeWidth - 2 * edgeMargin - 2 * minimumTabWidth
                           - 4 * controlGap);
        gridSize = max(120, gridSize);
        gridSize = min(gridSize, max(1, safeHeight - 2 * margin));
        /* Match IVAN's edge-to-edge portrait controller: the square command
           grid keeps its readable size while the two three-button rails take
           all remaining horizontal space instead of stopping at a narrow cap. */
        sideTabWidth = max(1, (safeWidth - 2 * edgeMargin - gridSize
                               - 4 * controlGap) / 2);
        int controlHeight = gridSize + 2 * margin;
        layout.controlArea = (SDL_Rect){
            insetLeft,
            insetTop + safeHeight - controlHeight,
            safeWidth,
            controlHeight
        };
        layout.gameArea = (SDL_Rect){
            insetLeft, insetTop, safeWidth,
            max(1, layout.controlArea.y - insetTop - margin)
        };
    } else {
        gridSize = min(safeHeight * 58 / 100, safeWidth * 27 / 100);
        gridSize = max(120, gridSize);
        gridSize = min(gridSize, max(1, safeHeight - 2 * margin));
        sideTabWidth = clampInt(gridSize / 5, 52, 96);
        int controlWidth = gridSize + 2 * sideTabWidth + 2 * margin + 4 * controlGap;
        int controlX = mobileLandscapeControllerLeft
            ? insetLeft + margin
            : insetLeft + safeWidth - controlWidth - margin;
        layout.controlArea = (SDL_Rect){
            controlX,
            insetTop + margin,
            controlWidth,
            safeHeight - 2 * margin
        };
        if (mobileLandscapeControllerLeft) {
            layout.gameArea = (SDL_Rect){
                layout.controlArea.x + layout.controlArea.w + margin, insetTop,
                max(1, safeWidth - (layout.controlArea.x - insetLeft)
                    - layout.controlArea.w - margin), safeHeight
            };
        } else {
            layout.gameArea = (SDL_Rect){
                insetLeft, insetTop,
                max(1, layout.controlArea.x - insetLeft - margin), safeHeight
            };
        }
    }

    /* Reserve a compact mobile status strip so the map itself contains only
       dungeon cells; desktop sidebar text is never scaled into this region. */
    int statusLineHeight = max(40, margin + 18);
    int statusHeight = max(132, statusLineHeight * 3 + margin);
    layout.gameArea.y += statusHeight;
    layout.gameArea.h = max(1, layout.gameArea.h - statusHeight);
    if (rogue.gameInProgress && layout.gameArea.w > 0 && layout.gameArea.h > 0) {
        const float areaAspect = (float)layout.gameArea.w / max(1, layout.gameArea.h);
        const float zoom = mobileZoomFactor();
        /* Derive both crop dimensions from one zoomed height.  Recomputing
           width from the exact tile aspect after rounding prevents the map
           from being stretched independently on the two axes. */
        float cropHeightFloat = DROWS / zoom;
        float cropWidthFloat = cropHeightFloat * areaAspect / MOBILE_TILE_ASPECT;
        if (cropWidthFloat > DCOLS) {
            cropWidthFloat = DCOLS;
            cropHeightFloat = cropWidthFloat * MOBILE_TILE_ASPECT / max(0.01f, areaAspect);
        }
        int cropHeight = clampInt((int)(cropHeightFloat + 0.5f), 1, DROWS);
        int cropWidth = clampInt((int)(cropHeight * areaAspect / MOBILE_TILE_ASPECT + 0.5f),
                                 1, DCOLS);
        if (cropWidth >= DCOLS && cropHeight < DROWS) {
            cropWidth = DCOLS;
            cropHeight = clampInt((int)(cropWidth * MOBILE_TILE_ASPECT
                                        / max(0.01f, areaAspect) + 0.5f), 1, DROWS);
        }
        boolean cursorCamera = (rogue.cursorMode || inspectionMode)
            && isPosInMap(rogue.cursorLoc);
        boolean cropChanged = mobileMapCropWidth != cropWidth
            || mobileMapCropHeight != cropHeight;
        int cropX;
        int cropY;
        if (!cursorCamera || cropChanged || mobileMapCropX < 0 || mobileMapCropY < 0) {
            /* Normal play and a newly opened cursor begin centered on the
             * player, preserving the existing viewport behavior. */
            cropX = clampInt(player.loc.x - cropWidth / 2, 0, DCOLS - cropWidth);
            cropY = clampInt(player.loc.y - cropHeight / 2, 0, DROWS - cropHeight);
        } else {
            /* While exploring, retain the current camera until the cursor
             * actually crosses an edge, then advance by the smallest amount
             * needed to bring that cell back into view. */
            cropX = mobileMapCropX;
            cropY = mobileMapCropY;
            if (rogue.cursorLoc.x < cropX) {
                cropX = rogue.cursorLoc.x;
            } else if (rogue.cursorLoc.x >= cropX + cropWidth) {
                cropX = rogue.cursorLoc.x - cropWidth + 1;
            }
            if (rogue.cursorLoc.y < cropY) {
                cropY = rogue.cursorLoc.y;
            } else if (rogue.cursorLoc.y >= cropY + cropHeight) {
                cropY = rogue.cursorLoc.y - cropHeight + 1;
            }
            cropX = clampInt(cropX, 0, DCOLS - cropWidth);
            cropY = clampInt(cropY, 0, DROWS - cropHeight);
        }
        mobileMapCropX = (short)cropX;
        mobileMapCropY = (short)cropY;
        mobileMapCropWidth = (short)cropWidth;
        mobileMapCropHeight = (short)cropHeight;
        layout.mapWindow = (SDL_Rect){
            STAT_BAR_WIDTH + 1 + cropX,
            MESSAGE_LINES + cropY,
            cropWidth,
            cropHeight
        };
    }

    int contentHeight = gridSize;
    int contentTop = layout.controlArea.y + max(margin, (layout.controlArea.h - contentHeight) / 2);
    int gridLeft = layout.controlArea.x + (layout.controlArea.w - gridSize) / 2;
    int gridTop = contentTop;
    int gap = max(3, gridSize / 160);
    int cell = (gridSize - 2 * gap) / 3;

    /* Each category aligns to a command row, producing the same strong
       three-tabs-per-side silhouette as IVAN without sacrificing Brogue's
       larger center action cells. */
    for (int i = 0; i < MOBILE_CATEGORY_COUNT; i++) {
        boolean right = i >= MOBILE_CATEGORY_COUNT / 2;
        int slot = right ? i - MOBILE_CATEGORY_COUNT / 2 : i;
        layout.category[i] = (SDL_Rect){
            right ? gridLeft + gridSize + controlGap
                  : gridLeft - controlGap - sideTabWidth,
            gridTop + slot * (cell + gap),
            sideTabWidth,
            cell
        };
    }

    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            int index = row * 3 + col;
            layout.pad[index] = (SDL_Rect){
                gridLeft + col * (cell + gap),
                gridTop + row * (cell + gap),
                cell, cell
            };
        }
    }
}

const mobileUiLayout *mobileUiGetLayout(void) {
    return &layout;
}

const SDL_Rect *mobileUiGetMapWindow(void) {
    return &layout.mapWindow;
}

static int touchX(float normalizedX) {
    return (int)(normalizedX * max(1, layout.safeArea.x + layout.safeArea.w + insetRight));
}

static int touchY(float normalizedY) {
    return (int)(normalizedY * max(1, layout.safeArea.y + layout.safeArea.h + insetBottom));
}

static boolean controllerHandleDirection(int dx, int dy, rogueEvent *event) {
    char key = controllerDirectionKeyForVector(dx, dy);
    if (!key) {
        setUiConsumedEvent(event);
        return true;
    }
    if (controllerStickEngaged && controllerDirectionKey == key) {
        setUiConsumedEvent(event);
        return true;
    }
    controllerDirectionKey = key;
    controllerStickEngaged = true;

    if (mobileUiTextScreenActive()) return controllerMoveTextScreen(dx, dy, event);
    if (mobileUiNumericPromptActive()) return controllerMoveNumericPrompt(dx, dy, event);
    if (mobileUiTextPromptActive() || mobileUiAcknowledgmentActive()) {
        setUiConsumedEvent(event);
        return true;
    }
    if (mobileUiButtonListActive()) return controllerMoveButtonFocus(dx, dy, event);

    if (targetingMode || mobileInspectionActive()) {
        repeatActive = true;
        repeatKey = key;
        repeatAt = SDL_GetTicks() + MOBILE_CONTROLLER_HOLD_DELAY;
        setKeyEvent(event, key);
        return true;
    }

    if (!rogue.gameInProgress) {
        setUiConsumedEvent(event);
        return true;
    }

    /* While A is held after a confirmed cursor move, the stick changes the
       walking direction directly instead of reopening the cursor. */
    if (controllerConfirmHeld && controllerMoveHoldActive) {
        repeatActive = false;
        setKeyEvent(event, key);
        return true;
    }

    /* Brogue owns cursor activation and highlighting. Use the same synthetic
       map click that desktop inspection uses so mainInputLoop consumes the
       queued stick direction as a cursor step, not as a player movement. */
    controllerBeginCursor(event, key);
    return true;
}

static boolean controllerHandleDpad(int dx, int dy, rogueEvent *event) {
    if (mobileUiControllerModalActive() || targetingMode || mobileInspectionActive()) {
        return controllerHandleDirection(dx, dy, event);
    }
    return controllerMovePadFocus(dx, dy, event);
}

static boolean controllerHandleButton(Uint8 button, boolean down, rogueEvent *event) {
    if (!down) {
        if (button == SDL_CONTROLLER_BUTTON_A) {
            controllerResetHold();
            setUiConsumedEvent(event);
            return true;
        }
        if (button == SDL_CONTROLLER_BUTTON_LEFTSTICK) {
            controllerStickEngaged = false;
            controllerDirectionKey = 0;
            repeatActive = false;
            setUiConsumedEvent(event);
            return true;
        }
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP
            || button == SDL_CONTROLLER_BUTTON_DPAD_DOWN
            || button == SDL_CONTROLLER_BUTTON_DPAD_LEFT
            || button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
            controllerStickEngaged = false;
            controllerDirectionKey = 0;
            repeatActive = false;
            setUiConsumedEvent(event);
            return true;
        }
        setUiConsumedEvent(event);
        return true;
    }

    switch (button) {
        case SDL_CONTROLLER_BUTTON_A:
            controllerConfirmHeld = true;
            controllerConfirmAt = SDL_GetTicks();
            controllerMoveHoldActive = false;
            if (mobileUiTextScreenActive()) {
                if (textScreenPage + 1 < textScreenPages) textScreenPage++;
                else setKeyEvent(event, ACKNOWLEDGE_KEY);
                controllerResetHold();
                return true;
            }
            if (mobileUiNumericPromptActive()) {
                static const long numericKeys[12] = {
                    '1', '2', '3', '4', '5', '6',
                    '7', '8', '9', DELETE_KEY, '0', RETURN_KEY
                };
                setKeyEvent(event, numericKeys[controllerPromptFocus]);
                controllerResetHold();
                return true;
            }
            if (mobileUiTextPromptActive()) {
                setKeyEvent(event, RETURN_KEY);
                controllerResetHold();
                return true;
            }
            if (mobileUiButtonListActive()) {
                controllerActivateButtonList(event);
                controllerResetHold();
                return true;
            }
            if (mobileUiAcknowledgmentActive()) {
                setKeyEvent(event, ACKNOWLEDGE_KEY);
                controllerResetHold();
                return true;
            }
            if (controllerPadFocusArmed && rogue.gameInProgress
                && !targetingMode && !mobileInspectionActive()) {
                controllerActivatePad(event);
                controllerPadFocusArmed = false;
                controllerResetHold();
                return true;
            }
            repeatActive = false;
            if (targetingMode || mobileInspectionActive()) {
                setKeyEvent(event, RETURN_KEY);
            } else if (rogue.gameInProgress) {
                controllerBeginCursor(event, 0);
            } else {
                setUiConsumedEvent(event);
                controllerResetHold();
            }
            return true;

        case SDL_CONTROLLER_BUTTON_B:
            controllerResetHold();
            if (mobileUiAcknowledgmentActive()) setKeyEvent(event, ACKNOWLEDGE_KEY);
            else mobileUiHandleBack(event);
            return true;

        case SDL_CONTROLLER_BUTTON_X:
            controllerResetHold();
            if (!mobileUiControllerModalActive() && rogue.gameInProgress
                && !targetingMode) {
                activeCategory = 2;
                setKeyEvent(event, INVENTORY_KEY);
            } else {
                setUiConsumedEvent(event);
            }
            return true;

        case SDL_CONTROLLER_BUTTON_Y:
            controllerResetHold();
            if (!mobileUiControllerModalActive() && rogue.gameInProgress
                && !targetingMode && !mobileInspectionActive()) {
                activeCategory = 1;
                controllerBeginCursor(event, 0);
            } else if (targetingMode || mobileInspectionActive()) {
                setKeyEvent(event, RETURN_KEY);
            } else {
                setUiConsumedEvent(event);
            }
            return true;

        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            controllerResetHold();
            if (mobileUiButtonListActive()) return controllerMoveButtonFocus(-1, 0, event);
            if (mobileUiTextScreenActive()) return controllerMoveTextScreen(-1, 0, event);
            if (targetingMode) {
                setKeyEvent(event, ESCAPE_KEY);
                return true;
            }
            if (mobileInspectionActive()) {
                setKeyEvent(event, ESCAPE_KEY);
                return true;
            }
            return controllerCycleCategory(-1, event);

        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            controllerResetHold();
            if (mobileUiButtonListActive()) return controllerMoveButtonFocus(1, 0, event);
            if (mobileUiTextScreenActive()) return controllerMoveTextScreen(1, 0, event);
            if (targetingMode) {
                setKeyEvent(event, TAB_KEY);
                return true;
            }
            if (mobileInspectionActive()) {
                setKeyEvent(event, ESCAPE_KEY);
                return true;
            }
            return controllerCycleCategory(1, event);

        case SDL_CONTROLLER_BUTTON_START:
            controllerResetHold();
            activeCategory = 5;
            setUiConsumedEvent(event);
            return true;

        case SDL_CONTROLLER_BUTTON_BACK:
        case SDL_CONTROLLER_BUTTON_GUIDE:
            controllerResetHold();
            mobileUiHandleBack(event);
            return true;

        case SDL_CONTROLLER_BUTTON_LEFTSTICK:
            controllerResetHold();
            setUiConsumedEvent(event);
            return true;

        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            return controllerHandleDpad(0, -1, event);
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            return controllerHandleDpad(0, 1, event);
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            return controllerHandleDpad(-1, 0, event);
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            return controllerHandleDpad(1, 0, event);

        default:
            setUiConsumedEvent(event);
            return true;
    }
}

boolean mobileUiHandleControllerEvent(const SDL_Event *source, rogueEvent *event) {
    if (!source || !event) return false;
    clearEvent(event);
    if (source->type != SDL_CONTROLLERDEVICEADDED
        && source->type != SDL_CONTROLLERDEVICEREMOVED) {
        controllerNavigationActive = true;
    }

    switch (source->type) {
        case SDL_CONTROLLERDEVICEADDED:
            if (!controllerHandle) {
                controllerHandle = SDL_GameControllerOpen(source->cdevice.which);
                if (controllerHandle) {
                    controllerInstance = SDL_JoystickInstanceID(
                        SDL_GameControllerGetJoystick(controllerHandle));
                }
            }
            setUiConsumedEvent(event);
            return true;

        case SDL_CONTROLLERDEVICEREMOVED:
            if (controllerHandle && source->cdevice.which == controllerInstance) {
                SDL_GameControllerClose(controllerHandle);
                controllerHandle = NULL;
                controllerInstance = -1;
            }
            controllerAxisX = controllerAxisY = 0;
            controllerDirectionKey = 0;
            controllerStickEngaged = false;
            controllerPendingKey = 0;
            controllerResetHold();
            controllerNavigationActive = false;
            repeatActive = false;
            setUiConsumedEvent(event);
            return true;

        case SDL_CONTROLLERAXISMOTION:
            if (source->caxis.which != controllerInstance && controllerInstance != -1) {
                setUiConsumedEvent(event);
                return true;
            }
            if (source->caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) {
                controllerAxisX = source->caxis.value;
            } else if (source->caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                controllerAxisY = source->caxis.value;
            } else {
                setUiConsumedEvent(event);
                return true;
            }
            {
                int dx = 0, dy = 0;
                if (!controllerAxisDirection(controllerAxisX, controllerAxisY, &dx, &dy)) {
                    controllerStickEngaged = false;
                    controllerDirectionKey = 0;
                    repeatActive = false;
                    setUiConsumedEvent(event);
                    return true;
                }
                return controllerHandleDirection(dx, dy, event);
            }

        case SDL_CONTROLLERBUTTONDOWN:
            if (controllerInstance != -1 && source->cbutton.which != controllerInstance) {
                setUiConsumedEvent(event);
                return true;
            }
            return controllerHandleButton(source->cbutton.button, true, event);

        case SDL_CONTROLLERBUTTONUP:
            if (controllerInstance != -1 && source->cbutton.which != controllerInstance) {
                setUiConsumedEvent(event);
                return true;
            }
            return controllerHandleButton(source->cbutton.button, false, event);

        default:
            return false;
    }
}

boolean mobileUiHandleTouchDown(float normalizedX, float normalizedY, rogueEvent *event) {
    clearEvent(event);
    int x = touchX(normalizedX), y = touchY(normalizedY);

    if (mobileUiTextScreenActive()) {
        textScreenAwaitingFreshTouch = false;
        if (inRect(&layout.listPrevious, x, y) && textScreenPage > 0) {
            textScreenPage--;
            setUiConsumedEvent(event);
            return true;
        }
        if (inRect(&layout.listNext, x, y) && textScreenPage + 1 < textScreenPages) {
            textScreenPage++;
            setUiConsumedEvent(event);
            return true;
        }
        uiTouchActive = true;
        setUiConsumedEvent(event);
        return true;
    }

    if (mobileUiTextPromptActive()) {
        if (numericPromptActive) {
            static const long numericKeys[12] = {
                '1', '2', '3', '4', '5', '6',
                '7', '8', '9', DELETE_KEY, '0', RETURN_KEY
            };
            int numericKey = numericPromptKeyAt(x, y);
            if (numericKey >= 0 && numericKey < 12) {
                setKeyEvent(event, numericKeys[numericKey]);
            } else {
                setUiConsumedEvent(event);
            }
        } else {
            setUiConsumedEvent(event);
        }
        uiTouchActive = true;
        return true;
    }

    if (mobileUiButtonListActive()) {
        buttonListAwaitingFreshTouch = false;
        buttonListCancelPressed = false;
        short row = buttonListRowAt(x, y);
        if (row >= 0) {
            buttonListPressed = buttonListRowEnabled(row) ? row : -1;
            return true;
        }
        if (buttonListHasCancel() && inRect(&layout.listCancel, x, y)) {
            buttonListPressed = -1;
            buttonListCancelPressed = true;
            return true;
        }
        if (inRect(&layout.listPrevious, x, y)) {
            if (buttonListPage > 0) buttonListPage--;
            mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                                 layout.safeArea.h + insetTop + insetBottom);
            setUiConsumedEvent(event);
            return true;
        }
        if (inRect(&layout.listNext, x, y)) {
            if (buttonListPage + 1 < buttonListPageCount()) buttonListPage++;
            mobileUiUpdateLayout(layout.safeArea.w + insetLeft + insetRight,
                                 layout.safeArea.h + insetTop + insetBottom);
            setUiConsumedEvent(event);
            return true;
        }
        setUiConsumedEvent(event);
        return true;
    }

    if (mobileUiAcknowledgmentActive()) {
        uiTouchActive = true;
        padPressed = -1;
        categoryPressed = -1;
        setUiConsumedEvent(event);
        return true;
    }

    for (int i = 0; i < MOBILE_CATEGORY_COUNT; i++) {
        if (inRect(&layout.category[i], x, y)) {
            uiTouchActive = true;
            categoryPressed = i;
            padPressed = -1;
            if (targetingMode) {
                if (i == 0) setKeyEvent(event, ESCAPE_KEY);
                else if (i == 1) setKeyEvent(event, TAB_KEY);
                else if (i == 2) setKeyEvent(event, RETURN_KEY);
                else setUiConsumedEvent(event);
                return true;
            }
            if (mobileInspectionActive()) {
                /* Match IVAN's prompt behavior: any category tab leaves the
                   directional cursor first, while selecting the requested
                   category for the action grid that follows. */
                activeCategory = i;
                hideCursor();
                setKeyEvent(event, ESCAPE_KEY);
                inspectionMode = false;
                inspectionText[0] = '\0';
                inspectionTextLoc = INVALID_POS;
                return true;
            }
            activeCategory = i;
            setUiConsumedEvent(event);
            return true;
        }
    }
    for (int i = 0; i < 9; i++) {
        if (inRect(&layout.pad[i], x, y)) {
            uiTouchActive = true;
            padPressed = i;
            categoryPressed = -1;
            if (activeCategory == 1 && i == 0 && !mobileInspectionActive()) {
                /* EXPLORE is Brogue's native Return-to-cursor command on
                   mobile. The game remains responsible for cursor state;
                   this shell flag switches the controls immediately while
                   that canonical event is being consumed. */
                inspectionMode = true;
                inspectionText[0] = '\0';
                inspectionTextLoc = INVALID_POS;
                repeatActive = false;
                setKeyEvent(event, RETURN_KEY);
                return true;
            }
            repeatKey = keyForPad(i);
            if (repeatKey == MOBILE_ZOOM_KEY) {
                mobileUiCycleZoom();
                repeatActive = false;
                setUiConsumedEvent(event);
                return true;
            }
            if (repeatKey == MOBILE_SWAP_KEY) {
                mobileUiToggleControllerSide();
                repeatActive = false;
                setUiConsumedEvent(event);
                return true;
            }
            if (!repeatKey) {
                repeatActive = false;
                setUiConsumedEvent(event);
                return true;
            }
            repeatActive = activeCategory == 0 || mobileInspectionActive();
            repeatAt = SDL_GetTicks() + 350;
            setKeyEvent(event, repeatKey);
            if (inspectionMode && !rogue.cursorMode) {
                inspectionMode = false;
                repeatActive = false;
            }
            return true;
        }
    }
    if (rogue.gameInProgress
        && x >= layout.safeArea.x
        && x < layout.safeArea.x + layout.safeArea.w
        && y >= layout.safeArea.y && y < layout.gameArea.y) {
        /* The HUD is informational. Consume touches across the whole strip so
         * removing the old graphics button cannot expose an accidental map or
         * desktop-canvas click. Graphics mode remains on the Display rail. */
        uiTouchActive = true;
        padPressed = -1;
        categoryPressed = -1;
        setUiConsumedEvent(event);
        return true;
    }
    if (inRect(&layout.gameArea, x, y)) {
        /* The dungeon is display-only on touch devices. Movement, selection,
         * and inspection all remain available through the controller, but a
         * stray map tap can no longer synthesize a mouse move/path command. */
        uiTouchActive = true;
        padPressed = -1;
        categoryPressed = -1;
        setUiConsumedEvent(event);
        return true;
    }
    /* Borders and gutters are part of the mobile console, too.  Consuming
       near-misses here prevents them from falling through as out-of-bounds
       desktop mouse clicks. */
    if (inRect(&layout.controlArea, x, y)) {
        setUiConsumedEvent(event);
        return true;
    }
    return false;
}

boolean mobileUiHandleTouchUp(float normalizedX, float normalizedY, rogueEvent *event) {
    clearEvent(event);
    repeatActive = false;
    boolean consumeTouch = uiTouchActive;
    uiTouchActive = false;
    padPressed = -1;
    categoryPressed = -1;

    if (mobileUiTextScreenActive()) {
        if (textScreenAwaitingFreshTouch) {
            textScreenAwaitingFreshTouch = false;
            setUiConsumedEvent(event);
            return true;
        }
        if (consumeTouch && textScreenPage + 1 < textScreenPages) {
            textScreenPage++;
            setUiConsumedEvent(event);
        } else if (consumeTouch) {
            setKeyEvent(event, ACKNOWLEDGE_KEY);
        } else {
            setUiConsumedEvent(event);
        }
        return true;
    }

    if (mobileUiTextPromptActive()) {
        setUiConsumedEvent(event);
        return true;
    }

    if (mobileUiButtonListActive()) {
        if (buttonListAwaitingFreshTouch) {
            buttonListAwaitingFreshTouch = false;
            buttonListPressed = -1;
            buttonListCancelPressed = false;
            setUiConsumedEvent(event);
            return true;
        }
        int x = touchX(normalizedX), y = touchY(normalizedY);
        short row = buttonListRowAt(x, y);
        /* A few Android input sources can deliver the release without the
         * matching press after a surface/focus transition.  A release inside
         * an enabled card is still an unambiguous activation in that case. */
        if (buttonListCancelPressed && inRect(&layout.listCancel, x, y)) {
            setKeyEvent(event, ESCAPE_KEY);
        } else if (row >= 0 && buttonListRowEnabled(row)
            && (buttonListPressed < 0 || row == buttonListPressed)) {
            setKeyEvent(event, buttonList[row].hotkey[0]);
        } else {
            setUiConsumedEvent(event);
        }
        buttonListPressed = -1;
        buttonListCancelPressed = false;
        return true;
    }

    if (mobileUiAcknowledgmentActive()) {
        if (consumeTouch) setKeyEvent(event, ACKNOWLEDGE_KEY);
        else setUiConsumedEvent(event);
        return true;
    }

    if (consumeTouch) setUiConsumedEvent(event);
    return consumeTouch;
}

boolean mobileUiPollRepeat(rogueEvent *event) {
    Uint32 now = SDL_GetTicks();

    if (controllerPendingKey) {
        char pending = controllerPendingKey;
        controllerPendingKey = 0;
        setKeyEvent(event, pending);
        return true;
    }

    if (controllerConfirmHeld && controllerDirectionKey) {
        if (mobileUiControllerModalActive() || targetingMode || mobileInspectionActive()) {
            controllerResetHold();
        } else if (!controllerMoveHoldActive
                   && (Sint32)(now - controllerConfirmAt)
                          >= MOBILE_CONTROLLER_HOLD_DELAY) {
            controllerMoveHoldActive = true;
            controllerMoveRepeatAt = now;
        }
        if (controllerMoveHoldActive
            && (Sint32)(now - controllerMoveRepeatAt) >= 0) {
            controllerMoveRepeatAt = now + MOBILE_CONTROLLER_REPEAT;
            setKeyEvent(event, controllerDirectionKey);
            return true;
        }
    }

    if (!repeatActive) return false;
    if ((Sint32)(now - repeatAt) < 0) return false;
    repeatAt = now + MOBILE_CONTROLLER_REPEAT;
    setKeyEvent(event, repeatKey);
    return true;
}

boolean mobileUiHandleBack(rogueEvent *event) {
    if (rogue.cursorMode || inspectionMode) hideCursor();
    inspectionMode = false;
    inspectionText[0] = '\0';
    inspectionTextLoc = INVALID_POS;
    setKeyEvent(event, ESCAPE_KEY);
    return true;
}

void mobileUiCancelTouches(void) {
    repeatActive = false;
    controllerPendingKey = 0;
    controllerDirectionKey = 0;
    controllerStickEngaged = false;
    controllerPadFocusArmed = false;
    controllerResetHold();
    buttonListPressed = -1;
    buttonListCancelPressed = false;
    uiTouchActive = false;
    padPressed = -1;
    categoryPressed = -1;
}

/* The checked-in mobile atlases provide the Oryx controller face and Brogue's
 * classic menu face. Keep this tiny 5x7 alphabet as a last-resort fallback so
 * a missing/corrupt optional presentation asset can never strand the player. */
static const char *glyphRows(char c) {
    switch (toupper((unsigned char)c)) {
        case 'A': return "01110100011000111111100011000110001";
        case 'B': return "11110100011000111110100011000111110";
        case 'C': return "01110100011000010000100001000101110";
        case 'D': return "11110100011000110001100011000111110";
        case 'E': return "11111100001000011110100001000011111";
        case 'F': return "11111100001000011110100001000010000";
        case 'G': return "01110100011000010111100011000101110";
        case 'H': return "10001100011000111111100011000110001";
        case 'I': return "11111001000010000100001000010011111";
        case 'J': return "00111000100001000010000101001001100";
        case 'K': return "10001100101010011000101001001010001";
        case 'L': return "10000100001000010000100001000011111";
        case 'M': return "10001110111010110101100011000110001";
        case 'N': return "10001110011010110011100011000110001";
        case 'O': return "01110100011000110001100011000101110";
        case 'P': return "11110100011000111110100001000010000";
        case 'Q': return "01110100011000110001101011001001101";
        case 'R': return "11110100011000111110101001001010001";
        case 'S': return "01111100001000001110000011000111110";
        case 'T': return "11111001000010000100001000010000100";
        case 'U': return "10001100011000110001100011000101110";
        case 'V': return "10001100011000110001010100101000100";
        case 'W': return "10001100011000110101101011101110001";
        case 'X': return "10001100010101000100010100100010001";
        case 'Y': return "10001100010101000100001000010000100";
        case 'Z': return "11111000010001000100001000100011111";
        case '0': return "01110100011001110101110011000101110";
        case '1': return "00100011000010000100001000010011111";
        case '2': return "01110100010000100010001000100011111";
        case '3': return "11111000010000100110000011000101110";
        case '4': return "00010001100101010010111110001000010";
        case '5': return "11111100001000011110000011000101110";
        case '6': return "01110100001000011110100011000101110";
        case '7': return "11111000010001000100001000010000100";
        case '8': return "01110100011000101110100011000101110";
        case '9': return "01110100011000101111000010000101110";
        case ':': return "00000001000000000000001000000000000";
        case ';': return "00000001000000000000001000010010000";
        case '/': return "00001000100001000100001000100010000";
        case '-': return "00000000000000011111000000000000000";
        case '_': return "00000000000000000000000000000011111";
        case '.': return "00000000000000000000000000000001000";
        case ',': return "00000000000000000000000000010010000";
        case '!': return "00100001000010000100001000000000100";
        case '?': return "01110100010001000100001000000000100";
        case '+': return "00000001000010011111001000010000000";
        case '=': return "00000111110000011111000000000000000";
        case '(': return "00010001000100001000010000010000010";
        case ')': return "01000001000010000100001000100001000";
        case '<': return "00010001000100010000010000010000010";
        case '>': return "01000001000010000010001000100001000";
        case '[': return "01110010000100001000010000100001110";
        case ']': return "01110000100001000010000100001001110";
        case '@': return "01110100011011110101101111000001110";
        case '#': return "01010010101111101010111110101001010";
        case '\'': return "00100001000000000000000000000000000";
        case '"': return "01010010100000000000000000000000000";
        default: return NULL;
    }
}

static boolean ensureMobileFontTexture(SDL_Renderer *renderer) {
    if (!renderer) return false;
    if (mobileFontRenderer != renderer) {
        /* Renderer destruction owns its textures. A changed renderer therefore
         * invalidates cached handles even when an address is reused. */
        mobileFontRenderer = renderer;
        mobileFontTexture = NULL;
        mobileClassicFontTexture = NULL;
    }

    SDL_Texture **target = mobileUseClassicFont
        ? &mobileClassicFontTexture : &mobileFontTexture;
    if (*target) return true;

    const char *assetName = mobileUseClassicFont
        ? "brogue-gui-font.bmp" : "oryx-gui-font.bmp";

    char filename[BROGUE_FILENAME_MAX];
    snprintf(filename, sizeof(filename), "%s/assets/%s", dataDirectory, assetName);
    SDL_Surface *surface = SDL_LoadBMP(filename);
    const char *loadedFrom = filename;
    if (!surface) {
        /* Upgrades from an older Android build may already have a valid
         * content marker and therefore lack this newly added extracted file.
         * SDL's Android RWops can read packaged APK assets directly. */
        char packagedName[BROGUE_FILENAME_MAX];
        snprintf(packagedName, sizeof(packagedName), "assets/%s", assetName);
        SDL_RWops *packaged = SDL_RWFromFile(packagedName, "rb");
        if (packaged) {
            surface = SDL_LoadBMP_RW(packaged, 1);
            loadedFrom = mobileUseClassicFont
                ? "packaged assets/brogue-gui-font.bmp"
                : "packaged assets/oryx-gui-font.bmp";
        }
    }
    if (!surface) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                    "Brogue mobile font unavailable; using fallback: %s",
                    SDL_GetError());
        return false;
    }

    Uint32 black = SDL_MapRGB(surface->format, 0, 0, 0);
    SDL_SetColorKey(surface, SDL_TRUE, black);
    *target = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
    if (!*target) return false;

    SDL_SetTextureBlendMode(*target, SDL_BLENDMODE_BLEND);
#if SDL_VERSION_ATLEAST(2, 0, 12)
    SDL_SetTextureScaleMode(*target, SDL_ScaleModeNearest);
#endif
    SDL_Log("Brogue mobile %s font loaded from %s",
            mobileUseClassicFont ? "classic" : "control", loadedFrom);
    return true;
}

void mobileUiReleaseRendererResources(void) {
    if (mobileFontTexture) SDL_DestroyTexture(mobileFontTexture);
    if (mobileClassicFontTexture) SDL_DestroyTexture(mobileClassicFontTexture);
    mobileFontTexture = NULL;
    mobileClassicFontTexture = NULL;
    mobileFontRenderer = NULL;
}

static void setGlyphColor(SDL_Renderer *renderer, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    if (ensureMobileFontTexture(renderer)) {
        SDL_Texture *texture = mobileUseClassicFont
            ? mobileClassicFontTexture : mobileFontTexture;
        SDL_SetTextureColorMod(texture, color.r, color.g, color.b);
        SDL_SetTextureAlphaMod(texture, color.a);
    }
}

static int glyphAdvance(int scale) {
    /* The classic Brogue sheet was authored for a narrower terminal cell than
     * the Oryx controller face. Keeping Oryx's six-unit advance made menu text
     * look artificially letter-spaced, most visibly around narrow glyphs. */
    return (mobileUseClassicFont ? 5 : 6) * scale;
}

static int glyphDrawWidth(int scale) {
    return 6 * scale;
}

static int glyphDrawHeight(int scale) {
    return (mobileUseClassicFont ? 10 : 9) * scale;
}

static int glyphLineHeight(int scale) {
    return (mobileUseClassicFont ? 11 : 9) * scale;
}

static int labelPixelWidth(int length, int scale) {
    if (length <= 0) return 0;
    if (mobileUseClassicFont) {
        return glyphDrawWidth(scale) + (length - 1) * glyphAdvance(scale);
    }
    /* Preserve the Oryx/fallback face's existing five-pixel visual measure. */
    return length * glyphAdvance(scale) - scale;
}

static void drawGlyph(SDL_Renderer *renderer, char c, int x, int y, int scale) {
    unsigned char code = (unsigned char)c;
    if (ensureMobileFontTexture(renderer)) {
        SDL_Texture *texture = mobileUseClassicFont
            ? mobileClassicFontTexture : mobileFontTexture;
        SDL_Rect source = {
            (code % 16) * 24, (code / 16) * 36, 24, 36
        };
        SDL_Rect destination = {
            x, y, glyphDrawWidth(scale), glyphDrawHeight(scale)
        };
        SDL_RenderCopy(renderer, texture, &source, &destination);
        return;
    }

    const char *bits = glyphRows(c);
    if (!bits) return;
    SDL_Rect pixel = { x, y, scale, scale };
    for (int row = 0; row < 7; row++) {
        for (int col = 0; col < 5; col++) {
            if (bits[row * 5 + col] == '1') {
                pixel.x = x + col * scale;
                pixel.y = y + row * scale;
                SDL_RenderFillRect(renderer, &pixel);
            }
        }
    }
}

static void drawSizedLabel(SDL_Renderer *renderer, const char *label,
                           const SDL_Rect *rect, SDL_Color color,
                           boolean centered, int scale) {
    int length = (int)strlen(label);
    scale = max(1, scale);
    int advance = glyphAdvance(scale);
    int available = max(1, rect->w - 2 * scale);
    int visible = min(length, max(1,
        1 + max(0, available - glyphDrawWidth(scale)) / advance));
    int x = rect->x + scale;
    if (centered) {
        x = rect->x + max(0, (rect->w - labelPixelWidth(visible, scale)) / 2);
    }
    int y = rect->y + max(0, (rect->h - glyphDrawHeight(scale)) / 2);
    setGlyphColor(renderer, color);
    for (int i = 0; i < visible; i++) {
        char c = label[i];
        if (!isspace((unsigned char)c)) {
            drawGlyph(renderer, c, x + i * advance, y, scale);
        }
    }
}

static void drawLabel(SDL_Renderer *renderer, const char *source,
                      const SDL_Rect *rect, SDL_Color color, boolean centered) {
    char label[BUTTON_TEXT_SIZE];
    trimButtonLabel(source, label, sizeof(label));
    int scale = max(2, min(5, rect->h / 10));
    int length = (int)strlen(label);
    /* Keep long mobile action names readable instead of clipping them at the
     * right edge of a narrow cell. */
    if (length > 0) {
        while (scale > 2 && labelPixelWidth(length, scale) > rect->w - 4) {
            scale--;
        }
    }
    drawSizedLabel(renderer, label, rect, color, centered, scale);
}

static void drawControlLabel(SDL_Renderer *renderer, const char *source,
                             const SDL_Rect *rect, SDL_Color color,
                             boolean centered) {
    char label[BUTTON_TEXT_SIZE];
    trimButtonLabel(source, label, sizeof(label));
    drawSizedLabel(renderer, label, rect, color, centered, 3);
}

static void drawDisplayLabel(SDL_Renderer *renderer, const char *source,
                             const SDL_Rect *rect, SDL_Color color,
                             boolean centered, int maximumScale) {
    char label[BUTTON_TEXT_SIZE];
    trimButtonLabel(source, label, sizeof(label));
    int length = (int)strlen(label);
    if (!length || rect->w <= 0 || rect->h <= 0) return;
    int scale = max(2, min(maximumScale, rect->h / 10));
    while (scale > 1 && labelPixelWidth(length, scale) > rect->w - 8) {
        scale--;
    }
    int advance = glyphAdvance(scale);
    int width = labelPixelWidth(length, scale);
    int x = centered ? rect->x + max(0, (rect->w - width) / 2)
                     : rect->x;
    int y = rect->y + max(0, (rect->h - glyphDrawHeight(scale)) / 2);
    setGlyphColor(renderer, color);
    for (int i = 0; i < length; i++) {
        if (!isspace((unsigned char)label[i])) {
            drawGlyph(renderer, label[i], x + i * advance, y, scale);
        }
    }
}

static const char *nextWrappedLine(const char *cursor, char *line,
                                   size_t lineSize, int maxChars) {
    if (!cursor || !cursor[0] || !line || lineSize == 0) return NULL;
    while (*cursor == ' ' || *cursor == '\t') cursor++;
    if (*cursor == '\n') {
        line[0] = '\0';
        return cursor + 1;
    }

    const char *end = cursor;
    const char *lastSpace = NULL;
    int count = 0;
    while (*end && *end != '\n' && count < maxChars) {
        if (*end == ' ' || *end == '\t') lastSpace = end;
        end++;
        count++;
    }
    if (*end && *end != '\n' && count >= maxChars && lastSpace && lastSpace > cursor) {
        end = lastSpace;
    }
    size_t length = min((size_t)(end - cursor), lineSize - 1);
    memcpy(line, cursor, length);
    line[length] = '\0';
    while (length > 0 && isspace((unsigned char)line[length - 1])) line[--length] = '\0';

    cursor = end;
    if (*cursor == '\n') cursor++;
    else while (*cursor == ' ' || *cursor == '\t') cursor++;
    return cursor;
}

static int wrappedTextMetrics(const char *source, const SDL_Rect *rect,
                              boolean classicFont, int *scaleOut,
                              int *maxCharsOut, int *linesPerPageOut) {
    int scale = clampInt(rect->w / 230, 3, 5);
    int advance = (classicFont ? 5 : 6) * scale;
    int lineHeight = (classicFont ? 11 : 9) * scale;
    int maxChars = max(12, (rect->w - 8) / advance);
    int linesPerPage = max(1, (rect->h - 8) / lineHeight);
    static char cleaned[TEXT_MAX_LENGTH * 4];
    char line[256];
    trimButtonLabel(source ? source : "", cleaned, sizeof(cleaned));
    int lines = 0;
    const char *cursor = cleaned;
    while (cursor && cursor[0]) {
        cursor = nextWrappedLine(cursor, line, sizeof(line), maxChars);
        lines++;
    }
    if (scaleOut) *scaleOut = scale;
    if (maxCharsOut) *maxCharsOut = maxChars;
    if (linesPerPageOut) *linesPerPageOut = linesPerPage;
    return max(1, (lines + linesPerPage - 1) / linesPerPage);
}

static int wrappedTextLineCount(const char *source, const SDL_Rect *rect,
                                boolean classicFont, int *scaleOut) {
    int scale, maxChars, ignoredLinesPerPage;
    wrappedTextMetrics(source, rect, classicFont, &scale, &maxChars,
                       &ignoredLinesPerPage);
    static char cleaned[TEXT_MAX_LENGTH * 4];
    char line[256];
    trimButtonLabel(source ? source : "", cleaned, sizeof(cleaned));
    int lines = 0;
    const char *cursor = cleaned;
    while (cursor && cursor[0]) {
        cursor = nextWrappedLine(cursor, line, sizeof(line), maxChars);
        lines++;
    }
    if (scaleOut) *scaleOut = scale;
    return max(1, lines);
}

static boolean isTextSectionHeading(const char *line) {
    int letters = 0;
    int length = (int)strlen(line ? line : "");
    if (length < 2 || length > 30) return false;
    for (int i = 0; i < length; i++) {
        unsigned char c = (unsigned char)line[i];
        if (isalpha(c)) {
            if (!isupper(c)) return false;
            letters++;
        } else if (!isspace(c) && c != '&' && c != '/' && c != '-'
                   && !isdigit(c)) {
            return false;
        }
    }
    return letters >= 2;
}

static int drawWrappedTextPageStyled(SDL_Renderer *renderer, const char *source,
                                     const SDL_Rect *rect, int requestedPage,
                                     SDL_Color color, boolean centered,
                                     boolean accentHeadings,
                                     boolean outlined) {
    int scale, maxChars, linesPerPage;
    int pages = wrappedTextMetrics(source, rect, mobileUseClassicFont,
                                   &scale, &maxChars, &linesPerPage);
    int page = clampInt(requestedPage, 0, pages - 1);
    static char cleaned[TEXT_MAX_LENGTH * 4];
    char line[256];
    trimButtonLabel(source ? source : "", cleaned, sizeof(cleaned));
    const char *cursor = cleaned;
    int lineNumber = 0;
    int firstLine = page * linesPerPage;
    while (cursor && cursor[0] && lineNumber < firstLine + linesPerPage) {
        cursor = nextWrappedLine(cursor, line, sizeof(line), maxChars);
        if (lineNumber >= firstLine) {
            int y = rect->y + 4 + (lineNumber - firstLine) * glyphLineHeight(scale);
            if (!line[0] && messageArchivePresentation()) {
                int center = rect->x + rect->w / 2;
                int sideInset = max(8, rect->w / 14);
                int centerGap = max(12, 4 * scale);
                int ruleY = y + glyphLineHeight(scale) / 2;
                SDL_SetRenderDrawColor(renderer, 69, 113, 117, 135);
                SDL_RenderDrawLine(renderer, rect->x + sideInset, ruleY,
                                   center - centerGap, ruleY);
                SDL_RenderDrawLine(renderer, center + centerGap, ruleY,
                                   rect->x + rect->w - sideInset, ruleY);
                SDL_SetRenderDrawColor(renderer, 187, 145, 68, 190);
                SDL_Rect marker = { center - scale, ruleY - scale,
                                    2 * scale, 2 * scale };
                SDL_RenderFillRect(renderer, &marker);
            }
            boolean heading = accentHeadings && isTextSectionHeading(line);
            SDL_Color lineColor = color;
            if (heading) {
                lineColor = outlined
                    ? (SDL_Color){ 255, 252, 224, 255 }
                    : (SDL_Color){ 246, 235, 190, 255 };
                if (outlined && strncmp(line, "HEALTH", 6) == 0) {
                    lineColor = (SDL_Color){ 157, 224, 164, 255 };
                } else if (outlined && strncmp(line, "DEFENSE", 7) == 0) {
                    lineColor = (SDL_Color){ 143, 210, 226, 255 };
                } else if (outlined && strncmp(line, "DAMAGE", 6) == 0) {
                    lineColor = (SDL_Color){ 240, 157, 135, 255 };
                }
            }
            int textWidth = labelPixelWidth((int)strlen(line), scale);
            int x = centered ? rect->x + max(4, (rect->w - textWidth) / 2)
                             : rect->x + 4;
            if (heading) {
                SDL_Rect marker = {
                    x, y + 8 * scale - max(2, scale / 2),
                    min(textWidth, rect->w / 3), max(2, scale / 2)
                };
                SDL_SetRenderDrawColor(renderer, 83, 141, 147, 180);
                SDL_RenderFillRect(renderer, &marker);
            }
            setGlyphColor(renderer, lineColor);
            for (int i = 0; line[i]; i++) {
                if (!isspace((unsigned char)line[i])) {
                    if (outlined) {
                        SDL_Color outlineColor = { 0, 0, 0, 245 };
                        int outline = max(2, scale / 2);
                        setGlyphColor(renderer, outlineColor);
                        for (int oy = -outline; oy <= outline; oy++) {
                            for (int ox = -outline; ox <= outline; ox++) {
                                if (ox || oy) {
                                    drawGlyph(renderer, line[i],
                                              x + i * glyphAdvance(scale) + ox,
                                              y + oy, scale);
                                }
                            }
                        }
                        setGlyphColor(renderer, lineColor);
                    }
                    drawGlyph(renderer, line[i], x + i * glyphAdvance(scale), y, scale);
                }
            }
        }
        lineNumber++;
    }
    return pages;
}

static int drawWrappedTextPage(SDL_Renderer *renderer, const char *source,
                               const SDL_Rect *rect, int requestedPage,
                               SDL_Color color) {
    return drawWrappedTextPageStyled(renderer, source, rect, requestedPage,
                                     color, false, false, false);
}

static void setRenderColor(SDL_Renderer *renderer, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
}

static int panelCut(const SDL_Rect *rect) {
    return clampInt(min(rect->w, rect->h) / 10, 4, 18);
}

static void fillChamferedRect(SDL_Renderer *renderer, const SDL_Rect *rect,
                             SDL_Color color, int cut) {
    if (!rect || rect->w <= 0 || rect->h <= 0) return;
    cut = clampInt(cut, 0, max(0, min(rect->w, rect->h) / 2));
    setRenderColor(renderer, color);
    SDL_Rect middle = { rect->x, rect->y + cut, rect->w, max(1, rect->h - 2 * cut) };
    SDL_Rect top = { rect->x + cut, rect->y, max(1, rect->w - 2 * cut), cut };
    SDL_Rect bottom = { rect->x + cut, rect->y + rect->h - cut,
                        max(1, rect->w - 2 * cut), cut };
    SDL_RenderFillRect(renderer, &middle);
    if (cut > 0) {
        SDL_RenderFillRect(renderer, &top);
        SDL_RenderFillRect(renderer, &bottom);
    }
}

static void outlineChamferedRect(SDL_Renderer *renderer, const SDL_Rect *rect,
                                SDL_Color color, int cut) {
    if (!rect || rect->w <= 1 || rect->h <= 1) return;
    cut = clampInt(cut, 0, max(0, min(rect->w, rect->h) / 2));
    SDL_Point points[9] = {
        { rect->x + cut, rect->y },
        { rect->x + rect->w - cut - 1, rect->y },
        { rect->x + rect->w - 1, rect->y + cut },
        { rect->x + rect->w - 1, rect->y + rect->h - cut - 1 },
        { rect->x + rect->w - cut - 1, rect->y + rect->h - 1 },
        { rect->x + cut, rect->y + rect->h - 1 },
        { rect->x, rect->y + rect->h - cut - 1 },
        { rect->x, rect->y + cut },
        { rect->x + cut, rect->y }
    };
    setRenderColor(renderer, color);
    SDL_RenderDrawLines(renderer, points, 9);
}

static void drawLayeredPanel(SDL_Renderer *renderer, const SDL_Rect *rect,
                             SDL_Color fill, SDL_Color border,
                             SDL_Color accent, boolean shadow) {
    int cut = panelCut(rect);
    if (shadow) {
        SDL_Rect shade = { rect->x + max(3, cut / 3), rect->y + max(4, cut / 2),
                           rect->w, rect->h };
        fillChamferedRect(renderer, &shade, (SDL_Color){ 0, 0, 0, 145 }, cut);
    }
    fillChamferedRect(renderer, rect, fill, cut);
    outlineChamferedRect(renderer, rect, border, cut);
    SDL_Rect highlight = {
        rect->x + cut + 2, rect->y + 2,
        max(1, rect->w - 2 * cut - 4), 2
    };
    setRenderColor(renderer, (SDL_Color){ border.r, border.g, border.b, 90 });
    SDL_RenderFillRect(renderer, &highlight);
    SDL_Rect rail = {
        rect->x + max(2, cut / 2), rect->y + cut,
        max(3, cut / 3), max(1, rect->h - 2 * cut)
    };
    setRenderColor(renderer, accent);
    SDL_RenderFillRect(renderer, &rail);
}

static void drawDungeonBackdrop(SDL_Renderer *renderer, const SDL_Rect *safe,
                                boolean hero) {
    setRenderColor(renderer, (SDL_Color){ 4, 8, 12, 255 });
    SDL_RenderFillRect(renderer, safe);

    int step = max(52, min(safe->w, safe->h) / 11);
    setRenderColor(renderer, (SDL_Color){ 31, 63, 70, hero ? 54 : 38 });
    for (int x = safe->x + step / 2; x < safe->x + safe->w; x += step) {
        SDL_RenderDrawLine(renderer, x, safe->y, x, safe->y + safe->h);
    }
    for (int y = safe->y + step / 2; y < safe->y + safe->h; y += step) {
        SDL_RenderDrawLine(renderer, safe->x, y, safe->x + safe->w, y);
    }

    /* A quiet, deterministic dungeon route gives the empty space identity
     * without competing with labels or pretending to be an actionable icon. */
    int routeX = safe->x + safe->w / 10;
    int routeY = safe->y + safe->h / 5;
    int routeW = safe->w * 8 / 10;
    int routeStep = max(18, step / 3);
    setRenderColor(renderer, (SDL_Color){ 86, 145, 148, hero ? 78 : 48 });
    SDL_RenderDrawLine(renderer, routeX, routeY, routeX + routeW / 3, routeY);
    SDL_RenderDrawLine(renderer, routeX + routeW / 3, routeY,
                       routeX + routeW / 3, routeY + routeStep * 2);
    SDL_RenderDrawLine(renderer, routeX + routeW / 3, routeY + routeStep * 2,
                       routeX + routeW * 2 / 3, routeY + routeStep * 2);
    SDL_RenderDrawLine(renderer, routeX + routeW * 2 / 3, routeY + routeStep * 2,
                       routeX + routeW * 2 / 3, routeY + routeStep * 4);
    SDL_RenderDrawLine(renderer, routeX + routeW * 2 / 3, routeY + routeStep * 4,
                       routeX + routeW, routeY + routeStep * 4);

    for (int i = 0; i < 18; i++) {
        int x = safe->x + ((i * 137 + 53) % max(1, safe->w));
        int y = safe->y + ((i * 257 + 97) % max(1, safe->h));
        int size = 2 + (i % 3);
        SDL_Rect dust = { x, y, size, size };
        setRenderColor(renderer, i % 4 == 0
            ? (SDL_Color){ 198, 157, 78, 80 }
            : (SDL_Color){ 87, 137, 143, 52 });
        SDL_RenderFillRect(renderer, &dust);
    }
}

static SDL_Color buttonAccent(const char *source) {
    char label[BUTTON_TEXT_SIZE];
    trimButtonLabel(source, label, sizeof(label));
    for (size_t i = 0; label[i]; i++) label[i] = (char)toupper((unsigned char)label[i]);
    if (strstr(label, "QUIT") || strstr(label, "DELETE") || strstr(label, "ABANDON")
        || strstr(label, "DROP") || strstr(label, "THROW")) {
        return (SDL_Color){ 186, 74, 66, 255 };
    }
    if (strstr(label, "NEW GAME") || strstr(label, "PLAY") || strstr(label, "YES")
        || strstr(label, "SAVE") || strstr(label, "OPEN") || strstr(label, "EQUIP")
        || strstr(label, "APPLY")) {
        return (SDL_Color){ 208, 166, 78, 255 };
    }
    if (strstr(label, "VIEW") || strstr(label, "FEAT") || strstr(label, "DISCOVER")
        || strstr(label, "CALL") || strstr(label, "RELABEL")) {
        return (SDL_Color){ 130, 126, 191, 255 };
    }
    return (SDL_Color){ 88, 157, 164, 255 };
}

static void drawMenuHeader(SDL_Renderer *renderer, const char *title,
                           const SDL_Rect *rect, boolean hero) {
    SDL_Color titleColor = hero ? (SDL_Color){ 226, 205, 151, 255 }
                                : (SDL_Color){ 205, 231, 232, 255 };
    SDL_Rect titleRect = *rect;
    if (!hero) {
        int inset = max(12, rect->h / 8);
        titleRect.x += inset * 2;
        titleRect.w -= inset * 4;
    }
    drawDisplayLabel(renderer, title, &titleRect, titleColor, true, hero ? 9 : 7);

    int lineY = rect->y + rect->h - max(5, rect->h / 10);
    int center = rect->x + rect->w / 2;
    int halfGap = max(28, rect->w / (hero ? 8 : 12));
    setRenderColor(renderer, (SDL_Color){ 70, 129, 137, 175 });
    SDL_RenderDrawLine(renderer, rect->x + rect->w / 10, lineY,
                       center - halfGap, lineY);
    SDL_RenderDrawLine(renderer, center + halfGap, lineY,
                       rect->x + rect->w * 9 / 10, lineY);
    SDL_Rect seal = { center - 5, lineY - 5, 10, 10 };
    setRenderColor(renderer, (SDL_Color){ 208, 166, 78, 220 });
    SDL_RenderDrawRect(renderer, &seal);
}

static void drawClassicMenuHeader(SDL_Renderer *renderer, const char *title,
                                  const SDL_Rect *rect) {
    SDL_Rect titleRect = *rect;
    titleRect.y -= max(0, rect->h / 12);
    drawDisplayLabel(renderer, title, &titleRect,
                     (SDL_Color){ 223, 219, 188, 255 }, true, 7);

    int lineY = rect->y + rect->h - max(3, rect->h / 12);
    int inset = max(18, rect->w / 7);
    setRenderColor(renderer, (SDL_Color){ 119, 101, 67, 205 });
    SDL_RenderDrawLine(renderer, rect->x + inset, lineY,
                       rect->x + rect->w - inset, lineY);
}

static void drawPageControls(SDL_Renderer *renderer, const SDL_Rect *previous,
                             const SDL_Rect *next, const SDL_Rect *footer,
                             int page, int pages) {
    boolean previousEnabled = page > 0;
    boolean nextEnabled = page + 1 < pages;
    SDL_Color muted = { 62, 76, 79, 255 };
    SDL_Color border = { 76, 125, 132, 220 };
    drawLayeredPanel(renderer, previous,
                     previousEnabled ? (SDL_Color){ 14, 28, 35, 248 }
                                     : (SDL_Color){ 9, 15, 20, 240 },
                     previousEnabled ? border : muted,
                     previousEnabled ? (SDL_Color){ 88, 157, 164, 210 } : muted,
                     false);
    drawLayeredPanel(renderer, next,
                     (SDL_Color){ 14, 28, 35, 248 }, border,
                     nextEnabled ? (SDL_Color){ 208, 166, 78, 220 }
                                 : (SDL_Color){ 186, 74, 66, 210 }, false);
    drawLabel(renderer, "PREV", previous,
              previousEnabled ? (SDL_Color){ 189, 215, 214, 255 }
                              : (SDL_Color){ 79, 91, 93, 255 }, true);
    drawLabel(renderer, nextEnabled ? "NEXT" : "CLOSE", next,
              (SDL_Color){ 215, 225, 214, 255 }, true);

    char pageLabel[24];
    snprintf(pageLabel, sizeof(pageLabel), "%d/%d", page + 1, pages);
    SDL_Rect pageRect = {
        previous->x + previous->w,
        footer->y,
        max(1, next->x - (previous->x + previous->w)), footer->h
    };
    drawDisplayLabel(renderer, pageLabel, &pageRect,
                     (SDL_Color){ 149, 145, 123, 255 }, true, 3);
}

static void inventoryRowText(const brogueButton *button,
                             char *label, size_t labelSize) {
    char cleaned[BUTTON_TEXT_SIZE];
    trimButtonLabel(button ? button->text : "", cleaned, sizeof(cleaned));
    const char *cursor = cleaned;
    while (*cursor && isspace((unsigned char)*cursor)) cursor++;

    if (isalpha((unsigned char)cursor[0])
        && (cursor[1] == ')' || cursor[1] == '}')) {
        cursor += 2;
        while (*cursor && isspace((unsigned char)*cursor)) cursor++;
    }
    copyMobileText(label, labelSize, cursor);
}

static void drawInventoryRow(SDL_Renderer *renderer, const brogueButton *button,
                             const SDL_Rect *rect, boolean enabled,
                             boolean pressed, int density10) {
    SDL_Color accent = enabled ? buttonAccent(button->text)
                               : (SDL_Color){ 70, 72, 66, 255 };
    if (pressed) {
        setRenderColor(renderer, (SDL_Color){ 35, 32, 23, 205 });
        SDL_RenderFillRect(renderer, rect);
    }

    int inset = mobileDp(10, density10);
    int ruleY = rect->y + rect->h - 1;
    setRenderColor(renderer, enabled ? (SDL_Color){ 69, 74, 65, 175 }
                                     : (SDL_Color){ 40, 44, 42, 150 });
    SDL_RenderDrawLine(renderer, rect->x + inset, ruleY,
                       rect->x + rect->w - inset, ruleY);
    SDL_Rect mark = {
        rect->x + inset, rect->y + rect->h / 2 - 1,
        max(4, mobileDp(3, density10)), max(2, mobileDp(1, density10))
    };
    setRenderColor(renderer, (SDL_Color){ accent.r, accent.g, accent.b, 220 });
    SDL_RenderFillRect(renderer, &mark);

    char label[BUTTON_TEXT_SIZE];
    inventoryRowText(button, label, sizeof(label));
    SDL_Rect labelRect = {
        mark.x + mark.w + inset, rect->y,
        max(1, rect->w - mark.w - 3 * inset), rect->h
    };
    drawLabel(renderer, label, &labelRect,
              enabled ? (SDL_Color){ 218, 216, 190, 255 }
                      : (SDL_Color){ 98, 99, 88, 255 }, false);
}

static void drawItemAction(SDL_Renderer *renderer, const brogueButton *button,
                           const SDL_Rect *rect, boolean enabled,
                           boolean pressed, int density10) {
    SDL_Color accent = enabled ? buttonAccent(button->text)
                               : (SDL_Color){ 55, 65, 67, 255 };
    if (pressed) {
        setRenderColor(renderer, (SDL_Color){ 35, 32, 23, 205 });
        SDL_RenderFillRect(renderer, rect);
    }
    SDL_Rect underline = {
        rect->x + rect->w / 5, rect->y + rect->h - max(2, mobileDp(1, density10)),
        max(1, rect->w * 3 / 5), max(2, mobileDp(1, density10))
    };
    setRenderColor(renderer, (SDL_Color){ accent.r, accent.g, accent.b, 185 });
    SDL_RenderFillRect(renderer, &underline);
    drawLabel(renderer, button->text, rect,
              enabled ? (SDL_Color){ 218, 216, 190, 255 }
                      : (SDL_Color){ 98, 99, 88, 255 }, true);
}

static void drawCompactListButton(SDL_Renderer *renderer, const SDL_Rect *rect,
                                  const char *label, boolean enabled,
                                  boolean pressed, SDL_Color accent) {
    if (pressed) {
        setRenderColor(renderer, (SDL_Color){ 40, 29, 23, 205 });
        SDL_RenderFillRect(renderer, rect);
    }
    char classicLabel[48];
    snprintf(classicLabel, sizeof(classicLabel), "[ %s ]", label);
    int lineY = rect->y + rect->h / 2;
    int lineWidth = rect->w / 5;
    setRenderColor(renderer, enabled
        ? (SDL_Color){ accent.r, accent.g, accent.b, 180 }
        : (SDL_Color){ 52, 54, 50, 145 });
    SDL_RenderDrawLine(renderer, rect->x, lineY,
                       rect->x + lineWidth, lineY);
    SDL_RenderDrawLine(renderer, rect->x + rect->w - lineWidth, lineY,
                       rect->x + rect->w, lineY);
    drawLabel(renderer, classicLabel, rect,
              enabled ? (SDL_Color){ 218, 219, 199, 255 }
                      : (SDL_Color){ 75, 83, 84, 255 }, true);
}

/* Literal 12x12 silhouettes keep the side rail readable without relying on
 * abstract decoration: d-pad, magnifier, backpack, information, eye, tools. */
static const char *categoryIconRows[MOBILE_CATEGORY_COUNT][12] = {
    {
        ".....33.....", "....2332....", "...223322...", ".....22.....",
        ".....22.....", "322222222223", "332222222233", ".....22.....",
        ".....22.....", "...223322...", "....2332....", ".....33....."
    },
    {
        "....1111....", "..11222211..", ".1223333221.", "1233....3321",
        "123......321", "123......321", "1233....3321", ".1223333221.",
        "..11222211..", ".......122..", "........122.", ".........11."
    },
    {
        "....1111....", "...122221...", "...122221...", "..11111111..",
        ".1222222221.", "123333333321", "123222222321", "123233332321",
        "123233332321", "123333333321", ".1111111111.", "............"
    },
    {
        ".....33.....", "....2332....", "....2332....", "............",
        "....1221....", "....1221....", "....1221....", "....1221....",
        "....1221....", "...123321...", "..12333321..", "..11111111.."
    },
    {
        "............", ".....11.....", "...112211...", "..12222221..",
        ".1223333221.", "12233..33221", "12233..33221", ".1223333221.",
        "..12222221..", "...112211...", ".....11.....", "............"
    },
    {
        "...11..11...", "....1221....", ".1.122221.1.", "111223322111",
        "..12333321..", "11233..33211", "11233..33211", "..12333321..",
        "111223322111", ".1.122221.1.", "....1221....", "...11..11..."
    }
};

static const SDL_Color categoryPrimary[MOBILE_CATEGORY_COUNT] = {
    { 92, 151, 93, 255 }, { 80, 151, 166, 255 }, { 184, 126, 55, 255 },
    { 104, 112, 177, 255 }, { 67, 132, 174, 255 }, { 146, 137, 111, 255 }
};

static const SDL_Color categoryHighlight[MOBILE_CATEGORY_COUNT] = {
    { 157, 211, 128, 255 }, { 172, 226, 229, 255 }, { 238, 190, 82, 255 },
    { 181, 191, 235, 255 }, { 140, 205, 226, 255 }, { 219, 211, 176, 255 }
};

static const SDL_Color categoryShadow[MOBILE_CATEGORY_COUNT] = {
    { 38, 78, 49, 255 }, { 35, 78, 89, 255 }, { 84, 55, 29, 255 },
    { 43, 47, 91, 255 }, { 29, 64, 92, 255 }, { 64, 60, 51, 255 }
};

static void drawCategoryIcon(SDL_Renderer *renderer, int category,
                             const SDL_Rect *rect, boolean active, boolean pressed) {
    category = clampInt(category, 0, MOBILE_CATEGORY_COUNT - 1);
    int iconAreaHeight = rect->h * 68 / 100;
    int scale = max(2, min(rect->w / 15, iconAreaHeight / 14));
    int iconSize = 12 * scale;
    int x = rect->x + (rect->w - iconSize) / 2;
    int y = rect->y + max(4, (iconAreaHeight - iconSize) / 2);
    SDL_Color colors[3] = {
        categoryShadow[category], categoryPrimary[category], categoryHighlight[category]
    };
    if (!active && !pressed) {
        for (int i = 0; i < 3; i++) {
            colors[i].r = (Uint8)(colors[i].r * 72 / 100);
            colors[i].g = (Uint8)(colors[i].g * 72 / 100);
            colors[i].b = (Uint8)(colors[i].b * 72 / 100);
        }
    }
    if (pressed) colors[2] = (SDL_Color){ 240, 247, 235, 255 };

    SDL_Rect pixel = { x, y, scale, scale };
    for (int row = 0; row < 12; row++) {
        for (int col = 0; col < 12; col++) {
            char value = categoryIconRows[category][row][col];
            if (value < '1' || value > '3') continue;
            SDL_Color color = colors[value - '1'];
            SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
            pixel.x = x + col * scale;
            pixel.y = y + row * scale;
            SDL_RenderFillRect(renderer, &pixel);
        }
    }
}

static void drawPadLabel(SDL_Renderer *renderer, int index, const SDL_Rect *rect) {
    boolean inspecting = mobileInspectionActive() || targetingMode;
    const char *label;
    char zoomLabel[24];
    if (targetingMode) {
        label = padLabels[0][index];
    } else if (rogue.playbackMode && activeCategory == 0) {
        static const char *playbackLabels[9] = {
            "Prev", "Faster", "Next", "Prev turn", "Pause", "Next turn", "Inv", "Slower", "Help"
        };
        label = playbackLabels[index];
        if (index == 4) label = rogue.playbackPaused ? "Play" : "Pause";
    } else {
        label = inspecting ? padLabels[0][index]
                           : padLabels[activeCategory][index];
    }
    if (!inspecting && activeCategory == 4 && index == 3) {
        snprintf(zoomLabel, sizeof(zoomLabel), "Zoom %.2fx", mobileZoomFactor());
        label = zoomLabel;
    }
    if (!inspecting && activeCategory == 5 && index == 3) {
        label = mobileLandscapeControllerLeft ? "To Right" : "To Left";
    }
    if (!inspecting && activeCategory == 5 && index == 1 && !WIZARD_MODE) {
        label = "";
    }
    if (inspecting && index == 4) label = "Select";
    boolean enabled = keyForPad(index) != 0;
    boolean isCenter = index == 4 && (activeCategory == 0 || inspecting);
    SDL_Color labelColor = padPressed == index
        ? (SDL_Color){ 235, 249, 250, 255 }
        : (!enabled ? (SDL_Color){ 59, 72, 75, 255 }
                    : (isCenter ? (SDL_Color){ 222, 218, 184, 255 }
                                : (SDL_Color){ 190, 219, 218, 255 }));
    drawControlLabel(renderer, label, rect, labelColor, true);
}

static void drawHudMetric(SDL_Renderer *renderer, const char *label,
                          const char *value, const SDL_Rect *rect, int scale,
                          SDL_Color labelColor, SDL_Color valueColor) {
    int labelWidth = labelPixelWidth((int)strlen(label), scale);
    int valueWidth = labelPixelWidth((int)strlen(value), scale);
    int gap = glyphAdvance(scale);
    int totalWidth = labelWidth + gap + valueWidth;
    int startX = rect->x + max(0, (rect->w - totalWidth) / 2);

    SDL_Rect labelRect = {
        startX - scale, rect->y,
        labelWidth + 2 * scale, rect->h
    };
    SDL_Rect valueRect = {
        startX + labelWidth + gap - scale, rect->y,
        valueWidth + 2 * scale, rect->h
    };
    drawSizedLabel(renderer, label, &labelRect, labelColor, false, scale);
    drawSizedLabel(renderer, value, &valueRect, valueColor, false, scale);
}

static void drawGameplayStatusBar(SDL_Renderer *renderer, int margin) {
    int statusLineHeight = max(40, margin + 18);
    int statusHeight = max(132, statusLineHeight * 3 + margin);
    SDL_Rect panel = {
        layout.safeArea.x, layout.safeArea.y,
        layout.safeArea.w, statusHeight
    };
    setRenderColor(renderer, (SDL_Color){ 3, 5, 4, 246 });
    SDL_RenderFillRect(renderer, &panel);

    /* The gameplay controls retain their Oryx face; only this compact ledger
     * uses the same classic Brogue typography as inventory and item details. */
    boolean previousFont = mobileUseClassicFont;
    mobileUseClassicFont = true;

    char hpValue[24], depthValue[16], strengthValue[16];
    char armorValue[16], goldValue[24], stealthValue[16];
    snprintf(hpValue, sizeof(hpValue), "%d/%d",
             player.currentHP, player.info.maxHP);
    snprintf(depthValue, sizeof(depthValue), "%d", rogue.depthLevel);
    snprintf(strengthValue, sizeof(strengthValue), "%d",
             rogue.strength - player.weaknessAmount);
    snprintf(armorValue, sizeof(armorValue), "%d", displayedArmorValue());
    snprintf(goldValue, sizeof(goldValue), "%lu", rogue.gold);
    snprintf(stealthValue, sizeof(stealthValue), "%d", rogue.stealthRange);

    int contentX = panel.x + margin;
    int contentWidth = max(1, panel.w - 2 * margin);
    int columnGap = max(4, margin / 3);
    int columnWidth = max(1, (contentWidth - 2 * columnGap) / 3);
    int topInset = max(2, margin / 5);
    int metricScale = clampInt(statusLineHeight / 12, 2, 4);
    SDL_Color labelColor = { 126, 158, 151, 255 };
    SDL_Color valueColor = { 225, 221, 190, 255 };
    SDL_Color treasureColor = { 218, 177, 88, 255 };
    SDL_Color hpColor = player.info.maxHP > 0
        && player.currentHP * 4 <= player.info.maxHP
        ? (SDL_Color){ 228, 116, 98, 255 } : valueColor;

    SDL_Rect metric[6];
    for (int i = 0; i < 3; i++) {
        metric[i] = (SDL_Rect){
            contentX + i * (columnWidth + columnGap),
            panel.y + topInset, columnWidth, statusLineHeight
        };
        metric[i + 3] = metric[i];
        metric[i + 3].y += statusLineHeight;
    }
    drawHudMetric(renderer, "HP", hpValue, &metric[0], metricScale,
                  labelColor, hpColor);
    drawHudMetric(renderer, "DEPTH", depthValue, &metric[1], metricScale,
                  labelColor, treasureColor);
    drawHudMetric(renderer, "STR", strengthValue, &metric[2], metricScale,
                  labelColor, valueColor);
    drawHudMetric(renderer, "ARMOR", armorValue, &metric[3], metricScale,
                  labelColor, valueColor);
    drawHudMetric(renderer, "GOLD", goldValue, &metric[4], metricScale,
                  labelColor, treasureColor);
    drawHudMetric(renderer, "STEALTH", stealthValue, &metric[5], metricScale,
                  labelColor, valueColor);

    setRenderColor(renderer, (SDL_Color){ 53, 65, 59, 155 });
    for (int i = 1; i < 3; i++) {
        int x = contentX + i * columnWidth + (i - 1) * columnGap
            + columnGap / 2;
        SDL_RenderDrawLine(renderer, x, panel.y + margin / 2,
                          x, panel.y + 2 * statusLineHeight);
    }

    char urgentLine[BUTTON_TEXT_SIZE] = "ALERT ";
    int urgentCount = 0;
    if (player.status[STATUS_NUTRITION] <= HUNGER_THRESHOLD) {
        const char *nutrition = player.status[STATUS_NUTRITION] <= FAINT_THRESHOLD
            ? "FAINT" : (player.status[STATUS_NUTRITION] <= WEAK_THRESHOLD
                ? "WEAK" : "HUNGRY");
        strncat(urgentLine, nutrition,
                sizeof(urgentLine) - strlen(urgentLine) - 1);
        urgentCount++;
    }
    for (int i = 0; i < NUMBER_OF_STATUS_EFFECTS && urgentCount < 3; i++) {
        const char *label = mobileUrgentStatusLabel(i);
        if (!label || player.status[i] <= 0) continue;
        char weakened[32];
        if (i == STATUS_WEAKENED) {
            snprintf(weakened, sizeof(weakened), "WEAK %d",
                     player.weaknessAmount);
            label = weakened;
        }
        if (urgentLine[6]) {
            strncat(urgentLine, " / ",
                    sizeof(urgentLine) - strlen(urgentLine) - 1);
        }
        strncat(urgentLine, label,
                sizeof(urgentLine) - strlen(urgentLine) - 1);
        urgentCount++;
    }
    if (!urgentCount) strcpy(urgentLine, "STATUS OK");

    SDL_Rect statusRect = {
        contentX, panel.y + topInset + 2 * statusLineHeight,
        contentWidth, max(1, panel.h - topInset - 2 * statusLineHeight)
    };
    int statusScale = metricScale;
    while (statusScale > 2
        && labelPixelWidth((int)strlen(urgentLine), statusScale)
            > statusRect.w - 2 * margin) {
        statusScale--;
    }
    int statusTextWidth = labelPixelWidth((int)strlen(urgentLine), statusScale);
    int centerX = statusRect.x + statusRect.w / 2;
    int halfGap = statusTextWidth / 2 + margin;
    int ruleY = statusRect.y + statusRect.h / 2;
    setRenderColor(renderer, urgentCount
        ? (SDL_Color){ 143, 65, 54, 190 }
        : (SDL_Color){ 73, 112, 93, 175 });
    if (centerX - halfGap > statusRect.x) {
        SDL_RenderDrawLine(renderer, statusRect.x, ruleY,
                          centerX - halfGap, ruleY);
    }
    if (centerX + halfGap < statusRect.x + statusRect.w) {
        SDL_RenderDrawLine(renderer, centerX + halfGap, ruleY,
                          statusRect.x + statusRect.w, ruleY);
    }
    drawSizedLabel(renderer, urgentLine, &statusRect,
                   urgentCount ? (SDL_Color){ 232, 128, 106, 255 }
                               : (SDL_Color){ 137, 195, 165, 255 },
                   true, statusScale);

    setRenderColor(renderer, (SDL_Color){ 135, 104, 53, 205 });
    SDL_RenderDrawLine(renderer, panel.x + margin / 2,
                      panel.y + panel.h - 1,
                      panel.x + panel.w - margin / 2,
                      panel.y + panel.h - 1);
    mobileUseClassicFont = previousFont;
}

void mobileUiDraw(SDL_Renderer *renderer) {
    if (!renderer || layout.safeArea.w <= 0) return;
    mobileUseClassicFont = false;
    SDL_BlendMode oldBlend;
    SDL_GetRenderDrawBlendMode(renderer, &oldBlend);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    if (mobileUiTextScreenActive() || mobileUiTextPromptActive()) {
        int density10 = mobileDensity10(layout.safeArea.w, layout.safeArea.h);
        int panelInset = mobileDp(12, density10);
        drawDungeonBackdrop(renderer, &layout.safeArea, false);
        drawMenuHeader(renderer,
                       mobileUiTextScreenActive() ? textScreenTitle : textPromptTitle,
                       &layout.modalTitle, false);

        boolean messageArchive = messageArchivePresentation();
        SDL_Rect textBody = layout.modalBody;
        if (messageArchive) {
            int availableHeight = layout.modalFooter.y
                - mobileDp(12, density10) - panelInset - textBody.y;
            textBody.h = clampInt(availableHeight,
                                  mobileDp(180, density10), textBody.h);
        }
        SDL_Rect bodyPanel = {
            textBody.x - panelInset,
            textBody.y - panelInset,
            textBody.w + 2 * panelInset,
            textBody.h + 2 * panelInset
        };
        boolean compactTextPanel = false;
        if (mobileUiTextScreenActive()) {
            int textScale;
            int lineCount = wrappedTextLineCount(textScreenBody, &textBody,
                                                 false, &textScale);
            int contentPanelHeight = lineCount * 9 * textScale + 2 * panelInset
                + mobileDp(8, density10);
            if (!messageArchive
                && contentPanelHeight < bodyPanel.h * 82 / 100) {
                bodyPanel.h = max(mobileDp(120, density10), contentPanelHeight);
                compactTextPanel = true;
            }
        }
        drawLayeredPanel(renderer, &bodyPanel,
                         (SDL_Color){ 9, 17, 23, 246 },
                         (SDL_Color){ 60, 100, 106, 220 },
                         (SDL_Color){ 187, 145, 68, 210 }, true);

        if (mobileUiTextScreenActive()) {
            textScreenPages = (short)drawWrappedTextPageStyled(
                renderer, textScreenBody, &textBody, textScreenPage,
                (SDL_Color){ 200, 215, 207, 255 }, false, true, false);
            textScreenPage = (short)clampInt(textScreenPage, 0, textScreenPages - 1);
            if (textScreenPages > 1) {
                drawPageControls(renderer, &layout.listPrevious, &layout.listNext,
                                 &layout.modalFooter, textScreenPage, textScreenPages);
            } else {
                SDL_Rect closeButton = layout.modalFooter;
                closeButton.x += closeButton.w / 8;
                closeButton.w -= closeButton.w / 4;
                if (compactTextPanel) {
                    closeButton.y = bodyPanel.y + bodyPanel.h + mobileDp(12, density10);
                }
                drawLayeredPanel(renderer, &closeButton,
                                 (SDL_Color){ 15, 31, 38, 248 },
                                 (SDL_Color){ 77, 129, 135, 230 },
                                 (SDL_Color){ 208, 166, 78, 220 }, true);
                drawLabel(renderer, "TAP TO CLOSE", &closeButton,
                          (SDL_Color){ 205, 224, 218, 255 }, true);
            }
        } else {
            boolean numericPrompt = numericPromptActive;
            SDL_Rect prompt = layout.modalBody;
            prompt.h = max(80, layout.modalBody.h * (numericPrompt ? 28 : 38) / 100);
            drawWrappedTextPage(renderer, textPromptBody, &prompt, 0,
                                (SDL_Color){ 200, 215, 207, 255 });
            int fieldHeight = clampInt(layout.modalBody.h / (numericPrompt ? 7 : 6),
                                       mobileDp(numericPrompt ? 48 : 52, density10),
                                       mobileDp(numericPrompt ? 68 : 76, density10));
            SDL_Rect field = {
                layout.modalBody.x,
                layout.modalBody.y + prompt.h
                    + mobileDp(numericPrompt ? 12 : 20, density10),
                layout.modalBody.w, fieldHeight
            };
            drawLayeredPanel(renderer, &field,
                             (SDL_Color){ 5, 12, 17, 255 },
                             (SDL_Color){ 84, 143, 150, 240 },
                             (SDL_Color){ 208, 166, 78, 230 }, false);
            char entry[BUTTON_TEXT_SIZE];
            snprintf(entry, sizeof(entry), "> %s_", textPromptInput);
            SDL_Rect fieldText = field;
            fieldText.x += mobileDp(18, density10);
            fieldText.w -= mobileDp(30, density10);
            drawLabel(renderer, entry, &fieldText,
                      (SDL_Color){ 232, 218, 169, 255 }, false);
            if (numericPrompt) {
                static const char *numericLabels[12] = {
                    "1", "2", "3", "4", "5", "6",
                    "7", "8", "9", "DEL", "0", "ENTER"
                };
                for (int index = 0; index < 12; index++) {
                    SDL_Rect key;
                    numericPromptKeyRect(index, &key);
                    boolean focused = controllerNavigationActive
                        && controllerPromptFocus == index;
                    drawLayeredPanel(renderer, &key,
                                     focused ? (SDL_Color){ 35, 61, 67, 255 }
                                             : (SDL_Color){ 14, 28, 35, 250 },
                                     focused ? (SDL_Color){ 194, 224, 226, 255 }
                                             : (SDL_Color){ 67, 112, 120, 230 },
                                     index == 11
                                         ? (SDL_Color){ 196, 153, 69, 220 }
                                         : (SDL_Color){ 86, 139, 143, 180 }, true);
                    drawLabel(renderer, numericLabels[index], &key,
                              index == 11
                                  ? (SDL_Color){ 232, 218, 169, 255 }
                                  : (SDL_Color){ 191, 215, 208, 255 }, true);
                }
                drawLabel(renderer, "TAP ENTER TO ACCEPT   BACK CANCELS",
                          &layout.modalFooter,
                          (SDL_Color){ 185, 207, 203, 255 }, true);
            } else {
                drawLayeredPanel(renderer, &layout.modalFooter,
                                 (SDL_Color){ 13, 26, 32, 248 },
                                 (SDL_Color){ 70, 113, 119, 220 },
                                 (SDL_Color){ 88, 157, 164, 210 }, false);
                drawLabel(renderer, "ENTER ACCEPTS   BACK CANCELS",
                          &layout.modalFooter, (SDL_Color){ 185, 207, 203, 255 }, true);
            }
        }
        SDL_SetRenderDrawBlendMode(renderer, oldBlend);
        return;
    }

    if (mobileUiButtonListActive()) {
        boolean mainMenu = mainMenuPresentation();
        boolean inventory = inventoryPresentation();
        boolean itemDetails = itemDetailsPresentation();
        boolean hasCancel = buttonListHasCancel();
        int density10 = mobileDensity10(layout.safeArea.w, layout.safeArea.h);
        mobileUseClassicFont = inventory || itemDetails;
        if (mobileUseClassicFont) {
            setRenderColor(renderer, (SDL_Color){ 3, 5, 4, 255 });
            SDL_RenderFillRect(renderer, &layout.safeArea);
        } else {
            drawDungeonBackdrop(renderer, &layout.safeArea, mainMenu);
        }
        if (mobileUseClassicFont) {
            drawClassicMenuHeader(renderer, buttonListTitle, &layout.modalTitle);
        } else {
            drawMenuHeader(renderer, buttonListTitle, &layout.modalTitle, mainMenu);
        }

        if (buttonListBody[0] && layout.modalBody.w > 0) {
            if (mainMenu) {
                drawWrappedTextPageStyled(renderer, buttonListBody,
                                           &layout.modalBody, 0,
                                           (SDL_Color){ 147, 178, 177, 255 },
                                           true, false, false);
            } else if (inventory) {
                drawWrappedTextPageStyled(renderer, buttonListBody,
                                           &layout.modalBody, 0,
                                           (SDL_Color){ 142, 174, 171, 255 },
                                           true, false, false);
            } else if (itemDetails) {
                int markerWidth = max(2, mobileDp(2, density10));
                SDL_Rect marker = {
                    layout.modalBody.x - mobileDp(8, density10),
                    layout.modalBody.y + mobileDp(2, density10),
                    markerWidth,
                    max(1, layout.modalBody.h - mobileDp(4, density10))
                };
                setRenderColor(renderer, (SDL_Color){ 196, 153, 69, 220 });
                SDL_RenderFillRect(renderer, &marker);
                drawWrappedTextPageStyled(renderer, buttonListBody,
                                           &layout.modalBody, 0,
                                           (SDL_Color){ 197, 214, 206, 255 },
                                           false, false, false);
            } else {
                int panelInset = mobileDp(8, density10);
                SDL_Rect contextPanel = {
                    layout.modalBody.x - panelInset,
                    layout.modalBody.y - panelInset / 2,
                    layout.modalBody.w + 2 * panelInset,
                    layout.modalBody.h + panelInset
                };
                drawLayeredPanel(renderer, &contextPanel,
                                 (SDL_Color){ 9, 18, 24, 242 },
                                 (SDL_Color){ 51, 86, 92, 210 },
                                 (SDL_Color){ 174, 133, 62, 200 }, false);
                drawWrappedTextPageStyled(renderer, buttonListBody,
                                           &layout.modalBody, 0,
                                           (SDL_Color){ 190, 207, 201, 255 },
                                           false, true, false);
            }
        }

        short pageStart = buttonListPageStart();
        for (short i = 0; i < layout.listRowCount; i++) {
            short buttonIndex = buttonListIndexForVisiblePosition((short)(pageStart + i));
            if (buttonIndex < 0) continue;
            brogueButton *button = &buttonList[buttonIndex];
            boolean enabled = buttonListRowEnabled(buttonIndex);
            boolean pressed = buttonIndex == buttonListPressed;
            boolean focused = controllerNavigationActive
                && buttonListIndexForVisiblePosition(controllerButtonFocus)
                    == buttonIndex;
            if (inventory) {
                drawInventoryRow(renderer, button, &layout.listRows[i],
                                 enabled, pressed || focused, density10);
                continue;
            }
            if (itemDetails) {
                drawItemAction(renderer, button, &layout.listRows[i],
                               enabled, pressed || focused, density10);
                continue;
            }
            SDL_Color accent = enabled ? buttonAccent(button->text)
                                      : (SDL_Color){ 57, 67, 68, 255 };
            SDL_Color fill = enabled
                ? ((pressed || focused) ? (SDL_Color){ 30, 61, 67, 255 }
                           : (mainMenu ? (SDL_Color){ 11, 22, 29, 246 }
                                        : (SDL_Color){ 13, 27, 34, 248 }))
                : (SDL_Color){ 9, 14, 18, 235 };
            SDL_Color border = enabled
                ? ((pressed || focused) ? (SDL_Color){ 137, 188, 190, 255 }
                           : (SDL_Color){ 58, 96, 101, 230 })
                : (SDL_Color){ 42, 50, 52, 210 };
            SDL_Rect card = layout.listRows[i];
            if (pressed) card.y += min(3, max(1, card.h / 30));
            drawLayeredPanel(renderer, &card, fill, border, accent,
                             enabled && !pressed && !focused);

            int labelInset = max(mobileDp(22, density10), card.h / 5);
            SDL_Rect labelRect = card;
            labelRect.x += labelInset;
            labelRect.w -= labelInset + max(mobileDp(28, density10), card.h / 3);
            drawLabel(renderer, button->text, &labelRect,
                      enabled ? (SDL_Color){ 211, 227, 220, 255 }
                              : (SDL_Color){ 92, 103, 104, 255 }, false);
            if (enabled) {
                int arrowWidth = max(mobileDp(18, density10), card.h / 4);
                SDL_Rect arrow = {
                    card.x + card.w - arrowWidth - max(6, panelCut(&card) / 2),
                    card.y, arrowWidth, card.h
                };
                drawDisplayLabel(renderer, ">", &arrow,
                                 (SDL_Color){ accent.r, accent.g, accent.b, 235 },
                                 true, 3);
            }
        }

        int pageCount = buttonListPageCount();
        if (hasCancel) {
            if (pageCount > 1) {
                boolean previousEnabled = buttonListPage > 0;
                boolean nextEnabled = buttonListPage + 1 < pageCount;
                drawCompactListButton(renderer, &layout.listPrevious, "PREV",
                                      previousEnabled, false,
                                      (SDL_Color){ 88, 157, 164, 220 });
                drawCompactListButton(renderer, &layout.listNext, "NEXT",
                                      nextEnabled, false,
                                      (SDL_Color){ 88, 157, 164, 220 });
                char centerLabel[32];
                snprintf(centerLabel, sizeof(centerLabel), "%s  %d/%d",
                         buttonListCancelLabel(),
                         buttonListPage + 1, pageCount);
                drawCompactListButton(renderer, &layout.listCancel, centerLabel,
                                      true, buttonListCancelPressed,
                                      (SDL_Color){ 190, 117, 74, 225 });
            } else {
                drawCompactListButton(renderer, &layout.listCancel,
                                      buttonListCancelLabel(),
                                      true, buttonListCancelPressed,
                                      (SDL_Color){ 190, 117, 74, 225 });
            }
        } else if (pageCount > 1) {
            drawPageControls(renderer, &layout.listPrevious, &layout.listNext,
                             &layout.modalFooter, buttonListPage, pageCount);
        }
        SDL_SetRenderDrawBlendMode(renderer, oldBlend);
        return;
    }

    int gameplayMargin = max(8, min(24, min(layout.safeArea.w, layout.safeArea.h) / 45));
    if (rogue.gameInProgress) {
        int margin = gameplayMargin;

        if (playbackProgressActive) {
            int density10 = mobileDensity10(layout.safeArea.w, layout.safeArea.h);
            int progressWidth = min(layout.gameArea.w - 2 * margin,
                                    mobileDp(320, density10));
            int progressHeight = mobileDp(96, density10);
            SDL_Rect progressPanel = {
                layout.gameArea.x + (layout.gameArea.w - progressWidth) / 2,
                layout.gameArea.y + (layout.gameArea.h - progressHeight) / 2,
                progressWidth, progressHeight
            };
            drawLayeredPanel(renderer, &progressPanel,
                             (SDL_Color){ 7, 15, 21, 245 },
                             (SDL_Color){ 76, 123, 128, 235 },
                             (SDL_Color){ 196, 153, 69, 220 }, true);
            SDL_Rect progressTitle = progressPanel;
            progressTitle.h = progressHeight / 2;
            drawLabel(renderer, "LOADING RECORDING", &progressTitle,
                      (SDL_Color){ 220, 224, 202, 255 }, true);
            SDL_Rect progressTrack = {
                progressPanel.x + margin,
                progressPanel.y + progressHeight * 3 / 5,
                max(1, progressPanel.w - 2 * margin),
                max(4, mobileDp(8, density10))
            };
            setRenderColor(renderer, (SDL_Color){ 28, 45, 48, 255 });
            SDL_RenderFillRect(renderer, &progressTrack);
            SDL_Rect progressFill = progressTrack;
            progressFill.w = (int)((uint64_t)progressTrack.w
                                   * min(playbackProgressCurrent,
                                         playbackProgressTotal)
                                   / max(1UL, playbackProgressTotal));
            setRenderColor(renderer, (SDL_Color){ 196, 153, 69, 255 });
            SDL_RenderFillRect(renderer, &progressFill);
        }

        boolean inspecting = mobileInspectionActive() || targetingMode;
        if (inspecting && isPosInMap(rogue.cursorLoc)
            && (!inspectionText[0]
                || inspectionTextLoc.x != rogue.cursorLoc.x
                || inspectionTextLoc.y != rogue.cursorLoc.y)) {
            /* A touch can expose the directional shell one frame before the
               main input loop calls printLocationDescription(). Fill that
               presentation-only gap from the same canonical description
               function, and refresh whenever the cursor changes tiles. */
            char liveDescription[DCOLS * 3];
            describeLocation(liveDescription, rogue.cursorLoc.x, rogue.cursorLoc.y);
            if (!liveDescription[0]) {
                if (rogue.cursorLoc.x == player.loc.x && rogue.cursorLoc.y == player.loc.y) {
                    snprintf(liveDescription, sizeof(liveDescription),
                             "you are standing on %s.",
                             tileText(rogue.cursorLoc.x, rogue.cursorLoc.y));
                } else {
                    copyMobileText(liveDescription, sizeof(liveDescription),
                                   "you have not explored this location.");
                }
            }
            mobileUiSetInspectionText(liveDescription);
        }
        char targetingSurface[DCOLS * 3 + 80];
        const char *surfaceText = inspecting && inspectionText[0]
            ? inspectionText : displayedMessage[0];
        if (targetingMode && targetingAction[0]) {
            snprintf(targetingSurface, sizeof(targetingSurface), "%s - select a target.\n%s",
                     targetingAction, surfaceText);
            surfaceText = targetingSurface;
        }
        /* Old saves can retain the desktop keyboard-help prompt in their
           message buffer. Never surface it in the touch-first Android UI. */
        if (!inspecting
            && strstr(surfaceText, "Press <?> for help at any time.")) {
            surfaceText = "";
        }
        if (surfaceText[0]) {
            int density10 = mobileDensity10(layout.safeArea.w, layout.safeArea.h);
            boolean inspectionMessage = inspecting && inspectionText[0];
            /* All transient map text now lives directly below the stat ledger.
             * Inspection is a real information panel: give it a translucent
             * Brogue frame and a padded reading column instead of floating
             * centered glyphs over the dungeon. */
            SDL_Rect message = {
                layout.gameArea.x + margin,
                layout.gameArea.y + margin,
                max(1, layout.gameArea.w - 2 * margin),
                max(1, min(layout.gameArea.h * (inspectionMessage ? 3 : 1) / 5,
                           mobileDp(inspectionMessage ? 420 : 64, density10)))
            };
            if (inspectionMessage) {
                int textScale = 3;
                int lineCount = wrappedTextLineCount(surfaceText, &message,
                                                     mobileUseClassicFont,
                                                     &textScale);
                int panelPadding = mobileDp(10, density10);
                int contentHeight = lineCount * glyphLineHeight(textScale)
                                    + panelPadding + mobileDp(8, density10);
                message.h = clampInt(contentHeight,
                                     mobileDp(112, density10),
                                     max(mobileDp(180, density10),
                                         layout.gameArea.h * 3 / 5));
            }
            if (inspectionMessage && message.h >= mobileDp(132, density10)) {
                /* Long inspection copy should improve map readability rather
                 * than compete with the light revealed tiles. Dim only the
                 * dungeon viewport; the stat ledger and controls remain crisp. */
                setRenderColor(renderer, (SDL_Color){ 0, 0, 0, 118 });
                SDL_RenderFillRect(renderer, &layout.gameArea);
            }
            SDL_Rect textRect = message;
            if (inspectionMessage) {
                /* Keep the map fully visible. Inspection is free text with a
                 * black glyph outline; there is no backing strip or card. */
                int topInset = mobileDp(4, density10);
                textRect.y += topInset;
                textRect.h = max(1, textRect.h - topInset);
            }
            SDL_Rect shadow = textRect;
            shadow.x += max(1, mobileDp(1, density10));
            shadow.y += max(1, mobileDp(1, density10));
            drawWrappedTextPageStyled(renderer, surfaceText, &shadow, 0,
                                      (SDL_Color){ 0, 0, 0, 230 },
                                      !inspectionMessage, inspectionMessage, false);
            drawWrappedTextPageStyled(renderer, surfaceText, &textRect, 0,
                                      inspectionMessage
                                          ? (SDL_Color){ 238, 241, 222, 255 }
                                          : (SDL_Color){ 220, 218, 190, 255 },
                                      !inspectionMessage, inspectionMessage,
                                      inspectionMessage);
        }
    }

    SDL_SetRenderDrawColor(renderer, 3, 6, 9, 245);
    SDL_RenderFillRect(renderer, &layout.controlArea);

    for (int i = 0; i < MOBILE_CATEGORY_COUNT; i++) {
        boolean active = i == activeCategory;
        boolean pressed = i == categoryPressed;
        SDL_Color primary = categoryPrimary[i];
        SDL_Color shadow = categoryShadow[i];
        SDL_Color fill = pressed
            ? (SDL_Color){ (Uint8)min(255, primary.r + 24),
                           (Uint8)min(255, primary.g + 24),
                           (Uint8)min(255, primary.b + 24), 255 }
            : (active ? (SDL_Color){ (Uint8)(shadow.r + primary.r / 4),
                                     (Uint8)(shadow.g + primary.g / 4),
                                     (Uint8)(shadow.b + primary.b / 4), 255 }
                      : (SDL_Color){ 12, 17, 21, 255 });
        SDL_SetRenderDrawColor(renderer, fill.r, fill.g, fill.b, fill.a);
        SDL_RenderFillRect(renderer, &layout.category[i]);
        SDL_Color outline = pressed ? categoryHighlight[i]
            : (active ? primary : (SDL_Color){ 84, 78, 60, 255 });
        SDL_SetRenderDrawColor(renderer, outline.r, outline.g, outline.b, 255);
        SDL_RenderDrawRect(renderer, &layout.category[i]);
        SDL_Rect tabInset = { layout.category[i].x + 3, layout.category[i].y + 3,
                              max(1, layout.category[i].w - 6),
                              max(1, layout.category[i].h - 6) };
        SDL_SetRenderDrawColor(renderer,
                               active ? primary.r : 35,
                               active ? primary.g : 44,
                               active ? primary.b : 45, 255);
        SDL_RenderDrawRect(renderer, &tabInset);
        const char *categoryLabel;
        if (targetingMode) {
            categoryLabel = i == 0 ? "Cancel" : (i == 1 ? "Next" : (i == 2 ? "Select" : ""));
        } else if (rogue.playbackMode && i == 0) {
            categoryLabel = "Playback";
        } else {
            categoryLabel = i == activeCategory && mobileInspectionActive() ? "Exit"
                : categoryShortLabels[i];
        }
        SDL_Color tabColor = pressed ? (SDL_Color){ 235, 249, 250, 255 }
            : (active ? (SDL_Color){ 230, 229, 202, 255 }
                      : (SDL_Color){ 138, 158, 157, 255 });
        drawCategoryIcon(renderer, i, &layout.category[i], active, pressed);
        SDL_Rect labelRect = layout.category[i];
        labelRect.y += labelRect.h * 70 / 100;
        labelRect.h = max(1, labelRect.h * 27 / 100);
        drawControlLabel(renderer, categoryLabel, &labelRect, tabColor, true);
    }

    for (int i = 0; i < 9; i++) {
        boolean enabled = keyForPad(i) != 0;
        boolean isCenter = i == 4 && (activeCategory == 0 || mobileInspectionActive());
        boolean pressed = i == padPressed;
        boolean focused = controllerNavigationActive && controllerPadFocusArmed
            && !targetingMode && !mobileInspectionActive()
            && i == controllerPadFocus;
        SDL_SetRenderDrawColor(renderer,
                               (pressed || focused) ? 62 : (isCenter ? 34 : (enabled ? 17 : 8)),
                               (pressed || focused) ? 103 : (isCenter ? 31 : (enabled ? 23 : 12)),
                               (pressed || focused) ? 111 : (isCenter ? 24 : (enabled ? 28 : 15)), 255);
        SDL_RenderFillRect(renderer, &layout.pad[i]);
        SDL_SetRenderDrawColor(renderer,
                               (pressed || focused) ? 194 : (isCenter ? 142 : (enabled ? 100 : 39)),
                               (pressed || focused) ? 224 : (isCenter ? 118 : (enabled ? 92 : 47)),
                               (pressed || focused) ? 226 : (isCenter ? 72 : (enabled ? 68 : 48)), 255);
        SDL_RenderDrawRect(renderer, &layout.pad[i]);
        SDL_SetRenderDrawColor(renderer,
                               enabled ? 55 : 24,
                               enabled ? 74 : 31,
                               enabled ? 76 : 32, 255);
        SDL_RenderDrawLine(renderer, layout.pad[i].x + 3, layout.pad[i].y + 3,
                           layout.pad[i].x + layout.pad[i].w - 4, layout.pad[i].y + 3);
        SDL_RenderDrawLine(renderer, layout.pad[i].x + 3, layout.pad[i].y + 3,
                           layout.pad[i].x + 3, layout.pad[i].y + layout.pad[i].h - 4);
        drawPadLabel(renderer, i, &layout.pad[i]);
    }

    if (mobileUiAcknowledgmentActive()) {
        int density10 = mobileDensity10(layout.safeArea.w, layout.safeArea.h);
        int acknowledgeMargin = mobileDp(16, density10);
        SDL_SetRenderDrawColor(renderer, 3, 6, 9, 248);
        SDL_RenderFillRect(renderer, &layout.controlArea);
        SDL_SetRenderDrawColor(renderer, 73, 119, 122, 185);
        SDL_RenderDrawLine(renderer, layout.controlArea.x + acknowledgeMargin,
                           layout.controlArea.y,
                           layout.controlArea.x + layout.controlArea.w - acknowledgeMargin,
                           layout.controlArea.y);

        int buttonHeight = clampInt(layout.controlArea.h * 42 / 100,
                                    mobileDp(72, density10),
                                    mobileDp(150, density10));
        SDL_Rect continueButton = {
            layout.controlArea.x + acknowledgeMargin,
            layout.controlArea.y + (layout.controlArea.h - buttonHeight) / 2,
            layout.controlArea.w - 2 * acknowledgeMargin,
            buttonHeight
        };
        drawLayeredPanel(renderer, &continueButton,
                         (SDL_Color){ 13, 30, 36, 252 },
                         (SDL_Color){ 78, 132, 136, 235 },
                         (SDL_Color){ 208, 166, 78, 225 }, true);
        drawLabel(renderer, "CONTINUE", &continueButton,
                  (SDL_Color){ 216, 229, 218, 255 }, true);
    }

    /* Landscape controls occupy a full-height side rail, including the empty
       area above their button grid. Draw the HUD last so that rail background
       cannot cover the right-hand (or left-hand after swapping) stats. */
    if (rogue.gameInProgress) {
        drawGameplayStatusBar(renderer, gameplayMargin);
    }

    SDL_SetRenderDrawBlendMode(renderer, oldBlend);
}

#endif /* BROGUE_ANDROID */
