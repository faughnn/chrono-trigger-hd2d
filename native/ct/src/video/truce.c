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
#include "video/village.h"
#include "world/world_map.h"
#include "world/world_people.h"

enum { LEFT = -112, TOP = -96, WIDTH = 1088, HEIGHT = 1264, STEP = 4, SEA = 36, LAST_SEA = 47 };
enum { PIXELS = WIDTH * HEIGHT, GRID = WIDTH / STEP + 1 };
typedef struct Surface {
    u32 texels[PIXELS + WIDTH];  /* index, light, water distance and priority, then one palette row */
    float heights[PIXELS];
    u32 versions[4];
    u16 palette[128];
    nshvc_vertex row[2][GRID], triangles[6 * GRID * 16];
} Surface;

static Surface *land;
static nshvc_shader shader;
static nshvc_image image;
static nshvc_draw_list layers[2];
static bool enabled, active, trace, initialized;
static int focus_x, focus_y;

/* The first panorama visits the same coastline before the party is on foot. */
static bool in_truce(void)
{
    Spot p = game.travel.walkers[0];
    bool present = game.arrival.place == FIRST_WORLD && world_map.number == 0;
    bool past = game.arrival.place == FIRST_WORLD+1 && world_map.number == 1;
    bool on_foot = world_map.main_state == WORLD_WALKS && game.travel.guidance == LED_BY_PAD
        && game.travel.by == BY_FOOT;
    bool road = past && p.x >= 176 && p.x <= 488 && p.y >= 176 && p.y <= 352;
    /* WORLD_WALKS starts after fade-in and ends before fade-out. The
       same world layers stay visible throughout both fades and on the ferry. */
    bool truce = present && p.x >= 272 && p.x <= 544 && p.y >= 144 && p.y <= 384;
    return world_shown == SHOWS_WORLD && ((present && game.story[STORY_PROGRESS] < 12) ||
        (on_foot && (road || truce)))
        && picture.layer[0].map == &world_layer_maps[0] && picture.layer[1].map == &world_layer_maps[1]
        && picture.sprite_tiles == &world_sprite_tiles && picture.mode == 1;
}

/* A diagnostic snapshot for tests/present.py. Use the same four samples
   as the walking code. A marked tile is only a candidate, since event
   scripts can prevent the party from entering it. */
static void trace_roads(void)
{
    Spot p = game.travel.walkers[0];
    fprintf(stderr,"roads: %u %u\n",p.x/8,p.y/8);
    for (int j = 0; j < WORLD_ROWS; j++) {
        char row[WORLD_COLUMNS+1];
        for (int i = 0; i < WORLD_COLUMNS; i++) {
            WorldGround g = WorldGroundRound(i*8,j*8);
            row[i] = WorldGroundBlocksWalking(g) ? '#' : WorldGroundIsMarked(g) ? 'x' : '.';
        }
        row[WORLD_COLUMNS] = 0;
        fprintf(stderr,"road: %s\n",row);
    }
    for (unsigned i = 0; i < world_record()->exits; i++) {
        const WorldExit *e = world_map.exits+i;
        if (e->on) fprintf(stderr,"exit: %u %u %u\n",e->x,e->y%WORLD_BIG_ROWS,e->place);
    }
}

