#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>

__attribute__((weak)) int sceShaccCgExtEnableExtensions(void) {
    return 0;
}

__attribute__((weak)) int sceShaccCgExtDisableExtensions(void) {
    return 0;
}

int _newlib_heap_size_user = 64 * 1024 * 1024;
unsigned int sceLibcHeapSize = 8 * 1024 * 1024;

#define SCREEN_W 960
#define SCREEN_H 544
#define DEG2RAD(x) ((x) * 0.017453292519943295f)
#define NUM_TREES 28
#define NUM_TARGETS 8
#define MAX_VERTS 32768
#define PLAYER_RADIUS 0.65f
#define CONSOLE_RADIUS 0.95f
#define TARGET_POST_RADIUS 0.35f

typedef struct {
    float x, z;
    float radius;
    float height;
    int style;
} Tree;

typedef struct {
    float base_x, base_y, z;
    float x, y;
    float move_amp_x;
    float move_speed;
    float move_phase;
    float bob_amp_y;
    float radius;
    bool hit;
    float hit_timer;
} Target;

typedef struct {
    float x, y, z;
    float vel_y;
    float eye_height;
    float yaw;
    float pitch;
    float health;
    float max_health;
    float muzzle_flash;
    float recoil;
    float bob_phase;
    float action_flash;
    float hitmarker_timer;
    float move_spread;
    bool grounded;
    bool crouching;
    bool zoomed;
    int score;
    int hits;
    int shots;
} Player;

typedef struct {
    float x, y, z;
    float radius;
    bool active;
} ConsoleNode;

static Tree trees[NUM_TREES];
static Target targets[NUM_TARGETS];
static Player player;
static ConsoleNode console_node;
static float world_time = 0.0f;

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

static void push_quad_3d(float x0, float y0, float z0,
                         float x1, float y1, float z1,
                         float x2, float y2, float z2,
                         float x3, float y3, float z3,
                         float r, float g, float b) {
    push_vertex(x0, y0, z0, r, g, b);
    push_vertex(x1, y1, z1, r, g, b);
    push_vertex(x2, y2, z2, r, g, b);

    push_vertex(x0, y0, z0, r, g, b);
    push_vertex(x2, y2, z2, r, g, b);
    push_vertex(x3, y3, z3, r, g, b);
}

static void push_box(float cx, float cy, float cz, float sx, float sy, float sz,
                     float r, float g, float b) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    push_quad_3d(cx - hx, cy - hy, cz + hz, cx + hx, cy - hy, cz + hz,
                 cx + hx, cy + hy, cz + hz, cx - hx, cy + hy, cz + hz, r, g, b);
    push_quad_3d(cx + hx, cy - hy, cz - hz, cx - hx, cy - hy, cz - hz,
                 cx - hx, cy + hy, cz - hz, cx + hx, cy + hy, cz - hz, r * 0.85f, g * 0.85f, b * 0.85f);
    push_quad_3d(cx - hx, cy - hy, cz - hz, cx - hx, cy - hy, cz + hz,
                 cx - hx, cy + hy, cz + hz, cx - hx, cy + hy, cz - hz, r * 0.90f, g * 0.90f, b * 0.90f);
    push_quad_3d(cx + hx, cy - hy, cz + hz, cx + hx, cy - hy, cz - hz,
                 cx + hx, cy + hy, cz - hz, cx + hx, cy + hy, cz + hz, r * 0.90f, g * 0.90f, b * 0.90f);
    push_quad_3d(cx - hx, cy + hy, cz + hz, cx + hx, cy + hy, cz + hz,
                 cx + hx, cy + hy, cz - hz, cx - hx, cy + hy, cz - hz, r * 1.08f, g * 1.08f, b * 1.08f);
    push_quad_3d(cx - hx, cy - hy, cz - hz, cx + hx, cy - hy, cz - hz,
                 cx + hx, cy - hy, cz + hz, cx - hx, cy - hy, cz + hz, r * 0.70f, g * 0.70f, b * 0.70f);
}

