#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Eksplicit heap/stack-størrelse for newlib / VitaSDK så malloc og vitaGL ikke fejler ved opstart
int _newlib_heap_size_user = 128 * 1024 * 1024;
unsigned int sceLibcHeapSize = 16 * 1024 * 1024;

#define SCREEN_W 960
#define SCREEN_H 544
#define DEG2RAD(x) ((x) * 0.017453292519943295f)
#define NUM_TREES 28
#define NUM_TARGETS 8

typedef struct {
    float x, z;
    float radius;
    float height;
    int style; // 0 = fyr/kegle, 1 = løvtræ/kube-krone, 2 = høj slank
} Tree;

typedef struct {
    float x, y, z;
    float radius;
    bool hit;
    float hit_timer;
} Target;

typedef struct {
    float x, y, z;
    float yaw;
    float pitch;
    float muzzle_flash;
    int score;
    int shots;
} Player;

static Tree trees[NUM_TREES];
static Target targets[NUM_TARGETS];
static Player player;

static float deadzone(int v) {
    float f = (v - 128) / 128.0f;
    if (fabsf(f) < 0.16f) return 0.0f;
    return f;
}

static void emit_quad(float x0, float y0, float z0,
                      float x1, float y1, float z1,
                      float x2, float y2, float z2,
                      float x3, float y3, float z3) {
    glVertex3f(x0, y0, z0); glVertex3f(x1, y1, z1); glVertex3f(x2, y2, z2);
    glVertex3f(x0, y0, z0); glVertex3f(x2, y2, z2); glVertex3f(x3, y3, z3);
}

static void emit_quad_2d(float x0, float y0, float x1, float y1,
                         float x2, float y2, float x3, float y3) {
    glVertex2f(x0, y0); glVertex2f(x1, y1); glVertex2f(x2, y2);
    glVertex2f(x0, y0); glVertex2f(x2, y2); glVertex2f(x3, y3);
}

static void init_world(void) {
    memset(&player, 0, sizeof(player));
    player.x = 0.0f;
    player.y = 2.0f;
    player.z = 26.0f;
    player.yaw = 0.0f;
    player.pitch = 0.0f;

    unsigned int seed = 1337u;
    for (int i = 0; i < NUM_TREES; i++) {
        seed = seed * 1664525u + 1013904223u;
        float rx = ((seed & 0xFFFF) / 65535.0f) * 90.0f - 45.0f;
        seed = seed * 1664525u + 1013904223u;
        float rz = ((seed & 0xFFFF) / 65535.0f) * 90.0f - 55.0f;

        if (fabsf(rx - player.x) < 6.0f && fabsf(rz - player.z) < 6.0f) {
            rx += (rx >= 0.0f) ? 8.0f : -8.0f;
        }

        trees[i].x = rx;
        trees[i].z = rz;
        trees[i].style = i % 3;
        trees[i].radius = 0.55f + (i % 4) * 0.18f;
        trees[i].height = 6.5f + (i % 5) * 1.4f;
    }

    float target_coords[NUM_TARGETS][3] = {
        {-12.0f, 2.2f,   6.0f},
        {  0.0f, 2.5f,   2.0f},
        { 13.0f, 2.2f,   5.0f},
        {-20.0f, 3.0f, -12.0f},
        { -6.0f, 2.0f, -18.0f},
        {  8.0f, 3.2f, -22.0f},
        { 22.0f, 2.4f, -14.0f},
        {  0.0f, 4.0f, -36.0f},
    };

    for (int i = 0; i < NUM_TARGETS; i++) {
        targets[i].x = target_coords[i][0];
        targets[i].y = target_coords[i][1];
        targets[i].z = target_coords[i][2];
        targets[i].radius = 1.35f;
        targets[i].hit = false;
        targets[i].hit_timer = 0.0f;
    }
}

static void draw_box(float cx, float cy, float cz, float sx, float sy, float sz,
                     float r, float g, float b) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    glColor3f(r, g, b);
    glBegin(GL_TRIANGLES);
        emit_quad(cx - hx, cy - hy, cz + hz, cx + hx, cy - hy, cz + hz,
                  cx + hx, cy + hy, cz + hz, cx - hx, cy + hy, cz + hz);
        emit_quad(cx + hx, cy - hy, cz - hz, cx - hx, cy - hy, cz - hz,
                  cx - hx, cy + hy, cz - hz, cx + hx, cy + hy, cz - hz);
        emit_quad(cx - hx, cy - hy, cz - hz, cx - hx, cy - hy, cz + hz,
                  cx - hx, cy + hy, cz + hz, cx - hx, cy + hy, cz - hz);
        emit_quad(cx + hx, cy - hy, cz + hz, cx + hx, cy - hy, cz - hz,
                  cx + hx, cy + hy, cz - hz, cx + hx, cy + hy, cz + hz);
        emit_quad(cx - hx, cy + hy, cz + hz, cx + hx, cy + hy, cz + hz,
                  cx + hx, cy + hy, cz - hz, cx - hx, cy + hy, cz - hz);
        emit_quad(cx - hx, cy - hy, cz - hz, cx + hx, cy - hy, cz - hz,
                  cx + hx, cy - hy, cz + hz, cx - hx, cy - hy, cz + hz);
    glEnd();
}