void truce_input(const nshvc_input *input)
{
    if (!initialized) {
        enabled = getenv("CT_TRUCE_ORIGINAL") == NULL;
        trace = getenv("CT_TRUCE_TRACE") != NULL;
        initialized = true;
    }
    if (trace) {
        static bool walking;
        bool on_foot = game.arrival.place == FIRST_WORLD && world_map.number == 0 &&
            world_map.main_state == WORLD_WALKS && game.travel.by == BY_FOOT &&
            game.travel.guidance == LED_BY_PAD && game.story[STORY_PROGRESS] > 0 &&
            game.story[STORY_PROGRESS] < 12;
        if (on_foot && !walking && getenv("CT_TRUCE_ROADS")) trace_roads();
        walking = on_foot;
        static int location = -1, progress = -1;
        if (location != game.arrival.place || progress != game.story[STORY_PROGRESS]) {
            location = game.arrival.place;
            progress = game.story[STORY_PROGRESS];
            fprintf(stderr, "route: %d %d %llu\n", location, progress, (unsigned long long)nshvc_updates());
        }
    }
    if (!NSHVC_KEY_PRESSED(input, 'H') || !(in_truce() || fair_place())) {
        return;
    }
    for (unsigned i = 0; i < ACTIONS; i++) {
        if (bindings.keys[i] == 'H') {
            return;
        }
    }
    enabled = !enabled;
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

/* A cottage with two gables, overhanging slate planes and a chimney.
   Each face gets a square of its own for the timber and tile patterns. */
static nshvc_mesh cottage;
static const nshvc_instance green[] = {
    {422,250,1,0.82f}, {438,261,1,1.05f}, {348,285,1,0.98f}, {376,254,1,0.94f},
    {414,300,1,0.80f}, {379,329,1,0.88f}, {504,312,1,0.86f}
};
static const nshvc_instance blue[] = {
    {346,272,1,1.03f}, {354,255,1,0.9f}, {365,261,1,0.82f}, {379,246,1,0.85f},
    {395,320,1,1.05f}, {409,319,1,0.90f}, {429,302,1,0.98f}, {434,315,1,0.82f}
};

typedef struct Point { float x, y, z; } Point;
static void quad(nshvc_mesh_vertex *v, unsigned face, Point a, Point b, Point c, Point d)
{
    float u = face * 16;
    v[0] = (nshvc_mesh_vertex){ a.x,a.y,a.z,u,0,0 };
    v[1] = (nshvc_mesh_vertex){ b.x,b.y,b.z,u+16,0,0 };
    v[2] = (nshvc_mesh_vertex){ c.x,c.y,c.z,u,16,0 };
    v[3] = v[2];
    v[4] = v[1];
    v[5] = (nshvc_mesh_vertex){ d.x,d.y,d.z,u+16,16,0 };
}

static void make_cottage(void)
{
    nshvc_mesh_vertex v[11*6];
    Point a = {-6,5,8}, b = {6,5,8}, c = {-6,-5,8}, d = {6,-5,8};
    Point e = {-6,5,0}, f = {6,5,0}, g = {-6,-5,0}, h = {6,-5,0};
    Point peak = {0,5,14}, ridge = {0,6,14}, back = {0,-6,14};
    quad(v, 0, a,b,e,f);
    quad(v+6, 1, c,a,g,e);
    quad(v+12, 1, b,d,f,h);
    quad(v+18, 2, peak,peak,a,b);
    quad(v+24, 3, back,ridge,(Point){-7,-6,7},(Point){-7,6,7});
    quad(v+30, 4, back,ridge,(Point){7,-6,7},(Point){7,6,7});
    Point fl = {2,-1,16}, fr = {4,-1,16}, bl = {2,-3,16}, br = {4,-3,16};
    quad(v+36, 5, bl,br,fl,fr);
    quad(v+42, 6, fl,fr,(Point){2,-1,9},(Point){4,-1,9});
    quad(v+48, 7, bl,fl,(Point){2,-3,9},(Point){2,-1,9});
    quad(v+54, 7, fr,br,(Point){4,-1,9},(Point){4,-3,9});
    quad(v+60, 1, d,c,h,g);
    cottage = nshvc_mesh_create(COUNT(v));
    if (cottage.id) nshvc_mesh_write(cottage, v, COUNT(v));
}

/* The model camera and the ground share the same eye and reciprocal depth.
   The ground alone compensates for the perspective already in its artwork. */
static const float lens = 1.0f / 0.0012f;
/* Woodland runs follow the 1000 AD shoreline and stop at paths,
   houses, the fair and the mountain pass. Keep the spacing irregular. */
static const struct {
    int x, y, trees;
} woods[] = {{352, 141, 3},  {403, 158, 3}, {414, 170, 7}, {334, 173, 2}, {337, 188, 9},  {434, 189, 4},
             {320, 201, 8},  {450, 205, 4}, {312, 212, 9}, {448, 220, 4}, {303, 223, 10}, {441, 231, 3},
             {251, 240, 10}, {276, 251, 7}, {298, 262, 4}, {303, 273, 3}, {177, 177, 4},  {176, 191, 6},
             {181, 204, 7},  {199, 218, 6}, {212, 231, 5}, {191, 245, 6}, {173, 261, 8},  {184, 274, 5},
             {287, 314, 3},  {281, 324, 4}, {299, 331, 1}, {195, 332, 4}, {206, 345, 3},  {213, 356, 2}};

static void buildings(nshvc_material material)
{
    if (!cottage.id) return;
    float c = 0.785f, s = 0.62f, scale = lens/(c*c+s*s);
    nshvc_view camera = {
        .eye = {focus_x, focus_y + s*scale, c*scale},
        .rot = {1,0,0, 0,c,-s, 0,-s,-c},
        .f = 1.04f*lens, .cx = SCREEN_WIDTH/2 + view.margin,
        .cy = SCREEN_LINES/2 + picture_rows_above(), .near = 1,
        .depth_a = 0.5f + lens/640, .depth_b = lens*lens/640, .depth_max = 1
    };
    material.inputs[7] = 1;
    nshvc_draw_mesh(layers[LAYER_2], cottage, &camera, green, COUNT(green), &material);
    material.inputs[7] = 2;
    nshvc_draw_mesh(layers[LAYER_2], cottage, &camera, blue, COUNT(blue), &material);
    nshvc_instance trees[COUNT(woods) * 10];
    unsigned count = 0;
    for (unsigned i = 0; i < COUNT(woods); i++) {
        for (int j = 0; j < woods[i].trees && count < COUNT(trees); j++) {
            int k = (i * 17 + j * 23) % 31;
            int x = woods[i].x + 10 * j + k % 4, y = woods[i].y + k % 6;
            if (abs(x - focus_x) > view.margin + 185 || abs(y - focus_y) > 191) continue;
            trees[count++] = (nshvc_instance){x, y, 1, .28f + .0035f * k};
        }
    }
    village_forest(layers[LAYER_2], &camera, material, trees, count);
}

/* Sink the old painted roofs under the mesh and keep each foundation's
   original stone edge. Cast the pitch of the roof onto the nearby grass. */
static void foundation(nshvc_instance house)
{
    int base = ((int)house.y - TOP)*WIDTH + (int)house.x - LEFT;
    for (int y = -12; y <= 10; y++) {
        for (int x = -17; x <= 8; x++) {
            int at = base + y*WIDTH + x;
            float dx = x/house.size, dy = y/house.size;
            if (fabsf(dx) <= 6 && dy >= -10 && dy <= 5) {
                land->heights[at] = 0;
                land->texels[at] &= 0x40ffffffu;
            }
            float a = fmaxf(0, fabsf(dx+6)-6), b = fmaxf(0, fabsf(dy-3)-4);
            float shade = 1 - 0.42f * clampf(1 - (a*a+b*b)*0.08f,0,1);
            unsigned light = (land->texels[at] >> 8) & 255;
            land->texels[at] = (land->texels[at] & ~0xff00u) | ((u32)(light*shade) << 8);
        }
    }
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
    float row[HEIGHT > WIDTH ? HEIGHT : WIDTH];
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
    u32 versions[] = { world_layer_maps[0].version, world_layer_maps[1].version, world_ground_tiles.version,
                       world_map.number };
    if (memcmp(land->versions, versions, sizeof versions) != 0) {
        sculpt();
        if (world_map.number == 0) {
            for (unsigned i = 0; i < COUNT(green); i++) foundation(green[i]);
            for (unsigned i = 0; i < COUNT(blue); i++) foundation(blue[i]);
        }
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
    float w = 1 - depth / lens;
    return (nshvc_vertex){
        .x = SCREEN_WIDTH / 2 + view.margin + 1.04f * dx / w,
        .y = SCREEN_LINES / 2 + picture_rows_above() + 1.04f * (0.785f * dy - 0.62f * height) / w,
        .z = 0.5f - depth / (640.0f * w), .w = w, .u = x - LEFT, .v = y - TOP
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
        .inputs = { 0, HEIGHT, t, focus_x - LEFT, focus_y - TOP, width, height, world_map.number ? -2 : game.story[STORY_PROGRESS] == 0 ? -1 : 0 } };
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
    if (world_map.number == 0) buildings(m);
}

void truce_prepare(bool allow)
{
    const Layer *a = &picture.layer[0], *b = &picture.layer[1];
    bool previous = active;
    active = false;
    fair_prepare(enabled && allow, trace);
    if (!enabled || !allow || !in_truce() || picture.off || picture.cut_on || picture.ground.on ||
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
        make_cottage();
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
    if (trace && enabled && layer == LAYER_1 && !picture.off && picture.brightness &&
        picture.layer[0].map == world_layer_maps && world_map.number == 0 &&
        game.story[STORY_PROGRESS] > 0 && game.story[STORY_PROGRESS] < 12) {
        /* Trace every visible world frame independently of in_truce().
           A lost frame at either end of a fade is a regression. */
        fprintf(stderr,"world: %llu %u %d\n",(unsigned long long)nshvc_updates(),picture.brightness,active);
    }
    if (!active) return fair_layer(layer, to);
    if (layer > LAYER_2) return false;
    to->draw_list = layers[layer];
    to->draw_list_place = layer == LAYER_1 ? NSHVC_LIST_FRONT : NSHVC_LIST_BACK;
    return true;
}

void truce_project_sprite(nshvc_sprite *s)
{
    int x, y;
    if (!active) {
        fair_project_sprite(s);
        return;
    }
    if (s->tile >= NAME_TILES ||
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