static void push_cone_tier(float cx, float base_y, float cz, float radius, float height,
                           float r, float g, float b) {
    const int segs = 8;
    for (int i = 0; i < segs; i++) {
        float a0 = (2.0f * 3.14159265f * i) / segs;
        float a1 = (2.0f * 3.14159265f * (i + 1)) / segs;
        float x0 = cx + cosf(a0) * radius;
        float z0 = cz + sinf(a0) * radius;
        float x1 = cx + cosf(a1) * radius;
        float z1 = cz + sinf(a1) * radius;

        float shade = (i % 2 == 0) ? 1.0f : 0.86f;
        push_vertex(cx, base_y + height, cz, r * shade, g * shade, b * shade);
        push_vertex(x0, base_y, z0, r * shade, g * shade, b * shade);
        push_vertex(x1, base_y, z1, r * shade, g * shade, b * shade);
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

static void push_out_circle(float ox, float oz, float obj_radius) {
    float min_dist = PLAYER_RADIUS + obj_radius;
    float dx = player.x - ox;
    float dz = player.z - oz;
    float dist2 = dx * dx + dz * dz;

    if (dist2 < min_dist * min_dist) {
        float dist = sqrtf(dist2);
        if (dist > 0.0001f) {
            float push = (min_dist - dist) / dist;
            player.x += dx * push;
            player.z += dz * push;
        } else {
            player.x += min_dist;
        }
    }
}

static void resolve_world_collisions(void) {
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < NUM_TREES; i++) {
            push_out_circle(trees[i].x, trees[i].z, trees[i].radius * 0.52f);
        }

        push_out_circle(console_node.x, console_node.z, CONSOLE_RADIUS);

        for (int i = 0; i < NUM_TARGETS; i++) {
            push_out_circle(targets[i].base_x, targets[i].z, TARGET_POST_RADIUS);
        }
    }
}

static void update_moving_targets(float dt) {
    world_time += dt;
    for (int i = 0; i < NUM_TARGETS; i++) {
        Target *tg = &targets[i];
        float wave = sinf(world_time * tg->move_speed + tg->move_phase);
        tg->x = tg->base_x + wave * tg->move_amp_x;
        tg->y = tg->base_y + cosf(world_time * (tg->move_speed * 0.7f) + tg->move_phase) * tg->bob_amp_y;

        if (tg->hit) {
            tg->hit_timer -= dt;
            if (tg->hit_timer <= 0.0f) {
                tg->hit = false;
            }
        }
    }
}

static void init_world(void) {
    world_time = 0.0f;
    memset(&player, 0, sizeof(player));
    player.x = 0.0f;
    player.eye_height = 2.0f;
    player.y = player.eye_height;
    player.vel_y = 0.0f;
    player.z = 26.0f;
    player.max_health = 100.0f;
    player.health = 100.0f;
    player.grounded = true;
    player.crouching = false;
    player.zoomed = false;

    console_node.x = 0.0f;
    console_node.y = 1.0f;
    console_node.z = 14.0f;
    console_node.radius = 5.5f;
    console_node.active = false;

    unsigned int seed = 1337u;
    for (int i = 0; i < NUM_TREES; i++) {
        seed = seed * 1664525u + 1013904223u;
        float rx = ((seed & 0xFFFF) / 65535.0f) * 86.0f - 43.0f;
        seed = seed * 1664525u + 1013904223u;
        float rz = ((seed & 0xFFFF) / 65535.0f) * 86.0f - 52.0f;

        if (fabsf(rx - player.x) < 6.0f && fabsf(rz - player.z) < 6.0f) {
            rx += (rx >= 0.0f) ? 8.0f : -8.0f;
        }
        if (fabsf(rx - console_node.x) < 4.0f && fabsf(rz - console_node.z) < 4.0f) {
            rx += (rx >= 0.0f) ? 6.0f : -6.0f;
        }

        trees[i].x = rx;
        trees[i].z = rz;
        trees[i].style = i % 3;
        trees[i].radius = 0.55f + (i % 4) * 0.16f;
        trees[i].height = 6.5f + (i % 5) * 1.3f;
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
        targets[i].base_x = target_coords[i][0];
        targets[i].base_y = target_coords[i][1];
        targets[i].z      = target_coords[i][2];
        targets[i].x      = targets[i].base_x;
        targets[i].y      = targets[i].base_y;
        targets[i].move_amp_x = 2.8f + (i % 3) * 1.4f;
        targets[i].move_speed = 1.1f + (i % 4) * 0.25f;
        targets[i].move_phase = i * 0.9f;
        targets[i].bob_amp_y  = (i % 2 == 0) ? 0.35f : 0.0f;
        targets[i].radius = 1.35f;
        targets[i].hit = false;
        targets[i].hit_timer = 0.0f;
    }
}

