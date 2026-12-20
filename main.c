#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>

int _newlib_heap_size_user = 128 * 1024 * 1024;
unsigned int sceLibcHeapSize = 16 * 1024 * 1024;

#define SCREEN_W 960
#define SCREEN_H 544
#define DEG2RAD(x) ((x) * 0.017453292519943295f)

typedef struct {
    float x, y, z;
    float yaw;
    float pitch;
} Player;

static Player player;

static float deadzone(int v) {
    float f = (v - 128) / 128.0f;
    if (fabsf(f) < 0.16f) return 0.0f;
    return f;
}

static void emit_quad_3d(float x0, float y0, float z0,
                         float x1, float y1, float z1,
                         float x2, float y2, float z2,
                         float x3, float y3, float z3) {
    glVertex3f(x0, y0, z0); glVertex3f(x1, y1, z1); glVertex3f(x2, y2, z2);
    glVertex3f(x0, y0, z0); glVertex3f(x2, y2, z2); glVertex3f(x3, y3, z3);
}

static void draw_ground(void) {
    const float tile = 4.0f;
    const int half_tiles = 16;

    glBegin(GL_TRIANGLES);
    for (int gx = -half_tiles; gx < half_tiles; gx++) {
        for (int gz = -half_tiles; gz < half_tiles; gz++) {
            float x0 = gx * tile;
            float z0 = gz * tile;
            float x1 = x0 + tile;
            float z1 = z0 + tile;

            int parity = (gx + gz) & 1;
            float shade = parity ? 0.24f : 0.18f;

            glColor3f(0.12f, shade, 0.10f);
            emit_quad_3d(x0, 0.0f, z1, x1, 0.0f, z1, x1, 0.0f, z0, x0, 0.0f, z0);
        }
    }
    glEnd();
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    vglInitExtended(0, SCREEN_W, SCREEN_H, 0x400000, SCE_GXM_MULTISAMPLE_NONE);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(0.34f, 0.46f, 0.52f, 1.0f);

    player.x = 0.0f;
    player.y = 2.0f;
    player.z = 22.0f;
    player.yaw = 0.0f;
    player.pitch = 0.0f;

    SceCtrlData pad;
    const float dt = 1.0f / 60.0f;

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);

        float lx = deadzone(pad.lx);
        float ly = deadzone(pad.ly);
        float rx = deadzone(pad.rx);
        float ry = deadzone(pad.ry);

        player.yaw   -= rx * 135.0f * dt;
        player.pitch -= ry * 85.0f * dt;
        if (player.pitch > 55.0f)  player.pitch = 55.0f;
        if (player.pitch < -55.0f) player.pitch = -55.0f;

        float yaw_r = DEG2RAD(player.yaw);
        float fwd_x = -sinf(yaw_r);
        float fwd_z = -cosf(yaw_r);
        float right_x = cosf(yaw_r);
        float right_z = -sinf(yaw_r);

        float move_speed = 13.0f * dt;
        player.x += (fwd_x * (-ly) + right_x * lx) * move_speed;
        player.z += (fwd_z * (-ly) + right_z * lx) * move_speed;

        if (player.x < -48.0f) player.x = -48.0f;
        if (player.x >  48.0f) player.x =  48.0f;
        if (player.z < -48.0f) player.z = -48.0f;
        if (player.z >  48.0f) player.z =  48.0f;

        glViewport(0, 0, SCREEN_W, SCREEN_H);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        float aspect = (float)SCREEN_W / (float)SCREEN_H;
        float fov = DEG2RAD(68.0f);
        float top = tanf(fov * 0.5f) * 0.2f;
        float right = top * aspect;
        glFrustum(-right, right, -top, top, 0.2f, 140.0f);

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glRotatef(-player.pitch, 1.0f, 0.0f, 0.0f);
        glRotatef(-player.yaw,   0.0f, 1.0f, 0.0f);
        glTranslatef(-player.x, -player.y, -player.z);

        draw_ground();

        vglSwapBuffers(GL_FALSE);
    }

    sceKernelExitProcess(0);
    return 0;
}
