#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>

int _newlib_heap_size_user = 64 * 1024 * 1024;
unsigned int sceLibcHeapSize = 8 * 1024 * 1024;

#define SCREEN_W 960
#define SCREEN_H 544
#define PI_F 3.14159265f
#define DEG2RAD(x) ((x) * 0.017453292519943295f)

#define NUM_BARRELS 10
#define NUM_PILLARS 6
#define NUM_GUARDS 4
#define MAX_VERTS 16384

typedef enum {
    WEAPON_PPK = 0,
    WEAPON_SMG = 1
} WeaponType;

typedef struct {
    float x, z, radius, height;
} Barrel;

typedef struct {
    float x, z, radius, height;
} Pillar;

typedef struct {
    float x, y, z;
    float base_x, base_z;
    float patrol_span;
    float patrol_phase;
    float yaw;
    float radius;
    bool alive;
    float hit_flash;
    float shoot_cooldown;
} Guard;

typedef struct {
    float x, y, z;
    float vel_y;
    float eye_height;
    float yaw;
    float pitch;
    float recoil;
    float muzzle_flash;
    float hit_marker;
    float action_flash;
    float damage_flash;
    bool grounded;
    bool crouching;
    bool zoomed;
    WeaponType weapon;
    int score;
    int hp;
} Player;

typedef struct {
    float x, y, z;
    float radius;
    bool open;
    float open_amount; // 0.0 = lukket, 1.0 = åben
} GateConsole;

static Barrel barrels[NUM_BARRELS];
static Pillar pillars[NUM_PILLARS];
static Guard guards[NUM_GUARDS];
static Player player;
static GateConsole console_node;

static float vert_buf[MAX_VERTS * 3];
static float color_buf[MAX_VERTS * 3];
static int vert_count = 0;

static void mesh_reset(void) {
    vert_count = 0;
}

static void push_vertex(float x, float y, float z, float r, float g, float b) {
    if (vert_count >= MAX_VERTS) return;
    int i3 = vert_count * 3;
    vert_buf[i3 + 0] = x;
    vert_buf[i3 + 1] = y;
    vert_buf[i3 + 2] = z;
    color_buf[i3 + 0] = r;
    color_buf[i3 + 1] = g;
    color_buf[i3 + 2] = b;
    vert_count++;
}

static void push_tri(float x0, float y0, float z0,
                     float x1, float y1, float z1,
                     float x2, float y2, float z2,
                     float r, float g, float b) {
    push_vertex(x0, y0, z0, r, g, b);
    push_vertex(x1, y1, z1, r, g, b);
    push_vertex(x2, y2, z2, r, g, b);
}

static void push_quad(float x0, float y0, float z0,
                      float x1, float y1, float z1,
                      float x2, float y2, float z2,
                      float x3, float y3, float z3,
                      float r, float g, float b) {
    push_tri(x0, y0, z0, x1, y1, z1, x2, y2, z2, r, g, b);
    push_tri(x0, y0, z0, x2, y2, z2, x3, y3, z3, r, g, b);
}

static void push_box(float cx, float cy, float cz, float sx, float sy, float sz,
                     float r, float g, float b) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    push_quad(cx - hx, cy - hy, cz + hz, cx + hx, cy - hy, cz + hz,
              cx + hx, cy + hy, cz + hz, cx - hx, cy + hy, cz + hz, r, g, b);
    push_quad(cx + hx, cy - hy, cz - hz, cx - hx, cy - hy, cz - hz,
              cx - hx, cy + hy, cz - hz, cx + hx, cy + hy, cz - hz, r * 0.84f, g * 0.84f, b * 0.84f);
    push_quad(cx - hx, cy - hy, cz - hz, cx - hx, cy - hy, cz + hz,
              cx - hx, cy + hy, cz + hz, cx - hx, cy + hy, cz - hz, r * 0.90f, g * 0.90f, b * 0.90f);
    push_quad(cx + hx, cy - hy, cz + hz, cx + hx, cy - hy, cz - hz,
              cx + hx, cy + hy, cz - hz, cx + hx, cy + hy, cz + hz, r * 0.90f, g * 0.90f, b * 0.90f);
    push_quad(cx - hx, cy + hy, cz + hz, cx + hx, cy + hy, cz + hz,
              cx + hx, cy + hy, cz - hz, cx - hx, cy + hy, cz - hz, r * 1.08f, g * 1.08f, b * 1.08f);
    push_quad(cx - hx, cy - hy, cz - hz, cx + hx, cy - hy, cz - hz,
              cx + hx, cy - hy, cz + hz, cx - hx, cy - hy, cz + hz, r * 0.70f, g * 0.70f, b * 0.70f);
}