static void draw_ground(void) {
    const float tile = 4.0f;
    const int half_tiles = 12;

    mesh_reset();
    for (int gx = -half_tiles; gx < half_tiles; gx++) {
        for (int gz = -half_tiles; gz < half_tiles; gz++) {
            float x0 = gx * tile;
            float z0 = gz * tile;
            float x1 = x0 + tile;
            float z1 = z0 + tile;

            int parity = (gx + gz) & 1;
            float g = parity ? 0.23f : 0.18f;
            push_quad_3d(x0, 0.0f, z1, x1, 0.0f, z1, x1, 0.0f, z0, x0, 0.0f, z0,
                         0.11f, g, 0.09f);
            if (vert_count > MAX_VERTS - 128) {
                mesh_flush();
            }
        }
    }
    mesh_flush();
}

static void draw_trees(void) {
    mesh_reset();
    for (int i = 0; i < NUM_TREES; i++) {
        const Tree *t = &trees[i];
        float trunk_h = t->height * 0.42f;
        push_box(t->x, trunk_h * 0.5f, t->z, t->radius, trunk_h, t->radius,
                 0.36f, 0.22f, 0.12f);

        if (t->style == 0) {
            push_cone_tier(t->x, trunk_h * 0.85f, t->z, t->radius * 3.0f, t->height * 0.42f,
                           0.08f, 0.34f, 0.14f);
            push_cone_tier(t->x, trunk_h * 0.85f + t->height * 0.25f, t->z, t->radius * 2.1f, t->height * 0.36f,
                           0.12f, 0.44f, 0.18f);
        } else if (t->style == 1) {
            push_box(t->x, trunk_h + t->height * 0.22f, t->z, t->radius * 4.2f, t->height * 0.34f, t->radius * 4.2f,
                     0.14f, 0.42f, 0.16f);
        } else {
            push_cone_tier(t->x, trunk_h * 0.8f, t->z, t->radius * 1.9f, t->height * 0.65f,
                           0.06f, 0.28f, 0.16f);
        }

        if (vert_count > MAX_VERTS - 512) {
            mesh_flush();
        }
    }
    mesh_flush();
}

static void draw_console_node(void) {
    mesh_reset();
    push_box(console_node.x, 0.5f, console_node.z, 1.4f, 1.0f, 1.4f, 0.28f, 0.30f, 0.36f);
    if (console_node.active) {
        push_box(console_node.x, 1.65f, console_node.z, 0.85f, 0.85f, 0.85f, 0.15f, 0.90f, 0.95f);
    } else {
        push_box(console_node.x, 1.65f, console_node.z, 0.85f, 0.85f, 0.85f, 0.90f, 0.35f, 0.18f);
    }
    mesh_flush();
}

static void draw_targets(void) {
    mesh_reset();
    for (int i = 0; i < NUM_TARGETS; i++) {
        const Target *tg = &targets[i];
        float post_h = tg->base_y;
        push_box(tg->base_x, post_h * 0.5f, tg->z, 0.25f, post_h, 0.25f, 0.45f, 0.45f, 0.50f);

        float rail_w = tg->move_amp_x * 2.0f + 0.6f;
        push_box(tg->base_x, post_h, tg->z, rail_w, 0.14f, 0.14f, 0.35f, 0.38f, 0.42f);

        float sz = tg->radius * 1.6f;
        if (tg->hit) {
            push_box(tg->x, tg->y, tg->z, sz, sz, 0.35f, 0.95f, 0.80f, 0.15f);
        } else {
            push_box(tg->x, tg->y, tg->z, sz, sz, 0.45f, 0.85f, 0.16f, 0.16f);
            push_box(tg->x, tg->y, tg->z + 0.06f, sz * 0.45f, sz * 0.45f, 0.48f, 0.96f, 0.96f, 0.92f);
        }
    }
    mesh_flush();
}

