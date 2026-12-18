#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define SCREEN_W 960
#define SCREEN_H 544
#define MAP_W 16
#define MAP_H 16
#define NUM_LEVELS 10
#define MAX_ENEMIES 6
#define PI_F 3.14159265f

typedef struct {
    float x, y, z;
    int hp;
    int alive;
    int hit_flash;
    float cooldown;
} Enemy;

typedef struct {
    int id;
    const char *name;
    float spawn_x, spawn_y, spawn_angle;
    float sky_r, sky_g, sky_b;
    float fog_r, fog_g, fog_b;
    float wall_r, wall_g, wall_b;
    int grid[MAP_H][MAP_W];
    Enemy enemies[MAX_ENEMIES];
    int enemy_count;
} Level;

static const int BASE_GRID[MAP_H][MAP_W] = {
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
    {1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,0,0,2,5,5,5,1,1,1,0,0,1},
    {1,0,0,1,0,0,1,0,0,0,1,0,0,0,0,1},
    {1,0,0,1,0,0,1,1,2,1,1,0,1,1,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,1,0,0,1},
    {1,1,1,0,1,1,1,0,1,1,1,0,1,0,1,1},
    {1,0,0,0,0,0,1,0,0,0,1,0,0,0,0,1},
    {1,0,1,1,1,0,1,0,1,0,1,1,1,1,0,1},
    {1,0,1,0,0,0,0,0,1,0,0,0,0,0,0,1},
    {1,0,1,0,1,1,1,0,1,1,1,0,1,1,0,1},
    {1,0,0,0,0,0,1,0,0,0,0,0,1,0,0,1},
    {1,0,1,1,1,0,1,1,2,1,1,0,1,0,1,1},
    {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,0,0,0,0,0,1,0,0,0,0,3,1},
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
};

static Level LEVELS[NUM_LEVELS] = {
    { 1, "DAM",        2.0f, 2.0f, 0.0f, 0.14f,0.22f,0.32f, 0.14f,0.22f,0.32f, 0.52f,0.58f,0.65f },
    { 2, "FACILITY",   2.0f, 2.0f, 0.0f, 0.10f,0.14f,0.18f, 0.10f,0.14f,0.18f, 0.45f,0.54f,0.62f },
    { 3, "RUNWAY",     2.0f, 2.0f, 0.0f, 0.18f,0.26f,0.38f, 0.18f,0.26f,0.38f, 0.68f,0.58f,0.46f },
    { 4, "SURFACE",    2.0f, 2.0f, 0.0f, 0.35f,0.45f,0.56f, 0.35f,0.45f,0.56f, 0.55f,0.68f,0.78f },
    { 5, "BUNKER",     2.0f, 2.0f, 0.0f, 0.08f,0.10f,0.12f, 0.08f,0.10f,0.12f, 0.42f,0.44f,0.48f },
    { 6, "SILO",       2.0f, 2.0f, 0.0f, 0.12f,0.16f,0.22f, 0.12f,0.16f,0.22f, 0.58f,0.48f,0.38f },
    { 7, "FRIGATE",    2.0f, 2.0f, 0.0f, 0.14f,0.24f,0.34f, 0.14f,0.24f,0.34f, 0.48f,0.60f,0.72f },
    { 8, "ARCHIVE",    2.0f, 2.0f, 0.0f, 0.16f,0.13f,0.10f, 0.16f,0.13f,0.10f, 0.66f,0.54f,0.42f },
    { 9, "STREETS",    2.0f, 2.0f, 0.0f, 0.20f,0.22f,0.28f, 0.20f,0.22f,0.28f, 0.56f,0.56f,0.62f },
    {10, "CRADLE",     2.0f, 2.0f, 0.0f, 0.18f,0.12f,0.22f, 0.18f,0.12f,0.22f, 0.68f,0.46f,0.60f }
};

static void init_levels(void) {
    for (int i = 0; i < NUM_LEVELS; i++) {
        memcpy(LEVELS[i].grid, BASE_GRID, sizeof(BASE_GRID));
        LEVELS[i].enemy_count = 4;
        Enemy e[4] = {
            { 5.5f, 2.0f, 0.0f, 60 + i * 5, 1, 0, 0.0f },
            { 8.5f, 2.5f, 0.0f, 60 + i * 5, 1, 0, 0.0f },
            { 5.5f, 7.5f, 0.0f, 70 + i * 5, 1, 0, 0.0f },
            { 12.5f,13.5f,0.0f, 80 + i * 5, 1, 0, 0.0f }
        };
        memcpy(LEVELS[i].enemies, e, sizeof(e));
    }
}