static void push_cylinder_y(float cx, float y0, float y1, float cz, float radius, int segs,
                            float r, float g, float b) {
    for (int i = 0; i < segs; i++) {
        float a0 = (2.0f * PI_F * i) / segs;
        float a1 = (2.0f * PI_F * (i + 1)) / segs;
        float x0 = cx + cosf(a0) * radius;
        float z0 = cz + sinf(a0) * radius;
        float x1 = cx + cosf(a1) * radius;
        float z1 = cz + sinf(a1) * radius;
        float shade = 0.82f + 0.22f * cosf((a0 + a1) * 0.5f);

        push_quad(x0, y0, z0, x1, y0, z1, x1, y1, z1, x0, y1, z0,
                  r * shade, g * shade, b * shade);
        push_tri(cx, y1, cz, x0, y1, z0, x1, y1, z1, r * 1.05f, g * 1.05f, b * 1.05f);
    }
}

static void push_cylinder_z(float cx, float cy, float z_front, float z_back, float radius, int segs,
                            float r, float g, float b) {
    for (int i = 0; i < segs; i++) {
        float a0 = (2.0f * PI_F * i) / segs;
        float a1 = (2.0f * PI_F * (i + 1)) / segs;
        float x0 = cx + cosf(a0) * radius;
        float y0 = cy + sinf(a0) * radius;
        float x1 = cx + cosf(a1) * radius;
        float y1 = cy + sinf(a1) * radius;
        float shade = 0.80f + 0.25f * sinf((a0 + a1) * 0.5f + 0.8f);

        push_quad(x0, y0, z_front, x1, y0, z_front, x1, y1, z_front, x0, y1, z_front,
                  r * shade, g * shade, b * shade);
        push_quad(x0, y0, z_back, x0, y0, z_front, x1, y1, z_front, x1, y1, z_back,
                  r * shade * 0.92f, g * shade * 0.92f, b * shade * 0.92f);
    }
}

static void push_sphere_approx(float cx, float cy, float cz, float radius, int rings, int segs,
                               float r, float g, float b) {
    for (int j = 0; j < rings; j++) {
        float v0 = -0.5f * PI_F + PI_F * j / rings;
        float v1 = -0.5f * PI_F + PI_F * (j + 1) / rings;
        float y0 = cy + sinf(v0) * radius;
        float y1 = cy + sinf(v1) * radius;
        float r0 = cosf(v0) * radius;
        float r1 = cosf(v1) * radius;

        for (int i = 0; i < segs; i++) {
            float a0 = (2.0f * PI_F * i) / segs;
            float a1 = (2.0f * PI_F * (i + 1)) / segs;
            float x00 = cx + cosf(a0) * r0, z00 = cz + sinf(a0) * r0;
            float x10 = cx + cosf(a1) * r0, z10 = cz + sinf(a1) * r0;
            float x11 = cx + cosf(a1) * r1, z11 = cz + sinf(a1) * r1;
            float x01 = cx + cosf(a0) * r1, z01 = cz + sinf(a0) * r1;
            float shade = 0.78f + 0.25f * sinf(v1);

            push_quad(x00, y0, z00, x10, y0, z10, x11, y1, z11, x01, y1, z01,
                      r * shade, g * shade, b * shade);
        }
    }
}

static void mesh_flush(void) {
    if (vert_count <= 0) return;
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, vert_buf);
    glColorPointer(3, GL_FLOAT, 0, color_buf);
    glDrawArrays(GL_TRIANGLES, 0, vert_count);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    mesh_reset();
}

