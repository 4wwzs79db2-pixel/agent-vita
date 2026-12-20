#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>
#include <string.h>

int _newlib_heap_size_user = 128 * 1024 * 1024;
unsigned int sceLibcHeapSize = 16 * 1024 * 1024;

#define SCREEN_W 960
#define SCREEN_H 544

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);

    vglInitExtended(0, SCREEN_W, SCREEN_H, 0x400000, SCE_GXM_MULTISAMPLE_NONE);

    int frame = 0;
    while (1) {
        float t = (frame % 120) / 120.0f;
        glViewport(0, 0, SCREEN_W, SCREEN_H);
        glClearColor(0.15f + t * 0.4f, 0.35f, 0.55f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        vglSwapBuffers(GL_FALSE);
        frame++;
    }

    sceKernelExitProcess(0);
    return 0;
}
