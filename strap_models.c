/* AppRecipes.StrapModels.asi 1.2.0: draws the straps of Weapons on Straps as models, in GTA San Andreas 1.0 US.
 *
 * Weapons on Straps computes the light on the straps itself and draws them with RwIm3D. Proper Shaders needs the direction of
 * each surface for its light and its own camera for the shadows of lamps, and RwIm3D gives it neither. The straps then reflect
 * light at random, and their shadow is far from CJ.
 *
 * We put the same triangles in a model, with a normal for each vertex, and draw it as the game draws a weapon. The models stay
 * from frame to frame, and we change their vertices once per frame.
 *
 * The guns on his body were too bright. The game draws a gun in a hand with a function of its own, and Proper Shaders gives what it
 * draws there the light around the person. Weapons on Straps draws its guns as any other object, which gets the light of the
 * street. We make it use the function for a gun in a hand, and use it for the straps too.
 *
 * When CJ has two guns of one kind, App Recipes Weapon Reach draws the second one on the other side of his body. We draw its holster
 * or its sling there too, as a mirror image of the leather of the first gun.
 *
 * The settings are in AppRecipes.StrapModels.ini. Call AppRecipes_ReadSettings after changing it while the game runs. */

#include <windows.h>
#include "plugin_log.h"
#include "reach.h"
#include <stdint.h>
#include <stdlib.h>

#ifndef STRAP_TEST
#define GAME_PROCESS_CALL 0x53E981u /* in Idle: call CGame::Process */
#define RENDER_ATOMIC(atomic) (g_draw_held ? g_draw_held : (DrawAtomic)DRAW_ATOMIC)(atomic)
#define DRAW_HELD_GUN 0x733670u /* the render callback of a gun in a hand. Proper Shaders replaces its start with a jump */
#define SPINE spine_of_player
#endif
#define PLAYER (*(uint8_t **)0xB7CD98u)
#define ENGINE (*(uint8_t **)0xC97B24u)
#define RENDER_STATE_SET(state, value) (*(int(__cdecl **)(int, uint32_t))(ENGINE + 0x20))(state, value)
#define RENDER_STATE_GET(state, value) (*(int(__cdecl **)(int, void *))(ENGINE + 0x24))(state, value)
#define STATE_RASTER 1

#define DRAW_ATOMIC 0x7491C0u /* AtomicDefaultRenderCallBack */

/* RenderWare in the game */
#define IM3D_TRANSFORM ((Transform)0x7EF450u)
#define GEOMETRY_CREATE ((uint8_t *(__cdecl *)(int, int, uint32_t))0x74CA90u)
#define GEOMETRY_LOCK ((uint8_t *(__cdecl *)(uint8_t *, int))0x74C7D0u)
#define GEOMETRY_UNLOCK ((uint8_t *(__cdecl *)(uint8_t *))0x74C800u)
#define TRIANGLE_SET_MATERIAL ((uint8_t *(__cdecl *)(uint8_t *, Triangle *, uint8_t *))0x74C6C0u)
#define MATERIAL_CREATE ((uint8_t *(__cdecl *)(void))0x74D990u)
#define MATERIAL_SET_TEXTURE ((uint8_t *(__cdecl *)(uint8_t *, uint8_t *))0x74DBC0u)
#define TEXTURE_CREATE ((uint8_t *(__cdecl *)(void *))0x7F37C0u)
#define ATOMIC_CREATE ((uint8_t *(__cdecl *)(void))0x749C50u)
#define ATOMIC_SET_GEOMETRY ((uint8_t *(__cdecl *)(uint8_t *, uint8_t *, int))0x749D40u)
#define ATOMIC_SET_FRAME ((uint8_t *(__cdecl *)(uint8_t *, uint8_t *))0x74BF20u)
#define FRAME_CREATE ((uint8_t *(__cdecl *)(void))0x7F0410u)
#define FRAME_UPDATE ((uint8_t *(__cdecl *)(uint8_t *))0x7F0910u)
#define FOR_ALL_ATOMICS ((void *(__cdecl *)(uint8_t *, void *, void *))0x749B70u)

typedef struct { Vec pos, normal; uint32_t color; float u, v; } StrapVertex; /* RwIm3DVertex */
_Static_assert(sizeof(StrapVertex) == 0x24, "the size of an RwIm3DVertex");
typedef struct { uint16_t vertex[3], material; } Triangle; /* RpTriangle */
typedef struct { float u, v; } TexCoords;

