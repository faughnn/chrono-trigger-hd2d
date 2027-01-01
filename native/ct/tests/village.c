/* A recording renderer for village.c. No cartridges or graphics device required. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "video/village.h"

static unsigned created, capacity[64], writes, instances;
static uint32_t ground[464 * 928];
#define DOT(x, y) ground[(y) * 928 + (x)]
static bool left_table, right_table;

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