static void perspective_gl(float fov_deg, float aspect, float znear, float zfar) {
    float fh = tanf(fov_deg * PI_F / 360.0f) * znear;
    float fw = fh * aspect;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-fw, fw, -fh, fh, znear, zfar);
}

static void draw_box_3d(float x0, float y0, float z0, float x1, float y1, float z1, float r, float g, float b) {
    glBegin(GL_QUADS);
    /* Top */
    glColor3f(r * 1.15f, g * 1.15f, b * 1.15f);
    glVertex3f(x0, z1, y0); glVertex3f(x1, z1, y0); glVertex3f(x1, z1, y1); glVertex3f(x0, z1, y1);
    /* Front / Back */
    glColor3f(r, g, b);
    glVertex3f(x0, z0, y1); glVertex3f(x1, z0, y1); glVertex3f(x1, z1, y1); glVertex3f(x0, z1, y1);
    glVertex3f(x1, z0, y0); glVertex3f(x0, z0, y0); glVertex3f(x0, z1, y0); glVertex3f(x1, z1, y0);
    /* Left / Right (shaded) */
    glColor3f(r * 0.72f, g * 0.72f, b * 0.72f);
    glVertex3f(x0, z0, y0); glVertex3f(x0, z0, y1); glVertex3f(x0, z1, y1); glVertex3f(x0, z1, y0);
    glVertex3f(x1, z0, y1); glVertex3f(x1, z0, y0); glVertex3f(x1, z1, y0); glVertex3f(x1, z1, y1);
    glEnd();
}

static void draw_enemy_3d(const Enemy *e, float cam_x, float cam_y) {
    if (!e->alive) return;
    float dx = cam_x - e->x;
    float dy = cam_y - e->y;
    float len = hypotf(dx, dy);
    if (len < 0.001f) len = 0.001f;
    float nx = -dy / len * 0.28f;
    float ny = dx / len * 0.28f;

    float r = e->hit_flash ? 1.0f : 0.22f;
    float g = e->hit_flash ? 0.35f : 0.30f;
    float b = e->hit_flash ? 0.35f : 0.42f;

    glBegin(GL_QUADS);
    glColor3f(r, g, b);
    glVertex3f(e->x - nx, 0.0f, e->y - ny);
    glVertex3f(e->x + nx, 0.0f, e->y + ny);
    glVertex3f(e->x + nx, 1.35f, e->y + ny);
    glVertex3f(e->x - nx, 1.35f, e->y - ny);

    glColor3f(e->hit_flash ? 1.0f : 0.85f, e->hit_flash ? 0.5f : 0.68f, e->hit_flash ? 0.5f : 0.55f);
    glVertex3f(e->x - nx * 0.55f, 1.35f, e->y - ny * 0.55f);
    glVertex3f(e->x + nx * 0.55f, 1.35f, e->y + ny * 0.55f);
    glVertex3f(e->x + nx * 0.55f, 1.78f, e->y + ny * 0.55f);
    glVertex3f(e->x - nx * 0.55f, 1.78f, e->y - ny * 0.55f);
    glEnd();
}

