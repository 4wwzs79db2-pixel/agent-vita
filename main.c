#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <vitaGL.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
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

#define DAM_MIN_X -26.0f
#define DAM_MAX_X  26.0f
#define DAM_MIN_Z -118.0f
#define DAM_MAX_Z  68.0f

#define NUM_WALLS 16
#define NUM_PLATFORMS 6
#define NUM_TARGETS 6
#define NUM_GUARDS 6
#define MAX_VERTS 32768
#define PLAYER_RADIUS 0.65f
#define CONSOLE_RADIUS 4.8f
#define GATE_INTERACT_DIST 2.8f
#define GATE_AUTOCLOSE_DIST 4.6f

#define AUDIO_SAMPLE_RATE 48000
#define AUDIO_GRAIN 1024

typedef struct {
    float x, z;
    float sx, sy, sz;
    float r, g, b;
    bool solid;
} WallBox;

typedef struct {
    float x, z;
    float sx, sz;
    float top_y;
    float r, g, b;
} PlatformBox;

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

typedef enum {
    GUARD_PATROL = 0,
    GUARD_ALERT,
    GUARD_DEAD
} GuardState;

typedef struct {
    float x, y, z;
    float patrol_min_x, patrol_max_x;
    float patrol_dir;
    float speed;
    float yaw;
    float walk_phase;
    float hit_flash;
    float fall_angle;
    int hp;
    GuardState state;
} Guard;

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

typedef struct {
    const char *name;
    float base_x, y, z;
    float slide_offset;
    float slide_max;
    float width;
    float height;
    float thickness;
    float trigger_radius;
    bool is_open;
    bool was_open;
} SlidingGate;

typedef struct {
    int audio_port;
    SceUID thread_id;
    volatile int running;

    volatile float shot_env;
    volatile float punch_env;
    volatile float hit_env;
    volatile float headshot_env;
    volatile float console_env;
    volatile float console_freq;
    volatile float jump_env;
    volatile float crouch_env;
    volatile float land_env;
    volatile float door_env;
    volatile float door_freq;

    unsigned int noise_seed;
    float punch_phase;
    float punch_freq;
    float noise_lp;
    float hit_phase;
    float headshot_phase;
    float console_phase;
    float jump_phase;
    float jump_freq;
    float crouch_phase;
    float crouch_freq;
    float land_phase;
    float land_freq;
    float land_lp;
    float door_phase;
    float door_lp;
} AudioEngine;

static WallBox walls[NUM_WALLS];
static PlatformBox platforms[NUM_PLATFORMS];
static Target targets[NUM_TARGETS];
static Guard guards[NUM_GUARDS];
static Player player;
static ConsoleNode console_node;
static SlidingGate gates[2];
static float world_time = 0.0f;
static AudioEngine audio_engine;

static float vert_buf[MAX_VERTS * 3];
static float color_buf[MAX_VERTS * 3];
static int vert_count = 0;

static float fast_noise(unsigned int *seed) {
    *seed = (*seed) * 1664525u + 1013904223u;
    return (((*seed) >> 8) & 0xFFFF) / 32768.0f - 1.0f;
}

static int audio_thread_entry(SceSize args, void *argp) {
    (void)args;
    (void)argp;

    int16_t buf[AUDIO_GRAIN * 2];

    while (audio_engine.running) {
        if (audio_engine.audio_port < 0) {
            sceKernelDelayThread(10000);
            continue;
        }

        float shot_env = audio_engine.shot_env;
        float punch_env = audio_engine.punch_env;
        float punch_freq = audio_engine.punch_freq;
        float noise_lp = audio_engine.noise_lp;
        float hit_env = audio_engine.hit_env;
        float headshot_env = audio_engine.headshot_env;
        float console_env = audio_engine.console_env;
        float console_freq = audio_engine.console_freq;
        float jump_env = audio_engine.jump_env;
        float jump_freq = audio_engine.jump_freq;
        float crouch_env = audio_engine.crouch_env;
        float crouch_freq = audio_engine.crouch_freq;
        float land_env = audio_engine.land_env;
        float land_freq = audio_engine.land_freq;
        float land_lp = audio_engine.land_lp;
        float door_env = audio_engine.door_env;
        float door_freq = audio_engine.door_freq;
        float door_lp = audio_engine.door_lp;

        for (int i = 0; i < AUDIO_GRAIN; i++) {
            float sample = 0.0f;

            if (punch_env > 0.0005f) {
                sample += sinf(audio_engine.punch_phase) * punch_env * 0.85f;
                audio_engine.punch_phase += (2.0f * 3.14159265f * punch_freq) / AUDIO_SAMPLE_RATE;
                if (audio_engine.punch_phase > 6.2831853f) audio_engine.punch_phase -= 6.2831853f;
                punch_freq = 42.0f + (punch_freq - 42.0f) * 0.9965f;
                punch_env *= 0.9988f;
            }

            if (shot_env > 0.0005f) {
                float raw_noise = fast_noise(&audio_engine.noise_seed);
                noise_lp += (raw_noise - noise_lp) * 0.28f;
                sample += noise_lp * shot_env * 0.95f;
                shot_env *= 0.99962f;
            }

            if (jump_env > 0.0005f) {
                sample += sinf(audio_engine.jump_phase) * jump_env * 0.22f;
                audio_engine.jump_phase += (2.0f * 3.14159265f * jump_freq) / AUDIO_SAMPLE_RATE;
                if (audio_engine.jump_phase > 6.2831853f) audio_engine.jump_phase -= 6.2831853f;
                jump_freq += 2.2f;
                jump_env *= 0.9985f;
            }

            if (crouch_env > 0.0005f) {
                sample += sinf(audio_engine.crouch_phase) * crouch_env * 0.16f;
                audio_engine.crouch_phase += (2.0f * 3.14159265f * crouch_freq) / AUDIO_SAMPLE_RATE;
                if (audio_engine.crouch_phase > 6.2831853f) audio_engine.crouch_phase -= 6.2831853f;
                crouch_env *= 0.9982f;
            }

            if (land_env > 0.0005f) {
                float raw_noise = fast_noise(&audio_engine.noise_seed);
                land_lp += (raw_noise - land_lp) * 0.08f;
                float thud = sinf(audio_engine.land_phase) * 0.85f + land_lp * 0.35f;
                sample += thud * land_env * 0.55f;
                audio_engine.land_phase += (2.0f * 3.14159265f * land_freq) / AUDIO_SAMPLE_RATE;
                if (audio_engine.land_phase > 6.2831853f) audio_engine.land_phase -= 6.2831853f;
                land_freq = 36.0f + (land_freq - 36.0f) * 0.994f;
                land_env *= 0.9978f;
            }

            if (door_env > 0.0005f) {
                float raw_noise = fast_noise(&audio_engine.noise_seed);
                door_lp += (raw_noise - door_lp) * 0.12f;
                float rumble = sinf(audio_engine.door_phase) * 0.65f + door_lp * 0.55f;
                sample += rumble * door_env * 0.48f;
                audio_engine.door_phase += (2.0f * 3.14159265f * door_freq) / AUDIO_SAMPLE_RATE;
                if (audio_engine.door_phase > 6.2831853f) audio_engine.door_phase -= 6.2831853f;
                door_freq = 58.0f + (door_freq - 58.0f) * 0.9975f;
                door_env *= 0.99945f;
            }

            if (hit_env > 0.0005f) {
                sample += sinf(audio_engine.hit_phase) * hit_env * 0.35f;
                audio_engine.hit_phase += (2.0f * 3.14159265f * 1350.0f) / AUDIO_SAMPLE_RATE;
                if (audio_engine.hit_phase > 6.2831853f) audio_engine.hit_phase -= 6.2831853f;
                hit_env *= 0.9986f;
            }

            if (headshot_env > 0.0005f) {
                sample += sinf(audio_engine.headshot_phase) * headshot_env * 0.42f;
                audio_engine.headshot_phase += (2.0f * 3.14159265f * 2250.0f) / AUDIO_SAMPLE_RATE;
                if (audio_engine.headshot_phase > 6.2831853f) audio_engine.headshot_phase -= 6.2831853f;
                headshot_env *= 0.9982f;
            }

            if (console_env > 0.0005f) {
                sample += sinf(audio_engine.console_phase) * console_env * 0.25f;
                audio_engine.console_phase += (2.0f * 3.14159265f * console_freq) / AUDIO_SAMPLE_RATE;
                if (audio_engine.console_phase > 6.2831853f) audio_engine.console_phase -= 6.2831853f;
                console_env *= 0.9992f;
            }

            sample = tanhf(sample * 1.45f);
            int16_t s = (int16_t)(sample * 18000.0f);
            buf[i * 2 + 0] = s;
            buf[i * 2 + 1] = s;
        }

        audio_engine.shot_env = shot_env;
        audio_engine.punch_env = punch_env;
        audio_engine.punch_freq = punch_freq;
        audio_engine.noise_lp = noise_lp;
        audio_engine.hit_env = hit_env;
        audio_engine.headshot_env = headshot_env;
        audio_engine.console_env = console_env;
        audio_engine.jump_env = jump_env;
        audio_engine.jump_freq = jump_freq;
        audio_engine.crouch_env = crouch_env;
        audio_engine.land_env = land_env;
        audio_engine.land_freq = land_freq;
        audio_engine.land_lp = land_lp;
        audio_engine.door_env = door_env;
        audio_engine.door_freq = door_freq;
        audio_engine.door_lp = door_lp;

        sceAudioOutOutput(audio_engine.audio_port, buf);
    }

    return sceKernelExitDeleteThread(0);
}

