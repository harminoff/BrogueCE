#include "sdl-gpu-renderer.h"

#include "SDL_gpu.h"
#include "platform.h"

static GPU_Target *screenTarget = NULL;


static void sdlGpuFatal(const char *message) {
    fprintf(stderr, "Fatal SDL_gpu error: %s\n", message);
    exit(EXIT_STATUS_FAILURE_PLATFORM_ERROR);
}


int sdlGpuRendererAvailable(void) {
    return true;
}


void sdlGpuRendererInit(SDL_Window *window, int width, int height) {
    if (screenTarget != NULL) {
        return;
    }

    if (window == NULL) {
        sdlGpuFatal("cannot initialize without an SDL window");
    }

    GPU_SetInitWindow(SDL_GetWindowID(window));
    screenTarget = GPU_Init((Uint16)width, (Uint16)height, GPU_DEFAULT_INIT_FLAGS);
    if (screenTarget == NULL) {
        sdlGpuFatal("failed to initialize renderer");
    }

    GPU_SetVirtualResolution(screenTarget, (Uint16)width, (Uint16)height);
}


void sdlGpuRendererResize(int width, int height) {
    if (screenTarget == NULL) {
        return;
    }

    GPU_SetWindowResolution((Uint16)width, (Uint16)height);
    GPU_SetVirtualResolution(screenTarget, (Uint16)width, (Uint16)height);
}


GPU_Target *sdlGpuRendererTarget(void) {
    return screenTarget;
}


void sdlGpuRendererPresent(void) {
    if (screenTarget == NULL) {
        return;
    }

    GPU_ClearRGB(screenTarget, 0, 0, 0);
    GPU_Flip(screenTarget);
}


void sdlGpuRendererShutdown(void) {
    if (screenTarget != NULL) {
        GPU_Quit();
        screenTarget = NULL;
    }
}
