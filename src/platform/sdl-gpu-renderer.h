#ifndef __SDL_GPU_RENDERER_H__
#define __SDL_GPU_RENDERER_H__

#include <SDL.h>
#include "SDL_gpu.h"

int sdlGpuRendererAvailable(void);
void sdlGpuRendererInit(SDL_Window *window, int width, int height);
void sdlGpuRendererResize(int width, int height);
GPU_Target *sdlGpuRendererTarget(void);
void sdlGpuRendererPresent(void);
void sdlGpuRendererShutdown(void);

#endif