static void audio_init(void) {
    memset(&audio_engine, 0, sizeof(audio_engine));
    audio_engine.noise_seed = 0x5A17C0DEu;
    audio_engine.console_freq = 660.0f;
    audio_engine.punch_freq = 195.0f;
    audio_engine.jump_freq = 170.0f;
    audio_engine.crouch_freq = 140.0f;
    audio_engine.land_freq = 115.0f;
    audio_engine.door_freq = 92.0f;

    audio_engine.audio_port = sceAudioOutOpenPort(
        SCE_AUDIO_OUT_PORT_TYPE_BGM,
        AUDIO_GRAIN,
        AUDIO_SAMPLE_RATE,
        SCE_AUDIO_OUT_MODE_STEREO
    );
    if (audio_engine.audio_port < 0) return;

    int vols[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
    sceAudioOutSetVolume(
        audio_engine.audio_port,
        SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH,
        vols
    );

    audio_engine.running = 1;
    audio_engine.thread_id = sceKernelCreateThread(
        "agent_audio_thread",
        audio_thread_entry,
        0x10000100,
        0x4000,
        0,
        0,
        NULL
    );

    if (audio_engine.thread_id >= 0) {
        sceKernelStartThread(audio_engine.thread_id, 0, NULL);
    } else {
        audio_engine.running = 0;
        sceAudioOutReleasePort(audio_engine.audio_port);
        audio_engine.audio_port = -1;
    }
}

static void audio_shutdown(void) {
    audio_engine.running = 0;
    if (audio_engine.thread_id >= 0) {
        sceKernelWaitThreadEnd(audio_engine.thread_id, NULL, NULL);
        sceKernelDeleteThread(audio_engine.thread_id);
        audio_engine.thread_id = -1;
    }
    if (audio_engine.audio_port >= 0) {
        sceAudioOutReleasePort(audio_engine.audio_port);
        audio_engine.audio_port = -1;
    }
}

static void audio_play_shot(void) {
    audio_engine.shot_env = 1.0f;
    audio_engine.punch_env = 1.0f;
    audio_engine.punch_freq = 195.0f;
    audio_engine.punch_phase = 0.0f;
}

static void audio_play_hit(bool headshot) {
    if (headshot) {
        audio_engine.headshot_env = 1.0f;
        audio_engine.headshot_phase = 0.0f;
    } else {
        audio_engine.hit_env = 1.0f;
        audio_engine.hit_phase = 0.0f;
    }
}

static void audio_play_console(bool active) {
    audio_engine.console_freq = active ? 880.0f : 440.0f;
    audio_engine.console_env = 0.9f;
    audio_engine.console_phase = 0.0f;
}

static void audio_play_jump(void) {
    audio_engine.jump_freq = 170.0f;
    audio_engine.jump_phase = 0.0f;
    audio_engine.jump_env = 0.85f;
}

static void audio_play_crouch(bool crouching) {
    audio_engine.crouch_freq = crouching ? 120.0f : 210.0f;
    audio_engine.crouch_phase = 0.0f;
    audio_engine.crouch_env = 0.85f;
}

static void audio_play_land(float impact_scale) {
    if (impact_scale < 0.25f) impact_scale = 0.25f;
    if (impact_scale > 1.0f) impact_scale = 1.0f;
    audio_engine.land_freq = 115.0f;
    audio_engine.land_phase = 0.0f;
    audio_engine.land_env = impact_scale;
}

static void audio_play_door(bool opening) {
    audio_engine.door_freq = opening ? 110.0f : 72.0f;
    audio_engine.door_phase = 0.0f;
    audio_engine.door_env = 0.90f;
}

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

static void push_box_yaw(float cx, float cy, float cz, float sx, float sy, float sz,
                         float yaw_rad, float r, float g, float b) {
    float c = cosf(yaw_rad);
    float s = sinf(yaw_rad);
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;

    float local_corners[8][3] = {
        {-hx, -hy,  hz}, { hx, -hy,  hz}, { hx,  hy,  hz}, {-hx,  hy,  hz},
        {-hx, -hy, -hz}, { hx, -hy, -hz}, { hx,  hy, -hz}, {-hx,  hy, -hz},
    };
    float w[8][3];
    for (int i = 0; i < 8; i++) {
        float lx = local_corners[i][0];
        float ly = local_corners[i][1];
        float lz = local_corners[i][2];
        w[i][0] = cx + lx * c + lz * s;
        w[i][1] = cy + ly;
        w[i][2] = cz - lx * s + lz * c;
    }

    int faces[6][4] = {
        {0, 1, 2, 3},
        {5, 4, 7, 6},
        {4, 0, 3, 7},
        {1, 5, 6, 2},
        {3, 2, 6, 7},
        {4, 5, 1, 0},
    };
    float shades[6] = {1.0f, 0.85f, 0.90f, 0.90f, 1.08f, 0.70f};
    for (int f = 0; f < 6; f++) {
        float sh = shades[f];
        int *idx = faces[f];
        push_quad_3d(w[idx[0]][0], w[idx[0]][1], w[idx[0]][2],
                     w[idx[1]][0], w[idx[1]][1], w[idx[1]][2],
                     w[idx[2]][0], w[idx[2]][1], w[idx[2]][2],
                     w[idx[3]][0], w[idx[3]][1], w[idx[3]][2],
                     r * sh, g * sh, b * sh);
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

static void push_out_box(float wx, float wz, float sx, float sz) {
    float hx = sx * 0.5f;
    float hz = sz * 0.5f;
    float closest_x = wx + fmaxf(-hx, fminf(hx, player.x - wx));
    float closest_z = wz + fmaxf(-hz, fminf(hz, player.z - wz));

    float dx = player.x - closest_x;
    float dz = player.z - closest_z;
    float dist2 = dx * dx + dz * dz;

    if (dist2 < PLAYER_RADIUS * PLAYER_RADIUS) {
        float dist = sqrtf(dist2);
        if (dist > 0.0001f) {
            float push = (PLAYER_RADIUS - dist) / dist;
            player.x += dx * push;
            player.z += dz * push;
        } else {
            player.z += PLAYER_RADIUS;
        }
    }
}

static float get_platform_height_at(float x, float z) {
    float best = 0.0f;
    for (int i = 0; i < NUM_PLATFORMS; i++) {
        const PlatformBox *p = &platforms[i];
        float hx = p->sx * 0.5f + PLAYER_RADIUS * 0.35f;
        float hz = p->sz * 0.5f + PLAYER_RADIUS * 0.35f;
        if (fabsf(x - p->x) <= hx && fabsf(z - p->z) <= hz) {
            if (p->top_y > best) best = p->top_y;
        }
    }
    return best;
}

static float get_ground_height_at(float x, float z) {
    float base_y = 0.0f;

    if (z >= 18.0f && z <= 28.0f && fabsf(x) <= 7.0f) {
        float t = (z - 18.0f) / 10.0f;
        base_y = -1.2f + t * 1.2f;
    } else if (z > 28.0f && z <= 46.0f && fabsf(x) <= 9.5f) {
        base_y = -1.2f;
    }

    float plat_y = get_platform_height_at(x, z);
    if (plat_y > base_y) base_y = plat_y;
    return base_y;
}

static void resolve_wall_collisions(void) {
    float feet_y = player.y - player.eye_height;

    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < NUM_WALLS; i++) {
            const WallBox *w = &walls[i];
            if (!w->solid) continue;
            push_out_box(w->x, w->z, w->sx, w->sz);
        }

        for (int i = 0; i < NUM_PLATFORMS; i++) {
            const PlatformBox *p = &platforms[i];
            if (feet_y < p->top_y - 0.35f) {
                push_out_box(p->x, p->z, p->sx, p->sz);
            }
        }

        for (int g = 0; g < 2; g++) {
            const SlidingGate *gate = &gates[g];
            if (gate->slide_offset < gate->slide_max * 0.85f) {
                float gx = gate->base_x + gate->slide_offset;
                push_out_box(gx, gate->z, gate->width, gate->thickness);
            }
        }
    }
}

static void activate_nearby_gate(void) {
    for (int g = 0; g < 2; g++) {
        SlidingGate *gate = &gates[g];
        float dx = player.x - gate->base_x;
        float dz = player.z - gate->z;
        float dist = sqrtf(dx * dx + dz * dz);

        if (dist <= gate->trigger_radius) {
            gate->is_open = !gate->is_open;
            if (gate->is_open != gate->was_open) {
                audio_play_door(gate->is_open);
                gate->was_open = gate->is_open;
            }
            player.action_flash = 0.25f;
            break;
        }
    }
}

static void update_gates(float dt) {
    for (int g = 0; g < 2; g++) {
        SlidingGate *gate = &gates[g];
        float dx = player.x - gate->base_x;
        float dz = player.z - gate->z;
        float dist = sqrtf(dx * dx + dz * dz);

        if (gate->is_open && dist > GATE_AUTOCLOSE_DIST) {
            gate->is_open = false;
            if (gate->is_open != gate->was_open) {
                audio_play_door(false);
                gate->was_open = false;
            }
        }

        float target = gate->is_open ? gate->slide_max : 0.0f;
        float speed = 4.6f;
        if (gate->slide_offset < target) {
            gate->slide_offset += speed * dt;
            if (gate->slide_offset > target) gate->slide_offset = target;
        } else if (gate->slide_offset > target) {
            gate->slide_offset -= speed * dt;
            if (gate->slide_offset < target) gate->slide_offset = target;
        }
    }
}

static void update_guards(float dt) {
    for (int i = 0; i < NUM_GUARDS; i++) {
        Guard *gd = &guards[i];
        if (gd->hit_flash > 0.0f) {
            gd->hit_flash -= dt;
            if (gd->hit_flash < 0.0f) gd->hit_flash = 0.0f;
        }

        if (gd->state == GUARD_DEAD) {
            if (gd->fall_angle < 1.35f) {
                gd->fall_angle += dt * 4.5f;
                if (gd->fall_angle > 1.35f) gd->fall_angle = 1.35f;
            }
            continue;
        }

        float dx = player.x - gd->x;
        float dz = player.z - gd->z;
        float dist = sqrtf(dx * dx + dz * dz);

        if (dist <= 38.0f) {
            gd->state = GUARD_ALERT;
            gd->yaw = atan2f(-dx, -dz);
            float strafe = sinf(world_time * 2.2f + i * 1.4f) * 3.4f * dt;
            float next_x = gd->x + strafe;
            if (next_x >= gd->patrol_min_x && next_x <= gd->patrol_max_x) {
                gd->x = next_x;
                gd->walk_phase += dt * 9.0f;
            }
        } else {
            gd->state = GUARD_PATROL;
            gd->x += gd->patrol_dir * gd->speed * dt;
            if (gd->x >= gd->patrol_max_x) {
                gd->x = gd->patrol_max_x;
                gd->patrol_dir = -1.0f;
            } else if (gd->x <= gd->patrol_min_x) {
                gd->x = gd->patrol_min_x;
                gd->patrol_dir = 1.0f;
            }
            gd->yaw = (gd->patrol_dir > 0.0f) ? 1.5708f : -1.5708f;
            gd->walk_phase += dt * 6.5f;
        }

        gd->y = get_ground_height_at(gd->x, gd->z);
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

static void init_dam_level(void) {
    world_time = 0.0f;
    memset(&player, 0, sizeof(player));
    player.x = 0.0f;
    player.eye_height = 2.0f;
    player.y = player.eye_height;
    player.z = 58.0f;
    player.max_health = 100.0f;
    player.health = 100.0f;
    player.grounded = true;

    console_node.x = 0.0f;
    console_node.y = 1.0f;
    console_node.z = -7.0f;
    console_node.radius = CONSOLE_RADIUS;
    console_node.active = false;

    gates[0].name = "SOUTH_GATE";
    gates[0].base_x = 0.0f;
    gates[0].y = 2.6f;
    gates[0].z = 10.0f;
    gates[0].slide_offset = 0.0f;
    gates[0].slide_max = 8.4f;
    gates[0].width = 8.6f;
    gates[0].height = 5.2f;
    gates[0].thickness = 1.2f;
    gates[0].trigger_radius = GATE_INTERACT_DIST;
    gates[0].is_open = false;
    gates[0].was_open = false;

    gates[1].name = "NORTH_GATE";
    gates[1].base_x = 0.0f;
    gates[1].y = 2.6f;
    gates[1].z = -25.0f;
    gates[1].slide_offset = 0.0f;
    gates[1].slide_max = 8.4f;
    gates[1].width = 8.6f;
    gates[1].height = 5.2f;
    gates[1].thickness = 1.2f;
    gates[1].trigger_radius = GATE_INTERACT_DIST;
    gates[1].is_open = false;
    gates[1].was_open = false;

    WallBox wall_defs[NUM_WALLS] = {
        {-8.4f,  10.0f,  8.4f, 6.2f, 1.4f, 0.36f, 0.40f, 0.44f, true},
        { 8.4f,  10.0f,  8.4f, 6.2f, 1.4f, 0.36f, 0.40f, 0.44f, true},

        {-8.4f, -25.0f,  8.4f, 6.2f, 1.4f, 0.36f, 0.40f, 0.44f, true},
        { 8.4f, -25.0f,  8.4f, 6.2f, 1.4f, 0.36f, 0.40f, 0.44f, true},

        {-12.5f, -7.5f,  1.4f, 6.2f, 36.4f, 0.33f, 0.37f, 0.41f, true},
        { 12.5f, -7.5f,  1.4f, 6.2f, 36.4f, 0.33f, 0.37f, 0.41f, true},

        {-8.4f,  10.0f,  8.4f, 0.7f, 2.2f, 0.22f, 0.25f, 0.29f, false},
        { 8.4f,  10.0f,  8.4f, 0.7f, 2.2f, 0.22f, 0.25f, 0.29f, false},
        {-8.4f, -25.0f,  8.4f, 0.7f, 2.2f, 0.22f, 0.25f, 0.29f, false},
        { 8.4f, -25.0f,  8.4f, 0.7f, 2.2f, 0.22f, 0.25f, 0.29f, false},

        { -6.2f, -7.5f,  3.2f, 1.2f, 1.1f, 0.30f, 0.34f, 0.38f, true},
        {  6.2f, -7.5f,  3.2f, 1.2f, 1.1f, 0.30f, 0.34f, 0.38f, true},

        {-14.0f, -56.0f, 7.0f, 1.5f, 1.5f, 0.46f, 0.42f, 0.26f, true},
        { 14.0f, -56.0f, 7.0f, 1.5f, 1.5f, 0.46f, 0.42f, 0.26f, true},

        {-24.5f, -96.0f, 3.2f, 9.0f, 3.2f, 0.28f, 0.32f, 0.36f, true},
        { 24.5f, -96.0f, 3.2f, 9.0f, 3.2f, 0.28f, 0.32f, 0.36f, true},
    };
    memcpy(walls, wall_defs, sizeof(wall_defs));

    PlatformBox plat_defs[NUM_PLATFORMS] = {
        { -8.2f,  -1.0f, 4.2f, 3.6f, 1.15f, 0.44f, 0.39f, 0.24f},
        {  8.2f,  -1.0f, 4.2f, 3.6f, 1.15f, 0.44f, 0.39f, 0.24f},
        {-19.0f,  -7.5f, 5.2f, 5.0f, 1.35f, 0.48f, 0.43f, 0.26f},
        { 19.0f,  -7.5f, 5.2f, 5.0f, 1.35f, 0.48f, 0.43f, 0.26f},
        {-14.5f, -40.0f, 5.5f, 4.5f, 1.25f, 0.44f, 0.39f, 0.24f},
        { 14.5f, -40.0f, 5.5f, 4.5f, 1.25f, 0.44f, 0.39f, 0.24f},
    };
    memcpy(platforms, plat_defs, sizeof(plat_defs));

    float target_coords[NUM_TARGETS][3] = {
        {-13.0f, 2.5f,   28.0f},
        { 13.0f, 2.5f,   24.0f},
        { -7.5f, 2.3f,  -15.0f},
        {  7.5f, 2.3f,  -15.0f},
        {  0.0f, 3.1f,  -72.0f},
        {  0.0f, 3.6f, -108.0f},
    };

    for (int i = 0; i < NUM_TARGETS; i++) {
        targets[i].base_x = target_coords[i][0];
        targets[i].base_y = target_coords[i][1];
        targets[i].z      = target_coords[i][2];
        targets[i].x      = targets[i].base_x;
        targets[i].y      = targets[i].base_y;
        targets[i].move_amp_x = 2.6f + (i % 3) * 1.1f;
        targets[i].move_speed = 1.0f + (i % 4) * 0.2f;
        targets[i].move_phase = i * 0.85f;
        targets[i].bob_amp_y  = (i % 2 == 0) ? 0.35f : 0.0f;
        targets[i].radius = 1.55f;
        targets[i].hit = false;
        targets[i].hit_timer = 0.0f;
    }

    struct { float x, z, min_x, max_x, speed; } guard_defs[NUM_GUARDS] = {
        {  0.0f,  26.0f, -14.0f,  14.0f, 3.2f},
        { -5.0f,   2.0f,  -9.8f,  -3.5f, 2.6f},
        {  5.0f, -16.0f,   3.5f,   9.8f, 2.6f},
        {-19.0f,  -7.5f, -23.0f, -15.5f, 2.4f},
        { 19.0f,  -7.5f,  15.5f,  23.0f, 2.4f},
        {  0.0f, -66.0f, -18.0f,  18.0f, 3.6f},
    };

    for (int i = 0; i < NUM_GUARDS; i++) {
        guards[i].x = guard_defs[i].x;
        guards[i].z = guard_defs[i].z;
        guards[i].y = get_ground_height_at(guards[i].x, guards[i].z);
        guards[i].patrol_min_x = guard_defs[i].min_x;
        guards[i].patrol_max_x = guard_defs[i].max_x;
        guards[i].patrol_dir = (i % 2 == 0) ? 1.0f : -1.0f;
        guards[i].speed = guard_defs[i].speed;
        guards[i].yaw = (guards[i].patrol_dir > 0.0f) ? 1.5708f : -1.5708f;
        guards[i].walk_phase = i * 1.1f;
        guards[i].hit_flash = 0.0f;
        guards[i].fall_angle = 0.0f;
        guards[i].hp = 100;
        guards[i].state = GUARD_PATROL;
    }
}

static void setup_dam_atmosphere(void) {
    glClearColor(0.18f, 0.27f, 0.33f, 1.0f);

    GLfloat fog_color[4] = {0.18f, 0.27f, 0.33f, 1.0f};
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogfv(GL_FOG_COLOR, fog_color);
    glFogf(GL_FOG_START, 22.0f);
    glFogf(GL_FOG_END, 195.0f);
}

static void draw_horizon_mountains(void) {
    mesh_reset();

    static const float back_peaks[9][4] = {
        {-150.0f, -195.0f, 78.0f, 44.0f},
        { -95.0f, -205.0f, 92.0f, 58.0f},
        { -42.0f, -198.0f, 74.0f, 39.0f},
        {   5.0f, -210.0f, 96.0f, 62.0f},
        {  62.0f, -200.0f, 84.0f, 46.0f},
        { 125.0f, -206.0f, 94.0f, 55.0f},
        { 178.0f, -194.0f, 76.0f, 41.0f},
        {-205.0f, -182.0f, 82.0f, 48.0f},
        { 225.0f, -182.0f, 82.0f, 47.0f},
    };

    for (int i = 0; i < 9; i++) {
        float cx = back_peaks[i][0];
        float cz = back_peaks[i][1];
        float w  = back_peaks[i][2];
        float h  = back_peaks[i][3];
        float hw = w * 0.5f;

        push_vertex(cx, h, cz, 0.17f, 0.25f, 0.30f);
        push_vertex(cx - hw, -12.0f, cz + 14.0f, 0.11f, 0.17f, 0.22f);
        push_vertex(cx + hw, -12.0f, cz + 14.0f, 0.13f, 0.20f, 0.25f);

        if (h > 50.0f) {
            push_vertex(cx, h, cz, 0.34f, 0.43f, 0.48f);
            push_vertex(cx - hw * 0.26f, h * 0.68f, cz + 3.0f, 0.18f, 0.26f, 0.31f);
            push_vertex(cx + hw * 0.26f, h * 0.68f, cz + 3.0f, 0.20f, 0.28f, 0.33f);
        }

        if (vert_count > MAX_VERTS - 128) mesh_flush();
    }

    for (int s = -2; s <= 2; s++) {
        float sz = s * 68.0f - 45.0f;
        float sh = 24.0f + (float)((s + 2) % 3) * 9.0f;

        push_vertex(-155.0f, sh, sz, 0.14f, 0.21f, 0.26f);
        push_vertex(-155.0f, -12.0f, sz - 42.0f, 0.09f, 0.15f, 0.19f);
        push_vertex(-155.0f, -12.0f, sz + 42.0f, 0.10f, 0.16f, 0.21f);

        push_vertex( 155.0f, sh, sz, 0.14f, 0.21f, 0.26f);
        push_vertex( 155.0f, -12.0f, sz + 42.0f, 0.10f, 0.16f, 0.21f);
        push_vertex( 155.0f, -12.0f, sz - 42.0f, 0.09f, 0.15f, 0.19f);
    }

    mesh_flush();
}

static void draw_dam_and_water(void) {
    mesh_reset();

    push_box(-95.0f, -2.9f, -25.0f, 140.0f, 0.4f, 280.0f, 0.04f, 0.12f, 0.18f);
    push_box( 95.0f, -2.9f, -25.0f, 140.0f, 0.4f, 280.0f, 0.04f, 0.12f, 0.18f);

    float span_z = DAM_MAX_Z - DAM_MIN_Z;
    float mid_z  = (DAM_MAX_Z + DAM_MIN_Z) * 0.5f;

    push_box(DAM_MIN_X - 1.2f, -2.42f, mid_z, 2.4f, 0.16f, span_z, 0.24f, 0.36f, 0.42f);
    push_box(DAM_MAX_X + 1.2f, -2.42f, mid_z, 2.4f, 0.16f, span_z, 0.24f, 0.36f, 0.42f);

    push_box(0.0f, -1.75f, mid_z, DAM_MAX_X - DAM_MIN_X, 3.5f, span_z, 0.21f, 0.24f, 0.27f);
    push_box(0.0f,  0.03f, mid_z, DAM_MAX_X - DAM_MIN_X - 1.6f, 0.08f, span_z, 0.14f, 0.16f, 0.19f);

    push_box(0.0f, -1.65f, 37.0f, 19.0f, 0.7f, 18.0f, 0.16f, 0.19f, 0.22f);
    for (int s = 0; s < 5; s++) {
        float frac = (float)s / 4.0f;
        float sz = 18.0f + frac * 10.0f;
        float sy = -1.2f + frac * 1.2f;
        push_box(0.0f, sy * 0.5f - 0.35f, sz, 14.0f, sy + 0.7f, 2.2f, 0.25f, 0.28f, 0.32f);
        push_box(0.0f, sy - 0.02f, sz + 0.95f, 14.0f, 0.08f, 0.25f, 0.58f, 0.44f, 0.16f);
    }

    for (float z = DAM_MIN_Z; z <= DAM_MAX_Z; z += 6.0f) {
        push_box(DAM_MIN_X, 0.65f, z, 0.45f, 1.3f, 0.45f, 0.26f, 0.29f, 0.33f);
        push_box(DAM_MAX_X, 0.65f, z, 0.45f, 1.3f, 0.45f, 0.26f, 0.29f, 0.33f);
    }
    push_box(DAM_MIN_X, 1.25f, mid_z, 0.20f, 0.14f, span_z, 0.78f, 0.52f, 0.14f);
    push_box(DAM_MAX_X, 1.25f, mid_z, 0.20f, 0.14f, span_z, 0.78f, 0.52f, 0.14f);

    for (int i = 0; i < NUM_WALLS; i++) {
        const WallBox *w = &walls[i];
        push_box(w->x, w->sy * 0.5f, w->z, w->sx, w->sy, w->sz, w->r, w->g, w->b);

        if (w->solid && w->sy >= 5.0f) {
            push_box(w->x, 0.35f, w->z, w->sx + 0.14f, 0.7f, w->sz + 0.14f, 0.13f, 0.15f, 0.18f);
            push_box(w->x, 3.6f, w->z, w->sx + 0.10f, 1.0f, w->sz + 0.10f, 0.09f, 0.15f, 0.20f);
            push_box(w->x, w->sy + 0.18f, w->z, w->sx + 0.32f, 0.36f, w->sz + 0.32f, 0.18f, 0.20f, 0.24f);
        }
        if (vert_count > MAX_VERTS - 512) mesh_flush();
    }

    for (int i = 0; i < NUM_PLATFORMS; i++) {
        const PlatformBox *p = &platforms[i];
        push_box(p->x, p->top_y * 0.5f, p->z, p->sx, p->top_y, p->sz, p->r, p->g, p->b);
        push_box(p->x, p->top_y + 0.03f, p->z, p->sx - 0.25f, 0.06f, p->sz - 0.25f,
                 p->r * 1.18f, p->g * 1.18f, p->b * 1.18f);
    }

    for (int g = 0; g < 2; g++) {
        const SlidingGate *gate = &gates[g];
        float gx = gate->base_x + gate->slide_offset;
        if (gate->is_open) {
            push_box(gx, gate->y, gate->z, gate->width, gate->height, gate->thickness,
                     0.14f, 0.52f, 0.60f);
        } else {
            push_box(gx, gate->y, gate->z, gate->width, gate->height, gate->thickness,
                     0.46f, 0.25f, 0.14f);
        }
        push_box(gx, 1.1f, gate->z, gate->width + 0.12f, 0.28f, gate->thickness + 0.12f,
                 0.82f, 0.62f, 0.14f);
    }

    mesh_flush();
}

static void draw_guards(void) {
    mesh_reset();

    for (int i = 0; i < NUM_GUARDS; i++) {
        const Guard *gd = &guards[i];
        float c = cosf(gd->yaw);
        float s = sinf(gd->yaw);

        float swing = (gd->state == GUARD_DEAD) ? 0.0f : sinf(gd->walk_phase) * 0.36f;
        float lift_y = (gd->state == GUARD_DEAD) ? -1.45f : 0.0f;
        float base_y = gd->y + lift_y;

        float body_r = (gd->hit_flash > 0.0f) ? 1.0f : 0.22f;
        float body_g = (gd->hit_flash > 0.0f) ? 0.92f : 0.26f;
        float body_b = (gd->hit_flash > 0.0f) ? 0.45f : 0.23f;

        /* Ben (2 stk.) */
        for (int side = -1; side <= 1; side += 2) {
            float lx = side * 0.22f;
            float lz = (side < 0) ? swing : -swing;
            float wx = gd->x + lx * c + lz * s;
            float wz = gd->z - lx * s + lz * c;
            push_box_yaw(wx, base_y + 0.52f, wz, 0.24f, 1.04f, 0.26f, gd->yaw, 0.14f, 0.16f, 0.18f);
        }

        /* Krop / vest */
        push_box_yaw(gd->x, base_y + 1.48f, gd->z, 0.72f, 0.92f, 0.42f, gd->yaw, body_r, body_g, body_b);

        /* Våben-arm + riffel */
        float arm_x = gd->x + 0.44f * c - 0.25f * s;
        float arm_z = gd->z - 0.44f * s - 0.25f * c;
        push_box_yaw(arm_x, base_y + 1.56f, arm_z, 0.20f, 0.22f, 0.78f, gd->yaw, 0.12f, 0.13f, 0.15f);

        /* Hoved + hjelm */
        float head_y = (gd->state == GUARD_DEAD) ? (base_y + 1.15f) : (base_y + 2.24f);
        float head_r = (gd->hit_flash > 0.0f) ? 1.0f : 0.84f;
        float head_g = (gd->hit_flash > 0.0f) ? 0.95f : 0.68f;
        float head_b = (gd->hit_flash > 0.0f) ? 0.60f : 0.56f;
        push_box_yaw(gd->x, head_y, gd->z, 0.44f, 0.46f, 0.44f, gd->yaw, head_r, head_g, head_b);

        if (gd->state != GUARD_DEAD) {
            float helm_r = (gd->state == GUARD_ALERT) ? 0.86f : 0.18f;
            float helm_g = (gd->state == GUARD_ALERT) ? 0.24f : 0.21f;
            float helm_b = (gd->state == GUARD_ALERT) ? 0.18f : 0.25f;
            push_box_yaw(gd->x, head_y + 0.25f, gd->z, 0.50f, 0.18f, 0.50f, gd->yaw, helm_r, helm_g, helm_b);
        }

        if (vert_count > MAX_VERTS - 512) mesh_flush();
    }

    mesh_flush();
}

static void draw_console_node(void) {
    mesh_reset();
    push_box(console_node.x, 0.55f, console_node.z, 1.6f, 1.1f, 1.3f, 0.24f, 0.27f, 0.32f);
    if (console_node.active) {
        push_box(console_node.x, 1.75f, console_node.z, 1.0f, 0.9f, 0.85f, 0.15f, 0.90f, 0.95f);
    } else {
        push_box(console_node.x, 1.75f, console_node.z, 1.0f, 0.9f, 0.85f, 0.92f, 0.36f, 0.18f);
    }
    mesh_flush();
}

static void draw_targets(void) {
    mesh_reset();
    for (int i = 0; i < NUM_TARGETS; i++) {
        const Target *tg = &targets[i];
        float post_h = tg->base_y;
        push_box(tg->base_x, post_h * 0.5f, tg->z, 0.28f, post_h, 0.28f, 0.45f, 0.45f, 0.50f);

        float rail_w = tg->move_amp_x * 2.0f + 0.8f;
        push_box(tg->base_x, post_h, tg->z, rail_w, 0.16f, 0.16f, 0.35f, 0.38f, 0.42f);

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

static bool ray_hits_sphere(float ox, float oy, float oz,
                            float dx, float dy, float dz,
                            float cx, float cy, float cz, float radius,
                            float *out_t) {
    float oc_x = cx - ox;
    float oc_y = cy - oy;
    float oc_z = cz - oz;
    float proj = oc_x * dx + oc_y * dy + oc_z * dz;
    if (proj < 0.0f || proj > *out_t) return false;

    float px = ox + dx * proj;
    float py = oy + dy * proj;
    float pz = oz + dz * proj;
    float ex = px - cx;
    float ey = py - cy;
    float ez = pz - cz;
    float dist2 = ex * ex + ey * ey + ez * ez;
    if (dist2 <= radius * radius) {
        *out_t = proj;
        return true;
    }
    return false;
}

static void fire_weapon(void) {
    player.shots++;
    player.muzzle_flash = 0.08f;
    player.recoil = 1.0f;
    audio_play_shot();

    float yaw_r = DEG2RAD(player.yaw);
    float pitch_r = DEG2RAD(player.pitch);
    float dir_x = -sinf(yaw_r) * cosf(pitch_r);
    float dir_y = sinf(pitch_r);
    float dir_z = -cosf(yaw_r) * cosf(pitch_r);

    float best_t = 220.0f;
    int best_target = -1;
    int best_guard = -1;
    bool best_headshot = false;

    for (int i = 0; i < NUM_TARGETS; i++) {
        float t = best_t;
        if (ray_hits_sphere(player.x, player.y, player.z, dir_x, dir_y, dir_z,
                            targets[i].x, targets[i].y, targets[i].z,
                            targets[i].radius * 1.15f, &t)) {
            best_t = t;
            best_target = i;
            best_guard = -1;
            best_headshot = false;
        }
    }

    for (int i = 0; i < NUM_GUARDS; i++) {
        Guard *gd = &guards[i];
        if (gd->state == GUARD_DEAD) continue;

        float t_head = best_t;
        if (ray_hits_sphere(player.x, player.y, player.z, dir_x, dir_y, dir_z,
                            gd->x, gd->y + 2.24f, gd->z, 0.44f, &t_head)) {
            best_t = t_head;
            best_target = -1;
            best_guard = i;
            best_headshot = true;
            continue;
        }

        float t_body = best_t;
        if (ray_hits_sphere(player.x, player.y, player.z, dir_x, dir_y, dir_z,
                            gd->x, gd->y + 1.45f, gd->z, 0.68f, &t_body)) {
            best_t = t_body;
            best_target = -1;
            best_guard = i;
            best_headshot = false;
        }
    }

    if (best_guard >= 0) {
        Guard *gd = &guards[best_guard];
        int dmg = best_headshot ? 100 : 50;
        gd->hp -= dmg;
        gd->hit_flash = 0.16f;
        gd->state = GUARD_ALERT;

        if (gd->hp <= 0) {
            gd->hp = 0;
            gd->state = GUARD_DEAD;
            player.score += best_headshot ? 200 : 100;
            player.hits++;
        } else {
            player.score += best_headshot ? 100 : 50;
        }
        player.hitmarker_timer = 0.22f;
        audio_play_hit(best_headshot);
    } else if (best_target >= 0) {
        if (!targets[best_target].hit) {
            player.score += 100;
            player.hits++;
        }
        targets[best_target].hit = true;
        targets[best_target].hit_timer = 3.5f;
        player.hitmarker_timer = 0.18f;
        audio_play_hit(false);
    }
}

static void update_console_auto(void) {
    float dx = player.x - console_node.x;
    float dz = player.z - console_node.z;
    float dist = sqrtf(dx * dx + dz * dz);

    bool near = (dist <= console_node.radius);
    if (near && !console_node.active) {
        console_node.active = true;
        player.action_flash = 0.35f;
        audio_play_console(true);
        for (int i = 0; i < NUM_TARGETS; i++) {
            targets[i].hit = false;
            targets[i].hit_timer = 0.0f;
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
    static const unsigned char font3x5[26][5] = {
        {0x7,0x5,0x7,0x5,0x5}, {0x6,0x5,0x6,0x5,0x6}, {0x7,0x4,0x4,0x4,0x7},
        {0x6,0x5,0x5,0x5,0x6}, {0x7,0x4,0x6,0x4,0x7}, {0x7,0x4,0x6,0x4,0x4},
        {0x7,0x4,0x5,0x5,0x7}, {0x5,0x5,0x7,0x5,0x5}, {0x7,0x2,0x2,0x2,0x7},
        {0x1,0x1,0x1,0x5,0x2}, {0x5,0x5,0x6,0x5,0x5}, {0x4,0x4,0x4,0x4,0x7},
        {0x5,0x7,0x5,0x5,0x5}, {0x7,0x5,0x5,0x5,0x5}, {0x7,0x5,0x5,0x5,0x7},
        {0x7,0x5,0x7,0x4,0x4}, {0x7,0x5,0x5,0x6,0x3}, {0x6,0x5,0x6,0x5,0x5},
        {0x7,0x4,0x7,0x1,0x7}, {0x7,0x2,0x2,0x2,0x2}, {0x5,0x5,0x5,0x5,0x7},
        {0x5,0x5,0x5,0x5,0x2}, {0x5,0x5,0x5,0x7,0x5}, {0x5,0x5,0x2,0x5,0x5},
        {0x5,0x5,0x2,0x2,0x2}, {0x7,0x1,0x2,0x4,0x7},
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

    push_box(0.0f, -0.055f, 0.085f, 0.048f, 0.11f, 0.062f, 0.18f, 0.19f, 0.22f);
    push_box(0.0f, -0.005f, -0.02f, 0.054f, 0.032f, 0.24f, 0.24f, 0.26f, 0.29f);
    push_box(0.0f, 0.024f, -0.025f, 0.058f, 0.038f, 0.26f, 0.34f, 0.36f, 0.40f);
    push_box(0.0f, 0.022f, -0.165f, 0.024f, 0.024f, 0.07f, 0.15f, 0.16f, 0.18f);
    push_box(-0.016f, 0.048f, 0.075f, 0.008f, 0.014f, 0.014f, 0.85f, 0.88f, 0.92f);
    push_box( 0.016f, 0.048f, 0.075f, 0.008f, 0.014f, 0.014f, 0.85f, 0.88f, 0.92f);
    push_box( 0.0f,   0.049f, -0.135f, 0.008f, 0.016f, 0.014f, 0.95f, 0.35f, 0.22f);

    const char *label = "GEEFORCE";
    for (int i = 0; label[i] != '\0'; i++) {
        float lz = -0.115f + i * 0.024f;
        push_glyph_strip(0.031f, 0.025f, lz, 0.0046f, label[i], 0.86f, 0.90f, 0.95f);
    }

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

    float hp_frac = player.health / (player.max_health > 0.0f ? player.max_health : 100.0f);
    push_rect_2d(20, 14, 190, 22, 0.08f, 0.11f, 0.14f);
    push_rect_2d(20, 14, 20 + hp_frac * 170.0f, 22, 0.20f, 0.86f, 0.48f);

    float score_frac = (float)player.score / (NUM_GUARDS * 200.0f);
    if (score_frac > 1.0f) score_frac = 1.0f;
    push_rect_2d(20, 26, 190, 32, 0.08f, 0.11f, 0.14f);
    push_rect_2d(20, 26, 20 + score_frac * 170.0f, 32, 0.30f, 0.88f, 0.62f);

    for (int i = 0; i < NUM_GUARDS; i++) {
        float tx0 = 202.0f + i * 15.0f;
        if (guards[i].state == GUARD_DEAD) {
            push_rect_2d(tx0, 14.0f, tx0 + 11.0f, 22.0f, 0.24f, 0.28f, 0.32f);
        } else if (guards[i].state == GUARD_ALERT) {
            push_rect_2d(tx0, 14.0f, tx0 + 11.0f, 22.0f, 0.98f, 0.32f, 0.18f);
        } else {
            push_rect_2d(tx0, 14.0f, tx0 + 11.0f, 22.0f, 0.88f, 0.68f, 0.20f);
        }
    }

    for (int g = 0; g < 2; g++) {
        float dx = player.x - gates[g].base_x;
        float dz = player.z - gates[g].z;
        float dist = sqrtf(dx * dx + dz * dz);
        if (dist <= gates[g].trigger_radius) {
            push_rect_2d(SCREEN_W - 110 + g * 46, 14, SCREEN_W - 70 + g * 46, 22, 0.98f, 0.80f, 0.22f);
        } else if (gates[g].is_open) {
            push_rect_2d(SCREEN_W - 110 + g * 46, 14, SCREEN_W - 70 + g * 46, 22, 0.22f, 0.90f, 0.95f);
        }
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
    setup_dam_atmosphere();

    init_dam_level();
    audio_init();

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
            init_dam_level();
        }
        if ((pad.buttons & SCE_CTRL_TRIANGLE) && !(prev_pad.buttons & SCE_CTRL_TRIANGLE)) {
            player.crouching = !player.crouching;
            audio_play_crouch(player.crouching);
        }
        if ((pad.buttons & SCE_CTRL_CIRCLE) && !(prev_pad.buttons & SCE_CTRL_CIRCLE)) {
            activate_nearby_gate();
        }
        if ((pad.buttons & SCE_CTRL_CROSS) && !(prev_pad.buttons & SCE_CTRL_CROSS) && player.grounded) {
            player.vel_y = 9.4f;
            player.grounded = false;
            player.crouching = false;
            audio_play_jump();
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

        float move_speed = player.crouching ? 9.5f : 17.5f;
        float move_mag = sqrtf(lx * lx + ly * ly);
        if (move_mag > 1.0f) move_mag = 1.0f;
        float target_spread = player.grounded ? move_mag : (move_mag + 0.6f);
        player.move_spread += (target_spread - player.move_spread) * 0.20f;
        if (move_mag > 0.05f && player.grounded) {
            player.bob_phase += dt * (player.crouching ? 7.5f : 11.5f) * move_mag;
        }

        player.x += (fwd_x * (-ly) + right_x * lx) * move_speed * dt;
        player.z += (fwd_z * (-ly) + right_z * lx) * move_speed * dt;

        resolve_wall_collisions();

        if (player.x < DAM_MIN_X + PLAYER_RADIUS) player.x = DAM_MIN_X + PLAYER_RADIUS;
        if (player.x > DAM_MAX_X - PLAYER_RADIUS) player.x = DAM_MAX_X - PLAYER_RADIUS;
        if (player.z < DAM_MIN_Z + PLAYER_RADIUS) player.z = DAM_MIN_Z + PLAYER_RADIUS;
        if (player.z > DAM_MAX_Z - PLAYER_RADIUS) player.z = DAM_MAX_Z - PLAYER_RADIUS;

        float ground_y = get_ground_height_at(player.x, player.z);
        float target_eye = ground_y + (player.crouching ? 1.05f : 2.0f);

        float pre_land_vel_y = player.vel_y;
        bool was_grounded = player.grounded;

        player.vel_y -= 22.0f * dt;
        player.y += player.vel_y * dt;
        if (player.y <= target_eye) {
            player.y = target_eye;
            player.vel_y = 0.0f;
            player.grounded = true;
            if (!was_grounded) {
                float impact = fabsf(pre_land_vel_y) / 9.5f;
                audio_play_land(impact);
            }
        } else {
            player.grounded = false;
        }

        if ((pad.buttons & SCE_CTRL_RTRIGGER) && fire_cooldown <= 0.0f) {
            fire_weapon();
            fire_cooldown = 0.22f;
        }

        update_gates(dt);
        update_console_auto();
        update_guards(dt);
        update_moving_targets(dt);

        glViewport(0, 0, SCREEN_W, SCREEN_H);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        float aspect = (float)SCREEN_W / (float)SCREEN_H;
        float fov = DEG2RAD(current_fov);
        float top = tanf(fov * 0.5f) * 0.2f;
        float right = top * aspect;
        glFrustum(-right, right, -top, top, 0.2f, 240.0f);

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glRotatef(-player.pitch, 1.0f, 0.0f, 0.0f);
        glRotatef(-player.yaw,   0.0f, 1.0f, 0.0f);
        glTranslatef(-player.x, -player.y, -player.z);

        draw_horizon_mountains();
        draw_dam_and_water();
        draw_console_node();
        draw_guards();
        draw_targets();
        draw_hud();
        draw_viewmodel();

        vglSwapBuffers(GL_FALSE);
        prev_pad = pad;
    }

    audio_shutdown();
    sceKernelExitProcess(0);
    return 0;
}
