#ifdef SDL_PATHS
#include <unistd.h>
#endif

#ifdef BROGUE_ANDROID
#include <unistd.h>
#endif

#include <limits.h>
#ifndef BROGUE_ANDROID
#include <SDL_image.h>
#endif
#include "platform.h"
#include "tiles.h"
#ifdef BROGUE_ANDROID
#include "mobile-ui.h"
#include "sdl2-audio.h"
#endif

#define PAUSE_BETWEEN_EVENT_POLLING     36L//17
#define MAX_REMAPS  128

struct keypair {
    char from;
    char to;
};

static struct keypair remapping[MAX_REMAPS];
static size_t nremaps = 0;
static enum graphicsModes showGraphics = TEXT_GRAPHICS;

static rogueEvent lastEvent;


static void sdlfatal(char *file, int line) {
    fprintf(stderr, "Fatal SDL error (%s:%d): %s\n", file, line, SDL_GetError());
    exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
}


#ifndef BROGUE_ANDROID
static void imgfatal(char *file, int line) {
    fprintf(stderr, "Fatal SDL_image error (%s:%d): %s\n", file, line, IMG_GetError());
    exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
}
#endif


/*
If the key is to be processed, returns true and updates event. False
otherwise. This function only listens for keypresses which do not produce
corresponding TextInputEvents.
*/
static boolean eventFromKey(rogueEvent *event, SDL_Keycode key) {
    event->param1 = -1;

    switch (key) {
        case SDLK_ESCAPE:
            event->param1 = ESCAPE_KEY;
            return true;
        case SDLK_UP:
            event->param1 = UP_ARROW;
            return true;
        case SDLK_DOWN:
            event->param1 = DOWN_ARROW;
            return true;
        case SDLK_RIGHT:
            event->param1 = RIGHT_ARROW;
            return true;
        case SDLK_LEFT:
            event->param1 = LEFT_ARROW;
            return true;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            event->param1 = RETURN_KEY;
            return true;
        case SDLK_BACKSPACE:
            event->param1 = DELETE_KEY;
            return true;
        case SDLK_TAB:
            event->param1 = TAB_KEY;
            return true;
        case SDLK_PRINTSCREEN:
            event->param1 = PRINTSCREEN_KEY;
            return true;
    }

    /*
    Only process keypad events when we're holding a modifier, as there is no
    TextInputEvent then.
    */
    if (event->shiftKey || event->controlKey) {
        switch (key) {
            case SDLK_KP_0:
                event->param1 = NUMPAD_0;
                return true;
            case SDLK_KP_1:
                event->param1 = NUMPAD_1;
                return true;
            case SDLK_KP_2:
                event->param1 = NUMPAD_2;
                return true;
            case SDLK_KP_3:
                event->param1 = NUMPAD_3;
                return true;
            case SDLK_KP_4:
                event->param1 = NUMPAD_4;
                return true;
            case SDLK_KP_5:
                event->param1 = NUMPAD_5;
                return true;
            case SDLK_KP_6:
                event->param1 = NUMPAD_6;
                return true;
            case SDLK_KP_7:
                event->param1 = NUMPAD_7;
                return true;
            case SDLK_KP_8:
                event->param1 = NUMPAD_8;
                return true;
            case SDLK_KP_9:
                event->param1 = NUMPAD_9;
                return true;
        }
    }

    // Ctrl+letter doesn't give a TextInputEvent
    if (event->controlKey && key >= SDLK_a && key <= SDLK_z) {
        event->param1 = 'a' + (key - SDLK_a);
        if (event->shiftKey) event->param1 -= 'a' - 'A';
        return true;
    }

    return false;
}


static boolean _modifierHeld(int mod) {
    SDL_Keymod km = SDL_GetModState();
    return mod == 0 && (km & (KMOD_LSHIFT | KMOD_RSHIFT))
        || mod == 1 && (km & (KMOD_LCTRL | KMOD_RCTRL));
}


static char applyRemaps(char c) {
    for (size_t i=0; i < nremaps; i++) {
        if (remapping[i].from == c) return remapping[i].to;
    }
    return c;
}