#define GEOMETRY_TRIANGLES(g) (*(Triangle **)((g) + 0x2C))
#define GEOMETRY_TEX_COORDS(g) (*(TexCoords **)((g) + 0x34))
#define GEOMETRY_MORPH(g) (*(uint8_t **)((g) + 0x5C))
#define MORPH_SPHERE(m) ((float *)((m) + 0x04))
#define MORPH_VERTICES(m) (*(Vec **)((m) + 0x14))
#define MORPH_NORMALS(m) (*(Vec **)((m) + 0x18))
#define MATERIAL_COLOR(m) (*(uint32_t *)((m) + 0x04))
#define MATERIAL_SURFACE(m) ((float *)((m) + 0x0C)) /* ambient, specular, diffuse */
#define ATOMIC_PIPELINE(a) (*(void **)((a) + 0x6C))
#define FRAME_MATRIX(f) ((Mat *)((f) + 0x10))
#define FRAME_MATRIX_FLAGS(f) (*(uint32_t *)((f) + 0x1C))
/* positions, one set of texture coordinates, normals, light and the color of the material */
#define FORMAT (0x02 | 0x04 | 0x10 | 0x20 | 0x40 | 0x10000)
#define LOCK_VERTICES 0x02
#define LOCK_NORMALS 0x04
#define LOCK_TEX_COORDS 0x10

/* Weapons on Straps 0.9.1 */
#define STRAPS_BUILD 0x5AB06769u
#define STRAPS_START_CALL 0x6C13u /* call: save the render states, before it draws the first strap */
#define STRAPS_START 0x39A30u
#define STRAPS_BRIGHTNESS 0xABC6Cu /* float */
#define STRAPS_LIST_COUNT 0xC06D8u
#define STRAPS_LIST 0xC06E0u
#define STRAPS_ENTRY 0x3Cu
/* Where the address of RwIm3DTransform is loaded into a register, after one byte of instruction. */
#define STRIP_CALL 0x6FB9u
/* Where the address of AtomicDefaultRenderCallBack is loaded into a register, for a gun with one part and with more. */
static const uint32_t GUN_CALLS[] = {0xC8EEu, 0xC97Au};
static const uint32_t LIST_CALLS[] = {0x70CDu, 0x71F3u};

typedef int (*Transform)(StrapVertex *vertices, uint32_t count, void *matrix, uint32_t flags);
typedef int(__attribute__((thiscall)) *Start)(void *saved_states);
typedef void(__cdecl *Function)(void);
typedef void *(__cdecl *DrawAtomic)(uint8_t *atomic);

enum { STRIP, LIST, KINDS };
typedef struct {
    uint8_t *atomic, *geometry, *material, *frame;
    void *raster;
    uint32_t room, count;
    StrapVertex *last; /* what the model has now */
} Model;
#define MODELS 24
static Model g_models[KINDS][MODELS];
static int g_next[KINDS];
static struct { void *raster; uint8_t *texture; } g_textures[8];
static uint8_t *g_straps;
static Start g_start;
static int g_enabled = 1, g_guns = 1;
#define MOST_SECOND 4
#define MOST_SLING 4000
#define MOST_MIRRORED 12000
static GetSecondGuns g_second_guns; /* NULL without App Recipes Weapon Reach */
static Vec g_up;                    /* along his spine */
static StrapVertex g_sling[MOST_SLING];
static uint32_t g_sling_count;
static DrawAtomic g_draw_held; /* NULL when the guns are drawn as other objects */
static char g_ini[MAX_PATH], g_log[MAX_PATH];

static void log_line(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log, format, args);
    va_end(args);
}

#ifndef STRAP_TEST
static int spine_of_player(Mat *spine) {
    uint8_t *ped = PLAYER;
    void *clump = ped ? *(void **)(ped + 0x18) : NULL;
    void *hierarchy = clump ? ((void *(__cdecl *)(void *))0x734A40u)(clump) : NULL;
    int index = hierarchy ? ((int(__cdecl *)(void *, int))0x7C51A0u)(hierarchy, 3) : -1;
    if (index < 0) return 0;
    *spine = ((Mat * (__cdecl *)(void *))0x7C5120u)(hierarchy)[index];
    return 1;
}
#endif

