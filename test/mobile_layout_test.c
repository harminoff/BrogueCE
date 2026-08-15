#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "mobile-ui.h"
#include "GlobalsBase.h"

/* Keep this as a standalone platform-adapter test instead of linking the
   entire game. Production definitions come from GlobalsBase.c/main.c. */
creature player;
playerCharacter rogue;
enum graphicsModes graphicsMode = TEXT_GRAPHICS;
char dataDirectory[BROGUE_FILENAME_MAX] = ".";
char displayedMessage[MESSAGE_LINES][COLS * 2];

void hideCursor(void) {
    rogue.cursorMode = false;
    rogue.cursorLoc = INVALID_POS;
}

short displayedArmorValue(void) {
    return 0;
}

void describeLocation(char buf[DCOLS], short x, short y) {
    snprintf(buf, DCOLS, "you see floor at %d, %d.", x, y);
}

const char *tileText(short x, short y) {
    (void)x;
    (void)y;
    return "the ground";
}

static void initializeTestButton(brogueButton *button) {
    memset(button, 0, sizeof(*button));
    button->flags = B_ENABLED | B_DRAW;
    button->opacity = 100;
}

static void assertLayout(int width, int height, boolean portrait) {
    mobileUiUpdateLayout(width, height);
    const mobileUiLayout *layout = mobileUiGetLayout();
    assert(layout->portrait == portrait);
    assert(layout->safeArea.w > 0 && layout->safeArea.h > 0);
    assert(layout->gameArea.w > 0 && layout->gameArea.h > 0);
    for (int i = 0; i < 9; i++) {
        assert(layout->pad[i].w > 0 && layout->pad[i].h > 0);
        assert(layout->pad[i].x >= layout->controlArea.x);
        assert(layout->pad[i].y >= layout->controlArea.y);
        assert(layout->pad[i].x + layout->pad[i].w <= layout->controlArea.x + layout->controlArea.w);
        assert(layout->pad[i].y + layout->pad[i].h <= layout->controlArea.y + layout->controlArea.h);
    }
    assert(layout->gameArea.x + layout->gameArea.w <= layout->controlArea.x
           || layout->gameArea.y + layout->gameArea.h <= layout->controlArea.y);
}