static float deadzone(int v) {
    float f = (v - 128) / 128.0f;
    if (fabsf(f) < 0.16f) return 0.0f;
    return f;
}

static void init_world(void) {
    memset(&player, 0, sizeof(player));
    player.x = 0.0f;
    player.eye_height = 2.0f;
    player.y = player.eye_height;
    player.z = 34.0f;
    player.grounded = true;
    player.weapon = WEAPON_PPK;
    player.hp = 100;

    console_node.x = 7.5f;
    console_node.y = 1.1f;
    console_node.z = 11.5f;
    console_node.radius = 6.0f;
    console_node.open = false;
    console_node.open_amount = 0.0f;

    Barrel b_init[NUM_BARRELS] = {
        {-6.5f, 22.0f, 0.75f, 1.8f}, {-5.0f, 21.4f, 0.75f, 1.8f},
        { 6.0f, 19.0f, 0.75f, 1.8f}, {-14.0f, 4.0f, 0.75f, 1.8f},
        { 14.0f, 3.0f, 0.75f, 1.8f}, { 15.6f, 3.8f, 0.75f, 1.8f},
        {-8.0f, -14.0f, 0.75f, 1.8f}, { 9.0f, -16.0f, 0.75f, 1.8f},
        { 0.0f, -24.0f, 0.75f, 1.8f}, {-18.0f, -26.0f, 0.75f, 1.8f}
    };
    memcpy(barrels, b_init, sizeof(barrels));

    Pillar p_init[NUM_PILLARS] = {
        {-16.0f, 10.0f, 1.15f, 8.5f}, { 16.0f, 10.0f, 1.15f, 8.5f},
        {-16.0f, -10.0f, 1.15f, 8.5f}, { 16.0f, -10.0f, 1.15f, 8.5f},
        {-16.0f, -32.0f, 1.15f, 8.5f}, { 16.0f, -32.0f, 1.15f, 8.5f}
    };
    memcpy(pillars, p_init, sizeof(pillars));

    Guard g_init[NUM_GUARDS] = {
        {-5.0f, 2.0f, -5.0f, 2.0f, 5.5f, 0.0f, 0.0f, 1.1f, true, 0.0f, 1.2f},
        { 6.0f, 2.0f, -10.0f, 6.0f, -10.0f, 6.0f, 1.7f, 1.1f, true, 0.0f, 1.6f},
        {-9.0f, 2.0f, -24.0f, -9.0f, -24.0f, 5.0f, 3.1f, 1.1f, true, 0.0f, 1.4f},
        { 2.0f, 2.0f, -35.0f, 2.0f, -35.0f, 7.0f, 4.6f, 1.1f, true, 0.0f, 1.0f}
    };
    memcpy(guards, g_init, sizeof(guards));
}