/* The index of corner `corner` of triangle `t`. */
static uint32_t corner_of(int kind, uint32_t t, int corner) {
    if (kind == LIST) return t * 3 + (uint32_t)corner;
    /* Every second triangle of a strip is the other way around. */
    static const uint8_t ORDER[2][3] = {{0, 1, 2}, {1, 0, 2}};
    return t + ORDER[t & 1][corner];
}
static uint32_t triangles_in(int kind, uint32_t count) { return kind == LIST ? count / 3 : count < 3 ? 0 : count - 2; }

/* The straps lie on his body, so every surface that we can see faces away from the middle of it. */
static Vec away_from_body(Vec point, const Mat *spine) {
    Vec from = v_sub(point, spine->pos);
    float up = clampf(v_dot(from, spine->x), -0.6f, 0.15f);
    return v_sub(from, v_scale(spine->x, up));
}

static void fill(Model *m, int kind, const StrapVertex *vertices, uint32_t count, const Mat *spine) {
    uint8_t *morph = GEOMETRY_MORPH(m->geometry);
    Vec *pos = MORPH_VERTICES(morph), *normal = MORPH_NORMALS(morph), origin = spine->pos;
    TexCoords *tex = GEOMETRY_TEX_COORDS(m->geometry);
    for (uint32_t i = 0; i < m->room; i++) {
        /* The rest of the vertices are all the last one, and their triangles have no area. */
        const StrapVertex *v = &vertices[i < count ? i : count - 1];
        pos[i] = v_sub(v->pos, origin);
        tex[i] = (TexCoords){v->u, v->v};
        normal[i] = (Vec){0, 0, 0};
    }
    for (uint32_t t = 0; t < triangles_in(kind, count); t++) {
        uint32_t c[3] = {corner_of(kind, t, 0), corner_of(kind, t, 1), corner_of(kind, t, 2)};
        Vec n = v_cross(v_sub(pos[c[1]], pos[c[0]]), v_sub(pos[c[2]], pos[c[0]]));
        Vec middle = v_scale(v_add(v_add(vertices[c[0]].pos, vertices[c[1]].pos), vertices[c[2]].pos), 1 / 3.0f);
        if (v_dot(n, away_from_body(middle, spine)) < 0) n = v_scale(n, -1);
        for (int k = 0; k < 3; k++) normal[c[k]] = v_add(normal[c[k]], n);
    }
    for (uint32_t i = 0; i < m->room; i++) {
        uint32_t from = i < count ? i : count - 1;
        Vec n = i < count ? normal[i] : normal[from];
        normal[i] = v_length(n) > 1e-9f ? v_scale(n, 1 / v_length(n)) : v_unit(away_from_body(vertices[from].pos, spine));
    }
}

static uint8_t *texture_for(void *raster) {
    for (int i = 0; i < 8; i++) {
        if (g_textures[i].texture && g_textures[i].raster == raster) return g_textures[i].texture;
        if (g_textures[i].texture) continue;
        uint8_t *texture = TEXTURE_CREATE(raster);
        if (!texture) return NULL;
        texture[0x50] = 6; /* linear between the smaller sizes of the texture too */
        g_textures[i].raster = raster;
        g_textures[i].texture = texture;
        return texture;
    }
    return NULL;
}

static void *__cdecl first_pipeline(uint8_t *atomic, void *found) { *(void **)found = ATOMIC_PIPELINE(atomic); return NULL; }
/* The guns on his body are drawn correctly, so the straps use the same pipeline. NULL is the one of the game. */
static void *pipeline_of_guns(void) {
    void *pipeline = NULL;
    int count = *(int *)(g_straps + STRAPS_LIST_COUNT);
    for (int i = 0; i < count && i < 10; i++) {
        uint8_t *gun = *(uint8_t **)(g_straps + STRAPS_LIST + STRAPS_ENTRY * i), *part = gun ? *(uint8_t **)(gun + 4) : NULL;
        if (!part) continue;
        if (part[0] == 1) return ATOMIC_PIPELINE(part);
        if (part[0] == 2) { FOR_ALL_ATOMICS(part, (void *)first_pipeline, &pipeline); return pipeline; }
    }
    return NULL;
}