int main(void) {
    mobileUiSetInsets(0, 0, 0, 0);
    assertLayout(1080, 2160, true);
    assertLayout(2160, 1080, false);

    mobileUiSetInsets(80, 40, 80, 60);
    assertLayout(2160, 1080, false);
    const mobileUiLayout *layout = mobileUiGetLayout();
    assert(layout->safeArea.x == 80 && layout->safeArea.y == 40);
    assert(layout->safeArea.w == 2000 && layout->safeArea.h == 980);

    /* The title screen uses compact, phone-sized action cards instead of
       stretching four choices into four giant equal-height slabs. */
    boolean initialGameInProgress = rogue.gameInProgress;
    rogue.gameInProgress = false;
    brogueButton mainButtons[4] = {{{0}}};
    const char *mainLabels[4] = { "NEW GAME", "PLAY", "VIEW", "QUIT" };
    for (int i = 0; i < 4; i++) {
        initializeTestButton(&mainButtons[i]);
        strcpy(mainButtons[i].text, mainLabels[i]);
        mainButtons[i].hotkey[0] = mainLabels[i][0];
    }
    mobileUiBeginButtonList(mainButtons, 4);
    mobileUiSetButtonListContext("BROGUE", "A touch-first port of Brogue Community Edition.");
    mobileUiSetInsets(0, 0, 0, 0);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    assert(layout->listRowCount == 4);
    assert(layout->listRows[0].h >= 120 && layout->listRows[0].h <= 240);
    assert(layout->listRows[1].y > layout->listRows[0].y + layout->listRows[0].h);
    assert(layout->listRows[3].y + layout->listRows[3].h
           <= layout->safeArea.y + layout->safeArea.h);

    /* The animated title loop may present the same list again between a
       normal-duration finger-down and finger-up. That redraw must not reset
       the active gesture or fresh-touch guard. */
    rogueEvent titleEvent;
    float titleX = (float)(layout->listRows[0].x + layout->listRows[0].w / 2) / 1080.0f;
    float titleY = (float)(layout->listRows[0].y + layout->listRows[0].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(titleX, titleY, &titleEvent));
    mobileUiBeginButtonList(mainButtons, 4);
    assert(mobileUiHandleTouchUp(titleX, titleY, &titleEvent));
    assert(titleEvent.eventType == KEYSTROKE && titleEvent.param1 == 'N');

    mobileUiEndButtonList();
    rogue.gameInProgress = initialGameInProgress;

    /* Modal lists retain context, suppress the gameplay canvas, and omit
       invisible keyboard-only navigation buttons from the touch rows. */
    brogueButton modalButtons[4] = {{{0}}};
    initializeTestButton(&modalButtons[0]);
    strcpy(modalButtons[0].text, "YES");
    modalButtons[0].hotkey[0] = 'y';
    initializeTestButton(&modalButtons[1]);
    modalButtons[1].flags = B_ENABLED;
    modalButtons[1].hotkey[0] = UP_ARROW;
    initializeTestButton(&modalButtons[2]);
    strcpy(modalButtons[2].text, "PRESS A-Z FOR MORE INFO");
    modalButtons[2].hotkey[0] = 0;
    initializeTestButton(&modalButtons[3]);
    strcpy(modalButtons[3].text, "DESKTOP STATUS HINT");
    modalButtons[3].flags = B_DRAW;
    modalButtons[3].hotkey[0] = 'z';
    mobileUiSetNextButtonListContext("CONFIRM", "Keep this run?");
    mobileUiBeginButtonList(modalButtons, 4);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    assert(mobileUiButtonListActive());
    assert(layout->gameArea.w == 0 && layout->gameArea.h == 0);
    assert(layout->modalTitle.w > 0 && layout->modalBody.w > 0);
    assert(layout->listRowCount == 1);
    rogueEvent modalEvent;
    /* A release left over from the command that opened a modal cannot select
       the card beneath it. */
    float modalX = (float)(layout->listRows[0].x + layout->listRows[0].w / 2) / 1080.0f;
    float modalY = (float)(layout->listRows[0].y + layout->listRows[0].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchUp(modalX, modalY, &modalEvent));
    assert(modalEvent.eventType == EVENT_ERROR);
    assert(mobileUiHandleTouchDown(modalX, modalY, &modalEvent));
    assert(mobileUiHandleTouchUp(modalX, modalY, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == 'y');
    mobileUiEndButtonList();

    /* Inventory is a dense touch list: its hint is a slim caption, its rows
       are ledger-like rather than oversized menu cards, and it always has an
       explicit touch target for leaving the screen. */
    brogueButton inventoryButtons[4] = {{{0}}};
    const char *inventoryLabels[4] = {
        " b) A +0 dagger <12> (in hand)",
        " d) +0 leather armor [3]<10> (worn)",
        " a) Some food", " c) 15 +0 darts <10>"
    };
    for (int i = 0; i < 4; i++) {
        initializeTestButton(&inventoryButtons[i]);
        strcpy(inventoryButtons[i].text, inventoryLabels[i]);
        inventoryButtons[i].hotkey[0] = (char)('a' + i);
    }
    mobileUiSetNextButtonListContext("INVENTORY", "Tap an item to inspect it.");
    mobileUiBeginButtonList(inventoryButtons, 4);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    assert(layout->modalBody.h > 0 && layout->modalBody.h <= 120);
    assert(layout->listRowCount == 4);
    assert(layout->listRows[0].h <= 150);
    assert(layout->listRows[1].y > layout->listRows[0].y + layout->listRows[0].h);
    assert(layout->listCancel.w > 0 && layout->listCancel.h > 0);
    float cancelX = (float)(layout->listCancel.x + layout->listCancel.w / 2) / 1080.0f;
    float cancelY = (float)(layout->listCancel.y + layout->listCancel.h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(cancelX, cancelY, &modalEvent));
    assert(mobileUiHandleTouchUp(cancelX, cancelY, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == ESCAPE_KEY);
    mobileUiEndButtonList();

    /* Item commands use a compact two-column action grid and Back returns to
       the inventory through Brogue's existing Escape event. */
    brogueButton detailButtons[5] = {{{0}}};
    const char *detailLabels[5] = { "equip", "drop", "throw", "call", "Relabel" };
    const char detailKeys[5] = { 'e', 'd', 't', 'c', 'R' };
    for (int i = 0; i < 5; i++) {
        initializeTestButton(&detailButtons[i]);
        strcpy(detailButtons[i].text, detailLabels[i]);
        detailButtons[i].hotkey[0] = detailKeys[i];
    }
    mobileUiSetNextButtonListContext(
        "ITEM DETAILS",
        "15 +0 darts <10> (c)\n\nThese simple metal spikes are weighted to fly true.\n"
        "Wielding them improves current accuracy but reduces damage.");
    mobileUiBeginButtonList(detailButtons, 5);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    assert(layout->modalBody.h > 0 && layout->modalBody.h <= 2160 * 28 / 100);
    assert(layout->listRowCount == 5);
    assert(layout->listRows[0].y == layout->listRows[1].y);
    assert(layout->listRows[0].x + layout->listRows[0].w < layout->listRows[1].x);
    assert(layout->listRows[2].y > layout->listRows[0].y + layout->listRows[0].h);
    assert(layout->listCancel.w > 0 && layout->listCancel.h > 0);
    float actionX = (float)(layout->listRows[0].x + layout->listRows[0].w / 2) / 1080.0f;
    float actionY = (float)(layout->listRows[0].y + layout->listRows[0].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(actionX, actionY, &modalEvent));
    assert(mobileUiHandleTouchUp(actionX, actionY, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == 'e');
    cancelX = (float)(layout->listCancel.x + layout->listCancel.w / 2) / 1080.0f;
    cancelY = (float)(layout->listCancel.y + layout->listCancel.h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(cancelX, cancelY, &modalEvent));
    assert(mobileUiHandleTouchUp(cancelX, cancelY, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == ESCAPE_KEY);
    mobileUiEndButtonList();

    /* Deterministic game-over fixture: the Android surface must expose both
       posthumous actions and translate them back to Brogue's existing keys.
       This keeps the death -> inventory -> continue contract testable without
       requiring a real run to die during a layout test. */
    brogueButton deathButtons[2] = {{{0}}};
    initializeTestButton(&deathButtons[0]);
    initializeTestButton(&deathButtons[1]);
    strcpy(deathButtons[0].text, "Continue");
    strcpy(deathButtons[1].text, "Inventory");
    deathButtons[0].hotkey[0] = ACKNOWLEDGE_KEY;
    deathButtons[1].hotkey[0] = INVENTORY_KEY;
    mobileUiSetNextButtonListContext("GAME OVER", "You die...\nThe dungeon claims another adventurer.");
    mobileUiBeginButtonList(deathButtons, 2);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    assert(layout->listRowCount == 2);
    float deathContinueX = (float)(layout->listRows[0].x + layout->listRows[0].w / 2) / 1080.0f;
    float deathContinueY = (float)(layout->listRows[0].y + layout->listRows[0].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(deathContinueX, deathContinueY, &modalEvent));
    assert(mobileUiHandleTouchUp(deathContinueX, deathContinueY, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == ACKNOWLEDGE_KEY);
    float deathInventoryX = (float)(layout->listRows[1].x + layout->listRows[1].w / 2) / 1080.0f;
    float deathInventoryY = (float)(layout->listRows[1].y + layout->listRows[1].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(deathInventoryX, deathInventoryY, &modalEvent));
    assert(mobileUiHandleTouchUp(deathInventoryX, deathInventoryY, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == INVENTORY_KEY);
    mobileUiEndButtonList();

    /* Deterministic end-run fixtures cover both ordinary escape and mastery
       summaries, including the normal acknowledgement path. */
    mobileUiBeginTextScreen("ESCAPED", "Treasure recovered.\nAchievement summary.");
    mobileUiUpdateLayout(1080, 2160);
    assert(mobileUiTextScreenActive());
    assert(mobileUiHandleTouchDown(0.5f, 0.5f, &modalEvent));
    assert(mobileUiHandleTouchUp(0.5f, 0.5f, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == ACKNOWLEDGE_KEY);
    mobileUiEndTextScreen();
    mobileUiBeginTextScreen("MASTERY", "The Dungeons of Doom are mastered.\nHigh score recorded.");
    mobileUiUpdateLayout(1080, 2160);
    assert(mobileUiTextScreenActive());
    mobileUiEndTextScreen();

    /* Playback loading/seek progress is a first-class modal state even when
       exercised with a short fixture recording. */
    mobileUiBeginPlaybackProgress(0, 4);
    mobileUiUpdatePlaybackProgress(2, 4);
    mobileUiEndPlaybackProgress();

    mobileUiBeginTextScreen("HELP", "Movement and item help.");
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    assert(mobileUiTextScreenActive());
    assert(layout->gameArea.w == 0 && layout->modalFooter.w > 0);
    assert(mobileUiHandleTouchUp(0.5f, 0.5f, &modalEvent));
    assert(modalEvent.eventType == EVENT_ERROR);
    assert(mobileUiHandleTouchDown(0.5f, 0.5f, &modalEvent));
    assert(mobileUiHandleTouchUp(0.5f, 0.5f, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == ACKNOWLEDGE_KEY);
    mobileUiEndTextScreen();

    mobileUiBeginTextPrompt("ENTER SEED", "Generate dungeon with seed number:", "1", false);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    assert(mobileUiTextPromptActive());
    assert(layout->gameArea.w == 0 && layout->modalBody.w > 0);
    assert(mobileUiHandleTouchDown(0.5f, 0.5f, &modalEvent));
    assert(mobileUiHandleTouchUp(0.5f, 0.5f, &modalEvent));
    assert(modalEvent.eventType == EVENT_ERROR);
    mobileUiEndTextPrompt();

    mobileUiBeginTextPrompt("SELECT QUANTITY", "How many darts do you want to throw?", "1", true);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    assert(mobileUiTextPromptActive() && mobileUiNumericPromptActive());
    int numericGap = 18;
    int numericPromptHeight = layout->modalBody.h * 28 / 100;
    if (numericPromptHeight < 80) numericPromptHeight = 80;
    int numericFieldHeight = layout->modalBody.h / 7;
    if (numericFieldHeight < 144) numericFieldHeight = 144;
    if (numericFieldHeight > 204) numericFieldHeight = 204;
    int numericKeypadY = layout->modalBody.y + numericPromptHeight
        + 12 * 3 / 10 + numericFieldHeight + 10 * 3 / 10;
    int numericKeypadHeight = layout->modalBody.y + layout->modalBody.h - numericKeypadY;
    int numericKeyWidth = (layout->modalBody.w - 2 * numericGap) / 3;
    int numericKeyHeight = (numericKeypadHeight - 3 * numericGap) / 4;
    int enterX = layout->modalBody.x + 2 * (numericKeyWidth + numericGap)
        + numericKeyWidth / 2;
    int enterY = numericKeypadY + 3 * (numericKeyHeight + numericGap)
        + numericKeyHeight / 2;
    assert(mobileUiHandleTouchDown((float)enterX / 1080.0f,
                                   (float)enterY / 2160.0f, &modalEvent));
    assert(modalEvent.eventType == KEYSTROKE && modalEvent.param1 == RETURN_KEY);
    mobileUiEndTextPrompt();

    boolean oldGameInProgress = rogue.gameInProgress;
    pos oldPlayerLoc = player.loc;
    rogue.gameInProgress = true;
    player.loc = (pos){ DCOLS / 2, DROWS / 2 };
    mobileUiSetInsets(0, 0, 0, 0);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    for (int i = 0; i < MOBILE_CATEGORY_COUNT; i++) {
        assert(layout->category[i].w > 0 && layout->category[i].h > 0);
        assert(layout->category[i].x >= layout->controlArea.x);
        assert(layout->category[i].x + layout->category[i].w
               <= layout->controlArea.x + layout->controlArea.w);
    }
    /* Portrait rails use the available width like IVAN instead of leaving a
       framed inset panel around the command surface. */
    assert(layout->category[0].x - layout->safeArea.x <= 32);
    assert(layout->safeArea.x + layout->safeArea.w
           - (layout->category[3].x + layout->category[3].w) <= 32);
    const SDL_Rect *mapWindow = mobileUiGetMapWindow();
    assert(mapWindow->w < DCOLS);
    assert(mapWindow->h > 0 && mapWindow->h < DROWS);
    assert(mapWindow->x <= STAT_BAR_WIDTH + 1 + player.loc.x);
    assert(mapWindow->x + mapWindow->w > STAT_BAR_WIDTH + 1 + player.loc.x);
    rogueEvent event;

    /* The former top-right graphics shortcut is now a non-interactive part of
       the classic HUD. It consumes the gesture without emitting a game key;
       graphics switching remains available from Display -> Graphics. */
    float hudX = (float)(layout->safeArea.x + layout->safeArea.w - 20) / 1080.0f;
    float hudY = (float)(layout->safeArea.y + layout->gameArea.y) / 2.0f / 2160.0f;
    assert(mobileUiHandleTouchDown(hudX, hudY, &event));
    assert(event.eventType == EVENT_ERROR);
    assert(mobileUiHandleTouchUp(hudX, hudY, &event));
    assert(event.eventType == EVENT_ERROR);

    float displayX = (float)(layout->category[4].x
                             + layout->category[4].w / 2) / 1080.0f;
    float displayY = (float)(layout->category[4].y
                             + layout->category[4].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(displayX, displayY, &event));
    assert(mobileUiHandleTouchUp(displayX, displayY, &event));
    float graphicsX = (float)(layout->pad[2].x + layout->pad[2].w / 2) / 1080.0f;
    float graphicsY = (float)(layout->pad[2].y + layout->pad[2].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(graphicsX, graphicsY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == GRAPHICS_KEY);
    assert(mobileUiHandleTouchUp(graphicsX, graphicsY, &event));

    /* Category changes and rail releases are consumed by the mobile shell;
       they must not surface as Brogue's Event error. */
    float systemX = (float)(layout->category[MOBILE_CATEGORY_COUNT - 1].x
                            + layout->category[MOBILE_CATEGORY_COUNT - 1].w / 2) / 1080.0f;
    float systemY = (float)(layout->category[MOBILE_CATEGORY_COUNT - 1].y
                            + layout->category[MOBILE_CATEGORY_COUNT - 1].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(systemX, systemY, &event));
    assert(event.eventType == EVENT_ERROR);
    assert(mobileUiHandleTouchUp(systemX, systemY, &event));
    assert(event.eventType == EVENT_ERROR);

    /* Empty spacing cells in the focused Info/Display/System pages consume
       touches without inventing a key command or triggering Event error. */
    float emptyX = (float)(layout->pad[1].x + layout->pad[1].w / 2) / 1080.0f;
    float emptyY = (float)(layout->pad[1].y + layout->pad[1].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(emptyX, emptyY, &event));
    assert(event.eventType == EVENT_ERROR);
    assert(mobileUiHandleTouchUp(emptyX, emptyY, &event));
    assert(event.eventType == EVENT_ERROR);

    /* INSPECT enters Brogue's native cursor mode. While it is active, the
       action grid becomes an IVAN-style direction pad with center Select. */
    float moveCenterX = (float)(layout->pad[4].x + layout->pad[4].w / 2) / 1080.0f;
    float moveCenterY = (float)(layout->pad[4].y + layout->pad[4].h / 2) / 2160.0f;
    float exploreCategoryX = (float)(layout->category[1].x + layout->category[1].w / 2) / 1080.0f;
    float exploreCategoryY = (float)(layout->category[1].y + layout->category[1].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(exploreCategoryX, exploreCategoryY, &event));
    assert(mobileUiHandleTouchUp(exploreCategoryX, exploreCategoryY, &event));
    float exploreX = (float)(layout->pad[0].x + layout->pad[0].w / 2) / 1080.0f;
    float exploreY = (float)(layout->pad[0].y + layout->pad[0].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(exploreX, exploreY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == RETURN_KEY);
    assert(mobileUiHandleTouchUp(exploreX, exploreY, &event));

    rogue.cursorMode = true;
    float northX = (float)(layout->pad[1].x + layout->pad[1].w / 2) / 1080.0f;
    float northY = (float)(layout->pad[1].y + layout->pad[1].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(northX, northY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == UP_KEY);
    assert(mobileUiHandleTouchUp(northX, northY, &event));
    assert(mobileUiHandleTouchDown(moveCenterX, moveCenterY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == RETURN_KEY);
    assert(mobileUiHandleTouchUp(moveCenterX, moveCenterY, &event));

    /* Tapping the active Explore rail exits cursor mode, and Auto remains a
       separate action so the existing auto-explore command is not lost. */
    assert(mobileUiHandleTouchDown(exploreCategoryX, exploreCategoryY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == ESCAPE_KEY);
    assert(mobileUiHandleTouchUp(exploreCategoryX, exploreCategoryY, &event));
    rogue.cursorMode = false;
    float autoX = (float)(layout->pad[8].x + layout->pad[8].w / 2) / 1080.0f;
    float autoY = (float)(layout->pad[8].y + layout->pad[8].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(autoX, autoY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == EXPLORE_KEY);
    assert(mobileUiHandleTouchUp(autoX, autoY, &event));
    rogue.gameInProgress = oldGameInProgress;
    player.loc = oldPlayerLoc;

    /* Targeting uses the same directional pad but exposes explicit Cancel,
       Next, and Select rail actions for throws and staff/wand use. */
    mobileUiBeginTargeting("THROW");
    assert(mobileUiTargetingActive());
    float cancelTargetX = (float)(layout->category[0].x + layout->category[0].w / 2) / 1080.0f;
    float cancelTargetY = (float)(layout->category[0].y + layout->category[0].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(cancelTargetX, cancelTargetY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == ESCAPE_KEY);
    assert(mobileUiHandleTouchUp(cancelTargetX, cancelTargetY, &event));
    float selectTargetX = (float)(layout->category[2].x + layout->category[2].w / 2) / 1080.0f;
    float selectTargetY = (float)(layout->category[2].y + layout->category[2].h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(selectTargetX, selectTargetY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == RETURN_KEY);
    assert(mobileUiHandleTouchUp(selectTargetX, selectTargetY, &event));
    mobileUiEndTargeting();
    assert(!mobileUiTargetingActive());

    assert(mobileUiHandleBack(&event));
    assert(event.eventType == KEYSTROKE && event.param1 == ESCAPE_KEY);

    /* The dungeon viewport is display-only. Map taps are consumed without
       entering inspection or producing Brogue's mouse/path movement event. */
    rogue.gameInProgress = true;
    player.loc = (pos){ DCOLS / 2, DROWS / 2 };
    mobileUiSetInsets(0, 0, 0, 0);
    mobileUiUpdateLayout(1080, 2160);
    layout = mobileUiGetLayout();
    float mapX = (float)(layout->gameArea.x + layout->gameArea.w / 2) / 1080.0f;
    float mapY = (float)(layout->gameArea.y + layout->gameArea.h / 2) / 2160.0f;
    assert(mobileUiHandleTouchDown(mapX, mapY, &event));
    assert(event.eventType == EVENT_ERROR);
    assert(mobileUiHandleTouchUp(mapX, mapY, &event));
    assert(event.eventType == EVENT_ERROR);

    /* REQUIRE_ACKNOWLEDGMENT notices temporarily own every touch target. A
       fresh tap anywhere emits Brogue's canonical Space key rather than a
       controller command; the release that opened the notice is ignored. */
    mobileUiBeginAcknowledgment();
    assert(mobileUiAcknowledgmentActive());
    assert(mobileUiHandleTouchUp(mapX, mapY, &event));
    assert(event.eventType == EVENT_ERROR);
    assert(mobileUiHandleTouchDown(mapX, mapY, &event));
    assert(event.eventType == EVENT_ERROR);
    assert(mobileUiHandleTouchUp(mapX, mapY, &event));
    assert(event.eventType == KEYSTROKE && event.param1 == ACKNOWLEDGE_KEY);
    mobileUiEndAcknowledgment();
    assert(!mobileUiAcknowledgmentActive());
    assert(!rogue.cursorMode);
    rogue.gameInProgress = oldGameInProgress;
    player.loc = oldPlayerLoc;
    puts("mobile layout/input checks passed");
    return 0;
}