static void draw_facility(void) {
    mesh_reset();

    // Gulv (mørk beton med flise-mønster ala GoldenEye)
    const float tile = 4.0f;
    for (int gx = -12; gx < 12; gx++) {
        for (int gz = -14; gz < 12; gz++) {
            float x0 = gx * tile, z0 = gz * tile;
            float shade = ((gx + gz) & 1) ? 0.25f : 0.21f;
            push_quad(x0, 0.0f, z0 + tile, x0 + tile, 0.0f, z0 + tile,
                      x0 + tile, 0.0f, z0, x0, 0.0f, z0,
                      shade * 0.92f, shade * 0.97f, shade * 1.02f);
            if (vert_count > MAX_VERTS - 256) mesh_flush();
        }
    }

    // Ydre anlæg-vægge (venstre, højre, bag)
    push_box(-46.0f, 5.5f, -6.0f, 2.0f, 11.0f, 96.0f, 0.30f, 0.33f, 0.37f);
    push_box( 46.0f, 5.5f, -6.0f, 2.0f, 11.0f, 96.0f, 0.30f, 0.33f, 0.37f);
    push_box(  0.0f, 5.5f, -54.0f, 94.0f, 11.0f, 2.0f, 0.28f, 0.31f, 0.35f);
    push_box(  0.0f, 5.5f,  42.0f, 94.0f, 11.0f, 2.0f, 0.28f, 0.31f, 0.35f);

    // Bunker-mur ved z = 10 med port-åbning i midten (-5.5 til +5.5)
    push_box(-26.5f, 4.5f, 10.0f, 42.0f, 9.0f, 2.2f, 0.36f, 0.39f, 0.43f);
    push_box( 26.5f, 4.5f, 10.0f, 42.0f, 9.0f, 2.2f, 0.36f, 0.39f, 0.43f);
    push_box(  0.0f, 7.6f, 10.0f, 11.2f, 2.8f, 2.2f, 0.34f, 0.37f, 0.41f);

    // Skydeport (glider op når console_node.open_amount stiger)
    float gate_lift = console_node.open_amount * 6.4f;
    push_box(0.0f, 3.1f + gate_lift, 10.0f, 10.8f, 6.2f, 0.8f, 0.24f, 0.29f, 0.35f);
    // Advarselsstribe på porten
    push_box(0.0f, 1.0f + gate_lift, 10.45f, 9.6f, 0.55f, 0.12f,
             console_node.open ? 0.15f : 0.92f,
             console_node.open ? 0.85f : 0.68f,
             console_node.open ? 0.45f : 0.12f);

    // Dækning / mure inde i anlægget
    push_box(-9.0f, 1.1f, -2.0f, 7.5f, 2.2f, 1.2f, 0.42f, 0.45f, 0.49f);
    push_box( 9.5f, 1.1f, -18.0f, 8.0f, 2.2f, 1.2f, 0.42f, 0.45f, 0.49f);
    push_box( 0.0f, 1.2f, -29.0f, 10.0f, 2.4f, 1.4f, 0.39f, 0.42f, 0.46f);

    // Rundede søjler
    for (int i = 0; i < NUM_PILLARS; i++) {
        const Pillar *p = &pillars[i];
        push_cylinder_y(p->x, 0.0f, p->height, p->z, p->radius, 12, 0.44f, 0.47f, 0.52f);
        if (vert_count > MAX_VERTS - 512) mesh_flush();
    }

    // Rundede tønder
    for (int i = 0; i < NUM_BARRELS; i++) {
        const Barrel *b = &barrels[i];
        push_cylinder_y(b->x, 0.0f, b->height, b->z, b->radius, 12, 0.66f, 0.22f, 0.18f);
        push_cylinder_y(b->x, b->height * 0.46f, b->height * 0.58f, b->z, b->radius * 1.04f, 12, 0.88f, 0.78f, 0.22f);
        if (vert_count > MAX_VERTS - 512) mesh_flush();
    }

    // Konsol-stand (rundet sokkel + glødende kuppel)
    push_cylinder_y(console_node.x, 0.0f, 1.15f, console_node.z, 0.95f, 12, 0.28f, 0.32f, 0.38f);
    if (console_node.open) {
        push_sphere_approx(console_node.x, 1.55f, console_node.z, 0.48f, 6, 10, 0.15f, 0.95f, 0.65f);
    } else {
        push_sphere_approx(console_node.x, 1.55f, console_node.z, 0.48f, 6, 10, 0.95f, 0.42f, 0.15f);
    }

    mesh_flush();
}

static void draw_guards(void) {
    mesh_reset();
    for (int i = 0; i < NUM_GUARDS; i++) {
        const Guard *g = &guards[i];
        if (!g->alive) continue;

        float r = g->hit_flash > 0.0f ? 1.0f : 0.22f;
        float gr = g->hit_flash > 0.0f ? 0.95f : 0.25f;
        float b = g->hit_flash > 0.0f ? 0.20f : 0.32f;

        // Ben
        push_box(g->x - 0.24f, 0.55f, g->z, 0.36f, 1.1f, 0.36f, 0.16f, 0.18f, 0.22f);
        push_box(g->x + 0.24f, 0.55f, g->z, 0.36f, 1.1f, 0.36f, 0.16f, 0.18f, 0.22f);
        // Torso
        push_box(g->x, 1.55f, g->z, 0.95f, 1.05f, 0.55f, r, gr, b);
        // Rundet hoved/hjelm
        push_sphere_approx(g->x, 2.38f, g->z, 0.42f, 6, 10, 0.78f, 0.62f, 0.50f);
        push_sphere_approx(g->x, 2.52f, g->z, 0.45f, 5, 10, 0.14f, 0.16f, 0.20f);
    }
    mesh_flush();
}