static void draw_cone_tier(float cx, float base_y, float cz, float radius, float height,
                           float r, float g, float b) {
    const int segs = 8;
    glColor3f(r, g, b);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < segs; i++) {
        float a0 = (2.0f * 3.14159265f * i) / segs;
        float a1 = (2.0f * 3.14159265f * (i + 1)) / segs;
        float x0 = cx + cosf(a0) * radius;
        float z0 = cz + sinf(a0) * radius;
        float x1 = cx + cosf(a1) * radius;
        float z1 = cz + sinf(a1) * radius;

        glVertex3f(cx, base_y + height, cz);
        glVertex3f(x0, base_y, z0);
        glVertex3f(x1, base_y, z1);
    }
    glEnd();
}

static void draw_ground(void) {
    const float tile = 4.0f;
    const int half_tiles = 18;

    glBegin(GL_TRIANGLES);
    for (int gx = -half_tiles; gx < half_tiles; gx++) {
        for (int gz = -half_tiles; gz < half_tiles; gz++) {
            float x0 = gx * tile;
            float z0 = gz * tile;
            float x1 = x0 + tile;
            float z1 = z0 + tile;

            int parity = (gx + gz) & 1;
            float shade = parity ? 0.22f : 0.17f;
            float dist = sqrtf((x0 + 2.0f) * (x0 + 2.0f) + (z0 + 2.0f) * (z0 + 2.0f));
            float moss = (dist > 34.0f) ? -0.05f : 0.03f;

            glColor3f(0.11f + moss * 0.4f, shade + moss, 0.09f);
            emit_quad(x0, 0.0f, z1, x1, 0.0f, z1, x1, 0.0f, z0, x0, 0.0f, z0);
        }
    }
    glEnd();
}

static void draw_trees(void) {
    for (int i = 0; i < NUM_TREES; i++) {
        const Tree *t = &trees[i];
        float trunk_h = t->height * 0.42f;
        draw_box(t->x, trunk_h * 0.5f, t->z, t->radius, trunk_h, t->radius, 0.36f, 0.22f, 0.12f);

        if (t->style == 0) {
            draw_cone_tier(t->x, trunk_h * 0.85f, t->z, t->radius * 3.1f, t->height * 0.42f, 0.08f, 0.34f, 0.14f);
            draw_cone_tier(t->x, trunk_h * 0.85f + t->height * 0.25f, t->z, t->radius * 2.2f, t->height * 0.36f, 0.12f, 0.44f, 0.18f);
        } else if (t->style == 1) {
            draw_box(t->x, trunk_h + t->height * 0.22f, t->z, t->radius * 4.4f, t->height * 0.34f, t->radius * 4.4f, 0.14f, 0.42f, 0.16f);
            draw_box(t->x, trunk_h + t->height * 0.44f, t->z, t->radius * 2.8f, t->height * 0.22f, t->radius * 2.8f, 0.20f, 0.52f, 0.20f);
        } else {
            draw_cone_tier(t->x, trunk_h * 0.8f, t->z, t->radius * 2.0f, t->height * 0.65f, 0.06f, 0.28f, 0.16f);
        }
    }
}

static void draw_targets(void) {
    for (int i = 0; i < NUM_TARGETS; i++) {
        const Target *tg = &targets[i];
        draw_box(tg->x, tg->y * 0.5f, tg->z, 0.25f, tg->y, 0.25f, 0.45f, 0.45f, 0.50f);

        float sz = tg->radius * 1.6f;
        if (tg->hit) {
            draw_box(tg->x, tg->y, tg->z, sz, sz, 0.35f, 0.95f, 0.80f, 0.15f);
        } else {
            draw_box(tg->x, tg->y, tg->z, sz, sz, 0.45f, 0.85f, 0.16f, 0.16f);
            draw_box(tg->x, tg->y, tg->z + 0.06f, sz * 0.45f, sz * 0.45f, 0.48f, 0.96f, 0.96f, 0.92f);
        }
    }
}