static void draw_rect_2d(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

static int is_solid(const Level *lvl, float x, float y) {
    int mx = (int)x, my = (int)y;
    if (mx < 0 || mx >= MAP_W || my < 0 || my >= MAP_H) return 1;
    int t = lvl->grid[my][mx];
    return (t == 1 || t == 2);
}

static void fire_hitscan(Level *lvl, float px, float py, float angle, int weapon, int *hit_marker) {
    float max_d = (weapon == 2) ? 14.0f : 11.0f;
    for (float d = 0.25f; d < max_d; d += 0.12f) {
        float rx = px + cosf(angle) * d;
        float ry = py + sinf(angle) * d;
        if (is_solid(lvl, rx, ry)) break;
        for (int i = 0; i < lvl->enemy_count; i++) {
            Enemy *e = &lvl->enemies[i];
            if (!e->alive) continue;
            if (hypotf(e->x - rx, e->y - ry) < 0.42f) {
                e->hp -= (weapon == 2) ? 24 : 38;
                e->hit_flash = 5;
                *hit_marker = 6;
                if (e->hp <= 0) { e->hp = 0; e->alive = 0; }
                return;
            }
        }
    }
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;

    vglInitExtended(0, SCREEN_W, SCREEN_H, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLING_NONE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    init_levels();

    int cur_lvl = 0;
    Level lvl = LEVELS[cur_lvl];
    float px = lvl.spawn_x, py = lvl.spawn_y, yaw = lvl.spawn_angle, pitch = 0.0f;
    float jump_y = 0.0f, jump_vel = 0.0f, crouch_y = 0.0f;
    int crouching = 0, hp = 100, weapon = 1, ammo = 12;
    int shoot_timer = 0, hit_marker = 0;
    float fire_cd = 0.0f;
    uint32_t prev_btn = 0;

    while (1) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t pressed = pad.buttons & ~prev_btn;
        prev_btn = pad.buttons;

        /* D-pad skifter bane under test */
        if (pressed & SCE_CTRL_RIGHT) {
            LEVELS[cur_lvl] = lvl;
            cur_lvl = (cur_lvl + 1) % NUM_LEVELS;
            lvl = LEVELS[cur_lvl];
            px = lvl.spawn_x; py = lvl.spawn_y; yaw = lvl.spawn_angle; pitch = 0.0f; hp = 100;
        }
        if (pressed & SCE_CTRL_LEFT) {
            LEVELS[cur_lvl] = lvl;
            cur_lvl = (cur_lvl - 1 + NUM_LEVELS) % NUM_LEVELS;
            lvl = LEVELS[cur_lvl];
            px = lvl.spawn_x; py = lvl.spawn_y; yaw = lvl.spawn_angle; pitch = 0.0f; hp = 100;
        }

        /* Square: PP7 / KF7 */
        if (pressed & SCE_CTRL_SQUARE) {
            weapon = (weapon == 1) ? 2 : 1;
            ammo = (weapon == 1) ? 12 : 30;
        }

        /* Hop & duk */
        if ((pressed & SCE_CTRL_CROSS) && jump_y == 0.0f) { crouching = 0; jump_vel = 0.14f; }
        if (pressed & SCE_CTRL_CIRCLE) crouching = !crouching;
        if (jump_y > 0.0f || jump_vel > 0.0f) {
            jump_y += jump_vel; jump_vel -= 0.009f;
            if (jump_y <= 0.0f) { jump_y = 0.0f; jump_vel = 0.0f; }
        }
        float target_crouch = crouching ? -0.35f : 0.0f;
        crouch_y += (target_crouch - crouch_y) * 0.25f;

        /* L = zoom, R = skyd */
        int zooming = (pad.buttons & SCE_CTRL_LTRIGGER) ? 1 : 0;
        float fov = zooming ? 26.0f : 65.0f;

        if (fire_cd > 0.0f) fire_cd -= 0.1f;
        int want_fire = (weapon == 2) ? ((pad.buttons & SCE_CTRL_RTRIGGER) != 0) : ((pressed & SCE_CTRL_RTRIGGER) != 0);
        if (want_fire && fire_cd <= 0.0f && ammo > 0) {
            ammo--;
            shoot_timer = 4;
            fire_cd = (weapon == 2) ? 0.22f : 0.45f;
            fire_hitscan(&lvl, px, py, yaw, weapon, &hit_marker);
        }
        if (shoot_timer > 0) shoot_timer--;
        if (hit_marker > 0) hit_marker--;

        /* Trekant: åbn dør (2) eller gå til næste bane ved udgang (3) */
        if (pressed & SCE_CTRL_TRIANGLE) {
            int tx = (int)(px + cosf(yaw) * 1.15f);
            int ty = (int)(py + sinf(yaw) * 1.15f);
            if (tx >= 0 && tx < MAP_W && ty >= 0 && ty < MAP_H) {
                if (lvl.grid[ty][tx] == 2) lvl.grid[ty][tx] = 0;
                else if (lvl.grid[ty][tx] == 3) {
                    LEVELS[cur_lvl] = lvl;
                    cur_lvl = (cur_lvl + 1) % NUM_LEVELS;
                    lvl = LEVELS[cur_lvl];
                    px = lvl.spawn_x; py = lvl.spawn_y; yaw = lvl.spawn_angle; pitch = 0.0f; hp = 100;
                }
            }
        }

        /* Analoge pinde */
        float lx = (pad.lx - 128) / 128.0f;
        float ly = (pad.ly - 128) / 128.0f;
        float rx = (pad.rx - 128) / 128.0f;
        float ry = (pad.ry - 128) / 128.0f;
        if (fabsf(lx) < 0.15f) lx = 0.0f;
        if (fabsf(ly) < 0.15f) ly = 0.0f;
        if (fabsf(rx) < 0.15f) rx = 0.0f;
        if (fabsf(ry) < 0.15f) ry = 0.0f;

        float sens = zooming ? 0.45f : 1.0f;
        yaw += rx * 0.055f * sens;
        pitch -= ry * 0.045f * sens;
        if (pitch > 1.1f) pitch = 1.1f;
        if (pitch < -1.1f) pitch = -1.1f;

        float fwd = -ly, strafe = lx;
        float spd = crouching ? 0.032f : 0.062f;
        float dx = (cosf(yaw) * fwd - sinf(yaw) * strafe) * spd;
        float dy = (sinf(yaw) * fwd + cosf(yaw) * strafe) * spd;
        if (!is_solid(&lvl, px + dx, py)) px += dx;
        if (!is_solid(&lvl, px, py + dy)) py += dy;

        /* Fjende-AI */
        for (int i = 0; i < lvl.enemy_count; i++) {
            Enemy *e = &lvl.enemies[i];
            if (!e->alive) continue;
            if (e->hit_flash > 0) e->hit_flash--;
            if (e->cooldown > 0.0f) e->cooldown -= 0.02f;
            if (hypotf(px - e->x, py - e->y) < 7.5f && e->cooldown <= 0.0f) {
                hp -= 3; if (hp < 0) hp = 0;
                e->cooldown = 1.5f;
            }
        }

        /* 3D-pass */
        glClearColor(lvl.sky_r, lvl.sky_g, lvl.sky_b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        perspective_gl(fov, (float)SCREEN_W / (float)SCREEN_H, 0.05f, 80.0f);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        float eye_y = 1.15f + jump_y + crouch_y;
        float look_x = px + cosf(yaw) * cosf(pitch);
        float look_y = eye_y + sinf(pitch);
        float look_z = py + sinf(yaw) * cosf(pitch);

        float fx = look_x - px, fy = look_y - eye_y, fz = look_z - py;
        float fl = sqrtf(fx*fx + fy*fy + fz*fz); fx/=fl; fy/=fl; fz/=fl;
        float ux = 0.0f, uy = 1.0f, uz = 0.0f;
        float sx = fy*uz - fz*uy, sy = fz*ux - fx*uz, sz = fx*uy - fy*ux;
        float sl = sqrtf(sx*sx + sy*sy + sz*sz); sx/=sl; sy/=sl; sz/=sl;
        ux = sy*fz - sz*fy; uy = sz*fx - sx*fz; uz = sx*fy - sy*fx;
        float m[16] = {
            sx, ux, -fx, 0.0f,
            sy, uy, -fy, 0.0f,
            sz, uz, -fz, 0.0f,
            0.0f, 0.0f, 0.0f, 1.0f
        };
        glMultMatrixf(m);
        glTranslatef(-px, -eye_y, -py);

        /* Gulv */
        glBegin(GL_QUADS);
        glColor3f(lvl.wall_r * 0.45f, lvl.wall_g * 0.45f, lvl.wall_b * 0.45f);
        glVertex3f(0.0f, 0.0f, 0.0f);
        glVertex3f(MAP_W, 0.0f, 0.0f);
        glVertex3f(MAP_W, 0.0f, MAP_H);
        glVertex3f(0.0f, 0.0f, MAP_H);
        glEnd();

        /* Geometri: vægge, døre (2), udgang (3), bro (5) */
        for (int y = 0; y < MAP_H; y++) {
            for (int x = 0; x < MAP_W; x++) {
                int t = lvl.grid[y][x];
                if (t == 1) draw_box_3d((float)x, (float)y, 0.0f, x + 1.0f, y + 1.0f, 2.8f, lvl.wall_r, lvl.wall_g, lvl.wall_b);
                else if (t == 2) draw_box_3d((float)x, (float)y, 0.0f, x + 1.0f, y + 1.0f, 2.4f, 0.85f, 0.65f, 0.18f);
                else if (t == 3) draw_box_3d((float)x + 0.15f, (float)y + 0.15f, 0.0f, x + 0.85f, y + 0.85f, 2.2f, 0.22f, 0.92f, 0.45f);
                else if (t == 5) draw_box_3d((float)x, (float)y, 0.75f, x + 1.0f, y + 1.0f, 0.95f, 0.78f, 0.62f, 0.36f);
            }
        }

        for (int i = 0; i < lvl.enemy_count; i++) {
            draw_enemy_3d(&lvl.enemies[i], px, py);
        }

        /* 2D HUD-pass */
        glDisable(GL_DEPTH_TEST);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        /* Minimap */
        int sc = 5, ox = 14, oy = 14;
        draw_rect_2d(ox - 2, oy - 2, MAP_W * sc + 4, MAP_H * sc + 4, 0.05f, 0.07f, 0.10f, 0.8f);
        for (int y = 0; y < MAP_H; y++) {
            for (int x = 0; x < MAP_W; x++) {
                int t = lvl.grid[y][x];
                if (t == 1) draw_rect_2d(ox + x * sc, oy + y * sc, sc - 1, sc - 1, 0.45f, 0.50f, 0.56f, 1.0f);
                else if (t == 2) draw_rect_2d(ox + x * sc, oy + y * sc, sc - 1, sc - 1, 0.85f, 0.65f, 0.18f, 1.0f);
                else if (t == 3) draw_rect_2d(ox + x * sc, oy + y * sc, sc - 1, sc - 1, 0.25f, 0.95f, 0.48f, 1.0f);
                else if (t == 5) draw_rect_2d(ox + x * sc, oy + y * sc, sc - 1, sc - 1, 0.78f, 0.62f, 0.36f, 1.0f);
            }
        }
        draw_rect_2d(ox + px * sc - 2, oy + py * sc - 2, 5, 5, 0.25f, 0.95f, 0.60f, 1.0f);

        /* Våben eller kikkert */
        if (!zooming) {
            float gx = SCREEN_W * 0.5f + 120.0f;
            float gy = SCREEN_H - 170.0f + (shoot_timer ? -18.0f : 0.0f);
            draw_rect_2d(gx + 16, gy + 20, 34, 105, 0.18f, 0.21f, 0.25f, 1.0f);
            draw_rect_2d(gx + 22, gy - 32, 22, 55, weapon == 1 ? 0.10f : 0.35f, 0.12f, 0.24f, 1.0f);
            if (shoot_timer) draw_rect_2d(gx + 8, gy - 95, 50, 36, 1.0f, 0.85f, 0.25f, 0.95f);
        } else {
            float cx = SCREEN_W * 0.5f, cy = (SCREEN_H - 44) * 0.5f;
            draw_rect_2d(0, 0, SCREEN_W, 34, 0.02f, 0.03f, 0.04f, 0.95f);
            draw_rect_2d(0, SCREEN_H - 78, SCREEN_W, 34, 0.02f, 0.03f, 0.04f, 0.95f);
            draw_rect_2d(0, 0, 180, SCREEN_H, 0.02f, 0.03f, 0.04f, 0.95f);
            draw_rect_2d(SCREEN_W - 180, 0, 180, SCREEN_H, 0.02f, 0.03f, 0.04f, 0.95f);
            draw_rect_2d(cx - 150, cy - 1, 300, 2, 0.25f, 0.95f, 0.60f, 0.9f);
            draw_rect_2d(cx - 1, cy - 150, 2, 300, 0.25f, 0.95f, 0.60f, 0.9f);
        }

        /* Sigtekorn */
        float cx = SCREEN_W * 0.5f, cy = (SCREEN_H - 44) * 0.5f;
        float cr = hit_marker ? 1.0f : 0.25f, cg = hit_marker ? 0.25f : 0.95f, cb = hit_marker ? 0.25f : 0.60f;
        draw_rect_2d(cx - 10, cy - 1, 8, 2, cr, cg, cb, 1.0f);
        draw_rect_2d(cx + 3, cy - 1, 8, 2, cr, cg, cb, 1.0f);
        draw_rect_2d(cx - 1, cy - 10, 2, 8, cr, cg, cb, 1.0f);
        draw_rect_2d(cx - 1, cy + 3, 2, 8, cr, cg, cb, 1.0f);

        /* Bund-HUD */
        float bar_y = SCREEN_H - 44.0f;
        draw_rect_2d(0, bar_y, SCREEN_W, 44, 0.04f, 0.06f, 0.08f, 0.95f);
        draw_rect_2d(18, bar_y + 12, 180, 20, 0.14f, 0.17f, 0.20f, 1.0f);
        draw_rect_2d(18, bar_y + 12, (hp * 180.0f) / 100.0f, 20, 0.16f, 0.78f, 0.42f, 1.0f);
        draw_rect_2d(SCREEN_W * 0.5f - 60, bar_y + 14, 120, 16, weapon == 1 ? 0.22f : 0.88f, 0.70f, 0.25f, 1.0f);
        int max_a = (weapon == 1) ? 12 : 30;
        draw_rect_2d(SCREEN_W - 198, bar_y + 12, 180, 20, 0.14f, 0.17f, 0.20f, 1.0f);
        draw_rect_2d(SCREEN_W - 198, bar_y + 12, (ammo * 180.0f) / max_a, 20, 0.95f, 0.72f, 0.28f, 1.0f);

        glEnable(GL_DEPTH_TEST);
        vglSwapBuffers(GL_FALSE);
    }

    return 0;
}
