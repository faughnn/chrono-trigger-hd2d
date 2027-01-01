/*
 * Truce's relief is built in world pixels from the live cells and tile sheets.
 * All caches and the display preference live outside quick saves and run-ahead.
 * No object, map, input binding, random number or camera in the game is changed.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/controls.h"
#include "video/truce.h"
#include "world/world_map.h"
#include "world/world_people.h"

enum { LEFT = -112, TOP = -96, WIDTH = 1088, HEIGHT = 672, STEP = 4, SEA = 36, LAST_SEA = 47 };
enum { PIXELS = WIDTH * HEIGHT, GRID = WIDTH / STEP + 1 };
typedef struct Surface {
    u32 texels[PIXELS + WIDTH];  /* index, light, water distance and priority, then one palette row */
    float heights[PIXELS];
    u32 versions[3];
    u16 palette[128];
    nshvc_vertex row[2][GRID], triangles[6 * GRID * 16];
} Surface;

static Surface *land;
static nshvc_shader shader;
static nshvc_image image;
static nshvc_draw_list layers[2];
static bool enabled, active, trace;
static int focus_x, focus_y;

/* Keep scripted flights, the opening panorama, sign screens and other eras on the original path. */
static bool on_foot(void)
{
    Spot p = game.travel.walkers[0];
    return game.arrival.place == FIRST_WORLD && world_map.number == 0 && world_shown == SHOWS_WORLD
        && world_map.main_state == WORLD_WALKS && game.travel.guidance == LED_BY_PAD
        && game.travel.by == BY_FOOT && p.x >= 272 && p.x <= 544 && p.y >= 144 && p.y <= 384
        && picture.layer[0].map == &world_layer_maps[0] && picture.layer[1].map == &world_layer_maps[1]
        && picture.sprite_tiles == &world_sprite_tiles && picture.mode == 1;
}

void truce_input(const nshvc_input *input)
{
    if (!NSHVC_KEY_PRESSED(input, 'H') || !on_foot()) {
        return;
    }
    for (unsigned i = 0; i < ACTIONS; i++) {
        if (bindings.keys[i] == 'H') {
            return;
        }
    }
    enabled = !enabled;
    trace = getenv("CT_TRUCE_TRACE") != NULL;
    if (trace && !enabled) fprintf(stderr, "truce: original\n");
}