static void fire_weapon(void) {
    player.shots++;
    player.muzzle_flash = 0.08f;

    float yaw_r = DEG2RAD(player.yaw);
    float pitch_r = DEG2RAD(player.pitch);
    float dir_x = -sinf(yaw_r) * cosf(pitch_r);
    float dir_y = sinf(pitch_r);
    float dir_z = -cosf(yaw_r) * cosf(pitch_r);

    float best_t = 120.0f;
    int best_idx = -1;

    for (int i = 0; i < NUM_TARGETS; i++) {
        float oc_x = targets[i].x - player.x;
        float oc_y = targets[i].y - player.y;
        float oc_z = targets[i].z - player.z;

        float proj = oc_x * dir_x + oc_y * dir_y + oc_z * dir_z;
        if (proj < 0.0f || proj > best_t) continue;

        float px = player.x + dir_x * proj;
        float py = player.y + dir_y * proj;
        float pz = player.z + dir_z * proj;

        float dx = px - targets[i].x;
        float dy = py - targets[i].y;
        float dz = pz - targets[i].z;
        float dist2 = dx * dx + dy * dy + dz * dz;

        float hit_r = targets[i].radius * 1.15f;
        if (dist2 <= hit_r * hit_r) {
            best_t = proj;
            best_idx = i;
        }
    }

    if (best_idx >= 0) {
        if (!targets[best_idx].hit) {
            player.score += 100;
        }
        targets[best_idx].hit = true;
        targets[best_idx].hit_timer = 3.5f;
    }
}

static void draw_hud(void) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);

    float cx = SCREEN_W * 0.5f;
    float cy = SCREEN_H * 0.5f;
    glColor3f(1.0f, 0.92f, 0.25f);
    glBegin(GL_LINES);
        glVertex2f(cx - 14, cy); glVertex2f(cx - 4, cy);
        glVertex2f(cx + 4,  cy); glVertex2f(cx + 14, cy);
        glVertex2f(cx, cy - 14); glVertex2f(cx, cy - 4);
        glVertex2f(cx, cy + 4);  glVertex2f(cx, cy + 14);
    glEnd();

    if (player.muzzle_flash > 0.0f) {
        glColor3f(1.0f, 0.78f, 0.20f);
        glBegin(GL_TRIANGLES);
            glVertex2f(cx + 110, SCREEN_H - 95);
            glVertex2f(cx + 75,  SCREEN_H - 30);
            glVertex2f(cx + 150, SCREEN_H - 30);
        glEnd();
    }

    float bar_w = (player.score / 800.0f) * 200.0f;
    if (bar_w > 200.0f) bar_w = 200.0f;
    glColor3f(0.15f, 0.15f, 0.18f);
    glBegin(GL_TRIANGLES);
        emit_quad_2d(18, 18, 222, 18, 222, 34, 18, 34);
    glEnd();
    glColor3f(0.20f, 0.85f, 0.35f);
    glBegin(GL_TRIANGLES);
        emit_quad_2d(20, 20, 20 + bar_w, 20, 20 + bar_w, 32, 20, 32);
    glEnd();

    glEnable(GL_DEPTH_TEST);
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    vglInitExtended(0, SCREEN_W, SCREEN_H, 0x800000, SCE_GXM_MULTISAMPLE_NONE);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(0.34f, 0.46f, 0.52f, 1.0f);

    init_world();

    SceCtrlData pad, prev_pad;
    memset(&prev_pad, 0, sizeof(prev_pad));
    float fire_cooldown = 0.0f;

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);

        float dt = 1.0f / 60.0f;
        if (fire_cooldown > 0.0f) fire_cooldown -= dt;
        if (player.muzzle_flash > 0.0f) player.muzzle_flash -= dt;

        if ((pad.buttons & SCE_CTRL_START) && !(prev_pad.buttons & SCE_CTRL_START)) {
            init_world();
        }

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

        if (player.x < -46.0f) player.x = -46.0f;
        if (player.x >  46.0f) player.x =  46.0f;
        if (player.z < -56.0f) player.z = -56.0f;
        if (player.z >  46.0f) player.z =  46.0f;

        bool fire_held = (pad.buttons & SCE_CTRL_RTRIGGER) || (pad.buttons & SCE_CTRL_CROSS);
        if (fire_held && fire_cooldown <= 0.0f) {
            fire_weapon();
            fire_cooldown = 0.22f;
        }

        for (int i = 0; i < NUM_TARGETS; i++) {
            if (targets[i].hit) {
                targets[i].hit_timer -= dt;
                if (targets[i].hit_timer <= 0.0f) {
                    targets[i].hit = false;
                }
            }
        }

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
        draw_trees();
        draw_targets();
        draw_hud();

        vglSwapBuffers(GL_FALSE);
        prev_pad = pad;
    }

    sceKernelExitProcess(0);
    return 0;
}