static void fire_weapon(void) {
    player.shots++;
    player.muzzle_flash = 0.08f;
    player.recoil = 1.0f;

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
            player.hits++;
        }
        targets[best_idx].hit = true;
        targets[best_idx].hit_timer = 3.5f;
        player.hitmarker_timer = 0.18f;
    }
}

static void activate_nearby(void) {
    float dx = player.x - console_node.x;
    float dz = player.z - console_node.z;
    float dist = sqrtf(dx * dx + dz * dz);

    if (dist <= console_node.radius) {
        console_node.active = !console_node.active;
        player.action_flash = 0.35f;
        if (console_node.active) {
            for (int i = 0; i < NUM_TARGETS; i++) {
                targets[i].hit = false;
                targets[i].hit_timer = 0.0f;
            }
        }
    }
}

static void push_rect_2d(float x0, float y0, float x1, float y1, float r, float g, float b) {
    push_vertex(x0, y0, 0.0f, r, g, b);
    push_vertex(x1, y0, 0.0f, r, g, b);
    push_vertex(x1, y1, 0.0f, r, g, b);

    push_vertex(x0, y0, 0.0f, r, g, b);
    push_vertex(x1, y1, 0.0f, r, g, b);
    push_vertex(x0, y1, 0.0f, r, g, b);
}

static void push_glyph_strip(float x, float y, float z, float scale, char ch,
                             float r, float g, float b) {
    /* 3x5 bitmap-bogstaver tegnet som tynde 3D-bokse langs højre side af slæden */
    static const unsigned char font3x5[26][5] = {
        {0x7,0x5,0x7,0x5,0x5}, /* A */
        {0x6,0x5,0x6,0x5,0x6}, /* B */
        {0x7,0x4,0x4,0x4,0x7}, /* C */
        {0x6,0x5,0x5,0x5,0x6}, /* D */
        {0x7,0x4,0x6,0x4,0x7}, /* E */
        {0x7,0x4,0x6,0x4,0x4}, /* F */
        {0x7,0x4,0x5,0x5,0x7}, /* G */
        {0x5,0x5,0x7,0x5,0x5}, /* H */
        {0x7,0x2,0x2,0x2,0x7}, /* I */
        {0x1,0x1,0x1,0x5,0x2}, /* J */
        {0x5,0x5,0x6,0x5,0x5}, /* K */
        {0x4,0x4,0x4,0x4,0x7}, /* L */
        {0x5,0x7,0x5,0x5,0x5}, /* M */
        {0x7,0x5,0x5,0x5,0x5}, /* N */
        {0x7,0x5,0x5,0x5,0x7}, /* O */
        {0x7,0x5,0x7,0x4,0x4}, /* P */
        {0x7,0x5,0x5,0x6,0x3}, /* Q */
        {0x6,0x5,0x6,0x5,0x5}, /* R */
        {0x7,0x4,0x7,0x1,0x7}, /* S */
        {0x7,0x2,0x2,0x2,0x2}, /* T */
        {0x5,0x5,0x5,0x5,0x7}, /* U */
        {0x5,0x5,0x5,0x5,0x2}, /* V */
        {0x5,0x5,0x5,0x7,0x5}, /* W */
        {0x5,0x5,0x2,0x5,0x5}, /* X */
        {0x5,0x5,0x2,0x2,0x2}, /* Y */
        {0x7,0x1,0x2,0x4,0x7}, /* Z */
    };

    if (ch < 'A' || ch > 'Z') return;
    const unsigned char *rows = font3x5[ch - 'A'];

    float px = scale * 0.65f;
    float py = scale * 0.95f;

    for (int row = 0; row < 5; row++) {
        unsigned char bits = rows[4 - row];
        for (int col = 0; col < 3; col++) {
            if (bits & (1u << (2 - col))) {
                float lz = z + (col - 1) * px;
                float ly = y + (row - 2) * py;
                push_box(x, ly, lz, 0.004f, py * 0.85f, px * 0.85f, r, g, b);
            }
        }
    }
}

