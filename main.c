#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>
#include <string.h>

int _newlib_heap_size_user = 64 * 1024 * 1024;
unsigned int sceLibcHeapSize = 8 * 1024 * 1024;

#define SCREEN_W 960
#define SCREEN_H 544

// Simpel vertex-array (ingen glBegin/glEnd immediate mode)
static const float tri_verts[] = {
    480.0f, 120.0f,
    260.0f, 420.0f,
    700.0f, 420.0f
};

static const float tri_colors[] = {
    1.0f, 0.2f, 0.2f,
    0.2f, 1.0f, 0.2f,
    0.2f, 0.4f, 1.0f
};

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    vglInitExtended(0, SCREEN_W, SCREEN_H, 0x200000, SCE_GXM_MULTISAMPLE_NONE);

    glClearColor(0.10f, 0.20f, 0.30f, 1.0f);

    while (1) {
        glViewport(0, 0, SCREEN_W, SCREEN_H);
        glClear(GL_COLOR_BUFFER_BIT);

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);

        glVertexPointer(2, GL_FLOAT, 0, tri_verts);
        glColorPointer(3, GL_FLOAT, 0, tri_colors);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glDisableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);

        vglSwapBuffers(GL_FALSE);
    }

    sceKernelExitProcess(0);
    return 0;
}
