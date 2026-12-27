/* Runs strap_models.c with the real model functions of gta_sa.exe and the real G6BackGun.asi, without a window or Direct3D.
 *     test_strap_models.exe <gta_sa.exe> <G6BackGun.asi> */
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#define STRAP_TEST
static uint8_t *drawn_atomic;
static int draws;
#define RENDER_ATOMIC(a) (drawn_atomic = (a), draws++)
#define DRAW_HELD_GUN 0x733670u
#define SPINE test_spine
#include "reach.h"
static Mat g_spine = {{0, 0, 1}, 0, {0, 1, 0}, 0, {-1, 0, 0}, 0, {2500, -1670, 14}, 0};
static int test_spine(Mat *m) { *m = g_spine; return 1; }
#include "strap_models.c"

static uint8_t g_space[0x900000]; /* the test is at the address of the game, and this is where its code and data go */
static uint8_t engine[0x400];
static int failed;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok" : "FAILED", what); failed += !ok; }
static void *__cdecl take(size_t size, uint32_t hint) { (void)hint; return calloc(1, size + 16); }
static void __cdecl give(void *p) { free(p); }
static void *__cdecl take_item(void *list, uint32_t hint) { (void)list; (void)hint; return calloc(1, 0x200); }
static void *__cdecl give_item(void *list, void *p) { free(p); return list; }
static uint32_t state_raster;
static int __cdecl state_get(int s, void *v) { *(uint32_t *)v = s == 1 ? state_raster : 0; return 1; }
static int __cdecl state_set(int s, uint32_t v) { if (s == 1) state_raster = v; return 1; }
static LONG CALLBACK on_fault(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    printf("FAILED: access violation at %08lX, address %08lX\n", e->ContextRecord->Eip, (DWORD)e->ExceptionRecord->ExceptionInformation[1]);
    exit(99);
}
static int *g_with_person;
void *__cdecl held(uint8_t *atomic) { ++*g_with_person; return atomic; }
static int load_game(const char *path) {
    uintptr_t first = (uintptr_t)g_space, last = first + sizeof g_space;
    static uint8_t header[0x1000];
    DWORD old;
    FILE *f = fopen(path, "rb");
    if (!f || first > 0x749000 || last < 0xC9C000 || !VirtualProtect(g_space, sizeof g_space, PAGE_EXECUTE_READWRITE, &old)) return 0;
    fread(header, 1, sizeof header, f);
    const IMAGE_NT_HEADERS32 *nt = (void *)(header + ((IMAGE_DOS_HEADER *)header)->e_lfanew);
    const IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        uintptr_t from = 0x400000 + s[i].VirtualAddress, to = from + s[i].SizeOfRawData, start = from < first ? first : from;
        if (to > last) to = last;
        if (start >= to) continue;
        fseek(f, (long)(s[i].PointerToRawData + (start - from)), SEEK_SET);
        fread((void *)start, 1, to - start, f);
    }
    fclose(f);
    return 1;
}
/* A strap around CJ: a ring of two rows of vertices at `radius` from his spine. */
static uint32_t ring(StrapVertex *v, uint32_t points, float radius, float phase) {
    for (uint32_t i = 0; i < points; i++)
        for (int side = 0; side < 2; side++) {
            float a = 6.2831853f * (float)i / (float)(points - 1) + phase;
            StrapVertex *x = &v[i * 2 + (uint32_t)side];
            memset(x, 0, sizeof *x);
            x->pos = v_add(g_spine.pos, (Vec){cosf(a) * radius, sinf(a) * radius, -0.1f + 0.036f * (float)side});
            x->color = 0xFF223344; x->u = (float)side; x->v = (float)i / 8;
        }
    return points * 2;
}
static int normals_ok(const Model *m, uint32_t count) {
    const Vec *n = MORPH_NORMALS(GEOMETRY_MORPH(m->geometry)), *p = MORPH_VERTICES(GEOMETRY_MORPH(m->geometry));
    int bad = 0;
    for (uint32_t i = 0; i < count; i++) {
        Vec out = v_unit((Vec){p[i].x, p[i].y, 0});
        if (fabsf(v_length(n[i]) - 1) > 0.001f || v_dot(n[i], out) < 0.95f) bad++;
    }
    for (uint32_t i = count; i < m->room; i++) if (v_length(v_sub(p[i], p[count - 1])) > 0) bad++;
    return !bad;
}

static SecondGun test_guns[2];
static int __cdecl two_guns(SecondGun *out, int most) { (void)most; memcpy(out, test_guns, sizeof test_guns); return 2; }