static int create(Model *m, int kind, uint32_t count) {
    uint32_t room = (count + count / 2 + 255) / 256 * 256;
    if (kind == LIST) room = room / 3 * 3;
    memset(m, 0, sizeof *m);
    m->last = calloc(room, sizeof *m->last);
    m->geometry = GEOMETRY_CREATE((int)room, (int)triangles_in(kind, room), FORMAT);
    m->material = MATERIAL_CREATE();
    m->atomic = ATOMIC_CREATE();
    m->frame = FRAME_CREATE();
    if (!m->last || !m->geometry || !m->material || !m->atomic || !m->frame) { memset(m, 0, sizeof *m); return 0; }
    m->room = room;
    MATERIAL_SURFACE(m->material)[0] = 1;
    MATERIAL_SURFACE(m->material)[1] = 0;
    MATERIAL_SURFACE(m->material)[2] = 1;
    for (uint32_t t = 0; t < triangles_in(kind, room); t++) {
        Triangle *triangle = &GEOMETRY_TRIANGLES(m->geometry)[t];
        for (int k = 0; k < 3; k++) triangle->vertex[k] = (uint16_t)corner_of(kind, t, k);
        TRIANGLE_SET_MATERIAL(m->geometry, triangle, m->material);
    }
    return 1;
}

/* Draw the triangles as a model. Return 0 when that is not possible. */
static int draw(int kind, const StrapVertex *vertices, uint32_t count) {
    static int logged;
    Mat spine;
    void *raster = NULL;
    if (count < 3) return 1;
    if (count > 40000 || g_next[kind] >= MODELS || !SPINE(&spine)) return 0;
    RENDER_STATE_GET(STATE_RASTER, &raster);
    if (!raster) return 0;
    Model *m = &g_models[kind][g_next[kind]];
    int is_new = !m->atomic || m->room < count;
    /* A larger one replaces a model that is too small. Proper Shaders can still be drawing the old one, so we leave it. */
    if (is_new && !create(m, kind, count)) return 0;
    g_next[kind]++;
    if (is_new || m->count != count || memcmp(m->last, vertices, count * sizeof *vertices)) {
        if (!is_new) GEOMETRY_LOCK(m->geometry, LOCK_VERTICES | LOCK_NORMALS | LOCK_TEX_COORDS);
        fill(m, kind, vertices, count, &spine);
        if (is_new) {
            float *sphere = MORPH_SPHERE(GEOMETRY_MORPH(m->geometry));
            sphere[0] = sphere[1] = sphere[2] = 0;
            sphere[3] = 2;
        }
        GEOMETRY_UNLOCK(m->geometry);
        if (is_new) {
            ATOMIC_SET_FRAME(m->atomic, m->frame);
            ATOMIC_SET_GEOMETRY(m->atomic, m->geometry, 0);
            ATOMIC_PIPELINE(m->atomic) = pipeline_of_guns();
            if (logged < 40 && ++logged)
                log_line("New model: %s, %u vertices, room for %u, pipeline %p.", kind == STRIP ? "strap" : "buckles and holster", count,
                         m->room, ATOMIC_PIPELINE(m->atomic));
        }
        memcpy(m->last, vertices, count * sizeof *vertices);
        m->count = count;
        *FRAME_MATRIX(m->frame) = (Mat){{1, 0, 0}, 0, {0, 1, 0}, 0, {0, 0, 1}, 0, spine.pos, 0};
        FRAME_MATRIX_FLAGS(m->frame) = 0;
        FRAME_UPDATE(m->frame);
    }
    if (m->raster != raster) {
        uint8_t *texture = texture_for(raster);
        if (!texture) return 0;
        MATERIAL_SET_TEXTURE(m->material, texture);
        m->raster = raster;
    }
    uint32_t light = (uint32_t)(clampf(*(float *)(g_straps + STRAPS_BRIGHTNESS), 0, 1) * 255);
    MATERIAL_COLOR(m->material) = 0xFF000000u | light << 16 | light << 8 | light;
    RENDER_ATOMIC(m->atomic);
    RENDER_STATE_SET(STATE_RASTER, (uint32_t)raster);
    return 1;
}

/* The distance from a point to the middle line of a gun. */
static float distance_to_gun(Vec point, const Mat *gun) {
    Vec from = v_sub(point, gun->pos);
    float along = clampf(v_dot(from, gun->x), -0.05f, 0.30f);
    return v_length(v_sub(from, v_scale(gun->x, along)));
}

/* Draw the mirror image of triangles. Close to the gun, they follow the place of the second gun, which is not exactly opposite.
 * `reach`: leave out what is farther from the first gun, or 0. */