/*
If an event is available, returns true and updates returnEvent. Otherwise
it returns false and an error event. This function also processes
platform-specific inputs/behaviours.
*/
static boolean pollBrogueEvent(rogueEvent *returnEvent, boolean textInput) {
    static int mx = 0, my = 0;

    returnEvent->eventType = EVENT_ERROR;
    returnEvent->shiftKey = _modifierHeld(0);
    returnEvent->controlKey = _modifierHeld(1);

    SDL_Event event;
    boolean ret = false;

#ifdef BROGUE_ANDROID
    static boolean textInputActive = false;
    boolean useIme = textInput;
    /* Numeric entry is rendered by the Brogue keypad so Android's IME cannot
       cover the prompt or inject locale-specific punctuation. */
    if (mobileUiNumericPromptActive()) useIme = false;
    if (useIme != textInputActive) {
        if (useIme) SDL_StartTextInput();
        else SDL_StopTextInput();
        textInputActive = useIme;
    }
    if (mobileUiPollRepeat(returnEvent)) return true;
#endif


    // ~ for (int i=0; i < 100 && SDL_PollEvent(&event); i++) {
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
#ifdef BROGUE_ANDROID
            /* Do not terminate the Android process from an SDL callback.  Let
               Brogue consume Escape through its normal menu/save path; the
               native main then returns normally after rogueMain finishes. */
            quitImmediately();
            mobileUiCancelTouches();
            returnEvent->eventType = KEYSTROKE;
            returnEvent->param1 = ESCAPE_KEY;
            return true;
#else
            // the player clicked the X button!
            SDL_Quit();
            int statusCode = quitImmediately();
            exit(statusCode);
#endif
        } else if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_RESIZED) {
            resizeWindow(event.window.data1, event.window.data2);
#ifdef BROGUE_ANDROID
        } else if (event.type == SDL_RENDER_TARGETS_RESET
                   || event.type == SDL_RENDER_DEVICE_RESET) {
            resetTiles();
            mobileUiCancelTouches();
        } else if (event.type == SDL_APP_WILLENTERBACKGROUND) {
            if (rogue.recording) flushBufferToFile();
            mobileUiCancelTouches();
            SDL_StopTextInput();
        } else if (event.type == SDL_APP_DIDENTERFOREGROUND) {
            resetTiles();
            resizeWindow(-1, -1);
            mobileUiCancelTouches();
        } else if (event.type == SDL_KEYDOWN) {
            SDL_Keycode key = event.key.keysym.sym;

            if (key == SDLK_AC_BACK) {
                mobileUiHandleBack(returnEvent);
                return true;
            }
#else
        } else if (event.type == SDL_KEYDOWN) {
            SDL_Keycode key = event.key.keysym.sym;
#endif

            if (key == SDLK_PAGEUP) {
                resizeWindow(max(windowWidth * 11/10, windowWidth + 1), max(windowHeight * 11/10, windowHeight + 1));
                continue;
            } else if (key == SDLK_PAGEDOWN) {
                fullScreen = false;
                resizeWindow(max(windowWidth * 10/11, 1), max(windowHeight * 10/11, 1));
                continue;
            } else if (key == SDLK_F11 || key == SDLK_F12
                    || key == SDLK_RETURN && (SDL_GetModState() & KMOD_ALT)) {
                fullScreen = !fullScreen;
                resizeWindow(-1, -1);  // Reset to starting resolution
                continue;
            }

            if (eventFromKey(returnEvent, key)) {
                returnEvent->eventType = KEYSTROKE;
#ifdef BROGUE_ANDROID
                sdlAudioPlaySfx("usr_button.wav");
#endif
                return true;
            }
#ifdef BROGUE_ANDROID
        } else if (event.type == SDL_CONTROLLERDEVICEADDED
                   || event.type == SDL_CONTROLLERDEVICEREMOVED
                   || event.type == SDL_CONTROLLERAXISMOTION
                   || event.type == SDL_CONTROLLERBUTTONDOWN
                   || event.type == SDL_CONTROLLERBUTTONUP) {
            /* Keep controller input on the same mobile adapter path as touch.
               Unsupported or unmapped controller events are still consumed so
               they cannot fall through as desktop mouse/keyboard actions. */
            if (mobileUiHandleControllerEvent(&event, returnEvent)) {
                if (returnEvent->eventType != EVENT_ERROR) {
                    sdlAudioPlaySfx("usr_click.wav");
                    return true;
                }
                ret = false;
                continue;
            }
#endif
#ifdef BROGUE_ANDROID
        } else if (event.type == SDL_FINGERDOWN
                   || event.type == SDL_FINGERUP
                   || event.type == SDL_FINGERMOTION) {
            /* SDL2's Android backend also emits a pixel-coordinate mouse
               stream for the primary finger (tagged SDL_TOUCH_MOUSEID).  The
               mouse stream is authoritative below: using both streams can
               double-fire a command, while relying on normalized finger
               coordinates alone has proven unreliable across edge-to-edge
               surface/window sizes. */
            continue;
        } else if (event.type == SDL_TEXTINPUT && (unsigned char)(event.text.text[0]) < 0x80) {
#else
        } else if (event.type == SDL_TEXTINPUT && (unsigned char)(event.text.text[0]) < 0x80) {
#endif
            /*
            It's difficult/impossible to check what characters are on the
            shifts of keys. So to detect '&', '>' etc. reliably we need to
            listen for text input events as well as keydowns. This results
            in hybrid keyboard code, where Brogue KEYSTROKEs can come from
            different SDL events.
            */
            char c = event.text.text[0];

            if (!textInput) {
                c = applyRemaps(c);
                if (c == '=' || c == '+') {
                    resizeWindow(max(windowWidth * 11/10, windowWidth + 1), max(windowHeight * 11/10, windowHeight + 1));
                } else if (c == '-') {
                    fullScreen = false;
                    resizeWindow(max(windowWidth * 10/11, 1), max(windowHeight * 10/11, 1));
                }
            }

            returnEvent->eventType = KEYSTROKE;
            returnEvent->param1 = c;
#ifdef BROGUE_ANDROID
            if (!textInput) sdlAudioPlaySfx("usr_button.wav");
#endif
            // ~ printf("textinput %s\n", event.text.text);
            return true;
        } else if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) {
#ifdef BROGUE_ANDROID
            /* SDL_TOUCH_MOUSEID is the primary physical-finger path on
               Android. Stylus, accessibility, DeX, and injected taps arrive
               through the same pixel-coordinate branch with another id. */
            if (event.button.button == SDL_BUTTON_LEFT) {
                float normalizedX = (float)event.button.x / max(1, windowWidth);
                float normalizedY = (float)event.button.y / max(1, windowHeight);
                boolean handled = event.type == SDL_MOUSEBUTTONDOWN
                    ? mobileUiHandleTouchDown(normalizedX, normalizedY, returnEvent)
                    : mobileUiHandleTouchUp(normalizedX, normalizedY, returnEvent);
                if (handled) {
                    if (returnEvent->eventType != EVENT_ERROR) {
                        sdlAudioPlaySfx("usr_click.wav");
                        return true;
                    }
                    ret = false;
                    continue;
                }
            }
#endif
            if (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT) {
                if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                    returnEvent->eventType = MOUSE_DOWN;
                } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                    returnEvent->eventType = MOUSE_UP;
                } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT) {
                    returnEvent->eventType = RIGHT_MOUSE_DOWN;
                } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_RIGHT) {
                    returnEvent->eventType = RIGHT_MOUSE_UP;
                }
                returnEvent->param1 = event.button.x * COLS / windowWidth;
                returnEvent->param2 = event.button.y * ROWS / windowHeight;
                return true;
            }
        } else if (event.type == SDL_MOUSEMOTION) {
#ifdef BROGUE_ANDROID
            /* Touch movement is consumed by the mobile pointer's down/up
               state. Do not leak its synthetic hover into Brogue's desktop
               cell input between the two button events. */
            if (event.motion.which == SDL_TOUCH_MOUSEID) continue;
#endif
            // We don't want to return on a mouse motion event, because only the last
            // in the queue is important. That's why we just set ret=true
            int xcell = event.motion.x * COLS / windowWidth,
                ycell = event.motion.y * ROWS / windowHeight;
            if (xcell != mx || ycell != my) {
                returnEvent->eventType = MOUSE_ENTERED_CELL;
                returnEvent->param1 = xcell;
                returnEvent->param2 = ycell;
                mx = xcell;
                my = ycell;
                ret = true;
            }
        }
    }

    return ret;
}


