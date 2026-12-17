#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>

#define SCREEN_W 960
#define SCREEN_H 544
#define SCREEN_PITCH 1024
#define MAP_W 16
#define MAP_H 16
#define NUM_LEVELS 8

typedef struct {
    int id;
    const char *name;
    const char *objective;
    float spawn_x;
    float spawn_y;
    float spawn_angle;
    uint32_t floor_color;
    uint32_t ceil_color;
    uint32_t wall_color;
    int grid[MAP_H][MAP_W];
} Level;

static const Level LEVELS[NUM_LEVELS] = {
    {
        .id = 1,
        .name = "LEVEL 1: DAM",
        .objective = "Reach the east control room",
        .spawn_x = 2.5f, .spawn_y = 2.5f, .spawn_angle = 0.0f,
        .floor_color = 0xFF282828, .ceil_color = 0xFF141820, .wall_color = 0xFF506070,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,1,0,0,1,1,0,0,0,0,1},
            {1,0,0,1,0,0,0,0,0,1,0,0,0,2,0,1},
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
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        }
    },
    {
        .id = 2,
        .name = "LEVEL 2: FACILITY",
        .objective = "Locate the security terminal",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.2f,
        .floor_color = 0xFF20252A, .ceil_color = 0xFF101216, .wall_color = 0xFF4A5A6A,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,1,0,0,0,0,0,1,0,0,0,0,1},
            {1,0,1,0,1,0,1,1,1,0,1,0,1,1,0,1},
            {1,0,1,0,0,0,0,0,1,0,0,0,0,1,0,1},
            {1,0,1,1,1,1,1,0,1,1,1,1,0,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1},
            {1,1,1,0,1,1,1,1,1,1,0,1,1,1,0,1},
            {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,1,1,0,1,1,1,0,1,1,1,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,1,0,1},
            {1,1,1,1,1,0,1,0,1,1,1,1,0,1,0,1},
            {1,0,0,0,0,0,0,0,1,0,0,0,0,0,0,1},
            {1,0,1,1,1,1,1,0,1,0,1,1,1,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,1,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        }
    },
    {
        .id = 3,
        .name = "LEVEL 3: RUNWAY",
        .objective = "Clear the hangar sector",
        .spawn_x = 2.0f, .spawn_y = 7.5f, .spawn_angle = 0.0f,
        .floor_color = 0xFF2B2822, .ceil_color = 0xFF161822, .wall_color = 0xFF6A5844,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,1,0,0,1,1,1,1,0,0,1,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,0,0,0,1,1,0,0,1,1,0,0,0,0,1},
            {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,1,0,0,0,0,2,0,0,0,0,0,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
            {1,0,0,0,0,1,1,0,0,1,1,0,0,0,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,1,1,0,0,1,1,1,1,0,0,1,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        }
    },
    {
        .id = 4,
        .name = "LEVEL 4: SEVERNAYA",
        .objective = "Bypass the radar bunker",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f,
        .floor_color = 0xFF222830, .ceil_color = 0xFF0E1218, .wall_color = 0xFF486878,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,1,0,0,0,0,0,1,0,0,0,1},
            {1,0,1,1,0,1,0,1,1,1,0,1,0,1,0,1},
            {1,0,1,0,0,0,0,0,0,1,0,0,0,1,0,1},
            {1,0,1,0,1,1,1,1,0,1,1,1,0,1,0,1},
            {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,1},
            {1,1,1,0,1,0,1,1,0,1,1,1,1,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,1,0,1},
            {1,0,1,1,1,0,1,0,1,1,1,1,0,1,0,1},
            {1,0,0,0,1,0,0,0,1,0,0,0,0,0,0,1},
            {1,1,1,0,1,1,1,0,1,0,1,1,1,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,1,0,0,0,0,1},
            {1,0,1,1,1,1,1,1,1,0,1,0,1,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        }
    },
    {
        .id = 5,
        .name = "LEVEL 5: ARCHIVES",
        .objective = "Retrieve the dossier",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f,
        .floor_color = 0xFF2A2420, .ceil_color = 0xFF14100E, .wall_color = 0xFF705848,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,1},
            {1,0,1,1,1,1,0,1,0,1,1,1,1,1,0,1},
            {1,0,1,0,0,0,0,0,0,1,0,0,0,0,0,1},
            {1,0,1,0,1,1,1,1,0,1,0,1,1,1,0,1},
            {1,0,0,0,1,0,0,0,0,0,0,1,0,0,0,1},
            {1,1,1,0,1,0,1,1,1,1,0,1,0,1,1,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,1},
            {1,0,1,1,1,0,1,0,1,1,1,1,1,1,0,1},
            {1,0,1,0,0,0,0,0,1,0,0,0,0,0,0,1},
            {1,0,1,0,1,1,1,0,1,0,1,1,1,1,0,1},
            {1,0,0,0,1,0,0,0,0,0,1,0,0,0,0,1},
            {1,1,1,0,1,0,1,1,1,0,1,0,1,1,0,1},
            {1,0,0,0,0,0,0,0,1,0,0,0,0,1,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        }
    },
    {
        .id = 6,
        .name = "LEVEL 6: STREETS",
        .objective = "Cross the city checkpoint",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f,
        .floor_color = 0xFF262628, .ceil_color = 0xFF12141A, .wall_color = 0xFF5A5A64,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,0,0,1,0,0,0,0,0,0,1},
            {1,0,1,1,0,1,1,0,1,0,1,1,0,1,0,1},
            {1,0,1,0,0,0,1,0,0,0,1,0,0,1,0,1},
            {1,0,0,0,1,0,0,0,1,0,0,0,1,1,0,1},
            {1,1,1,0,1,1,1,0,1,1,1,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,1,1,1,1,0,1},
            {1,0,1,1,1,0,1,1,1,0,0,0,0,0,0,1},
            {1,0,0,0,1,0,1,0,0,0,1,1,1,0,1,1},
            {1,1,1,0,1,0,1,0,1,0,1,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,1,0,1,0,1,1,0,1},
            {1,0,1,1,1,1,1,0,1,0,0,0,1,0,0,1},
            {1,0,0,0,0,0,1,0,0,0,1,0,0,0,1,1},
            {1,1,1,1,1,0,1,1,1,0,1,1,1,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        }
    },
    {
        .id = 7,
        .name = "LEVEL 7: JUNGLES",
        .objective = "Navigate the temple ruins",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f,
        .floor_color = 0xFF1E2B1E, .ceil_color = 0xFF0E160E, .wall_color = 0xFF3E6842,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,1,0,0,0,0,0,1,0,0,0,0,1},
            {1,0,1,0,1,0,1,1,1,0,1,0,1,1,0,1},
            {1,0,1,0,0,0,0,0,1,0,0,0,0,1,0,1},
            {1,0,1,1,1,1,1,0,1,1,1,1,0,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,0,1,0,0,0,1},
            {1,1,1,1,1,0,1,1,1,1,0,1,1,1,0,1},
            {1,0,0,0,0,0,0,0,0,1,0,0,0,0,0,1},
            {1,0,1,1,1,1,1,1,0,1,1,1,1,1,0,1},
            {1,0,0,0,0,0,0,1,0,0,0,0,0,1,0,1},
            {1,1,1,0,1,1,0,1,1,1,1,1,0,1,0,1},
            {1,0,0,0,1,0,0,0,0,0,0,1,0,0,0,1},
            {1,0,1,1,1,0,1,1,1,1,0,1,1,1,0,1},
            {1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        }
    },
    {
        .id = 8,
        .name = "LEVEL 8: CRADLE",
        .objective = "Complete the final extraction",
        .spawn_x = 2.0f, .spawn_y = 2.0f, .spawn_angle = 0.0f,
        .floor_color = 0xFF282028, .ceil_color = 0xFF120E14, .wall_color = 0xFF7A4868,
        .grid = {
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
            {1,0,1,1,1,0,1,1,1,1,0,1,1,1,0,1},
            {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
            {1,0,1,0,1,1,0,1,1,0,1,1,0,1,0,1},
            {1,0,0,0,1,0,0,0,0,0,0,1,0,0,0,1},
            {1,1,1,0,1,0,1,1,1,1,0,1,0,1,1,1},
            {1,0,0,0,0,0,1,2,2,1,0,0,0,0,0,1},
            {1,0,1,1,1,0,1,2,2,1,0,1,1,1,0,1},
            {1,0,0,0,1,0,1,1,1,1,0,1,0,0,0,1},
            {1,1,1,0,1,0,0,0,0,0,0,1,0,1,1,1},
            {1,0,0,0,1,1,1,0,1,1,1,1,0,0,0,1},
            {1,0,1,1,0,0,0,0,0,0,0,0,1,1,0,1},
            {1,0,0,0,0,1,1,0,1,1,0,0,0,0,0,1},
            {1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,1},
            {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
        }
    }
};

static void clear_screen(uint32_t *fb, uint32_t floor_col, uint32_t ceil_col, int horizon) {
    if (horizon < 0) horizon = 0;
    if (horizon > SCREEN_H) horizon = SCREEN_H;

    for (int y = 0; y < horizon; y++) {
        uint32_t *row = &fb[y * SCREEN_PITCH];
        for (int x = 0; x < SCREEN_W; x++) {
            row[x] = ceil_col;
        }
    }
    for (int y = horizon; y < SCREEN_H; y++) {
        uint32_t *row = &fb[y * SCREEN_PITCH];
        for (int x = 0; x < SCREEN_W; x++) {
            row[x] = floor_col;
        }
    }
}

static void draw_vline(uint32_t *fb, int x, int y0, int y1, uint32_t color) {
    if (x < 0 || x >= SCREEN_W) return;
    if (y0 < 0) y0 = 0;
    if (y1 >= SCREEN_H) y1 = SCREEN_H - 1;
    for (int y = y0; y <= y1; y++) {
        fb[y * SCREEN_PITCH + x] = color;
    }
}

static void draw_rect(uint32_t *fb, int x0, int y0, int w, int h, uint32_t color) {
    for (int y = y0; y < y0 + h; y++) {
        if (y < 0 || y >= SCREEN_H) continue;
        for (int x = x0; x < x0 + w; x++) {
            if (x < 0 || x >= SCREEN_W) continue;
            fb[y * SCREEN_PITCH + x] = color;
        }
    }
}

static int is_solid(const Level *lvl, float x, float y) {
    int mx = (int)x;
    int my = (int)y;
    if (mx < 0 || mx >= MAP_W || my < 0 || my >= MAP_H) return 1;
    int tile = lvl->grid[my][mx];
    return (tile == 1 || tile == 2);
}

static void render_raycast(
    uint32_t *fb,
    const Level *lvl,
    float px,
    float py,
    float angle,
    float pitch,
    float height_z,
    float fov_rad,
    int zoomed,
    int shoot_flash
) {
    int horizon = (SCREEN_H / 2) + (int)pitch;
    clear_screen(fb, lvl->floor_color, lvl->ceil_color, horizon);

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
            } else if (lvl->grid[map_y][map_x] > 0) {
                hit = 1;
                tile_hit = lvl->grid[map_y][map_x];
            }
        }

        float perp_wall_dist = (side == 0)
            ? ((map_x - px + (1 - step_x) * 0.5f) / (fabsf(ray_dx) < 1e-6f ? 1e-6f : ray_dx))
            : ((map_y - py + (1 - step_y) * 0.5f) / (fabsf(ray_dy) < 1e-6f ? 1e-6f : ray_dy));

        if (!isfinite(perp_wall_dist) || perp_wall_dist < 0.05f) perp_wall_dist = 0.05f;

        int line_height = (int)(SCREEN_H / perp_wall_dist);
        if (line_height > SCREEN_H * 4) line_height = SCREEN_H * 4;

        /* Vertical camera height offset (jump vs crouch) scaled by distance */
        int z_offset = (int)(height_z / perp_wall_dist);
        int draw_start = -line_height / 2 + horizon + z_offset;
        int draw_end = line_height / 2 + horizon + z_offset;

        uint32_t base_col = lvl->wall_color;
        if (tile_hit == 2) base_col = 0xFF3A7CA5;
        if (tile_hit == 3) base_col = 0xFF38B000;

        uint8_t r = (base_col >> 16) & 0xFF;
        uint8_t g = (base_col >> 8) & 0xFF;
        uint8_t b = base_col & 0xFF;

        if (side == 1) {
            r = (uint8_t)(r * 0.7f);
            g = (uint8_t)(g * 0.7f);
            b = (uint8_t)(b * 0.7f);
        }

        float shade = 1.0f / (1.0f + perp_wall_dist * 0.08f);
        r = (uint8_t)(r * shade);
        g = (uint8_t)(g * shade);
        b = (uint8_t)(b * shade);

        uint32_t final_col = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        draw_vline(fb, col, draw_start, draw_end, final_col);
    }

    /* Simple weapon viewmodel & muzzle flash on right trigger (R) */
    if (!zoomed) {
        int gun_x = SCREEN_W / 2 + 120;
        int gun_y = SCREEN_H - 120 + (shoot_flash ? -14 : 0);
        draw_rect(fb, gun_x, gun_y, 70, 120, 0xFF2B2F36);
        draw_rect(fb, gun_x + 18, gun_y - 45, 22, 55, 0xFF1A1D22);
        if (shoot_flash) {
            draw_rect(fb, gun_x + 12, gun_y - 82, 34, 34, 0xFFFFCC00);
        }
    } else {
        /* Scope / binocular zoom overlay when holding L */
        draw_rect(fb, 0, 0, SCREEN_W, 48, 0xFF090C10);
        draw_rect(fb, 0, SCREEN_H - 48, SCREEN_W, 48, 0xFF090C10);
        draw_rect(fb, 0, 0, 140, SCREEN_H, 0xFF090C10);
        draw_rect(fb, SCREEN_W - 140, 0, 140, SCREEN_H, 0xFF090C10);
    }

    /* Crosshair */
    uint32_t ch_col = shoot_flash ? 0xFFFF4444 : 0xFF00FF66;
    draw_rect(fb, SCREEN_W / 2 - 8, SCREEN_H / 2 - 1, 16, 2, ch_col);
    draw_rect(fb, SCREEN_W / 2 - 1, SCREEN_H / 2 - 8, 2, 16, ch_col);

    /* Level indicator bar in top-left */
    draw_rect(fb, 16, 16, 12 + lvl->id * 16, 14, 0xFF00D4FF);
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

    int current_level = 0;
    float px = LEVELS[0].spawn_x;
    float py = LEVELS[0].spawn_y;
    float angle = LEVELS[0].spawn_angle;
    float pitch = 0.0f;

    float jump_z = 0.0f;
    float jump_vel = 0.0f;
    int crouching = 0;
    float crouch_offset = 0.0f;

    int shoot_timer = 0;
    int has_zoom_gear = 1; /* Ready for scope/binoculars with L */
    int active_weapon = 1; /* 1 = Pistol/SMG, 2 = Sniper/Binoculars */

    uint32_t prev_buttons = 0;

    while (1) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);

        uint32_t pressed = pad.buttons & ~prev_buttons;
        prev_buttons = pad.buttons;

        /* D-pad Left/Right switches levels for quick testing */
        if (pressed & SCE_CTRL_RIGHT) {
            current_level = (current_level + 1) % NUM_LEVELS;
            px = LEVELS[current_level].spawn_x;
            py = LEVELS[current_level].spawn_y;
            angle = LEVELS[current_level].spawn_angle;
            pitch = 0.0f;
            jump_z = 0.0f;
            jump_vel = 0.0f;
            crouching = 0;
            crouch_offset = 0.0f;
        }
        if (pressed & SCE_CTRL_LEFT) {
            current_level = (current_level - 1 + NUM_LEVELS) % NUM_LEVELS;
            px = LEVELS[current_level].spawn_x;
            py = LEVELS[current_level].spawn_y;
            angle = LEVELS[current_level].spawn_angle;
            pitch = 0.0f;
            jump_z = 0.0f;
            jump_vel = 0.0f;
            crouching = 0;
            crouch_offset = 0.0f;
        }

        /* Square switches active weapon slot */
        if (pressed & SCE_CTRL_SQUARE) {
            active_weapon = (active_weapon == 1) ? 2 : 1;
        }

        /* Jump with Cross (X) when on ground */
        if ((pressed & SCE_CTRL_CROSS) && jump_z == 0.0f) {
            crouching = 0;
            jump_vel = 20.0f;
        }

        /* Crouch toggle with Circle (O) */
        if (pressed & SCE_CTRL_CIRCLE) {
            crouching = !crouching;
        }

        /* Gravity & jump update */
        if (jump_z > 0.0f || jump_vel > 0.0f) {
            jump_z += jump_vel;
            jump_vel -= 1.4f;
            if (jump_z <= 0.0f) {
                jump_z = 0.0f;
                jump_vel = 0.0f;
            }
        }

        /* Smooth crouch camera offset */
        float target_crouch = crouching ? -36.0f : 0.0f;
        crouch_offset += (target_crouch - crouch_offset) * 0.25f;

        /* Zoom with L trigger */
        int zooming = (has_zoom_gear && (pad.buttons & SCE_CTRL_LTRIGGER)) ? 1 : 0;
        float target_fov = zooming ? 0.36f : 1.0471975f;
        float fov_rad = target_fov;

        /* Shoot with R trigger */
        if (pressed & SCE_CTRL_RTRIGGER) {
            shoot_timer = 5;
        }
        if (shoot_timer > 0) {
            shoot_timer--;
        }

        /* Interact / Activate with Triangle */
        if (pressed & SCE_CTRL_TRIANGLE) {
            float check_x = px + cosf(angle) * 1.1f;
            float check_y = py + sinf(angle) * 1.1f;
            int tx = (int)check_x;
            int ty = (int)check_y;
            if (tx >= 0 && tx < MAP_W && ty >= 0 && ty < MAP_H) {
                int tile = LEVELS[current_level].grid[ty][tx];
                if (tile == 3) {
                    current_level = (current_level + 1) % NUM_LEVELS;
                    px = LEVELS[current_level].spawn_x;
                    py = LEVELS[current_level].spawn_y;
                    angle = LEVELS[current_level].spawn_angle;
                    pitch = 0.0f;
                    jump_z = 0.0f;
                    jump_vel = 0.0f;
                    crouching = 0;
                    crouch_offset = 0.0f;
                }
            }
        }

        /* Analog stick movement & look */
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

        /* Right stick turns left/right and looks up/down */
        angle += rx * turn_speed * 1.2f;
        pitch -= ry * look_speed;
        if (pitch > 220.0f) pitch = 220.0f;
        if (pitch < -220.0f) pitch = -220.0f;

        /* Left stick moves forward/back and strafes left/right */
        float forward = -ly;
        float strafe = lx;
        if (pad.buttons & SCE_CTRL_UP)   forward += 1.0f;
        if (pad.buttons & SCE_CTRL_DOWN) forward -= 1.0f;

        float dx = (cosf(angle) * forward - sinf(angle) * strafe) * move_speed;
        float dy = (sinf(angle) * forward + cosf(angle) * strafe) * move_speed;

        if (!is_solid(&LEVELS[current_level], px + dx, py)) px += dx;
        if (!is_solid(&LEVELS[current_level], px, py + dy)) py += dy;

        /* Check exit tile (3) to advance level */
        int mx = (int)px;
        int my = (int)py;
        if (mx >= 0 && mx < MAP_W && my >= 0 && my < MAP_H && LEVELS[current_level].grid[my][mx] == 3) {
            current_level = (current_level + 1) % NUM_LEVELS;
            px = LEVELS[current_level].spawn_x;
            py = LEVELS[current_level].spawn_y;
            angle = LEVELS[current_level].spawn_angle;
            pitch = 0.0f;
            jump_z = 0.0f;
            jump_vel = 0.0f;
            crouching = 0;
            crouch_offset = 0.0f;
        }

        uint32_t *active_fb = fb[buf_idx];
        if (active_fb) {
            render_raycast(
                active_fb,
                &LEVELS[current_level],
                px,
                py,
                angle,
                pitch,
                jump_z + crouch_offset,
                fov_rad,
                zooming,
                shoot_timer > 0
            );

            SceDisplayFrameBuf framebuf;
            framebuf.size = sizeof(SceDisplayFrameBuf);
            framebuf.base = active_fb;
            framebuf.pitch = SCREEN_PITCH;
            framebuf.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
            framebuf.width = SCREEN_W;
            framebuf.height = SCREEN_H;

            sceDisplaySetFrameBuf(&framebuf, SCE_DISPLAY_SETBUF_NEXTFRAME);

            if (fb[1 - buf_idx]) {
                buf_idx = 1 - buf_idx;
            }
        }

        sceDisplayWaitVblankStart();
    }

    sceKernelExitProcess(0);
    return 0;
}