static void draw_viewmodel(void) {
    if (player.zoomed) return;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float aspect = (float)SCREEN_W / (float)SCREEN_H;
    float fov = DEG2RAD(55.0f);
    float top = tanf(fov * 0.5f) * 0.12f;
    float right = top * aspect;
    glFrustum(-right, right, -top, top, 0.12f, 20.0f);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    float bob_y = -0.24f - player.recoil * 0.045f;
    float bob_z = -0.58f + player.recoil * 0.09f;

    mesh_reset();

    if (player.weapon == WEAPON_PPK) {
        // Walther PPK med lyddæmper (slank + tydelig cylinder foran)
        push_box(0.20f, bob_y - 0.05f, bob_z + 0.06f, 0.055f, 0.14f, 0.085f, 0.16f, 0.16f, 0.18f);
        push_box(0.20f, bob_y + 0.025f, bob_z, 0.062f, 0.062f, 0.24f, 0.24f, 0.26f, 0.30f);
        // Lyddæmper
        push_cylinder_z(0.20f, bob_y + 0.025f, bob_z - 0.12f, bob_z - 0.42f, 0.036f, 12,
                        0.12f, 0.13f, 0.15f);
        if (player.muzzle_flash > 0.0f) {
            push_sphere_approx(0.20f, bob_y + 0.025f, bob_z - 0.46f, 0.032f, 4, 8, 0.75f, 0.90f, 1.0f);
        }
    } else {
        // Maskinpistol (bredere krop, magasin under, dobbelt løb)
        push_box(0.21f, bob_y + 0.02f, bob_z, 0.115f, 0.095f, 0.32f, 0.20f, 0.22f, 0.24f);
        push_box(0.21f, bob_y - 0.09f, bob_z - 0.02f, 0.045f, 0.16f, 0.075f, 0.13f, 0.14f, 0.16f);
        push_box(0.21f, bob_y - 0.05f, bob_z + 0.10f, 0.065f, 0.13f, 0.085f, 0.32f, 0.24f, 0.16f);
        push_cylinder_z(0.185f, bob_y + 0.025f, bob_z - 0.16f, bob_z - 0.34f, 0.020f, 8, 0.36f, 0.38f, 0.40f);
        push_cylinder_z(0.235f, bob_y + 0.025f, bob_z - 0.16f, bob_z - 0.34f, 0.020f, 8, 0.36f, 0.38f, 0.40f);
        if (player.muzzle_flash > 0.0f) {
            push_sphere_approx(0.21f, bob_y + 0.025f, bob_z - 0.40f, 0.075f, 4, 8, 1.0f, 0.72f, 0.18f);
        }
    }

    mesh_flush();
}

