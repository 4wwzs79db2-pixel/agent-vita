#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>
#include <math.h>
#include <string.h>

int _newlib_heap_size_user = 128 * 1024 * 1024;
unsigned int sceLibcHeapSize = 16 * 1024 * 1024;

#define SCREEN_W 960
#define SCREEN_H 544
#define DEG2RAD(x) ((x) * 0.017453292519943295f)

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    vglInitExtended(0, SCREEN_W, SCREEN_H, 0x400000, SCE_GXM_MULTISAMPLE_NONE);

    // 1) Tjek at 2D ortho-trekant virker (beviser at glBegin/GL_TRIANGLES virker)
    // 2) Skift derefter til 3D-perspektiv
    float yaw = 0.0f;
    int mode = 0; // 0 = 2D trekant, 1 = 3D trekant med glFrustum
    int frame = 0;

    while (1) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);

        float rx = (pad.rx - 128) / 128.0f;
        if (fabsf(rx) > 0.16f) yaw -= rx * 2.0f;

        if (pad.buttons & SCE_CTRL_CROSS) mode = 1;
        if (pad.buttons & SCE_CTRL_CIRCLE) mode = 0;

        glViewport(0, 0, SCREEN_W, SCREEN_H);
        glClearColor(0.18f, 0.24f, 0.34f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        if (mode == 0) {
            glMatrixMode(GL_PROJECTION);
            glLoadIdentity();
            glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);

            glMatrixMode(GL_MODELVIEW);
            glLoadIdentity();

            glBegin(GL_TRIANGLES);
                glColor3f(0.2f, 0.85f, 0.35f);
                glVertex2f(480.0f, 120.0f);
                glVertex2f(260.0f, 420.0f);
                glVertex2f(700.0f, 420.0f);
            glEnd();
        } else {
            glMatrixMode(GL_PROJECTION);
            glLoadIdentity();
            float aspect = (float)SCREEN_W / (float)SCREEN_H;
            float fov = DEG2RAD(68.0f);
            float top = tanf(fov * 0.5f) * 0.2f;
            float right = top * aspect;
            glFrustum(-right, right, -top, top, 0.2f, 140.0f);

            glMatrixMode(GL_MODELVIEW);
            glLoadIdentity();
            glTranslatef(0.0f, -1.0f, -8.0f);
            glRotatef(yaw, 0.0f, 1.0f, 0.0f);

            glBegin(GL_TRIANGLES);
                glColor3f(0.95f, 0.55f, 0.15f);
                glVertex3f(-4.0f, 0.0f,  3.0f);
                glVertex3f( 4.0f, 0.0f,  3.0f);
                glVertex3f( 0.0f, 0.0f, -4.0f);
            glEnd();
        }

        vglSwapBuffers(GL_FALSE);
        frame++;
    }

    sceKernelExitProcess(0);
    return 0;
}
