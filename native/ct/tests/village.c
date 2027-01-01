/* A recording renderer for village.c. No cartridges or graphics device required. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "video/village.h"
#include "video/village_art.h"

static unsigned created, capacity[64], writes, instances;
static uint32_t ground[464 * 928];
#define DOT(x, y) ground[(y) * 928 + (x)]
static bool left_table, right_table, used[64][FINISHES];
static uint32_t art[ART_WIDTH * (ART_HEIGHT + 1)];

/* Simulate the indexed layer of a field. High priority and other channels
   must never be mistaken for part of the colour index. */
static uint32_t field_dot(int x, int y)
{
    assert(x >= 0 && x < 1024 && y >= 0 && y < 1024);
    return 0xff00a000u | ((x + 13 * y) & 127) << 16;
}

static uint32_t sample(int kind, int u, int v)
{
    const uint32_t *entry = art + ART_DIRECTORY + 2 * kind;
    int x = (entry[0] >> 8) & 65535;
    int w = (entry[1] >> 16) & 255, h = (entry[1] >> 8) & 255;
    assert(x >= 48 && x + w <= ART_WIDTH && h <= ART_HEIGHT);
    assert(u >= 0 && u < w && v >= 0 && v < h);
    assert((entry[1] & 255) == (unsigned)village_fitted(kind));
    return art[(v + 1) * ART_WIDTH + x + u];
}

static void check_art(int place)
{
    memset(art, 0, sizeof art);
    for (int i = 0; i < 128; i++) art[i] = 0xff000000u + i;
    village_art(place, art, field_dot);
    for (int k = 0; k < FINISHES; k++) {
        uint32_t info = art[ART_DIRECTORY + 2 * k + 1];
        if (!info) continue;
        int w = (info >> 16) & 255, h = (info >> 8) & 255;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) assert((sample(k, x, y) & 0xffffff80u) == 0xff000000u);
    }
    if (place == BEDROOM) {
        uint32_t curtain = sample(WINDOW, 10, 9);
        assert(curtain == art[(383 + 13 * 52) & 127]);
        art[curtain & 127] = 0xff88aaccu;
        village_art(place, art, field_dot);
        assert(sample(WINDOW, 10, 9) == 0xff88aaccu);
    } else if (place == HOUSE) {
        assert(sample(TABLE_TOP, 4, 12) == art[(70 + 13 * 117) & 127]);
        assert(sample(CARPET, 16, 24) == art[(61 + 13 * 136) & 127]);
    } else if (place == SOUTH) {
        assert(sample(BLUE_DOME, 26, 21) == art[(512 + 13 * 452) & 127]);
        assert(art[ART_WIDTH] == art[(368 + 13 * 448) & 127]);
    }
}

nshvc_shader nshvc_shader_load(const char *name)
{
    assert(strcmp(name, "village") == 0);
    return (nshvc_shader){1};
}

nshvc_mesh nshvc_mesh_create(uint32_t size)
{
    assert(size && size <= 262144 && size % 3 == 0);
    created++;
    assert(created < sizeof capacity / sizeof *capacity);
    capacity[created] = size;
    return (nshvc_mesh){created};
}

void nshvc_mesh_write(nshvc_mesh model, const nshvc_mesh_vertex *v, uint32_t size)
{
    assert(model.id && model.id <= created && size == capacity[model.id]);
    for (unsigned i = 0; i < size; i++) {
        assert(isfinite(v[i].x) && isfinite(v[i].y) && isfinite(v[i].z));
        assert(v[i].u >= 0 && v[i].u < 128 * FINISHES);
        used[model.id][(int)v[i].u / 128] = true;
        /* No triangle may interpolate across two finishes or lighting levels. */
        assert(floorf(v[i].u / 128) == floorf(v[i - i % 3].u / 128));
        assert(floorf(v[i].v / 128) == floorf(v[i - i % 3].v / 128));
    }
    writes++;
}

void nshvc_draw_mesh(nshvc_draw_list list, nshvc_mesh model, const nshvc_view *view, const nshvc_instance *at,
                     uint32_t count, const nshvc_material *material)
{
    assert(list.id && model.id && model.id <= created && material->shader.id && count);
    assert(view->near > 0);
    for (int k = 0; k < FINISHES; k++)
        if (used[model.id][k]) assert(art[ART_DIRECTORY + 2 * k + 1]);
    for (unsigned i = 0; i < count; i++) {
        assert(at[i].size > 0 && isfinite(at[i].z));
        if (at[i].x == 88 && at[i].y == 181) left_table = true;
        if (at[i].x == 168 && at[i].y == 181) right_table = true;
    }
    instances += count;
}

static float level(float y)
{
    (void)y;
    return 0;
}

static void scene(int place, int x, int y)
{
    const Village v = {place, x, y, 928, 464, 928, ground, level};
    memset(ground, 0, sizeof ground);
    instances = 0;
    check_art(place);
    village_place(&v);
    village_draw((nshvc_draw_list){1}, &(nshvc_view){.near = 1}, (nshvc_material){0});
    assert(instances);
}

int main(void)
{
    assert(village_ready());
    const unsigned models = created;
    assert(models && writes == models);
    scene(BEDROOM, -80, -112);
    assert(instances == 1 && DOT(80 + 424, 112 + 134) && !DOT(0, 0));
    scene(HOUSE, -336, -112);
    assert(instances == 1 && DOT(336 + 80, 112 + 140) && !DOT(0, 0));
    scene(SOUTH, -80, 320);
    assert(DOT(384 + 80, 537 - 320));
    scene(NORTH, -80, -64);
    assert(DOT(392 + 80, 173 + 64));
    scene(WEST, -336, -112);
    scene(TELEPOD, -336, -112);
    scene(TENT, -336, -112);
    left_table = right_table = false;
    scene(EAST, -336, -112);
    assert(left_table && right_table);
    /* Replace both painted tables, leaving the space between them free. */
    assert(DOT(336 + 88, 112 + 180) && DOT(336 + 168, 112 + 180));
    assert(!DOT(336 + 128, 112 + 180));
    assert(village_ready() && created == models && writes == models);
    printf("Truce models OK: %u shared models, eight field maps\n", models);
    return 0;
}