static void draw_mirrored(int kind, const StrapVertex *vertices, uint32_t count, const SecondGun *gun, float reach) {
    static StrapVertex out[MOST_MIRRORED];
    uint32_t n = 0;
    Mat opposite = second_gun(&gun->first, gun->point, gun->normal);
    Vec moved = v_sub(gun->second.pos, opposite.pos);
    for (uint32_t t = 0; t < triangles_in(kind, count) && n + 3 <= MOST_MIRRORED; t++) {
        const StrapVertex *corner[3];
        int is_close = 1;
        for (int k = 0; k < 3; k++) {
            corner[k] = &vertices[corner_of(kind, t, k)];
            if (reach > 0 && distance_to_gun(corner[k]->pos, &gun->first) > reach) is_close = 0;
        }
        if (!is_close) continue;
        /* A mirror turns the triangles around, so we take their corners in the other order. */
        for (int k = 2; k >= 0; k--) {
            StrapVertex *v = &out[n++];
            *v = *corner[k];
            v->pos = v_add(gun->point, v_reflect(v_sub(v->pos, gun->point), gun->normal));
            v->pos = v_add(v->pos, v_scale(moved, 1 - smooth((distance_to_gun(v->pos, &opposite) - 0.08f) / 0.27f)));
            /* The straps of the two guns cross. This one is a little farther from his body. */
            Vec outward = v_sub(v->pos, gun->point);
            outward = v_sub(outward, v_scale(g_up, v_dot(outward, g_up)));
            if (!gun->is_pistol) v->pos = v_add(v->pos, v_scale(v_unit(outward), 0.004f));
        }
    }
    if (n) draw(LIST, out, n);
}

static int second_guns(SecondGun *out) {
    if (!g_second_guns) return 0;
    Mat spine;
    if (!SPINE(&spine)) return 0;
    g_up = spine.x;
    return g_second_guns(out, MOST_SECOND);
}

/* The metal of a sling touches its gun. */
static int belongs_to(const StrapVertex *vertices, uint32_t count, const Mat *gun) {
    for (uint32_t i = 0; i < count; i++) if (distance_to_gun(vertices[i].pos, gun) < 0.05f) return 1;
    return 0;
}

/* Weapons on Straps calls these instead of RwIm3DTransform. After 0, it draws nothing more. It draws each sling and then the metal
 * of that sling, and the holster after all slings. */
static int strip_transform(StrapVertex *vertices, uint32_t count, void *matrix, uint32_t flags) {
    g_sling_count = 0;
    if (g_enabled && g_second_guns && count <= MOST_SLING) { memcpy(g_sling, vertices, count * sizeof *vertices); g_sling_count = count; }
    return g_enabled && draw(STRIP, vertices, count) ? 0 : IM3D_TRANSFORM(vertices, count, matrix, flags);
}
static int metal_transform(StrapVertex *vertices, uint32_t count, void *matrix, uint32_t flags) {
    if (!g_enabled || !draw(LIST, vertices, count)) return IM3D_TRANSFORM(vertices, count, matrix, flags);
    SecondGun guns[MOST_SECOND];
    for (int i = second_guns(guns) - 1; i >= 0; i--) {
        if (guns[i].is_pistol || !g_sling_count || !belongs_to(vertices, count, &guns[i].first)) continue;
        draw_mirrored(STRIP, g_sling, g_sling_count, &guns[i], 0);
        draw_mirrored(LIST, vertices, count, &guns[i], 0);
        break;
    }
    return 0;
}
static int holster_transform(StrapVertex *vertices, uint32_t count, void *matrix, uint32_t flags) {
    if (!g_enabled || !draw(LIST, vertices, count)) return IM3D_TRANSFORM(vertices, count, matrix, flags);
    SecondGun guns[MOST_SECOND];
    /* The belt goes around his body already, so we need only what is around the pistol. */
    for (int i = second_guns(guns) - 1; i >= 0; i--) if (guns[i].is_pistol) draw_mirrored(LIST, vertices, count, &guns[i], 0.16f);
    return 0;
}
static int __attribute__((thiscall)) start_hook(void *saved_states) {
    g_next[STRIP] = g_next[LIST] = 0;
    return g_start(saved_states);
}

__declspec(dllexport) void __cdecl AppRecipes_ReadSettings(void) {
    g_enabled = GetPrivateProfileIntA("Straps", "Enabled", 1, g_ini) != 0;
    g_guns = GetPrivateProfileIntA("Guns", "LightOfPerson", 1, g_ini) != 0; /* used at the start only */
}

