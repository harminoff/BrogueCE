#include <stdio.h>

#include "SDL.h"
#include "SDL_gpu.h"

static const char *VERT_SHADER =
    "attribute vec3 gpu_Vertex;\n"
    "attribute vec2 gpu_TexCoord;\n"
    "attribute vec4 gpu_Color;\n"
    "uniform mat4 gpu_ModelViewProjectionMatrix;\n"
    "varying vec4 color;\n"
    "varying vec2 texCoord;\n"
    "void main(void) {\n"
    "    color = gpu_Color;\n"
    "    texCoord = vec2(gpu_TexCoord);\n"
    "    gl_Position = gpu_ModelViewProjectionMatrix * vec4(gpu_Vertex, 1.0);\n"
    "}\n";

static const char *FRAG_SHADER =
    "varying vec4 color;\n"
    "varying vec2 texCoord;\n"
    "uniform float time;\n"
    "void main(void) {\n"
    "    vec3 tint = vec3(0.55 + 0.45 * sin(time), 0.35, 0.75);\n"
    "    gl_FragColor = vec4(tint, 1.0) * color;\n"
    "}\n";

int main(int argc, char **argv)
{
    GPU_Target *screen;
    Uint32 vertex_shader;
    Uint32 fragment_shader;
    Uint32 program;
    GPU_ShaderBlock block;
    int time_uniform;

    (void)argc;
    (void)argv;

    screen = GPU_Init(64, 64, SDL_WINDOW_HIDDEN);
    if (screen == NULL) {
        fprintf(stderr, "GPU_Init failed: %s\n", SDL_GetError());
        GPU_Quit();
        return 1;
    }

    vertex_shader = GPU_CompileShader(GPU_VERTEX_SHADER, VERT_SHADER);
    if (vertex_shader == 0) {
        fprintf(stderr, "vertex shader failed: %s\n", GPU_GetShaderMessage());
        GPU_Quit();
        return 2;
    }

    fragment_shader = GPU_CompileShader(GPU_FRAGMENT_SHADER, FRAG_SHADER);
    if (fragment_shader == 0) {
        fprintf(stderr, "fragment shader failed: %s\n", GPU_GetShaderMessage());
        GPU_FreeShader(vertex_shader);
        GPU_Quit();
        return 3;
    }

    program = GPU_LinkShaders(vertex_shader, fragment_shader);
    if (program == 0) {
        fprintf(stderr, "shader link failed: %s\n", GPU_GetShaderMessage());
        GPU_FreeShader(vertex_shader);
        GPU_FreeShader(fragment_shader);
        GPU_Quit();
        return 4;
    }

    block = GPU_LoadShaderBlock(
        program,
        "gpu_Vertex",
        "gpu_TexCoord",
        "gpu_Color",
        "gpu_ModelViewProjectionMatrix");
    GPU_ActivateShaderProgram(program, &block);

    time_uniform = GPU_GetUniformLocation(program, "time");
    GPU_SetUniformf(time_uniform, 1.0f);
    GPU_ClearRGB(screen, 24, 26, 37);
    GPU_Flip(screen);

    printf("SDL_gpu shader smoke test passed. Renderer: %s\n", GPU_GetCurrentRenderer()->id.name);

    GPU_ActivateShaderProgram(0, NULL);
    GPU_FreeShaderProgram(program);
    GPU_FreeShader(vertex_shader);
    GPU_FreeShader(fragment_shader);
    GPU_Quit();
    return 0;
}