static float clampf(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

/* Return the palette entry of the visible dot and whether it is above the party.
   In mode 1 a high-priority BG2 tile covers a low-priority BG1 tile. */
static unsigned sample(int x, int y, bool *front, unsigned *big, bool *raised)
{
    unsigned here = (y / 8) * WORLD_COLUMNS + x / 8;
    const Cell *a = &world_layer_maps[0].cells[here], *b = &world_layer_maps[1].cells[here];
    unsigned first = b->priority > a->priority;
    for (unsigned n = 0; n < 2; n++) {
        unsigned layer = n ^ first;
        const Cell *cell = layer ? b : a;
        const Tile *tile = &world_ground_tiles.tiles[cell->tile];
        unsigned u = (x & 7) ^ (cell->hflip ? 7 : 0), v = (y & 7) ^ (cell->vflip ? 7 : 0);
        unsigned dot = tile->dots[v][u];
        if (dot) {
            *front = cell->priority != 0;
            *big = world_map.map[layer][y / 16][x / 16];
            *raised = layer == 0;
            return 16 * cell->palette + dot;
        }
    }
    return 0;
}

/* Interpret the 1000 AD tileset, leaving the pier and the plank bridge flat. */
static float elevation(unsigned index, bool raised, unsigned tile, int run)
{
    if (index >= SEA && index <= LAST_SEA) return -6.0f;
    if (index <= 3 || (index >= 33 && index <= 35)) return -3.4f;
    if (index >= 53 && index <= 63 && (raised || index >= 58)) {
        return 2.4f + 0.30f * (63 - index) + fminf(4.0f, run * 0.43f);
    }
    if (index >= 113 && index <= 122) return 4.0f + 0.4f * (122 - index) + fminf(20.0f, run * 0.58f);
    if (index >= 97 && index <= 106) return raised ? 4.5f + fminf(18.0f, run * 0.47f) : 1.5f;
    if (raised && index >= 64 && index < 96) {
        switch (tile) {
        case 0x66: case 0x76: case 0x86: case 0x4e: case 0x4f: case 0xbd: case 0xbe: return 0.2f;
        default: return 1.0f + fminf(12.0f, run * 0.49f);
        }
    }
    return 0;
}

/* Bake the relief when the game edits the map. A separable tent smooths the silhouettes.
   Lighting and the soft cast shadows stay fixed in world coordinates during scrolling. */
static void sculpt(void)
{
    float *h = land->heights;
    u32 *tex = land->texels;
    int run[WIDTH] = { 0 };
    unsigned previous[WIDTH] = { 0 };
    for (int y = HEIGHT - 1; y >= 0; y--) {
        for (int x = 0; x < WIDTH; x++) {
            bool front = false, raised = false;
            unsigned tile = 0;
            unsigned col = sample(world_wrap_x(x + LEFT), world_wrap_y(y + TOP), &front, &tile, &raised);
            unsigned kind = (col / 16) * 2 + raised;
            run[x] = previous[x] == kind ? run[x] + 1 : 0;
            previous[x] = kind;
            int i = y * WIDTH + x;
            h[i] = elevation(col, raised, tile, run[x]);
            tex[i] = (front ? 0xff000000u : 0x40000000u) | (col << 16) | (col >= SEA && col <= LAST_SEA ? 55u : 0);
        }
    }
    /* Distance to shore in both directions. */
    for (int stride = -1; stride <= 1; stride += 2) {
        for (int i = stride > 0 ? WIDTH + 1 : PIXELS - WIDTH - 2; i > WIDTH && i < PIXELS - WIDTH - 1; i += stride) {
            unsigned d = tex[i] & 255;
            if (d) {
                unsigned a = 1 + (tex[i - stride] & 255), b = 1 + (tex[i - stride * WIDTH] & 255);
                if (a < d) d = a;
                if (b < d) d = b;
                tex[i] = (tex[i] & ~255u) | d;
            }
        }
    }
    float row[WIDTH];
    for (int axis = 0; axis < 2; axis++) {
        int step = axis ? WIDTH : 1, n = axis ? HEIGHT : WIDTH, lines = axis ? WIDTH : HEIGHT;
        for (int j = 0; j < lines; j++) {
            float *p = h + (axis ? j : j * WIDTH);
            for (int i = 0; i < n; i++) row[i] = p[i * step];
            for (int i = 2; i < n - 2; i++) {
                p[i * step] = (row[i-2] + 2*row[i-1] + 3*row[i] + 2*row[i+1] + row[i+2]) / 9.0f;
            }
        }
    }
    for (int y = 16; y < HEIGHT - 2; y++) {
        for (int x = 2; x < WIDTH - 26; x++) {
            int i = y * WIDTH + x;
            float dx = h[i + 2] - h[i - 2], dy = h[i + 2 * WIDTH] - h[i - 2 * WIDTH];
            float slope = clampf((dy * 0.037f - dx * 0.054f), -0.29f, 0.29f);
            float shade = 0;
            for (int d = 2; d <= 24; d += 2) {
                float obstruction = h[i + d - (d / 2) * WIDTH] - h[i] - d * 0.47f;
                shade = fmaxf(shade, obstruction / (2.0f + d * 0.15f));
            }
            float light = (1.0f + slope) * (1.0f - 0.30f * fminf(shade, 1));
            tex[i] |= (u32)(light * 160) << 8;
        }
    }
}

/* A palette change only repacks the last row, preserving the game's animated colours. */
static void refresh(void)
{
    u32 versions[] = { world_layer_maps[0].version, world_layer_maps[1].version, world_ground_tiles.version };
    if (memcmp(land->versions, versions, sizeof versions) != 0) {
        sculpt();
        memcpy(land->versions, versions, sizeof versions);
    } else if (memcmp(land->palette, picture.colours, sizeof land->palette) == 0) {
        return;
    }
    memcpy(land->palette, picture.colours, sizeof land->palette);
    for (unsigned i = 0; i < COUNT(land->palette); i++) {
        u32 c = land->palette[i], r = (c & 31) * 255 / 31, g = (c >> 5 & 31) * 255 / 31, b = (c >> 10 & 31) * 255 / 31;
        land->texels[PIXELS + i] = 0xff000000u | r << 16 | g << 8 | b;
    }
    nshvc_image_write(image, land->texels);
}

/* Pitch the surface about the camera target. W carries perspective to the GPU.
   Both grid corners and the feet of the actors pass through the same lens. */
static nshvc_vertex project(float x, float y, float height)
{
    /* The art already shows the sides of each house. Advance the base of its
       relief towards the camera to avoid stretching those walls a second time. */
    float dx = x - focus_x, dy = y - focus_y + 0.58f * height;
    float depth = 0.62f * dy + 0.785f * height;
    float w = 1 - 0.0012f * depth;
    return (nshvc_vertex){
        .x = SCREEN_WIDTH / 2 + view.margin + 1.04f * dx / w,
        .y = SCREEN_LINES / 2 + picture_rows_above() + 1.04f * (0.785f * dy - 0.62f * height) / w,
        .z = 0.5f - depth / 640.0f, .w = w, .u = x - LEFT, .v = y - TOP
    };
}

static float terrain(int x, int y)
{
    return land->heights[(y - TOP) * WIDTH + x - LEFT];
}

/* Only the visible part of the grid is submitted. The same geometry is drawn in two
   priority bands so ordinary sprites can still pass behind the buildings and trees. */
static void draw_grid(void)
{
    int width = SCREEN_WIDTH + 2 * view.margin, height = SCREEN_LINES + 2 * view.margin_rows;
    int reach = (width * 55 / 100 + 12);
    int left = (focus_x - reach) & ~(STEP - 1), right = focus_x + reach;
    int top = (focus_y - 200) & ~(STEP - 1), bottom = focus_y + 184;
    float t = game.time.frames / 60.0f + game.time.seconds + game.time.minute_ones * 60;
    nshvc_material m = { .image = image, .shader = shader,
        .inputs = { 0, HEIGHT, t, focus_x - LEFT, focus_y - TOP, width, height } };
    for (unsigned l = 0; l < 2; l++) nshvc_draw_list_clear(layers[l], width, height);
    int row = 0, count = 0;
    for (int y = top; y <= bottom; y += STEP, row++) {
        nshvc_vertex *a = land->row[(row + 1) & 1], *b = land->row[row & 1];
        int n = 0;
        for (int x = left; x <= right; x += STEP) {
            float h = (4 * terrain(x, y) + terrain(x-2, y) + terrain(x+2, y) +
                       terrain(x, y-2) + terrain(x, y+2)) * 0.125f;
            b[n++] = project(x, y, h);
        }
        if (!row) continue;
        for (int k = 1; k < n; k++) {
            nshvc_vertex *v = land->triangles + count;
            v[0] = a[k-1]; v[1] = a[k]; v[2] = b[k-1];
            v[3] = b[k-1]; v[4] = a[k]; v[5] = b[k];
            count += 6;
        }
        if (row % 16 != 0 && y + STEP <= bottom) continue;
        for (unsigned l = 0; l < 2; l++) {
            m.inputs[0] = l == LAYER_1 ? 1 : 0;
            nshvc_draw_tris(layers[l], land->triangles, count, &m);
        }
        count = 0;
    }
}

void truce_prepare(bool allow)
{
    const Layer *a = &picture.layer[0], *b = &picture.layer[1];
    bool previous = active;
    active = false;
    if (!enabled || !allow || !on_foot() || picture.off || picture.cut_on || picture.ground.on ||
        picture.mode7.tiles || picture.figure_count || picture.brightness == 0 ||
        (picture.main & (SHOW_1 | SHOW_2)) != (SHOW_1 | SHOW_2) ||
        a->tiles != &world_ground_tiles || b->tiles != &world_ground_tiles ||
        !a->map->cells || !b->map->cells || !a->tiles->tiles ||
        a->scroll_x != b->scroll_x || a->scroll_y != b->scroll_y || a->mosaic > 1 || b->mosaic > 1) return;
    focus_x = world_wrap_x(b->scroll_x + SCREEN_WIDTH / 2);
    focus_y = world_wrap_y(b->scroll_y + SCREEN_LINES / 2);
    int half = (SCREEN_WIDTH + 2 * view.margin) * 55 / 100 + 24;
    if (focus_x - half <= LEFT + 2 || focus_x + half >= LEFT + WIDTH - 2 ||
        focus_y - 208 <= TOP || focus_y + 192 >= TOP + HEIGHT || view.margin_rows > 20) return;

    if (!land) {
        land = calloc(1, sizeof *land);
        if (!land) return;
        shader = nshvc_shader_load("truce");
        image = nshvc_image_create(WIDTH, HEIGHT + 1, NSHVC_IMAGE_RGBA);
        for (unsigned i = 0; i < 2; i++) layers[i] = nshvc_draw_list_create();
    }
    if (!shader.id || !image.id || !layers[0].id || !layers[1].id) return;
    refresh();
    draw_grid();
    active = true;
    if (trace && !previous) fprintf(stderr, "truce: relief at %d %d\n", focus_x, focus_y);
}

bool truce_layer(unsigned layer, nshvc_layer *to)
{
    if (!active || layer > LAYER_2) return false;
    to->draw_list = layers[layer];
    to->draw_list_place = layer == LAYER_1 ? NSHVC_LIST_FRONT : NSHVC_LIST_BACK;
    return true;
}

void truce_project_sprite(nshvc_sprite *s)
{
    int x, y;
    if (!active || s->tile >= NAME_TILES ||
        !WorldSpriteOrigin(s->tile, s->x - view.margin, s->y - picture_rows_above(), &x, &y)) return;
    int wx = focus_x + x - SCREEN_WIDTH / 2, wy = focus_y + y - SCREEN_LINES / 2;
    if (wx <= LEFT || wx >= LEFT + WIDTH || wy <= TOP || wy >= TOP + HEIGHT) return;

    float fx = s->x_sub / 256.0f, fy = s->y_sub / 256.0f;
    float h = terrain(wx, wy);
    if (s->tile >= PARTY_TILES && s->tile < PARTY_EXTRA_TILES + 32) h = clampf(h, -2.0f, 1.0f);
    nshvc_vertex p = project(wx + fx, wy + fy, h);
    s->x += (int)floorf(p.x) - x - view.margin;
    s->y += (int)floorf(p.y) - y - picture_rows_above();
    s->x_sub = (s16)((p.x - floorf(p.x)) * 256);
    s->y_sub = (s16)((p.y - floorf(p.y)) * 256);
}
