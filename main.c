#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define SCREEN_W 960
#define SCREEN_H 544
#define SCREEN_PITCH 1024
#define HUD_H 44
#define VIEW_H (SCREEN_H - HUD_H)
#define MAP_W 16
#define MAP_H 16
#define TEX_SIZE 64
#define NUM_TEX 4
#define MAX_ENEMIES 8

typedef struct {
    float x;
    float y;
    int hp;
    int alive;
    int hit_flash;
    float cooldown;
} Enemy;

typedef struct {
    int id;
    const char *name;
    float spawn_x;
    float spawn_y;
    float spawn_angle;
    uint32_t ceil_top;
    uint32_t ceil_bot;
    uint32_t floor_top;
    uint32_t floor_bot;
    uint32_t wall_tint;
    int grid[MAP_H][MAP_W];
    Enemy enemies[MAX_ENEMIES];
    int enemy_count;
} Level;

static Level DAM_LEVEL = {
    .id = 1,
    .name = "DAM",
    .spawn_x = 2.0f,
    .spawn_y = 2.0f,
    .spawn_angle = 0.0f,
    .ceil_top = 0xFF101924,
    .ceil_bot = 0xFF28384A,
    .floor_top = 0xFF2C3238,
    .floor_bot = 0xFF15191D,
    .wall_tint = 0xFFC5D0DC,
    .grid = {
        {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        {1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,1},
        {1,0,0,0,0,0,2,0,0,0,1,1,1,0,0,1},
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
    },
    .enemy_count = 6,
    .enemies = {
        { .x = 5.2f,  .y = 2.0f,  .hp = 60, .alive = 1, .hit_flash = 0, .cooldown = 0.0f },
        { .x = 8.5f,  .y = 2.5f,  .hp = 60, .alive = 1, .hit_flash = 0, .cooldown = 0.0f },
        { .x = 13.5f, .y = 3.5f,  .hp = 80, .alive = 1, .hit_flash = 0, .cooldown = 0.0f },
        { .x = 5.5f,  .y = 7.5f,  .hp = 60, .alive = 1, .hit_flash = 0, .cooldown = 0.0f },
        { .x = 9.5f,  .y = 9.5f,  .hp = 80, .alive = 1, .hit_flash = 0, .cooldown = 0.0f },
        { .x = 12.5f, .y = 13.5f, .hp = 100,.alive = 1, .hit_flash = 0, .cooldown = 0.0f }
    }
};

static uint32_t TEX[NUM_TEX][TEX_SIZE * TEX_SIZE];
static float ZBUF[SCREEN_W];

static uint32_t lerp_color(uint32_t c0, uint32_t c1, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    uint32_t r0 = (c0 >> 16) & 0xFF, g0 = (c0 >> 8) & 0xFF, b0 = c0 & 0xFF;
    uint32_t r1 = (c1 >> 16) & 0xFF, g1 = (c1 >> 8) & 0xFF, b1 = c1 & 0xFF;
    uint32_t r = r0 + (uint32_t)((r1 - r0) * t);
    uint32_t g = g0 + (uint32_t)((g1 - g0) * t);
    uint32_t b = b0 + (uint32_t)((b1 - b0) * t);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static uint32_t shade_color(uint32_t base, uint32_t tint, float shade) {
    if (shade < 0.14f) shade = 0.14f;
    uint32_t r = ((((base >> 16) & 0xFF) * ((tint >> 16) & 0xFF)) / 255);
    uint32_t g = ((((base >> 8) & 0xFF) * ((tint >> 8) & 0xFF)) / 255);
    uint32_t b = (((base & 0xFF) * (tint & 0xFF)) / 255);
    r = (uint32_t)(r * shade); if (r > 255) r = 255;
    g = (uint32_t)(g * shade); if (g > 255) g = 255;
    b = (uint32_t)(b * shade); if (b > 255) b = 255;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void build_textures(void) {
    for (int y = 0; y < TEX_SIZE; y++) {
        for (int x = 0; x < TEX_SIZE; x++) {
            /* 0: Dam concrete blocks */
            int block_h = (y % 16 == 0);
            int block_v = ((y / 16) % 2 == 0) ? (x % 32 == 0) : ((x + 16) % 32 == 0);
            int noise = ((x * 7 + y * 13) % 11) == 0;
            TEX[0][y * TEX_SIZE + x] = (block_h || block_v) ? 0xFF424A52 : (noise ? 0xFFC2CAD2 : 0xFF9AA4AE);

            /* 1: Security door */
            int frame = (x < 5 || x >= TEX_SIZE - 5 || y < 5 || y >= TEX_SIZE - 5);
            int stripe = (y >= 26 && y <= 38 && x >= 12 && x <= 52);
            TEX[1][y * TEX_SIZE + x] = stripe ? 0xFFD9A726 : (frame ? 0xFF2B343D : 0xFF5D7F9C);

            /* 2: Extraction / heli-pad beacon */
            int box = (x >= 16 && x < 48 && y >= 14 && y < 50);
            int diag = ((x + y) / 8) % 2;
            TEX[2][y * TEX_SIZE + x] = box ? 0xFF48F07A : (diag ? 0xFF1D6E38 : 0xFF114222);

            /* 3: Guard sprite (torso + helmet + visor) */
            uint32_t sp = 0;
            if (x >= 22 && x <= 41 && y >= 6 && y <= 18) sp = 0xFF3A4958; /* Helmet */
            if (x >= 25 && x <= 38 && y >= 12 && y <= 16) sp = 0xFFD9B89C; /* Face */
            if (x >= 18 && x <= 45 && y >= 19 && y <= 44) sp = 0xFF2E3A46; /* Uniform */
            if (x >= 28 && x <= 35 && y >= 21 && y <= 42) sp = 0xFF8C2D2D; /* Tie / badge */
            if (x >= 20 && x <= 29 && y >= 45 && y <= 62) sp = 0xFF1E252C; /* Left leg */
            if (x >= 34 && x <= 43 && y >= 45 && y <= 62) sp = 0xFF1E252C; /* Right leg */
            TEX[3][y * TEX_SIZE + x] = sp;
        }
    }
}

static void draw_rect(uint32_t *fb, int x0, int y0, int w, int h, uint32_t col) {
    for (int y = y0; y < y0 + h; y++) {
        if (y < 0 || y >= SCREEN_H) continue;
        uint32_t *row = &fb[y * SCREEN_PITCH];
        for (int x = x0; x < x0 + w; x++) {
            if (x < 0 || x >= SCREEN_W) continue;
            row[x] = col;
        }
    }
}

static int is_solid(const Level *lvl, float x, float y) {
    int mx = (int)x, my = (int)y;
    if (mx < 0 || mx >= MAP_W || my < 0 || my >= MAP_H) return 1;
    int t = lvl->grid[my][mx];
    return (t == 1 || t == 2);
}

static void draw_backdrop(uint32_t *fb, const Level *lvl, int horizon) {
    for (int y = 0; y < VIEW_H; y++) {
        uint32_t *row = &fb[y * SCREEN_PITCH];
        uint32_t col;
        if (y < horizon) {
            float t = (horizon > 0) ? (float)y / (float)horizon : 1.0f;
            col = lerp_color(lvl->ceil_top, lvl->ceil_bot, t);
        } else {
            int denom = VIEW_H - horizon;
            float t = (denom > 0) ? (float)(y - horizon) / (float)denom : 1.0f;
            col = lerp_color(lvl->floor_top, lvl->floor_bot, t);
        }
        for (int x = 0; x < SCREEN_W; x++) {
            row[x] = col;
        }
    }
}

static void fire_hitscan(Level *lvl, float px, float py, float angle, int weapon, int *hit_marker) {
    float max_range = (weapon == 2) ? 14.0f : 11.0f;
    float step = 0.12f;
    float dx = cosf(angle) * step;
    float dy = sinf(angle) * step;

    for (float dist = 0.2f; dist < max_range; dist += step) {
        float rx = px + cosf(angle) * dist;
        float ry = py + sinf(angle) * dist;
        if (is_solid(lvl, rx, ry)) break;

        for (int i = 0; i < lvl->enemy_count; i++) {
            Enemy *e = &lvl->enemies[i];
            if (!e->alive) continue;
            float ex = e->x - rx;
            float ey = e->y - ry;
            if (ex * ex + ey * ey < 0.28f) {
                int dmg = (weapon == 2) ? 24 : 38;
                e->hp -= dmg;
                e->hit_flash = 4;
                *hit_marker = 5;
                if (e->hp <= 0) {
                    e->hp = 0;
                    e->alive = 0;
                }
                return;
            }
        }
    }
}

static void render_enemies(uint32_t *fb, const Level *lvl, float px, float py, float angle, float fov_rad, int horizon, float height_z) {
    float half_fov = fov_rad * 0.5f;
    for (int i = 0; i < lvl->enemy_count; i++) {
        const Enemy *e = &lvl->enemies[i];
        if (!e->alive) continue;

        float dx = e->x - px;
        float dy = e->y - py;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist < 0.35f || dist > 18.0f) continue;

        float ang = atan2f(dy, dx) - angle;
        while (ang > 3.14159265f) ang -= 6.2831853f;
        while (ang < -3.14159265f) ang += 6.2831853f;

        if (fabsf(ang) > half_fov + 0.25f) continue;

        int screen_x = (int)((0.5f + ang / fov_rad) * SCREEN_W);
        int spr_h = (int)(VIEW_H / dist);
        if (spr_h > VIEW_H * 2) spr_h = VIEW_H * 2;
        int spr_w = spr_h / 2;
        if (spr_w < 8) spr_w = 8;

        int top_y = horizon - spr_h / 2 + (int)(height_z / dist);
        int left_x = screen_x - spr_w / 2;

        float shade = 1.0f / (1.0f + dist * 0.08f);
        for (int sx = 0; sx < spr_w; sx++) {
            int x = left_x + sx;
            if (x < 0 || x >= SCREEN_W) continue;
            if (dist >= ZBUF[x]) continue;

            int tx = (sx * TEX_SIZE) / spr_w;
            for (int sy = 0; sy < spr_h; sy++) {
                int y = top_y + sy;
                if (y < 0 || y >= VIEW_H) continue;
                int ty = (sy * TEX_SIZE) / spr_h;
                uint32_t c = TEX[3][ty * TEX_SIZE + tx];
                if ((c & 0xFF000000u) == 0) continue;
                uint32_t tint = e->hit_flash ? 0xFFFF6666 : 0xFFFFFFFF;
                fb[y * SCREEN_PITCH + x] = shade_color(c, tint, shade);
            }
        }
    }
}

static void render_hud(uint32_t *fb, const Level *lvl, float px, float py, float angle, int hp, int ammo, int weapon, int zoomed, int shoot_flash, int hit_marker) {
    /* Minimap top-left */
    int scale = 5, ox = 14, oy = 14;
    draw_rect(fb, ox - 2, oy - 2, MAP_W * scale + 4, MAP_H * scale + 4, 0xCC0A0E14);
    for (int y = 0; y < MAP_H; y++) {
        for (int x = 0; x < MAP_W; x++) {
            int t = lvl->grid[y][x];
            uint32_t c = 0xFF1B2129;
            if (t == 1) c = 0xFF697482;
            else if (t == 2) c = 0xFFD9A726;
            else if (t == 3) c = 0xFF48F07A;
            draw_rect(fb, ox + x * scale, oy + y * scale, scale - 1, scale - 1, c);
        }
    }
    for (int i = 0; i < lvl->enemy_count; i++) {
        if (!lvl->enemies[i].alive) continue;
        draw_rect(fb, ox + (int)(lvl->enemies[i].x * scale) - 1, oy + (int)(lvl->enemies[i].y * scale) - 1, 3, 3, 0xFFFF4444);
    }
    int ppx = ox + (int)(px * scale), ppy = oy + (int)(py * scale);
    draw_rect(fb, ppx - 2, ppy - 2, 5, 5, 0xFF42F59B);
    draw_rect(fb, ppx + (int)(cosf(angle) * 6) - 1, ppy + (int)(sinf(angle) * 6) - 1, 3, 3, 0xFFFFFF66);

    /* Weapon viewmodel or scope */
    if (!zoomed) {
        int gx = SCREEN_W / 2 + 115;
        int gy = VIEW_H - 125 + (shoot_flash ? -18 : 0);
        if (weapon == 1) {
            /* PP7 Pistol */
            draw_rect(fb, gx + 20, gy + 15, 28, 100, 0xFF282E36);
            draw_rect(fb, gx + 24, gy - 32, 20, 50, 0xFF171A1F);
        } else {
            /* KF7 Soviet Rifle */
            draw_rect(fb, gx + 10, gy + 5, 48, 115, 0xFF4B3724);
            draw_rect(fb, gx + 20, gy - 45, 26, 65, 0xFF1D2228);
            draw_rect(fb, gx + 28, gy - 82, 10, 40, 0xFF111418);
        }
        if (shoot_flash) {
            draw_rect(fb, gx + 10, gy - 115, 48, 34, 0xFFFFD64D);
        }
    } else {
        int cx = SCREEN_W / 2, cy = VIEW_H / 2;
        draw_rect(fb, 0, 0, SCREEN_W, 34, 0xFF06090D);
        draw_rect(fb, 0, VIEW_H - 34, SCREEN_W, 34, 0xFF06090D);
        draw_rect(fb, 0, 0, 180, VIEW_H, 0xFF06090D);
        draw_rect(fb, SCREEN_W - 180, 0, 180, VIEW_H, 0xFF06090D);
        draw_rect(fb, cx - 150, cy - 1, 300, 2, 0xFF42F59B);
        draw_rect(fb, cx - 1, cy - 150, 2, 300, 0xFF42F59B);
    }

    /* Crosshair & hitmarker */
    int cx = SCREEN_W / 2, cy = VIEW_H / 2;
    uint32_t ch = hit_marker ? 0xFFFF3B3B : (shoot_flash ? 0xFFFFE066 : 0xFF42F59B);
    draw_rect(fb, cx - 10, cy - 1, 8, 2, ch);
    draw_rect(fb, cx + 3, cy - 1, 8, 2, ch);
    draw_rect(fb, cx - 1, cy - 10, 2, 8, ch);
    draw_rect(fb, cx - 1, cy + 3, 2, 8, ch);
    if (hit_marker) {
        draw_rect(fb, cx - 6, cy - 6, 4, 4, 0xFFFF3B3B);
        draw_rect(fb, cx + 3, cy - 6, 4, 4, 0xFFFF3B3B);
        draw_rect(fb, cx - 6, cy + 3, 4, 4, 0xFFFF3B3B);
        draw_rect(fb, cx + 3, cy + 3, 4, 4, 0xFFFF3B3B);
    }

    /* GoldenEye bottom HUD */
    draw_rect(fb, 0, VIEW_H, SCREEN_W, HUD_H, 0xFF0A0E14);
    draw_rect(fb, 0, VIEW_H, SCREEN_W, 2, 0xFF2B4C65);

    /* HP */
    draw_rect(fb, 18, VIEW_H + 12, 180, 20, 0xFF202730);
    draw_rect(fb, 18, VIEW_H + 12, (hp * 180) / 100, 20, 0xFF29C468);

    /* Weapon indicator (1 = PP7, 2 = KF7) */
    draw_rect(fb, SCREEN_W / 2 - 60, VIEW_H + 14, 120, 16, weapon == 1 ? 0xFF38B6FF : 0xFFE07A38);

    /* Ammo */
    int max_ammo = (weapon == 1) ? 12 : 30;
    draw_rect(fb, SCREEN_W - 198, VIEW_H + 12, 180, 20, 0xFF202730);
    draw_rect(fb, SCREEN_W - 198, VIEW_H + 12, (ammo * 180) / max_ammo, 20, 0xFFF2B84B);
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;

    size_t fb_size = (SCREEN_PITCH * SCREEN_H * sizeof(uint32_t) + 0xFFFFF) & ~0xFFFFF;
    SceUID mem0 = sceKernelAllocMemBlock("AgentVitaFB0", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, fb_size, NULL);
    SceUID mem1 = sceKernelAllocMemBlock("AgentVitaFB1", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, fb_size, NULL);
    void *ptr0 = NULL, *ptr1 = NULL;
    if (mem0 >= 0) sceKernelGetMemBlockBase(mem0, &ptr0);
    if (mem1 >= 0) sceKernelGetMemBlockBase(mem1, &ptr1);
    uint32_t *fb[2] = { (uint32_t *)ptr0, (uint32_t *)ptr1 };
    int buf_idx = 0;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    build_textures();

    Level cur = DAM_LEVEL;
    float px = cur.spawn_x, py = cur.spawn_y, angle = cur.spawn_angle, pitch = 0.0f;
    float jump_z = 0.0f, jump_vel = 0.0f, crouch_off = 0.0f;
    int crouching = 0, hp = 100, weapon = 1, ammo = 12;
    int shoot_timer = 0, hit_marker = 0;
    float fire_cooldown = 0.0f;
    uint32_t prev_buttons = 0;

    while (1) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t pressed = pad.buttons & ~prev_buttons;
        prev_buttons = pad.buttons;

        /* Square: switch weapon (PP7 / KF7) */
        if (pressed & SCE_CTRL_SQUARE) {
            weapon = (weapon == 1) ? 2 : 1;
            ammo = (weapon == 1) ? 12 : 30;
        }

        /* Jump & crouch */
        if ((pressed & SCE_CTRL_CROSS) && jump_z == 0.0f) { crouching = 0; jump_vel = 18.0f; }
        if (pressed & SCE_CTRL_CIRCLE) crouching = !crouching;
        if (jump_z > 0.0f || jump_vel > 0.0f) {
            jump_z += jump_vel; jump_vel -= 1.4f;
            if (jump_z <= 0.0f) { jump_z = 0.0f; jump_vel = 0.0f; }
        }
        float target_crouch = crouching ? -32.0f : 0.0f;
        crouch_off += (target_crouch - crouch_off) * 0.25f;

        /* L = zoom, R = shoot */
        int zooming = (pad.buttons & SCE_CTRL_LTRIGGER) ? 1 : 0;
        float fov_rad = zooming ? 0.36f : 1.0471975f;

        if (fire_cooldown > 0.0f) fire_cooldown -= 0.1f;
        int want_fire = (weapon == 2) ? ((pad.buttons & SCE_CTRL_RTRIGGER) != 0) : ((pressed & SCE_CTRL_RTRIGGER) != 0);
        if (want_fire && fire_cooldown <= 0.0f && ammo > 0) {
            ammo--;
            shoot_timer = 4;
            fire_cooldown = (weapon == 2) ? 0.22f : 0.45f;
            fire_hitscan(&cur, px, py, angle, weapon, &hit_marker);
        }
        if (shoot_timer > 0) shoot_timer--;
        if (hit_marker > 0) hit_marker--;

        /* Triangle: open door (2) or restart mission at exit (3) */
        if (pressed & SCE_CTRL_TRIANGLE) {
            int tx = (int)(px + cosf(angle) * 1.1f);
            int ty = (int)(py + sinf(angle) * 1.1f);
            if (tx >= 0 && tx < MAP_W && ty >= 0 && ty < MAP_H) {
                if (cur.grid[ty][tx] == 2) cur.grid[ty][tx] = 0;
                else if (cur.grid[ty][tx] == 3) {
                    cur = DAM_LEVEL;
                    px = cur.spawn_x; py = cur.spawn_y; angle = cur.spawn_angle; pitch = 0.0f; hp = 100; ammo = (weapon == 1) ? 12 : 30;
                }
            }
        }

        /* Analog sticks */
        float lx = (pad.lx - 128) / 128.0f, ly = (pad.ly - 128) / 128.0f;
        float rx = (pad.rx - 128) / 128.0f, ry = (pad.ry - 128) / 128.0f;
        if (fabsf(lx) < 0.15f) lx = 0.0f; if (fabsf(ly) < 0.15f) ly = 0.0f;
        if (fabsf(rx) < 0.15f) rx = 0.0f; if (fabsf(ry) < 0.15f) ry = 0.0f;

        float sens = zooming ? 0.45f : 1.0f;
        angle += rx * 0.055f * sens;
        pitch -= ry * 8.5f * sens;
        if (pitch > 160.0f) pitch = 160.0f;
        if (pitch < -160.0f) pitch = -160.0f;

        float forward = -ly, strafe = lx;
        float move_speed = crouching ? 0.032f : 0.062f;
        float dx = (cosf(angle) * forward - sinf(angle) * strafe) * move_speed;
        float dy = (sinf(angle) * forward + cosf(angle) * strafe) * move_speed;
        if (!is_solid(&cur, px + dx, py)) px += dx;
        if (!is_solid(&cur, px, py + dy)) py += dy;

        /* Enemy AI: patrol/shoot when in line sight */
        for (int i = 0; i < cur.enemy_count; i++) {
            Enemy *e = &cur.enemies[i];
            if (!e->alive) continue;
            if (e->hit_flash > 0) e->hit_flash--;
            if (e->cooldown > 0.0f) e->cooldown -= 0.02f;
            float dist = hypotf(px - e->x, py - e->y);
            if (dist < 7.5f && e->cooldown <= 0.0f) {
                hp -= 4;
                if (hp < 0) hp = 0;
                e->cooldown = 1.4f;
            }
        }

        uint32_t *active_fb = fb[buf_idx];
        if (active_fb) {
            int horizon = (VIEW_H / 2) + (int)pitch;
            if (horizon < 60) horizon = 60;
            if (horizon > VIEW_H - 60) horizon = VIEW_H - 60;

            draw_backdrop(active_fb, &cur, horizon);

            float half_tan = tanf(fov_rad * 0.5f);
            for (int col = 0; col < SCREEN_W; col++) {
                float cam_x = (2.0f * col) / (float)SCREEN_W - 1.0f;
                float ray_ang = angle + atanf(cam_x * half_tan);
                float rdx = cosf(ray_ang), rdy = sinf(ray_ang);
                int mx = (int)px, my = (int)py;
                float ddx = (fabsf(rdx) < 1e-6f) ? 1e30f : fabsf(1.0f / rdx);
                float ddy = (fabsf(rdy) < 1e-6f) ? 1e30f : fabsf(1.0f / rdy);
                float sdx, sdy; int sx, sy, side = 0, hit = 0, tile = 1;

                if (rdx < 0) { sx = -1; sdx = (px - mx) * ddx; } else { sx = 1; sdx = (mx + 1.0f - px) * ddx; }
                if (rdy < 0) { sy = -1; sdy = (py - my) * ddy; } else { sy = 1; sdy = (my + 1.0f - py) * ddy; }

                for (int step = 0; step < 64 && !hit; step++) {
                    if (sdx < sdy) { sdx += ddx; mx += sx; side = 0; }
                    else { sdy += ddy; my += sy; side = 1; }
                    if (mx < 0 || mx >= MAP_W || my < 0 || my >= MAP_H) { hit = 1; tile = 1; }
                    else if (cur.grid[my][mx] > 0) { hit = 1; tile = cur.grid[my][mx]; }
                }

                float dist = (side == 0)
                    ? ((mx - px + (1 - sx) * 0.5f) / (fabsf(rdx) < 1e-6f ? 1e-6f : rdx))
                    : ((my - py + (1 - sy) * 0.5f) / (fabsf(rdy) < 1e-6f ? 1e-6f : rdy));
                if (!isfinite(dist) || dist < 0.05f) dist = 0.05f;
                ZBUF[col] = dist;

                float wall_x = (side == 0) ? (py + dist * rdy) : (px + dist * rdx);
                wall_x -= floorf(wall_x);
                int tx = (int)(wall_x * TEX_SIZE) & (TEX_SIZE - 1);

                int lh = (int)(VIEW_H / dist);
                if (lh > VIEW_H * 4) lh = VIEW_H * 4;
                int z_off = (int)((jump_z + crouch_off) / dist);
                int y0 = -lh / 2 + horizon + z_off;
                int y1 = lh / 2 + horizon + z_off;

                int tex_id = (tile == 2) ? 1 : ((tile == 3) ? 2 : 0);
                uint32_t tint = (tile == 1) ? cur.wall_tint : 0xFFFFFFFF;
                float shade = 1.0f / (1.0f + dist * 0.07f);
                if (side == 1) shade *= 0.72f;

                int sy0 = y0 < 0 ? 0 : y0;
                int sy1 = y1 >= VIEW_H ? VIEW_H - 1 : y1;
                float step_y = (float)TEX_SIZE / (float)(lh > 0 ? lh : 1);
                float tpos = (sy0 - y0) * step_y;

                for (int y = sy0; y <= sy1; y++) {
                    int ty = ((int)tpos) & (TEX_SIZE - 1);
                    tpos += step_y;
                    active_fb[y * SCREEN_PITCH + col] = shade_color(TEX[tex_id][ty * TEX_SIZE + tx], tint, shade);
                }
            }

            render_enemies(active_fb, &cur, px, py, angle, fov_rad, horizon, jump_z + crouch_off);
            render_hud(active_fb, &cur, px, py, angle, hp, ammo, weapon, zooming, shoot_timer > 0, hit_marker > 0);

            SceDisplayFrameBuf framebuf;
            framebuf.size = sizeof(SceDisplayFrameBuf);
            framebuf.base = active_fb;
            framebuf.pitch = SCREEN_PITCH;
            framebuf.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
            framebuf.width = SCREEN_W;
            framebuf.height = SCREEN_H;
            sceDisplaySetFrameBuf(&framebuf, SCE_DISPLAY_SETBUF_NEXTFRAME);
            if (fb[1 - buf_idx]) buf_idx = 1 - buf_idx;
        }

        sceDisplayWaitVblankStart();
    }

    sceKernelExitProcess(0);
    return 0;
}