#ifdef BROGUE_ANDROID
void sdlPrepareForStart(void) {
    const char *assetPath = getenv("BROGUE_DATA_DIR");
    const char *userPath = getenv("BROGUE_USER_DIR");

    if (assetPath && assetPath[0]) {
        strncpy(dataDirectory, assetPath, BROGUE_FILENAME_MAX - 1);
        dataDirectory[BROGUE_FILENAME_MAX - 1] = '\0';
    }

    if (userPath && userPath[0] && chdir(userPath) != 0) {
        fprintf(stderr, "Failed to change to the Android user directory: %s\n", userPath);
        exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
    }
}
#endif


static void _gameLoop() {
#ifdef SDL_PATHS
    char *path = SDL_GetBasePath();
    if (path) {
        fprintf(stderr, "Base path: %s\n", path);
        path[strlen(path) - 1] = '\0';  // remove trailing separator
        strcpy(dataDirectory, path);
    } else {
        fprintf(stderr, "Failed to find the path to the application\n");
        exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
    }
    free(path);

    path = SDL_GetPrefPath("Brogue", "Brogue CE");
    if (!path || chdir(path) != 0) {
        fprintf(stderr, "Failed to find or change to the save directory\n");
        exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
    }
    fprintf(stderr, "Save path: %s\n", path);
    free(path);
#endif

#ifdef BROGUE_ANDROID
    /* Use one deterministic Android pointer stream. SDL2 generates mouse
       events from the primary touch by default; request that behavior
       explicitly because the mobile UI consumes SDL_TOUCH_MOUSEID events. */
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER) < 0) sdlfatal(__FILE__, __LINE__);
    sdlAudioInit();
    sdlAudioPlayRandomMusic();