static void push_rect_2d(float x0, float y0, float x1, float y1, float r, float g, float b) {
    push_quad(x0, y0, 0.0f, x1, y0, 0.0f, x1, y1, 0.0f, x0, y1, 0.0f, r, g, b);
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

    mesh_reset();

    // Skade-flash i kanterne
    if (player.damage_flash > 0.0f) {
        float s = player.damage_flash * 0.7f;
        push_rect_2d(0, 0, SCREEN_W, 24, s, 0.05f, 0.05f);
        push_rect_2d(0, SCREEN_H - 24, SCREEN_W, SCREEN_H, s, 0.05f, 0.05f);
    }

    // Zoom-ramme
    if (player.zoomed) {
        push_rect_2d(0, 0, SCREEN_W, 18, 0.05f, 0.08f, 0.12f);
        push_rect_2d(0, SCREEN_H - 18, SCREEN_W, SCREEN_H, 0.05f, 0.08f, 0.12f);
        push_rect_2d(0, 0, 28, SCREEN_H, 0.05f, 0.08f, 0.12f);
        push_rect_2d(SCREEN_W - 28, 0, SCREEN_W, SCREEN_H, 0.05f, 0.08f, 0.12f);
    }

    // Sigtekorn
    float gap = player.zoomed ? 2.5f : (player.weapon == WEAPON_PPK ? 4.0f : 7.5f);
    float len = gap + 10.0f;
    push_rect_2d(cx - len, cy - 1.5f, cx - gap, cy + 1.5f, 1.0f, 0.92f, 0.25f);
    push_rect_2d(cx + gap,  cy - 1.5f, cx + len, cy + 1.5f, 1.0f, 0.92f, 0.25f);
    push_rect_2d(cx - 1.5f, cy - len, cx + 1.5f, cy - gap, 1.0f, 0.92f, 0.25f);
    push_rect_2d(cx - 1.5f, cy + gap,  cx + 1.5f, cy + len, 1.0f, 0.92f, 0.25f);

    // Hitmarker
    if (player.hit_marker > 0.0f) {
        push_rect_2d(cx - 12, cy - 12, cx - 5, cy - 5, 1.0f, 0.20f, 0.20f);
        push_rect_2d(cx + 5,  cy - 12, cx + 12, cy - 5, 1.0f, 0.20f, 0.20f);
        push_rect_2d(cx - 12, cy + 5,  cx - 5, cy + 12, 1.0f, 0.20f, 0.20f);
        push_rect_2d(cx + 5,  cy + 5,  cx + 12, cy + 12, 1.0f, 0.20f, 0.20f);
    }

    // HP-bjælke
    float hp_w = (player.hp / 100.0f) * 180.0f;
    push_rect_2d(18, 18, 202, 34, 0.14f, 0.16f, 0.20f);
    push_rect_2d(20, 20, 20 + hp_w, 32, 0.20f, 0.85f, 0.42f);

    // Våben-indikator (blå = PPK m. lyddæmper, orange = Maskinpistol)
    if (player.weapon == WEAPON_PPK) {
        push_rect_2d(18, 42, 118, 56, 0.28f, 0.62f, 0.95f);
    } else {
        push_rect_2d(18, 42, 118, 56, 0.95f, 0.56f, 0.18f);
    }

    // Status: Duk / Port åben / Zoom
    if (player.crouching) {
        push_rect_2d(126, 42, 174, 56, 0.95f, 0.78f, 0.20f);
    }
    if (console_node.open || player.action_flash > 0.0f) {
        push_rect_2d(182, 42, 238, 56, 0.18f, 0.90f, 0.65f);
    }
    if (player.zoomed) {
        push_rect_2d(246, 42, 294, 56, 0.45f, 0.78f, 1.0f);
    }

    mesh_flush();
    glEnable(GL_DEPTH_TEST);
}

static void fire_weapon(void) {
    float yaw_r = DEG2RAD(player.yaw);
    float pitch_r = DEG2RAD(player.pitch);
    float dir_x = -sinf(yaw_r) * cosf(pitch_r);
    float dir_y = sinf(pitch_r);
    float dir_z = -cosf(yaw_r) * cosf(pitch_r);

    player.muzzle_flash = (player.weapon == WEAPON_PPK) ? 0.045f : 0.07f;
    player.recoil = (player.weapon == WEAPON_PPK) ? 0.45f : 0.90f;

    float best_t = 120.0f;
    int best_guard = -1;

    for (int i = 0; i < NUM_GUARDS; i++) {
        if (!guards[i].alive) continue;
        float oc_x = guards[i].x - player.x;
        float oc_y = (guards[i].y - 0.5f) - player.y;
        float oc_z = guards[i].z - player.z;

        float proj = oc_x * dir_x + oc_y * dir_y + oc_z * dir_z;
        if (proj < 0.0f || proj > best_t) continue;

        float px = player.x + dir_x * proj;
        float py = player.y + dir_y * proj;
        float pz = player.z + dir_z * proj;

        float dx = px - guards[i].x;
        float dy = py - (guards[i].y - 0.4f);
        float dz = pz - guards[i].z;
        float dist2 = dx * dx + dy * dy + dz * dz;

        float hit_r = guards[i].radius * 1.15f;
        if (dist2 <= hit_r * hit_r) {
            best_t = proj;
            best_guard = i;
        }
    }

    if (best_guard >= 0) {
        guards[best_guard].alive = false;
        player.hit_marker = 0.18f;
        player.score += 150;
    }
}

