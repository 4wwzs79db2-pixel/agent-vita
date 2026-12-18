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
#define MAP_W 16
#define MAP_H 16
#define NUM_LEVELS 8
#define TEX_SIZE 64
#define NUM_TEX 5

typedef struct {
    int id;
    const char *name;
    float spawn_x;
    float spawn_y;
    float spawn_angle;
    float spawn_z;
    uint32_t floor_tint;
    uint32_t ceil_tint;
    uint32_t wall_tint;
    uint32_t bridge_tint;
    int grid[MAP_H][MAP_W];
    float elev[MAP_H][MAP_W];
} Level;

static Level LEVELS[NUM_LEVELS] = {
    {
        .id = 1,
        .name = "DAM",
        .spawn_x = 2.5f, .spawn_y = 2.5f, .spawn_angle = 0.0f, .spawn_z = 0.0f,
        .floor_tint = 0xFF8C9298, .ceil_tint = 0xFF556270, .wall_tint = 0xFFB8C4D0, .bridge_tint = 0xFFD0A868,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,4,5,5,5,5,5,5,0,0,1},
            {1,0,0,1,0,0,1,0,0,1,0,0,0,2,0,1},
            {1,0,0,1,0,0,1,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,1,1,1,0,1,1,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,1,0,0,0,0,1},
            {1,1,1,0,1,1,1,0,1,0,1,0,1,1,0,1},
            {1,0,0,0,0,0,1,0,1,0,0,0,0,1,0,1},
            {1,0,1,1,1,0,1,0,1,1,1,1,0,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,0,1,1,1,1,0,1,1,1,1,1,0,1},
            {1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,1},
            {1,0,1,1,1,1,0,1,1,1,0,1,1,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
        },
        .elev = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,0,1,1,1,1,1,1,0,0,1},
            {1,0,0,1,0,0,1,0,0,1,0,0,0,0,0,1},
            {1,0,0,1,0,0,1,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,1,1,1,0,1,1,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,1,0,0,0,0,1},
            {1,1,1,0,1,1,1,0,1,0,1,0,1,1,0,1},
            {1,0,0,0,0,0,1,0,1,0,0,0,0,1,0,1},
            {1,0,1,1,1,0,1,0,1,1,1,1,0,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,0,1,1,1,1,0,1,1,1,1,1,0,1},
            {1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,1},
            {1,0,1,1,1,1,0,1,1,1,0,1,1,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
        }
    },
    {
        .id = 2,
        .name = "FACILITY",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.2f, .spawn_z = 0.0f,
        .floor_tint = 0xFF7B8894, .ceil_tint = 0xFF3E4854, .wall_tint = 0xFFA4B6C8, .bridge_tint = 0xFF8CA0B4,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,1,0,0,0,0,0,1,0,0,0,0,1},
            {1,0,1,0,2,0,1,1,1,0,1,0,1,1,0,1},
            {1,0,1,0,0,0,0,0,1,0,0,0,0,1,0,1},
            {1,0,1,1,1,1,1,0,1,1,1,1,0,1,0,1},
            {1,0,0,0,0,0,0,4,5,5,5,1,0,0,0,1},
            {1,1,1,0,1,1,1,1,1,1,0,1,1,1,0,1},
            {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,1,1,0,1,1,1,0,1,1,1,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,1,0,1},
            {1,1,1,1,1,0,1,0,1,1,1,1,0,1,0,1},
            {1,0,0,0,0,0,0,0,1,0,0,0,0,0,0,1},
            {1,0,1,1,1,1,1,0,1,0,1,1,1,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,1,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
        },
        .elev = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,1,0,0,0,0,0,1,0,0,0,0,1},
            {1,0,1,0,0,0,1,1,1,0,1,0,1,1,0,1},
            {1,0,1,0,0,0,0,0,1,0,0,0,0,1,0,1},
            {1,0,1,1,1,1,1,0,1,1,1,1,0,1,0,1},
            {1,0,0,0,0,0,0,0,1,1,1,1,0,0,0,1},
            {1,1,1,0,1,1,1,1,1,1,0,1,1,1,0,1},
            {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,1,1,0,1,1,1,0,1,1,1,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,1,0,1},
            {1,1,1,1,1,0,1,0,1,1,1,1,0,1,0,1},
            {1,0,0,0,0,0,0,0,1,0,0,0,0,0,0,1},
            {1,0,1,1,1,1,1,0,1,0,1,1,1,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,1,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
        }
    },
    {
        .id = 3,
        .name = "RUNWAY",
        .spawn_x = 2.0f, .spawn_y = 7.5f, .spawn_angle = 0.0f, .spawn_z = 0.0f,
        .floor_tint = 0xFF9A9284, .ceil_tint = 0xFF495870, .wall_tint = 0xFFD2B896, .bridge_tint = 0xFFE0BE82,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,1,0,0,1,1,1,1,0,0,1,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,0,0,0,1,1,0,0,1,1,0,0,0,0,1},
            {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
            {1,0,1,0,0,0,0,4,5,5,0,0,0,1,0,1},
            {1,0,1,0,0,0,0,2,0,0,0,0,0,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
            {1,0,0,0,0,1,1,0,0,1,1,0,0,0,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,1,1,0,0,1,1,1,1,0,0,1,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
        },
        .elev = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,1,0,0,1,1,1,1,0,0,1,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,0,0,0,1,1,0,0,1,1,0,0,0,0,1},
            {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
            {1,0,1,0,0,0,0,0,1,1,0,0,0,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
            {1,0,0,0,0,1,1,0,0,1,1,0,0,0,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,1,1,0,0,1,1,1,1,0,0,1,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
        }
    },
    {
        .id = 4,
        .name = "SEVERNAYA",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f, .spawn_z = 0.0f,
        .floor_tint = 0xFFA8BAC8, .ceil_tint = 0xFF3A4D62, .wall_tint = 0xFF9AC2D8, .bridge_tint = 0xFF8FB4C8
    },
    {
        .id = 5,
        .name = "ARCHIVES",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f, .spawn_z = 0.0f,
        .floor_tint = 0xFF9B8878, .ceil_tint = 0xFF4A3D34, .wall_tint = 0xFFD0AE8E, .bridge_tint = 0xFFC29B76
    },
    {
        .id = 6,
        .name = "STREETS",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f, .spawn_z = 0.0f,
        .floor_tint = 0xFF868690, .ceil_tint = 0xFF464D5E, .wall_tint = 0xFFB8B8C6, .bridge_tint = 0xFF9EA2B0
    },
    {
        .id = 7,
        .name = "JUNGLES",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f, .spawn_z = 0.0f,
        .floor_tint = 0xFF6B8B6A, .ceil_tint = 0xFF355238, .wall_tint = 0xFF88BE8E, .bridge_tint = 0xFFB49B6B
    },
    {
        .id = 8,
        .name = "CRADLE",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f, .spawn_z = 0.0f,
        .floor_tint = 0xFF907A90, .ceil_tint = 0xFF46364E, .wall_tint = 0xFFD098BC, .bridge_tint = 0xFFD8B0C8
    }
};

static uint32_t TEXTURES[NUM_TEX][TEX_SIZE * TEX_SIZE];

static uint32_t tint_color(uint32_t base, uint32_t tint, float shade) {
    uint32_t r = (((base >> 16) & 0xFF) * ((tint >> 16) & 0xFF)) / 255;
    uint32_t g = (((base >> 8) & 0xFF) * ((tint >> 8) & 0xFF)) / 255;
    uint32_t b = ((base & 0xFF) * (tint & 0xFF)) / 255;

    r = (uint32_t)(r * shade);
    g = (uint32_t)(g * shade);
    b = (uint32_t)(b * shade);

    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void generate_textures(void) {
    for (int y = 0; y < TEX_SIZE; y++) {
        for (int x = 0; x < TEX_SIZE; x++) {
            /* 0: Concrete / bunker wall with panel seams */
            int seam = (x % 32 == 0 || y % 16 == 0);
            int rivet = ((x % 32 == 4 || x % 32 == 28) && (y % 16 == 4));
            uint32_t c0 = seam ? 0xFF4A5058 : (rivet ? 0xFFD0D8E0 : 0xFFA4ACB4);
            TEXTURES[0][y * TEX_SIZE + x] = c0;

            /* 1: Door with steel frame & lock strip */
            int border = (x < 4 || x >= TEX_SIZE - 4 || y < 4 || y >= TEX_SIZE - 4);
            int handle = (x >= 46 && x <= 54 && y >= 28 && y <= 38);
            uint32_t c1 = handle ? 0xFFFFCC33 : (border ? 0xFF39424C : 0xFF6B8DA8);
            TEXTURES[1][y * TEX_SIZE + x] = c1;

            /* 2: Extraction / exit beacon wall */
            int stripe = ((x + y) / 8) % 2;
            int core = (x >= 18 && x < 46 && y >= 14 && y < 50);
            uint32_t c2 = core ? 0xFF5CFF88 : (stripe ? 0xFF1F7A3E : 0xFF144D28);
            TEXTURES[2][y * TEX_SIZE + x] = c2;

            /* 3: Ladder with rails and rungs */
            int rail = (x >= 10 && x <= 14) || (x >= 50 && x <= 54);
            int rung = (y % 10 < 3) && (x >= 10 && x <= 54);
            uint32_t c3 = (rail || rung) ? 0xFFF2B84B : 0xFF382C20;
            TEXTURES[3][y * TEX_SIZE + x] = c3;

            /* 4: Floor / bridge grate tile */
            int grid_line = (x % 16 == 0 || y % 16 == 0);
            int cross = (x % 16 == 8 && y % 16 == 8);
            uint32_t c4 = cross ? 0xFFE6E8EC : (grid_line ? 0xFF424850 : 0xFF9AA2AA);
            TEXTURES[4][y * TEX_SIZE + x] = c4;
        }
    }
}

static void init_levels(void) {
    const int copy_from[5] = { 1, 0, 2, 0, 2 };
    for (int i = 3; i < NUM_LEVELS; i++) {
        int src = copy_from[i - 3];
        memcpy(LEVELS[i].grid, LEVELS[src].grid, sizeof(LEVELS[i].grid));
        memcpy(LEVELS[i].elev, LEVELS[src].elev, sizeof(LEVELS[i].elev));
    }
}

static void draw_rect(uint32_t *fb, int x0, int y0, int w, int h, uint32_t color) {
    for (int y = y0; y < y0 + h; y++) {
        if (y < 0 || y >= SCREEN_H) continue;
        uint32_t *row = &fb[y * SCREEN_PITCH];
        for (int x = x0; x < x0 + w; x++) {
            if (x < 0 || x >= SCREEN_W) continue;
            row[x] = color;
        }
    }
}

static int is_solid(const Level *lvl, float x, float y, float player_z) {
    int mx = (int)x;
    int my = (int)y;
    if (mx < 0 || mx >= MAP_W || my < 0 || my >= MAP_H) return 1;
    int tile = lvl->grid[my][mx];
    if (tile == 1 || tile == 2) return 1;
    float cell_elev = lvl->elev[my][mx];
    if (tile != 5 && cell_elev > player_z + 0.65f) return 1;
    return 0;
}

static void render_floor_ceiling(
    uint32_t *fb,
    const Level *lvl,
    float px,
    float py,
    float angle,
    int horizon,
    float fov_rad
) {
    float dir_x = cosf(angle);
    float dir_y = sinf(angle);
    float plane_len = tanf(fov_rad * 0.5f);
    float plane_x = -dir_y * plane_len;
    float plane_y = dir_x * plane_len;

    float ray_dir_x0 = dir_x - plane_x;
    float ray_dir_y0 = dir_y - plane_y;
    float ray_dir_x1 = dir_x + plane_x;
    float ray_dir_y1 = dir_y + plane_y;

    float pos_z = 0.5f * SCREEN_H;

    for (int y = 0; y < SCREEN_H; y++) {
        int is_floor = (y > horizon);
        float p = is_floor ? (float)(y - horizon) : (float)(horizon - y);
        if (p < 1.0f) continue;

        float row_dist = pos_z / p;
        float shade = 1.0f / (1.0f + row_dist * 0.08f);
        if (shade < 0.14f) shade = 0.14f;

        float floor_step_x = row_dist * (ray_dir_x1 - ray_dir_x0) / SCREEN_W;
        float floor_step_y = row_dist * (ray_dir_y1 - ray_dir_y0) / SCREEN_W;

        float floor_x = px + row_dist * ray_dir_x0;
        float floor_y = py + row_dist * ray_dir_y0;

        uint32_t *row = &fb[y * SCREEN_PITCH];
        for (int x = 0; x < SCREEN_W; x += 2) {
            int cell_x = (int)floor_x;
            int cell_y = (int)floor_y;
            int tx = ((int)(floor_x * TEX_SIZE)) & (TEX_SIZE - 1);
            int ty = ((int)(floor_y * TEX_SIZE)) & (TEX_SIZE - 1);

            uint32_t col;
            if (is_floor) {
                int tile = (cell_x >= 0 && cell_x < MAP_W && cell_y >= 0 && cell_y < MAP_H)
                    ? lvl->grid[cell_y][cell_x] : 0;
                uint32_t tex = TEXTURES[4][ty * TEX_SIZE + tx];
                uint32_t tint = (tile == 5) ? lvl->bridge_tint : lvl->floor_tint;
                if (tile == 3) tint = 0xFF52E07A;
                col = tint_color(tex, tint, shade * (tile == 5 ? 1.12f : 0.85f));
            } else {
                uint32_t tex = TEXTURES[0][ty * TEX_SIZE + tx];
                col = tint_color(tex, lvl->ceil_tint, shade * 0.55f);
            }

            row[x] = col;
            if (x + 1 < SCREEN_W) row[x + 1] = col;

            floor_x += floor_step_x * 2.0f;
            floor_y += floor_step_y * 2.0f;
        }
    }
}

static void render_hud_minimap(uint32_t *fb, const Level *lvl, float px, float py, float angle, float pz, int zoomed, int shoot_flash) {
    /* Minimap top-left */
    int scale = 5;
    int ox = 14;
    int oy = 14;
    draw_rect(fb, ox - 2, oy - 2, MAP_W * scale + 4, MAP_H * scale + 4, 0xCC0B1016);

    for (int y = 0; y < MAP_H; y++) {
        for (int x = 0; x < MAP_W; x++) {
            int t = lvl->grid[y][x];
            uint32_t c = 0xFF1D242C;
            if (t == 1) c = 0xFF6B7785;
            else if (t == 2) c = 0xFF4CA3D8;
            else if (t == 3) c = 0xFF38E06A;
            else if (t == 4) c = 0xFFF2B84B;
            else if (t == 5) c = 0xFFD0A868;
            draw_rect(fb, ox + x * scale, oy + y * scale, scale - 1, scale - 1, c);
        }
    }

    int ppx = ox + (int)(px * scale);
    int ppy = oy + (int)(py * scale);
    draw_rect(fb, ppx - 2, ppy - 2, 5, 5, 0xFFFF4444);
    draw_rect(fb, ppx + (int)(cosf(angle) * 6) - 1, ppy + (int)(sinf(angle) * 6) - 1, 3, 3, 0xFFFFFF66);

    /* GoldenEye-style bottom status bar */
    int bar_y = SCREEN_H - 42;
    draw_rect(fb, 0, bar_y, SCREEN_W, 42, 0xE60B0F14);
    draw_rect(fb, 0, bar_y, SCREEN_W, 2, 0xFF2B4C65);

    /* Health bar */
    draw_rect(fb, 20, bar_y + 12, 180, 18, 0xFF242B33);
    draw_rect(fb, 20, bar_y + 12, 155, 18, 0xFF29B865);

    /* Elevation / altitude indicator */
    int alt_fill = (int)(pz * 80.0f) + 12;
    if (alt_fill > 120) alt_fill = 120;
    draw_rect(fb, SCREEN_W / 2 - 60, bar_y + 14, 120, 14, 0xFF242B33);
    draw_rect(fb, SCREEN_W / 2 - 60, bar_y + 14, alt_fill, 14, 0xFFF2B84B);

    /* Ammo / zoom status on right */
    draw_rect(fb, SCREEN_W - 200, bar_y + 12, 180, 18, 0xFF242B33);
    draw_rect(fb, SCREEN_W - 200, bar_y + 12, zoomed ? 180 : 120, 18, zoomed ? 0xFF38C6FF : 0xFFE06638);

    /* Viewmodel / Scope */
    if (!zoomed) {
        int gx = SCREEN_W / 2 + 120;
        int gy = SCREEN_H - 148 + (shoot_flash ? -16 : 0);
        draw_rect(fb, gx + 16, gy, 36, 110, 0xFF2C323A);
        draw_rect(fb, gx + 24, gy - 42, 18, 52, 0xFF1A1E24);
        draw_rect(fb, gx + 28, gy - 54, 10, 14, 0xFF0E1014);
        if (shoot_flash) {
            draw_rect(fb, gx + 10, gy - 92, 46, 38, 0xFFFFD84D);
            draw_rect(fb, gx + 22, gy - 108, 22, 22, 0xFFFFFFFF);
        }
    } else {
        int cx = SCREEN_W / 2;
        int cy = (SCREEN_H - 42) / 2;
        draw_rect(fb, 0, 0, SCREEN_W, 38, 0xFF070A0E);
        draw_rect(fb, 0, SCREEN_H - 80, SCREEN_W, 38, 0xFF070A0E);
        draw_rect(fb, 0, 0, 170, SCREEN_H, 0xFF070A0E);
        draw_rect(fb, SCREEN_W - 170, 0, 170, SCREEN_H, 0xFF070A0E);
        draw_rect(fb, cx - 140, cy - 1, 280, 2, 0xFF42F59B);
        draw_rect(fb, cx - 1, cy - 140, 2, 280, 0xFF42F59B);
    }

    /* Crosshair */
    int cx = SCREEN_W / 2;
    int cy = (SCREEN_H - 42) / 2;
    uint32_t ch = shoot_flash ? 0xFFFF4D4D : 0xFF42F59B;
    draw_rect(fb, cx - 10, cy - 1, 8, 2, ch);
    draw_rect(fb, cx + 3, cy - 1, 8, 2, ch);
    draw_rect(fb, cx - 1, cy - 10, 2, 8, ch);
    draw_rect(fb, cx - 1, cy + 3, 2, 8, ch);
}

static void render_scene(
    uint32_t *fb,
    const Level *lvl,
    float px,
    float py,
    float pz,
    float angle,
    float pitch,
    float height_z,
    float fov_rad,
    int zoomed,
    int shoot_flash
) {
    int horizon = (SCREEN_H / 2) + (int)pitch;
    if (horizon < 60) horizon = 60;
    if (horizon > SCREEN_H - 80) horizon = SCREEN_H - 80;

    render_floor_ceiling(fb, lvl, px, py, angle, horizon, fov_rad);

    float half_tan = tanf(fov_rad * 0.5f);

    for (int col = 0; col < SCREEN_W; col++) {
        float camera_x = (2.0f * col) / (float)SCREEN_W - 1.0f;
        float ray_angle = angle + atanf(camera_x * half_tan);

        float ray_dx = cosf(ray_angle);
        float ray_dy = sinf(ray_angle);

        int map_x = (int)px;
        int map_y = (int)py;

        float delta_dist_x = (fabsf(ray_dx) < 1e-6f) ? 1e30f : fabsf(1.0f / ray_dx);
        float delta_dist_y = (fabsf(ray_dy) < 1e-6f) ? 1e30f : fabsf(1.0f / ray_dy);

        float side_dist_x, side_dist_y;
        int step_x, step_y;

        if (ray_dx < 0) {
            step_x = -1;
            side_dist_x = (px - map_x) * delta_dist_x;
        } else {
            step_x = 1;
            side_dist_x = (map_x + 1.0f - px) * delta_dist_x;
        }

        if (ray_dy < 0) {
            step_y = -1;
            side_dist_y = (py - map_y) * delta_dist_y;
        } else {
            step_y = 1;
            side_dist_y = (map_y + 1.0f - py) * delta_dist_y;
        }

        int hit = 0;
        int side = 0;
        int tile_hit = 1;
        int steps = 0;

        while (!hit && steps < 64) {
            steps++;
            if (side_dist_x < side_dist_y) {
                side_dist_x += delta_dist_x;
                map_x += step_x;
                side = 0;
            } else {
                side_dist_y += delta_dist_y;
                map_y += step_y;
                side = 1;
            }

            if (map_x < 0 || map_x >= MAP_W || map_y < 0 || map_y >= MAP_H) {
                hit = 1;
                tile_hit = 1;
            } else if (lvl->grid[map_y][map_x] > 0 && lvl->grid[map_y][map_x] != 5) {
                hit = 1;
                tile_hit = lvl->grid[map_y][map_x];
            }
        }

        float perp_wall_dist = (side == 0)
            ? ((map_x - px + (1 - step_x) * 0.5f) / (fabsf(ray_dx) < 1e-6f ? 1e-6f : ray_dx))
            : ((map_y - py + (1 - step_y) * 0.5f) / (fabsf(ray_dy) < 1e-6f ? 1e-6f : ray_dy));

        if (!isfinite(perp_wall_dist) || perp_wall_dist < 0.05f) perp_wall_dist = 0.05f;

        float wall_x = (side == 0) ? (py + perp_wall_dist * ray_dy) : (px + perp_wall_dist * ray_dx);
        wall_x -= floorf(wall_x);
        int tex_x = (int)(wall_x * TEX_SIZE);
        if (side == 0 && ray_dx > 0) tex_x = TEX_SIZE - tex_x - 1;
        if (side == 1 && ray_dy < 0) tex_x = TEX_SIZE - tex_x - 1;
        if (tex_x < 0) tex_x = 0;
        if (tex_x >= TEX_SIZE) tex_x = TEX_SIZE - 1;

        float wall_elev = (map_x >= 0 && map_x < MAP_W && map_y >= 0 && map_y < MAP_H) ? lvl->elev[map_y][map_x] : 0.0f;
        float rel_h = (wall_elev - pz) * (float)SCREEN_H;

        int line_height = (int)(SCREEN_H / perp_wall_dist);
        if (line_height > SCREEN_H * 4) line_height = SCREEN_H * 4;

        int z_offset = (int)(height_z / perp_wall_dist) - (int)(rel_h / perp_wall_dist);
        int draw_start = -line_height / 2 + horizon + z_offset;
        int draw_end = line_height / 2 + horizon + z_offset;

        int tex_id = 0;
        uint32_t tint = lvl->wall_tint;
        if (tile_hit == 2) { tex_id = 1; tint = 0xFF9CD0F0; }
        else if (tile_hit == 3) { tex_id = 2; tint = 0xFFFFFFFF; }
        else if (tile_hit == 4) { tex_id = 3; tint = 0xFFFFFFFF; }

        float shade = 1.0f / (1.0f + perp_wall_dist * 0.075f);
        if (side == 1) shade *= 0.72f;
        if (tex_x == 0 || tex_x == TEX_SIZE - 1) shade *= 0.78f;
        if (shade < 0.16f) shade = 0.16f;

        int y0 = draw_start < 0 ? 0 : draw_start;
        int y1 = draw_end >= SCREEN_H ? SCREEN_H - 1 : draw_end;
        float step_y_tex = (float)TEX_SIZE / (float)(line_height > 0 ? line_height : 1);
        float tex_pos = (y0 - draw_start) * step_y_tex;

        for (int y = y0; y <= y1; y++) {
            int tex_y = ((int)tex_pos) & (TEX_SIZE - 1);
            tex_pos += step_y_tex;
            uint32_t base = TEXTURES[tex_id][tex_y * TEX_SIZE + tex_x];
            fb[y * SCREEN_PITCH + col] = tint_color(base, tint, shade);
        }
    }

    render_hud_minimap(fb, lvl, px, py, angle, pz, zoomed, shoot_flash);
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    size_t single_fb_size = (SCREEN_PITCH * SCREEN_H * sizeof(uint32_t) + 0xFFFFF) & ~0xFFFFF;
    SceUID mem0 = sceKernelAllocMemBlock("AgentVitaFB0", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, single_fb_size, NULL);
    SceUID mem1 = sceKernelAllocMemBlock("AgentVitaFB1", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, single_fb_size, NULL);

    void *ptr0 = NULL;
    void *ptr1 = NULL;
    if (mem0 >= 0) sceKernelGetMemBlockBase(mem0, &ptr0);
    if (mem1 >= 0) sceKernelGetMemBlockBase(mem1, &ptr1);

    uint32_t *fb[2] = { (uint32_t *)ptr0, (uint32_t *)ptr1 };
    int buf_idx = 0;

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    generate_textures();
    init_levels();

    int current_level = 0;
    Level cur = LEVELS[current_level];
    float px = cur.spawn_x;
    float py = cur.spawn_y;
    float pz = cur.spawn_z;
    float angle = cur.spawn_angle;
    float pitch = 0.0f;

    float jump_z = 0.0f;
    float jump_vel = 0.0f;
    int crouching = 0;
    float crouch_offset = 0.0f;
    int shoot_timer = 0;

    uint32_t prev_buttons = 0;

    while (1) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);

        uint32_t pressed = pad.buttons & ~prev_buttons;
        prev_buttons = pad.buttons;

        if (pressed & SCE_CTRL_RIGHT) {
            LEVELS[current_level] = cur;
            current_level = (current_level + 1) % NUM_LEVELS;
            cur = LEVELS[current_level];
            px = cur.spawn_x; py = cur.spawn_y; pz = cur.spawn_z; angle = cur.spawn_angle;
            pitch = jump_z = jump_vel = crouch_offset = 0.0f; crouching = 0;
        }
        if (pressed & SCE_CTRL_LEFT) {
            LEVELS[current_level] = cur;
            current_level = (current_level - 1 + NUM_LEVELS) % NUM_LEVELS;
            cur = LEVELS[current_level];
            px = cur.spawn_x; py = cur.spawn_y; pz = cur.spawn_z; angle = cur.spawn_angle;
            pitch = jump_z = jump_vel = crouch_offset = 0.0f; crouching = 0;
        }

        if ((pressed & SCE_CTRL_CROSS) && jump_z == 0.0f) {
            crouching = 0;
            jump_vel = 20.0f;
        }
        if (pressed & SCE_CTRL_CIRCLE) {
            crouching = !crouching;
        }

        if (jump_z > 0.0f || jump_vel > 0.0f) {
            jump_z += jump_vel;
            jump_vel -= 1.4f;
            if (jump_z <= 0.0f) { jump_z = 0.0f; jump_vel = 0.0f; }
        }

        float target_crouch = crouching ? -36.0f : 0.0f;
        crouch_offset += (target_crouch - crouch_offset) * 0.25f;

        int zooming = (pad.buttons & SCE_CTRL_LTRIGGER) ? 1 : 0;
        float fov_rad = zooming ? 0.36f : 1.0471975f;

        if (pressed & SCE_CTRL_RTRIGGER) shoot_timer = 5;
        if (shoot_timer > 0) shoot_timer--;

        if (pressed & SCE_CTRL_TRIANGLE) {
            int tx = (int)(px + cosf(angle) * 1.1f);
            int ty = (int)(py + sinf(angle) * 1.1f);
            if (tx >= 0 && tx < MAP_W && ty >= 0 && ty < MAP_H) {
                int tile = cur.grid[ty][tx];
                if (tile == 2) {
                    cur.grid[ty][tx] = 0;
                } else if (tile == 4) {
                    pz = (pz < 0.5f) ? 1.0f : 0.0f;
                } else if (tile == 3) {
                    LEVELS[current_level] = cur;
                    current_level = (current_level + 1) % NUM_LEVELS;
                    cur = LEVELS[current_level];
                    px = cur.spawn_x; py = cur.spawn_y; pz = cur.spawn_z; angle = cur.spawn_angle;
                    pitch = jump_z = jump_vel = crouch_offset = 0.0f; crouching = 0;
                }
            }
        }

        float lx = (pad.lx - 128) / 128.0f;
        float ly = (pad.ly - 128) / 128.0f;
        float rx = (pad.rx - 128) / 128.0f;
        float ry = (pad.ry - 128) / 128.0f;

        if (fabsf(lx) < 0.15f) lx = 0.0f;
        if (fabsf(ly) < 0.15f) ly = 0.0f;
        if (fabsf(rx) < 0.15f) rx = 0.0f;
        if (fabsf(ry) < 0.15f) ry = 0.0f;

        float zoom_sens = zooming ? 0.45f : 1.0f;
        float turn_speed = 0.045f * zoom_sens;
        float look_speed = 9.0f * zoom_sens;
        float move_speed = crouching ? 0.028f : 0.052f;

        angle += rx * turn_speed * 1.2f;
        pitch -= ry * look_speed;
        if (pitch > 220.0f) pitch = 220.0f;
        if (pitch < -220.0f) pitch = -220.0f;

        float forward = -ly;
        float strafe = lx;
        if (pad.buttons & SCE_CTRL_UP)   forward += 1.0f;
        if (pad.buttons & SCE_CTRL_DOWN) forward -= 1.0f;

        float dx = (cosf(angle) * forward - sinf(angle) * strafe) * move_speed;
        float dy = (sinf(angle) * forward + cosf(angle) * strafe) * move_speed;

        if (!is_solid(&cur, px + dx, py, pz)) px += dx;
        if (!is_solid(&cur, px, py + dy, pz)) py += dy;

        int mx = (int)px;
        int my = (int)py;
        if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H) {
            int t = cur.grid[my][mx];
            if (t == 5) {
                pz += (1.0f - pz) * 0.25f;
            } else if (t == 4 && forward > 0.2f) {
                pz += 0.05f;
                if (pz > 1.0f) pz = 1.0f;
            } else if (t == 0 && cur.elev[my][mx] == 0.0f) {
                pz += (0.0f - pz) * 0.15f;
            }
            if (t == 3) {
                LEVELS[current_level] = cur;
                current_level = (current_level + 1) % NUM_LEVELS;
                cur = LEVELS[current_level];
                px = cur.spawn_x; py = cur.spawn_y; pz = cur.spawn_z; angle = cur.spawn_angle;
                pitch = jump_z = jump_vel = crouch_offset = 0.0f; crouching = 0;
            }
        }

        uint32_t *active_fb = fb[buf_idx];
        if (active_fb) {
            render_scene(active_fb, &cur, px, py, pz, angle, pitch, jump_z + crouch_offset, fov_rad, zooming, shoot_timer > 0);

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