#else
    if (SDL_Init(SDL_INIT_VIDEO) < 0) sdlfatal(__FILE__, __LINE__);
#endif

#ifndef BROGUE_ANDROID
    if (!(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG)) imgfatal(__FILE__, __LINE__);
#endif

    initTiles();

    lastEvent.eventType = EVENT_ERROR;

    resizeWindow(windowWidth, windowHeight);

    int statusCode = rogueMain();

#ifdef BROGUE_ANDROID
    sdlAudioShutdown();
#endif
    SDL_Quit();

#ifdef BROGUE_ANDROID
    /* SDL2's Android glue owns the process.  Returning lets it tear down the
       Activity cleanly instead of calling exit() from native code. */
    (void)statusCode;
    return;
#else
    exit(statusCode);
#endif
}

static long lastDelayTime = 0;

// Like SDL_Delay, but reduces the delay if time has passed since the last delay
static void _delayUpTo(short ms) {
    long curTime = SDL_GetTicks();
    long timeDiff = curTime - lastDelayTime;
    ms -= timeDiff;

    if (ms > 0) {
        SDL_Delay(ms);
    } // else delaying further would go past the time we want to delay until

    lastDelayTime = SDL_GetTicks();
}

static boolean _pauseForMilliseconds(short ms, PauseBehavior behavior) {
    updateScreen();
    _delayUpTo(ms);

    if (lastEvent.eventType != EVENT_ERROR
        && (lastEvent.eventType != MOUSE_ENTERED_CELL || behavior.interuptForMouseMove)) {
        return true; // SDL already gave us an interrupting event to process
    }

    return pollBrogueEvent(&lastEvent, false) // ask SDL for a new event if one is available
        && lastEvent.eventType != EVENT_ERROR // and check if it is interrupting
        && (lastEvent.eventType != MOUSE_ENTERED_CELL || behavior.interuptForMouseMove);
}


static void _nextKeyOrMouseEvent(rogueEvent *returnEvent, boolean textInput, boolean colorsDance) {
#ifdef BROGUE_ANDROID
    sdlAudioUpdate();
#endif
    updateScreen();

    if (lastEvent.eventType != EVENT_ERROR) {
        *returnEvent = lastEvent;
        lastEvent.eventType = EVENT_ERROR;
        return;
    }

    while (true) {
#ifdef BROGUE_ANDROID
        sdlAudioUpdate();
#endif
        if (colorsDance) {
            shuffleTerrainColors(3, true);
            commitDraws();
        }

        updateScreen();

        if (pollBrogueEvent(returnEvent, textInput)) break;

        _delayUpTo(PAUSE_BETWEEN_EVENT_POLLING);
    }
}