/* Replace the target of the call instruction at `at`. Return the old target, or NULL if there is no call there. */
static void *replace_call(uint8_t *code, void *target) {
    DWORD protection;
    if (code[0] != 0xE8 || !VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &protection)) return NULL;
    int32_t *offset = (int32_t *)(code + 1);
    void *old_target = code + 5 + *offset;
    *offset = (int32_t)((uint8_t *)target - (code + 5));
    VirtualProtect(code, 5, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 5);
    return old_target;
}
static int loads(const uint8_t *code, uint32_t function) { return (code[0] & 0xF8) == 0xB8 && *(const uint32_t *)(code + 1) == function; }
static int loads_transform(const uint8_t *code) { return loads(code, 0x7EF450u); }
static void load_instead(uint8_t *code, uint32_t function) {
    DWORD protection;
    VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &protection);
    *(uint32_t *)(code + 1) = function;
    VirtualProtect(code, 5, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 5);
}

static int install(uint8_t *module) {
    if (!module) { log_line("Weapons on Straps is not loaded: off."); return 0; }
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(module + ((const IMAGE_DOS_HEADER *)module)->e_lfanew);
    const uint8_t *start = module + STRAPS_START_CALL;
    if (nt->FileHeader.TimeDateStamp != STRAPS_BUILD || !loads_transform(module + STRIP_CALL) ||
        !loads_transform(module + LIST_CALLS[0]) || !loads_transform(module + LIST_CALLS[1]) || start[0] != 0xE8 ||
        start + 5 + *(const int32_t *)(start + 1) != module + STRAPS_START) {
        log_line("Weapons on Straps is another build: off.");
        return 0;
    }
    g_straps = module;
    g_start = (Start)(void *)(module + STRAPS_START);
    if (!replace_call(module + STRAPS_START_CALL, (void *)start_hook)) return 0;
    load_instead(module + STRIP_CALL, (uint32_t)(uintptr_t)strip_transform);
    load_instead(module + LIST_CALLS[0], (uint32_t)(uintptr_t)metal_transform);
    load_instead(module + LIST_CALLS[1], (uint32_t)(uintptr_t)holster_transform);
    /* Without Proper Shaders, the game draws both in the same light, and its function for a gun in a hand can leave it out. */
    if (g_guns && *(const uint8_t *)DRAW_HELD_GUN == 0xE9 && loads(module + GUN_CALLS[0], DRAW_ATOMIC) && loads(module + GUN_CALLS[1], DRAW_ATOMIC)) {
        g_draw_held = (DrawAtomic)DRAW_HELD_GUN;
        for (int i = 0; i < 2; i++) load_instead(module + GUN_CALLS[i], DRAW_HELD_GUN);
    }
    log_line("1.2.0 on: %s, %s.", g_enabled ? "the straps are models" : "the straps are switched off in the ini",
             g_draw_held ? "the guns on his body have the light of a person" : "the guns on his body have the light of the street");
    return 1;
}

#ifndef STRAP_TEST
static Function g_game_process;

/* We install in the first frame, after every plugin has loaded. */
static void game_process_hook(void) {
    static int started;
    if (!started) { started = 1; install((uint8_t *)GetModuleHandleA("G6BackGun.asi"));
        HMODULE reach = GetModuleHandleA("AppRecipes.WeaponReach.asi");
        g_second_guns = reach ? (GetSecondGuns)(void *)GetProcAddress(reach, "AppRecipes_SecondGuns") : NULL;
        if (!g_second_guns) log_line("App Recipes Weapon Reach 1.2 is not there: no leather for a second gun.");
    }
    g_game_process();
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        DWORD n = GetModuleFileNameA(self, g_ini, MAX_PATH);
        char *dot = strrchr(g_ini, '.');
        if (!n || n >= MAX_PATH || !dot) return TRUE;
        strcpy(dot, ".ini");
        strcpy(g_log, g_ini);
        strcpy(strrchr(g_log, '.'), ".log");
        AppRecipes_ReadSettings();
        g_game_process = (Function)replace_call((uint8_t *)GAME_PROCESS_CALL, (void *)game_process_hook);
        if (!g_game_process) log_line("The call to CGame::Process is not where we expect it: off.");
    }
    return TRUE;
}
#endif