static void draw_viewmodel(void) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float aspect = (float)SCREEN_W / (float)SCREEN_H;
    float fov = DEG2RAD(60.0f);
    float top = tanf(fov * 0.5f) * 0.08f;
    float right = top * aspect;
    glFrustum(-right, right, -top, top, 0.08f, 10.0f);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    float bob_x = cosf(player.bob_phase * 0.5f) * 0.014f * player.move_spread;
    float bob_y = fabsf(sinf(player.bob_phase)) * 0.012f * player.move_spread;

    float base_x = player.zoomed ? 0.04f : 0.20f;
    float base_y = player.zoomed ? -0.145f : -0.21f;
    float base_z = -0.44f + player.recoil * 0.065f;

    glTranslatef(base_x + bob_x, base_y - bob_y + player.recoil * 0.024f, base_z);
    glRotatef(player.recoil * 14.0f, 1.0f, 0.0f, 0.0f);

    mesh_reset();

    /* Greb */
    push_box(0.0f, -0.055f, 0.085f, 0.048f, 0.11f, 0.062f, 0.18f, 0.19f, 0.22f);
    /* Ramme / underdel */
    push_box(0.0f, -0.005f, -0.02f, 0.054f, 0.032f, 0.24f, 0.24f, 0.26f, 0.29f);
    /* Slæde */
    push_box(0.0f, 0.024f, -0.025f, 0.058f, 0.038f, 0.26f, 0.34f, 0.36f, 0.40f);
    /* Løb */
    push_box(0.0f, 0.022f, -0.165f, 0.024f, 0.024f, 0.07f, 0.15f, 0.16f, 0.18f);
    /* Sigtemidler */
    push_box(-0.016f, 0.048f, 0.075f, 0.008f, 0.014f, 0.014f, 0.85f, 0.88f, 0.92f);
    push_box( 0.016f, 0.048f, 0.075f, 0.008f, 0.014f, 0.014f, 0.85f, 0.88f, 0.92f);
    push_box( 0.0f,   0.049f, -0.135f, 0.008f, 0.016f, 0.014f, 0.95f, 0.35f, 0.22f);

    /* "GEEFORCE" langs højre side af slæden */
    const char *label = "GEEFORCE";
    for (int i = 0; label[i] != '\0'; i++) {
        float lz = -0.115f + i * 0.024f;
        push_glyph_strip(0.031f, 0.025f, lz, 0.0046f, label[i], 0.86f, 0.90f, 0.95f);
    }

    /* Mundingsglimt */
    if (player.muzzle_flash > 0.0f) {
        push_box(0.0f, 0.024f, -0.235f, 0.075f, 0.075f, 0.045f, 1.0f, 0.82f, 0.28f);
        push_box(0.0f, 0.024f, -0.265f, 0.035f, 0.13f,  0.025f, 1.0f, 0.94f, 0.55f);
    }

    mesh_flush();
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

    if (player.zoomed) {
        push_rect_2d(0, 0, SCREEN_W, 12, 0.03f, 0.05f, 0.08f);
        push_rect_2d(0, SCREEN_H - 12, SCREEN_W, SCREEN_H, 0.03f, 0.05f, 0.08f);
        push_rect_2d(0, 0, 22, SCREEN_H, 0.03f, 0.05f, 0.08f);
        push_rect_2d(SCREEN_W - 22, 0, SCREEN_W, SCREEN_H, 0.03f, 0.05f, 0.08f);

        push_rect_2d(36, 26, 76, 29, 0.45f, 0.85f, 0.92f);
        push_rect_2d(36, 26, 39, 66, 0.45f, 0.85f, 0.92f);
        push_rect_2d(SCREEN_W - 76, 26, SCREEN_W - 36, 29, 0.45f, 0.85f, 0.92f);
        push_rect_2d(SCREEN_W - 39, 26, SCREEN_W - 36, 66, 0.45f, 0.85f, 0.92f);

        push_rect_2d(cx - 1.5f, cy - 1.5f, cx + 1.5f, cy + 1.5f, 1.0f, 0.30f, 0.22f);
    }

    float spread = player.zoomed ? 0.0f : player.move_spread * 7.0f;
    float gap = (player.zoomed ? 4.0f : 6.0f) + spread;
    float len = (player.zoomed ? 16.0f : 13.0f) + spread * 0.4f;
    push_rect_2d(cx - len, cy - 1.0f, cx - gap, cy + 1.0f, 0.95f, 0.96f, 0.98f);
    push_rect_2d(cx + gap,  cy - 1.0f, cx + len, cy + 1.0f, 0.95f, 0.96f, 0.98f);
    push_rect_2d(cx - 1.0f, cy - len, cx + 1.0f, cy - gap, 0.95f, 0.96f, 0.98f);
    push_rect_2d(cx - 1.0f, cy + gap,  cx + 1.0f, cy + len, 0.95f, 0.96f, 0.98f);

    if (player.hitmarker_timer > 0.0f) {
        float hm_gap = 5.0f;
        float hm_len = 12.0f;
        push_rect_2d(cx - hm_len, cy - hm_len, cx - hm_gap, cy - hm_gap, 1.0f, 0.28f, 0.22f);
        push_rect_2d(cx + hm_gap, cy - hm_len, cx + hm_len, cy - hm_gap, 1.0f, 0.28f, 0.22f);
        push_rect_2d(cx - hm_len, cy + hm_gap, cx - hm_gap, cy + hm_len, 1.0f, 0.28f, 0.22f);
        push_rect_2d(cx + hm_gap, cy + hm_gap, cx + hm_len, cy + hm_len, 1.0f, 0.28f, 0.22f);
    }

    float hp_max = (player.max_health > 0.0f) ? player.max_health : 100.0f;
    float hp_frac = player.health / hp_max;
    if (hp_frac < 0.0f) hp_frac = 0.0f;
    if (hp_frac > 1.0f) hp_frac = 1.0f;
    float hp_r = (hp_frac > 0.5f) ? 0.20f : ((hp_frac > 0.25f) ? 0.95f : 0.92f);
    float hp_g = (hp_frac > 0.5f) ? 0.86f : ((hp_frac > 0.25f) ? 0.72f : 0.24f);
    float hp_b = (hp_frac > 0.5f) ? 0.48f : 0.20f;
    push_rect_2d(20, 14, 190, 22, 0.08f, 0.11f, 0.14f);
    push_rect_2d(20, 14, 20 + hp_frac * 170.0f, 22, hp_r, hp_g, hp_b);

    float score_frac = (float)player.score / 800.0f;
    if (score_frac > 1.0f) score_frac = 1.0f;
    push_rect_2d(20, 26, 190, 32, 0.08f, 0.11f, 0.14f);
    push_rect_2d(20, 26, 20 + score_frac * 170.0f, 32, 0.30f, 0.88f, 0.62f);

    if (player.crouching) {
        push_rect_2d(20, 38, 56, 42, 0.92f, 0.72f, 0.24f);
    }
    if (player.action_flash > 0.0f || console_node.active) {
        push_rect_2d(62, 38, 108, 42, 0.22f, 0.85f, 0.95f);
    }
    if (player.zoomed) {
        push_rect_2d(114, 38, 154, 42, 0.55f, 0.78f, 1.0f);
    }

    for (int i = 0; i < NUM_TARGETS; i++) {
        float tx0 = 202.0f + i * 14.0f;
        if (targets[i].hit) {
            push_rect_2d(tx0, 14.0f, tx0 + 10.0f, 22.0f, 0.24f, 0.28f, 0.32f);
        } else {
            push_rect_2d(tx0, 14.0f, tx0 + 10.0f, 22.0f, 0.88f, 0.28f, 0.24f);
        }
    }

    float cdx = player.x - console_node.x;
    float cdz = player.z - console_node.z;
    float cdist = sqrtf(cdx * cdx + cdz * cdz);
    if (cdist <= console_node.radius) {
        push_rect_2d(SCREEN_W - 64, 14, SCREEN_W - 20, 22, 0.22f, 0.90f, 0.95f);
    }

    mesh_flush();
    glEnable(GL_DEPTH_TEST);
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    vglInitExtended(0, SCREEN_W, SCREEN_H, 0x200000, SCE_GXM_MULTISAMPLE_NONE);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(0.34f, 0.46f, 0.52f, 1.0f);

    init_world();

    SceCtrlData pad, prev_pad;
    memset(&prev_pad, 0, sizeof(prev_pad));
    float fire_cooldown = 0.0f;
    float current_fov = 68.0f;

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);

        const float dt = 1.0f / 60.0f;
        if (fire_cooldown > 0.0f) fire_cooldown -= dt;
        if (player.muzzle_flash > 0.0f) player.muzzle_flash -= dt;
        if (player.action_flash > 0.0f) player.action_flash -= dt;
        if (player.hitmarker_timer > 0.0f) player.hitmarker_timer -= dt;
        if (player.recoil > 0.0f) {
            player.recoil -= dt * 5.2f;
            if (player.recoil < 0.0f) player.recoil = 0.0f;
        }

        if ((pad.buttons & SCE_CTRL_START) && !(prev_pad.buttons & SCE_CTRL_START)) {
            init_world();
        }

        if ((pad.buttons & SCE_CTRL_TRIANGLE) && !(prev_pad.buttons & SCE_CTRL_TRIANGLE)) {
            player.crouching = !player.crouching;
        }

        if ((pad.buttons & SCE_CTRL_CIRCLE) && !(prev_pad.buttons & SCE_CTRL_CIRCLE)) {
            activate_nearby();
        }

        if ((pad.buttons & SCE_CTRL_CROSS) && !(prev_pad.buttons & SCE_CTRL_CROSS) && player.grounded) {
            player.vel_y = 8.2f;
            player.grounded = false;
            player.crouching = false;
        }

        player.zoomed = (pad.buttons & SCE_CTRL_LTRIGGER) != 0;
        float target_fov = player.zoomed ? 34.0f : 68.0f;
        current_fov += (target_fov - current_fov) * 0.25f;

        float lx = deadzone(pad.lx);
        float ly = deadzone(pad.ly);
        float rx = deadzone(pad.rx);
        float ry = deadzone(pad.ry);

        float look_scale = player.zoomed ? 0.55f : 1.0f;
        player.yaw   -= rx * 135.0f * look_scale * dt;
        player.pitch -= ry * 85.0f * look_scale * dt;
        if (player.pitch > 55.0f)  player.pitch = 55.0f;
        if (player.pitch < -55.0f) player.pitch = -55.0f;

        float yaw_r = DEG2RAD(player.yaw);
        float fwd_x = -sinf(yaw_r);
        float fwd_z = -cosf(yaw_r);
        float right_x = cosf(yaw_r);
        float right_z = -sinf(yaw_r);

        float move_speed = player.crouching ? 7.0f : 13.0f;
        float move_mag = sqrtf(lx * lx + ly * ly);
        if (move_mag > 1.0f) move_mag = 1.0f;
        float target_spread = player.grounded ? move_mag : (move_mag + 0.6f);
        player.move_spread += (target_spread - player.move_spread) * 0.20f;
        if (move_mag > 0.05f && player.grounded) {
            player.bob_phase += dt * (player.crouching ? 7.5f : 11.5f) * move_mag;
        }

        player.x += (fwd_x * (-ly) + right_x * lx) * move_speed * dt;
        player.z += (fwd_z * (-ly) + right_z * lx) * move_speed * dt;

        resolve_world_collisions();

        if (player.x < -46.0f) player.x = -46.0f;
        if (player.x >  46.0f) player.x =  46.0f;
        if (player.z < -56.0f) player.z = -56.0f;
        if (player.z >  46.0f) player.z =  46.0f;

        float target_eye = player.crouching ? 1.05f : 2.0f;
        player.eye_height += (target_eye - player.eye_height) * 0.22f;

        player.vel_y -= 22.0f * dt;
        player.y += player.vel_y * dt;
        if (player.y <= player.eye_height) {
            player.y = player.eye_height;
            player.vel_y = 0.0f;
            player.grounded = true;
        }

        if ((pad.buttons & SCE_CTRL_RTRIGGER) && fire_cooldown <= 0.0f) {
            fire_weapon();
            fire_cooldown = 0.22f;
        }

        update_moving_targets(dt);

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

        draw_ground();
        draw_trees();
        draw_console_node();
        draw_targets();
        draw_hud();
        draw_viewmodel();

        vglSwapBuffers(GL_FALSE);
        prev_pad = pad;
    }

    sceKernelExitProcess(0);
    return 0;
}