static bool blocked_by_world(float nx, float nz) {
    if (nx < -43.5f || nx > 43.5f || nz < -51.5f || nz > 39.5f) return true;

    // Bunker-mur ved z = 10 (port mellem -5.2 og +5.2 er fri når den er åben)
    if (fabsf(nz - 10.0f) < 1.8f) {
        if (console_node.open_amount < 0.65f) {
            if (fabsf(nx) < 6.0f) return true;
        }
        if (fabsf(nx) >= 5.2f) return true;
    }

    for (int i = 0; i < NUM_PILLARS; i++) {
        float dx = nx - pillars[i].x;
        float dz = nz - pillars[i].z;
        float r = pillars[i].radius + 0.65f;
        if (dx * dx + dz * dz < r * r) return true;
    }
    for (int i = 0; i < NUM_BARRELS; i++) {
        float dx = nx - barrels[i].x;
        float dz = nz - barrels[i].z;
        float r = barrels[i].radius + 0.55f;
        if (dx * dx + dz * dz < r * r) return true;
    }
    return false;
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    vglInitExtended(0, SCREEN_W, SCREEN_H, 0x200000, SCE_GXM_MULTISAMPLE_NONE);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(0.24f, 0.31f, 0.38f, 1.0f);

    init_world();

    SceCtrlData pad, prev_pad;
    memset(&prev_pad, 0, sizeof(prev_pad));
    float fire_cooldown = 0.0f;
    float current_fov = 68.0f;
    float world_time = 0.0f;

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);

        const float dt = 1.0f / 60.0f;
        world_time += dt;

        if (fire_cooldown > 0.0f) fire_cooldown -= dt;
        if (player.muzzle_flash > 0.0f) player.muzzle_flash -= dt;
        if (player.hit_marker > 0.0f) player.hit_marker -= dt;
        if (player.action_flash > 0.0f) player.action_flash -= dt;
        if (player.damage_flash > 0.0f) player.damage_flash -= dt;
        player.recoil *= 0.82f;

        if ((pad.buttons & SCE_CTRL_START) && !(prev_pad.buttons & SCE_CTRL_START)) {
            init_world();
        }

        // Skift mellem Walther PPK m. lyddæmper og Maskinpistol (D-pad venstre/højre eller SELECT)
        if (((pad.buttons & SCE_CTRL_LEFT) && !(prev_pad.buttons & SCE_CTRL_LEFT)) ||
            ((pad.buttons & SCE_CTRL_RIGHT) && !(prev_pad.buttons & SCE_CTRL_RIGHT)) ||
            ((pad.buttons & SCE_CTRL_SELECT) && !(prev_pad.buttons & SCE_CTRL_SELECT))) {
            player.weapon = (player.weapon == WEAPON_PPK) ? WEAPON_SMG : WEAPON_PPK;
            fire_cooldown = 0.12f;
        }

        // Trekant: duk dig
        if ((pad.buttons & SCE_CTRL_TRIANGLE) && !(prev_pad.buttons & SCE_CTRL_TRIANGLE)) {
            player.crouching = !player.crouching;
        }

        // Cirkel: aktiver bunker-port via konsollen
        if ((pad.buttons & SCE_CTRL_CIRCLE) && !(prev_pad.buttons & SCE_CTRL_CIRCLE)) {
            float dx = player.x - console_node.x;
            float dz = player.z - console_node.z;
            if (sqrtf(dx * dx + dz * dz) <= console_node.radius) {
                console_node.open = !console_node.open;
                player.action_flash = 0.45f;
            }
        }

        // Kryds: hop
        if ((pad.buttons & SCE_CTRL_CROSS) && !(prev_pad.buttons & SCE_CTRL_CROSS) && player.grounded) {
            player.vel_y = 8.2f;
            player.grounded = false;
            player.crouching = false;
        }

        // L: zoom ind
        player.zoomed = (pad.buttons & SCE_CTRL_LTRIGGER) != 0;
        float target_fov = player.zoomed ? 34.0f : 68.0f;
        current_fov += (target_fov - current_fov) * 0.25f;

        float lx = deadzone(pad.lx);
        float ly = deadzone(pad.ly);
        float rx = deadzone(pad.rx);
        float ry = deadzone(pad.ry);

        float look_scale = player.zoomed ? 0.52f : 1.0f;
        player.yaw   -= rx * 135.0f * look_scale * dt;
        player.pitch -= ry * 85.0f * look_scale * dt;
        if (player.pitch > 55.0f)  player.pitch = 55.0f;
        if (player.pitch < -55.0f) player.pitch = -55.0f;

        float yaw_r = DEG2RAD(player.yaw);
        float fwd_x = -sinf(yaw_r);
        float fwd_z = -cosf(yaw_r);
        float right_x = cosf(yaw_r);
        float right_z = -sinf(yaw_r);

        float move_speed = player.crouching ? 6.8f : 12.5f;
        float nx = player.x + (fwd_x * (-ly) + right_x * lx) * move_speed * dt;
        float nz = player.z + (fwd_z * (-ly) + right_z * lx) * move_speed * dt;
        if (!blocked_by_world(nx, player.z)) player.x = nx;
        if (!blocked_by_world(player.x, nz)) player.z = nz;

        float target_eye = player.crouching ? 1.05f : 2.0f;
        player.eye_height += (target_eye - player.eye_height) * 0.22f;
        player.vel_y -= 22.0f * dt;
        player.y += player.vel_y * dt;
        if (player.y <= player.eye_height) {
            player.y = player.eye_height;
            player.vel_y = 0.0f;
            player.grounded = true;
        }

        // Port-animation
        float target_open = console_node.open ? 1.0f : 0.0f;
        console_node.open_amount += (target_open - console_node.open_amount) * 0.08f;

        // Skyd med R
        if ((pad.buttons & SCE_CTRL_RTRIGGER) && fire_cooldown <= 0.0f) {
            fire_weapon();
            fire_cooldown = (player.weapon == WEAPON_PPK) ? 0.26f : 0.11f;
        }

        // Vagter (patrulje + let modangreb hvis man står i åbent syn)
        for (int i = 0; i < NUM_GUARDS; i++) {
            Guard *g = &guards[i];
            if (!g->alive) continue;
            if (g->hit_flash > 0.0f) g->hit_flash -= dt;

            if (g->patrol_span > 0.01f) {
                g->x = g->base_x + sinf(world_time * 0.9f + g->patrol_phase) * g->patrol_span;
            }

            float dx = player.x - g->x;
            float dz = player.z - g->z;
            float dist = sqrtf(dx * dx + dz * dz);
            g->shoot_cooldown -= dt;
            if (dist < 26.0f && g->shoot_cooldown <= 0.0f) {
                g->shoot_cooldown = 2.2f + i * 0.4f;
                if (!player.crouching && dist < 18.0f) {
                    player.hp -= 5;
                    if (player.hp < 0) player.hp = 0;
                    player.damage_flash = 0.45f;
                }
            }
        }

        glViewport(0, 0, SCREEN_W, SCREEN_H);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        float aspect = (float)SCREEN_W / (float)SCREEN_H;
        float fov = DEG2RAD(current_fov);
        float top = tanf(fov * 0.5f) * 0.2f;
        float right = top * aspect;
        glFrustum(-right, right, -top, top, 0.2f, 140.0f);

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glRotatef(-player.pitch, 1.0f, 0.0f, 0.0f);
        glRotatef(-player.yaw,   0.0f, 1.0f, 0.0f);
        glTranslatef(-player.x, -player.y, -player.z);

        draw_facility();
        draw_guards();
        draw_viewmodel();
        draw_hud();

        vglSwapBuffers(GL_FALSE);
        prev_pad = pad;
    }

    sceKernelExitProcess(0);
    return 0;
}