/*
Returns the index of the sprite representing the given glyph. Sprites <256 are
from the text font sheet, 256+ are from the tiles sheet.
*/
static int fontIndex(enum displayGlyph glyph) {
    // These are the only non-ASCII glyphs which always come from the font sheet
    if (glyph == G_UP_ARROW) return 0x90;
    if (glyph == G_DOWN_ARROW) return 0x91;

    if (glyph < 128) {
        // ASCII characters map directly
        return glyph;
    } else if (showGraphics == TILES_GRAPHICS || (showGraphics == HYBRID_GRAPHICS && isEnvironmentGlyph(glyph))) {
        // Tile glyphs have sprite indices starting at 256
        // -2 to disregard the up and down arrow glyphs
        return glyph + 128 - 2;
    } else {
        unsigned int code = glyphToUnicode(glyph);
        switch (code) {
            case U_MIDDLE_DOT: return 0x80;
            case U_FOUR_DOTS: return 0x81;
            case U_DIAMOND: return 0x82;
            case U_FLIPPED_V: return 0x83;
            case U_ARIES: return 0x84;
            case U_ESZETT: return 0xdf;
            case U_ANKH: return 0x85;
            case U_MUSIC_NOTE: return 0x86;
            case U_CIRCLE: return 0x87;
            case U_LIGHTNING_BOLT: return 0x99;
            case U_FILLED_CIRCLE: return 0x89;
            case U_NEUTER: return 0x8a;
            case U_U_ACUTE: return 0xda;
            case U_CURRENCY: return 0xa4;
            case U_UP_ARROW: return 0x90;
            case U_DOWN_ARROW: return 0x91;
            case U_LEFT_ARROW: return 0x92;
            case U_RIGHT_ARROW: return 0x93;
            case U_OMEGA: return 0x96;
            case U_CIRCLE_BARS: return 0x8c;
            case U_FILLED_CIRCLE_BARS: return 0x8d;
            case U_LEFT_TRIANGLE: return 0x8e;

            default:
                brogueAssert(code < 256);
                return code;
        }
    }
}

int graphicsGlyphIndex(enum displayGlyph glyph) {
    return fontIndex(glyph);
}


static void _plotChar(
    enum displayGlyph inputChar,
    short x, short y,
    short foreRed, short foreGreen, short foreBlue,
    short backRed, short backGreen, short backBlue
) {
    updateTile(y, x, fontIndex(inputChar),
        foreRed, foreGreen, foreBlue,
        backRed, backGreen, backBlue);
}


static void _remap(const char *from, const char *to) {
    if (nremaps < MAX_REMAPS) {
        remapping[nremaps].from = from[0];
        remapping[nremaps].to = to[0];
        nremaps++;
    }
}


/*
 * Take screenshot in current working directory (ScreenshotN.png)
 */
static boolean _takeScreenshot() {
    SDL_Surface *screenshot = captureScreen();
    if (!screenshot) return false;

    // choose filename
    char screenshotFilepath[BROGUE_FILENAME_MAX];
#ifdef BROGUE_ANDROID
    getAvailableFilePath(screenshotFilepath, "Screenshot", ".bmp");
    strcat(screenshotFilepath, ".bmp");
    SDL_SaveBMP(screenshot, screenshotFilepath);
#else
    getAvailableFilePath(screenshotFilepath, "Screenshot", SCREENSHOT_SUFFIX);
    strcat(screenshotFilepath, SCREENSHOT_SUFFIX);
    IMG_SavePNG(screenshot, screenshotFilepath);
#endif
    SDL_FreeSurface(screenshot);

    return true;
}


static enum graphicsModes _setGraphicsMode(enum graphicsModes mode) {
    showGraphics = mode;
    refreshScreen();
    updateScreen();
    return mode;
}


struct brogueConsole sdlConsole = {
    _gameLoop,
    _pauseForMilliseconds,
    _nextKeyOrMouseEvent,
    _plotChar,
    _remap,
    _modifierHeld,
    NULL,
    _takeScreenshot,
    _setGraphicsMode
};