int main(int argc, char **argv) {
    static StrapVertex v[4000];
    static int raster[2][32];
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 3 || !load_game(argv[1])) { printf("FAILED: the game file\n"); return 2; }
    AddVectoredExceptionHandler(1, on_fault);
    strcpy(g_log, "test_strap_models.log");
    *(uint8_t **)0xC97B24 = engine;
    *(void **)(engine + 0x20) = (void *)state_set; *(void **)(engine + 0x24) = (void *)state_get;
    *(void **)(engine + 0x134) = (void *)take; *(void **)(engine + 0x138) = (void *)give;
    *(void **)(engine + 0x144) = (void *)take_item; *(void **)(engine + 0x148) = (void *)give_item;
    *(void **)(engine + 0xBC) = engine + 0xBC; *(void **)(engine + 0xC0) = engine + 0xBC; /* the list of changed frames */
    *(uint32_t *)0xC924AC = 0x200; *(uint32_t *)0xC92514 = 0x210; *(uint32_t *)0xC97B4C = 0x220; *(uint32_t *)0xC9796C = 0x230;

    /* Proper Shaders puts a jump there, and its function draws the atomic with the light of a person. */
    static int with_person;
    extern void *__cdecl held(uint8_t *atomic);
    *(uint8_t *)DRAW_HELD_GUN = 0xE9;
    *(int32_t *)(DRAW_HELD_GUN + 1) = (int32_t)((uint32_t)(uintptr_t)held - (DRAW_HELD_GUN + 5));
    g_with_person = &with_person;

    uint8_t *module = (uint8_t *)LoadLibraryExA(argv[2], NULL, DONT_RESOLVE_DLL_REFERENCES);
    check(module && install(module), "the real Weapons on Straps");
    if (!g_straps) return 1;
    check(*(uint32_t *)(module + STRIP_CALL + 1) == (uint32_t)(uintptr_t)strip_transform &&
          *(uint32_t *)(module + LIST_CALLS[0] + 1) == (uint32_t)(uintptr_t)metal_transform &&
          *(uint32_t *)(module + LIST_CALLS[1] + 1) == (uint32_t)(uintptr_t)holster_transform, "it calls our functions");
    check(g_draw_held && loads(module + GUN_CALLS[0], DRAW_HELD_GUN) && loads(module + GUN_CALLS[1], DRAW_HELD_GUN), "the guns are drawn as a gun in a hand");
    /* Run the code of Weapons on Straps that draws one part of a gun. */
    static uint8_t part[0x80], part_geometry[0x80];
    part[0] = 1; part[2] = 4; *(uint8_t **)(part + 0x18) = part_geometry;
    int triangles = 0;
    ((void *(__cdecl *)(uint8_t *, int *))(void *)(module + 0xC930))(part, &triangles);
    check(with_person == 1, "its own code calls the function of Proper Shaders");
    *(float *)(module + STRAPS_BRIGHTNESS) = 0.55f;
    state_raster = (uint32_t)(uintptr_t)raster[0];

    uint32_t count = ring(v, 44, 0.2f, 0);
    check(strip_transform(v, count, NULL, 0x19) == 0 && draws == 1, "a strap is drawn as a model");
    Model *m = &g_models[STRIP][0];
    uint8_t *g = m->geometry;
    check(drawn_atomic == m->atomic && *(uint8_t **)(m->atomic + 0x18) == g && *(uint8_t **)(m->atomic + 4) == m->frame, "the atomic has it");
    check(*(int *)(g + 0x14) == (int)m->room && *(void **)(g + 0x54) != NULL && !(*(uint16_t *)(g + 0xC) & 0), "the game built the mesh");
    check(normals_ok(m, count), "every surface faces away from his body");
    const uint8_t *mesh = *(uint8_t **)(g + 0x54);
    printf("   %u vertices, room for %u, %u indices, kind of mesh %u\n", count, m->room, *(uint32_t *)(mesh + 8), *(uint32_t *)mesh);
    check(FRAME_MATRIX(m->frame)->pos.x == 2500 && (MATERIAL_COLOR(m->material) & 0xFF) == 140, "place and brightness");
    check(state_raster == (uint32_t)(uintptr_t)raster[0], "the texture for the next strap is still selected");

    *(uint16_t *)(g + 0xC) = 0; /* the renderer does this after it has copied the vertices */
    g_next[STRIP] = 0;
    strip_transform(v, count, NULL, 0x19);
    check(*(uint16_t *)(g + 0xC) == 0 && draws == 2, "the shadow pass of the same frame changes nothing");
    count = ring(v, 40, 0.21f, 0.3f);
    g_next[STRIP] = 0;
    strip_transform(v, count, NULL, 0x19);
    check(*(uint16_t *)(g + 0xC) == 0x16 && *(void **)(g + 0x54) == mesh && m->geometry == g && normals_ok(m, count), "the next frame moves the vertices only");

    uint32_t strip_count = ring(v, 30, 0.2f, 0), list_count = 0;
    static StrapVertex list[4000];
    for (uint32_t t = 0; t < triangles_in(STRIP, strip_count); t++) for (int k = 0; k < 3; k++) list[list_count++] = v[corner_of(STRIP, t, k)];
    state_raster = (uint32_t)(uintptr_t)raster[1];
    check(holster_transform(list, list_count, NULL, 0x19) == 0 && normals_ok(&g_models[LIST][0], list_count), "loose triangles");
    check(g_models[LIST][0].raster == raster[1] && *(void **)*(uint8_t **)g_models[LIST][0].material == raster[1], "its own texture");
    g_next[LIST] = 0;
    for (int i = 0; i < 3; i++) memcpy(list + list_count * (uint32_t)i, list, list_count * sizeof *list);
    check(holster_transform(list, list_count * 3, NULL, 0x19) == 0 && g_models[LIST][0].room >= list_count * 3, "a larger one gets a larger model");
    for (int i = 0; i < 400; i++) {
        g_next[STRIP] = g_next[LIST] = 0;
        for (int k = 0; k < 6; k++) { uint32_t n = ring(v, 20 + (uint32_t)((i * 7 + k * 13) % 60), 0.2f, (float)i); if (strip_transform(v, n, NULL, 0x19)) check(0, "many frames"); }
    }
    check(1, "400 frames with six straps");

    /* Two pistols and two Tec-9s. */
    g_second_guns = two_guns;
    Mat pistol = {{0, 0, -1}, 0, {0, 1, 0}, 0, {1, 0, 0}, 0, v_add(g_spine.pos, (Vec){0.2f, 0, -0.35f}), 0};
    test_guns[0] = (SecondGun){22, 1, pistol, second_gun(&pistol, g_spine.pos, g_spine.z), g_spine.pos, g_spine.z};
    Mat place = {{-0.88f, 0.1f, 0.43f}, 0, {0, 1, 0}, 0, {0, 0, 0}, 0, {0.02f, -0.2f, -0.01f}, 0};
    place.x = v_unit(place.x); place.z = v_unit(v_cross(place.x, place.y)); place.y = v_cross(place.z, place.x);
    Mat across = second_gun_on_back(&place, 0.055f);
    test_guns[1] = (SecondGun){32, 0, mat_to_outer(&place, &g_spine), mat_to_outer(&across, &g_spine), g_spine.pos, g_spine.z};
    g_next[STRIP] = g_next[LIST] = 0; draws = 0;
    for (int k = 0; k < 6; k++) { /* two triangles at the pistol, and the rest on the other side of the belt */
        memset(&list[k], 0, sizeof list[k]);
        list[k].pos = v_add(k < 3 ? pistol.pos : g_spine.pos, k < 3 ? (Vec){0.01f * (float)k, 0.02f * (float)(k & 1), -0.05f} : (Vec){-0.2f, 0.01f * (float)k, -0.3f});
    }
    holster_transform(list, 6, NULL, 0x19);
    Model *left = &g_models[LIST][1];
    check(draws == 2 && left->count == 3, "a second holster, without the belt");
    int opposite = 1;
    for (int k = 0; k < 3; k++) if (fabsf((left->last[k].pos.x - g_spine.pos.x) + (list[2 - k].pos.x - g_spine.pos.x)) > 0.001f) opposite = 0;
    check(opposite, "it is at the other hip");
    count = ring(v, 44, 0.2f, 0);
    g_next[STRIP] = g_next[LIST] = 0; draws = 0;
    strip_transform(v, count, NULL, 0x19);
    for (int k = 0; k < 3; k++) { memset(&list[k], 0, sizeof list[k]); list[k].pos = v_add(test_guns[1].first.pos, v_scale(test_guns[1].first.x, 0.01f * (float)k)); }
    metal_transform(list, 3, NULL, 0x19);
    check(draws == 4 && g_models[LIST][1].count == triangles_in(STRIP, count) * 3, "a second sling with its metal");
    check(v_length(v_sub(g_models[LIST][2].last[2].pos, test_guns[1].second.pos)) < 0.07f, "the metal is at the second gun");
    g_next[STRIP] = g_next[LIST] = 0; draws = 0;
    strip_transform(v, count, NULL, 0x19);
    for (int k = 0; k < 3; k++) list[k].pos = v_add(g_spine.pos, (Vec){0.1f, -0.2f, 0.4f});
    metal_transform(list, 3, NULL, 0x19);
    check(draws == 2, "the sling of a single gun stays alone");
    printf("%d failed\n", failed);
    return failed;
}
