/*
 * The opening's field maps. Keep the two sprite priority bands, the game's
 * window rows and the third layer (the light in the house and the clouds).
 * Nothing here is saved. The same picture can be drawn again after run-ahead.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "field/field.h"
#include "field/field_frame.h"
#include "field/field_objects.h"
#include "system/system.h"
#include "video/picture_lines.h"
#include "video/truce.h"

enum {
    HOUSE = 1, BEDROOM = 2, SOUTH = 5, WEST = 6, EAST = 7, TELEPOD = 8, TENT = 434, NORTH = 439,
    W = 800, H = 336, STEP = 4, COLS = W / STEP + 1, ROWS = H / STEP + 1, BATCH = 8,
    MASK = FIELD_MAP_CELLS * 8 - 1
};

typedef struct Stage {
    nshvc_image sheet;
    nshvc_shader shader;
    nshvc_draw_list bands[2];
    u32 ink[W * (H + 1)];
    float z[ROWS][COLS];
    nshvc_vertex edge[2][COLS], faces[6 * COLS * BATCH];
} Stage;

static Stage *stage;
static int place, centre_x, centre_y, origin_x, origin_y, half_w, half_h;
static bool showing;

bool fair_place(void)
{
    const FrameWork *work = system_frame_work_now();
    if (!work || work->run != FieldFrameWork) return false;
    switch (game.arrival.place) {
    case HOUSE: case BEDROOM: case SOUTH: case NORTH: case TENT:
    case WEST: case EAST: case TELEPOD:
        return true;
    default:
        return false;
    }
}

/* Roof folds, stalls, the bell arch and the back walls. Coordinates are in
   each map's own dots, including the offset of the upstairs room. The canvas
   peaks and the ridges of the awnings have different cross sections. */
typedef struct Rise {
    int scene, x, y, rx, ry, height;
    bool round;
} Rise;
static const Rise rises[] = {
    { BEDROOM, 376,  64, 80, 40, 16, false }, { BEDROOM, 424, 124, 24, 36, 7, false },
    { HOUSE,   80,  44, 56, 36, 15, false }, { HOUSE, 184, 60, 48, 36, 12, false },
    { HOUSE,   80, 132, 28, 32,  8, false }, { HOUSE, 152, 124, 28, 36, 8, false },
    { SOUTH,  696, 400, 60, 64, 32, true }, { SOUTH, 304, 456, 36, 44, 23, true },
    { SOUTH,  512, 456, 36, 44, 23, true }, { SOUTH, 240, 552, 36, 48, 24, true },
    { SOUTH,  384, 516, 32, 40, 16, true },
    { SOUTH,  128, 404, 40, 32, 13, false }, { SOUTH, 80, 424, 24, 32, 12, false },
    { SOUTH,  352, 432, 20, 32, 12, false }, { SOUTH, 416, 432, 20, 32, 12, false },
    { SOUTH,  336, 580, 24, 32, 12, false }, { SOUTH, 432, 580, 24, 32, 12, false },
    { SOUTH,  480, 560, 40, 32, 14, false },
    { NORTH,  320, 104, 36, 48, 24, true }, { NORTH, 592, 120, 36, 48, 24, true },
    { NORTH,  160, 112, 40, 36, 12, false }, { NORTH, 256, 116, 20, 36, 12, false },
    { NORTH,  128, 212, 20, 44, 12, false }, { NORTH, 192, 228, 20, 44, 12, false },
    { NORTH,  448,  48, 20, 32, 12, false }, { NORTH, 504, 80, 44, 36, 12, false },
    { NORTH,  656, 128, 36, 44, 12, false }, { NORTH, 592, 224, 20, 44, 12, false },
    { NORTH,  392, 124, 36, 28, 17, false },
    { WEST,   208,  30, 36, 44, 21, true },
    { EAST,    88, 124, 28, 36,  9, false }, { EAST, 168, 124, 28, 36, 9, false },
    { TENT,    88,  54, 24, 32,  9, true }, { TENT, 168, 54, 24, 32, 9, true },
    { TELEPOD, 66, 49, 28, 32, 16, true }, { TELEPOD, 190, 49, 28, 32, 16, true }
};

static float unit(float a) { return fminf(1, fmaxf(0, a)); }

/* The terrace at the top of the stairs is raised all the way across.
   This is the surface the actors stand on, without roofs or furniture. */
static float floor_z(float y)
{
    if (place == NORTH) return 14 * unit((352 - y) / 88);
    if (place == SOUTH) return 8 * unit((380 - y) / 56);
    if (place == TELEPOD) return 10 * unit((140 - y) / 72);
    if (place == EAST || place == WEST) return 6 * unit((160 - y) / 112);
    if (place == TENT) return 9 * unit((192 - y) / 128);
    return 0;
}

static void build_stage(void)
{
    int left = origin_x, top = origin_y;
    for (int j = 0; j < ROWS; j++) {
        float z = floor_z(top + j*STEP);
        for (int i = 0; i < COLS; i++) stage->z[j][i] = z;
    }
    for (unsigned n = 0; n < COUNT(rises); n++) {
        const Rise *r = rises + n;
        if (place != r->scene) continue;
        int x = r->x - left, y = r->y - top;
        for (int j = y > r->ry ? (y - r->ry)/STEP : 0; j < ROWS && j*STEP <= y + r->ry; j++) {
            for (int i = x > r->rx ? (x - r->rx)/STEP : 0; i < COLS && i*STEP <= x + r->rx; i++) {
                float u = fabsf((float)(i*STEP - x) / r->rx), v = fabsf((float)(j*STEP - y) / r->ry);
                float rise = r->round ? 1 - sqrtf(u*u + v*v) : fminf(1 - v, 3 * (1 - u));
                float z = floor_z(top + j*STEP) + r->height * unit(rise);
                stage->z[j][i] = fmaxf(stage->z[j][i], z);
            }
        }
    }
}

/* Red holds the live palette index. Green is skylight and blue the contact
   shadow. Alpha selects the band's priority. Map rows beyond MASK belong to
   the original dialogue window and must never wrap into the scenery. */
static u32 dot_at(int x, int y)
{
    /* The house shares a map with other interiors. Do not let the
       extra reach of the lens reveal the adjoining rooms at its edges. */
    if (place == BEDROOM && (x < 288 || x >= 464 || y < 16 || y >= 224)) return 0;
    if (place == TENT && (y < 0 || y >= 224)) return 0;
    if (place == HOUSE && (x < 16 || x >= 240 || y < 0 || y >= 224)) return 0;
    int at = ((y & MASK) >> 3) * FIELD_MAP_CELLS + ((x & MASK) >> 3);
    const Cell *a = field_maps[0].cells + at, *b = field_maps[1].cells + at;
    if (b->priority > a->priority) {
        const Cell *swap = a; a = b; b = swap;
    }
    for (int i = 0; i < 2; i++) {
        const Cell *c = i ? b : a;
        const Tile *tile = field_ground_tiles.tiles + c->tile;
        int col = (x & 7) ^ (c->hflip ? 7 : 0), row = (y & 7) ^ (c->vflip ? 7 : 0);
        unsigned dot = tile->dots[row][col];
        if (dot) return (c->priority ? 0xff000000u : 0x40000000u) | ((16*c->palette + dot) << 16);
    }
    return 0;
}

static void paint(int left, int right)
{
    for (int i = 0; i < 128; i++) {
        u32 c = picture.colours[i];
        stage->ink[W*H + i] = 0xff000000u | ((c & 31)*255/31 << 16)
            | (((c >> 5) & 31)*255/31 << 8) | ((c >> 10) & 31)*255/31;
    }
    /* Read the live curtain tiles. Morning light follows the opening
       animation rather than the number of frames since the game started. */
    if (place == BEDROOM) {
        unsigned light = 0;
        for (int y = 44; y < 72; y += 2) {
            for (int x = 382; x < 402; x += 2) {
                unsigned c = stage->ink[W*H + (dot_at(x,y) >> 16 & 127)];
                light += (c >> 8) & 255;
            }
        }
        stage->ink[W*H + 128] = 0xff000000u | (light / 140);
    }
    for (int y = 0; y < H; y++) {
        int j = y / STEP;
        for (int x = left; x < right; x += STEP) {
            int i = x / STEP;
            float z = stage->z[j][i];
            float slope = stage->z[j+1][i] - stage->z[j][i+1];
            float shade = 0;
            for (int d = 1; d <= 5 && i+d < COLS && j >= d; d++) {
                shade = fmaxf(shade, (stage->z[j-d][i+d] - z - 2*d) / (4 + d));
            }
            u32 light = (u32)(160 + 32*unit(slope/3) - 36*unit(-slope/3) - 48*unit(shade));
            for (int k = 0; k < STEP; k++) {
                stage->ink[y*W + x+k] = dot_at(origin_x + x+k, origin_y + y) | (light << 8);
            }
        }
    }
}

/* One footprint per person, including passers-by. Use the same on-screen
   spot as SpriteListBuild and FieldSpritesShow, even during a camera pan. */
static void shadows(void)
{
    bool seen[FIELD_OBJECTS] = { false };
    for (unsigned i = 0; i < SPRITES; i++) {
        const Sprite *part = picture.sprites + i;
        unsigned n = part->palette - FIELD_FIGURE_PALETTES;
        if (!part->shown || n >= FIELD_OBJECTS || seen[n]) continue;
        seen[n] = true;
        const FieldObject *o = field_objects + n;
        if (o->jumps || o->type > OBJECT_PERSON || (!o->solid && o->type == OBJECT_PERSON)) continue;
        int cx = centre_x - origin_x - SCREEN_WIDTH/2 + o->screen_x + field_slide_x - field_screen.shake_x;
        int cy = centre_y - origin_y - SCREEN_LINES/2 + o->screen_y + field_slide_y - field_screen.shake_y;
        for (int y = -2; y <= 5; y++) {
            if ((unsigned)(cy+y) >= H) continue;
            for (int x = -14; x <= 8; x++) {
                if ((unsigned)(cx+x) >= W) continue;
                float u = (x + y*1.6f) / 8, v = (y - 1) / 3.5f;
                u32 *texel = &stage->ink[(cy+y)*W + cx+x];
                unsigned dark = (unsigned)(135*unit(1 - u*u - v*v));
                if ((*texel & 255) < dark) *texel = (*texel & ~255u) | dark;
            }
        }
    }
}

static nshvc_vertex project(float x, float y, float z)
{
    float dx = x - centre_x, dy = y - centre_y;
    float dz = z - floor_z(centre_y);
    float depth = 0.39f*dy + 0.92f*dz;
    float w = 1 - 0.00155f*depth;
    return (nshvc_vertex){
        .x = half_w + dx / w, .y = SCREEN_LINES/2 + picture_rows_above() + (0.945f*dy - 0.39f*dz)/w,
        .z = 0.5f - depth/256, .w = w, .u = x - origin_x, .v = y - origin_y
    };
}

/* A line between two posts. The cable sags in world space. Only the
   free corner of each pennant follows the breeze. Keep it behind actors. */
static void pennants(int x, int end, int y, float t)
{
    if (y < centre_y-half_h-8 || y > centre_y+half_h+50 ||
        end < centre_x-half_w-16 || x > centre_x+half_w+16) return;
    static const u32 fabric[] = { 0xffc42a46, 0xffffb536, 0xff216688, 0xfff6df9e, 0xff269982 };
    enum { FLAGS = 11 };
    nshvc_vertex cord[FLAGS*2+4], flags[FLAGS*3];
    float base = floor_z(y), dx = (float)(end-x) / FLAGS;
    for (int i = 0; i < FLAGS; i++) {
        float a = (float)i / FLAGS, b = (float)(i+1) / FLAGS;
        float z = base+54 - 44*a*(1-a), next = base+54 - 44*b*(1-b);
        float at = x + i*dx, wind = sinf(t*2.7f + at*0.095f);
        nshvc_vertex *v = flags + i*3;
        cord[2*i] = project(at,y,z);
        cord[2*i+1] = project(at+dx,y,next);
        v[0] = project(at+1,y,z);
        v[1] = project(at+dx-1,y,next);
        v[2] = project(at+dx*0.5f-2+wind, y+2+1.5f*wind, (z+next)*0.5f-16);
        v[0].colour = v[1].colour = fabric[i % COUNT(fabric)];
        v[2].colour = fabric[i % COUNT(fabric)];
    }
    for (int k = 0; k < 2; k++) {
        int post = k ? end : x;
        cord[FLAGS*2+k*2] = project(post,y,base);
        cord[FLAGS*2+k*2+1] = project(post,y,base+57);
    }
    for (unsigned i = 0; i < COUNT(cord); i++) cord[i].colour = 0xff75422a;
    nshvc_draw_lines(stage->bands[LAYER_2],cord,COUNT(cord),NULL);
    nshvc_draw_tris(stage->bands[LAYER_2],flags,COUNT(flags),NULL);
}

static void draw(void)
{
    int width = half_w*2, height = half_h*2;
    int left = ((W/2 - half_w*11/10 - 8) / STEP) * STEP;
    float t = game.time.frames/60.0f + game.time.seconds + game.time.minute_ones*60;
    nshvc_material m = { .image = stage->sheet, .shader = stage->shader,
        .inputs = { 0, place, t, origin_x, origin_y, width, height, H } };
    build_stage();
    paint(left, W-left);
    shadows();
    nshvc_image_write(stage->sheet, stage->ink);
    for (int band = 0; band < 2; band++) nshvc_draw_list_clear(stage->bands[band], width, height);
    unsigned count = 0;
    for (int j = 0; j < ROWS; j++) {
        nshvc_vertex *a = stage->edge[(j+1)&1], *b = stage->edge[j&1];
        for (int i = left/STEP; i <= (W-left)/STEP; i++) {
            b[i] = project(origin_x + i*STEP, origin_y + j*STEP, stage->z[j][i]);
            if (j == 0 || i == left/STEP) continue;
            nshvc_vertex *v = stage->faces + count;
            v[0] = a[i-1]; v[1] = a[i]; v[2] = b[i-1];
            v[3] = b[i-1]; v[4] = a[i]; v[5] = b[i];
            count += 6;
        }
        if (!count || (j % BATCH && j+1 < ROWS)) continue;
        for (int band = 0; band < 2; band++) {
            m.inputs[0] = band == LAYER_1;
            nshvc_draw_tris(stage->bands[band], stage->faces, count, &m);
        }
        count = 0;
    }
    if (place == SOUTH) {
        pennants(312, 456, 680, t);
        pennants(156, 268, 502, t);
        pennants(548, 660, 502, t);
    } else if (place == NORTH) {
        pennants(144, 288, 246, t);
        pennants(496, 624, 246, t);
    }
}

void fair_prepare(bool allow, bool trace)
{
    int last = showing ? place : -1;
    showing = false;
    const Layer *a = picture.layer, *b = a+1;
    if (!allow || !fair_place() || picture.off || !picture.brightness || picture.mode != 1 ||
        picture.ground.on || picture.figure_count || picture.mode7.tiles || field_screen.waves[LAYER_2] ||
        picture.sprite_tiles != &field_sprite_tiles || a->map != field_maps || b->map != field_maps+1 ||
        a->tiles != &field_ground_tiles || b->tiles != a->tiles || a->scroll_x != b->scroll_x ||
        a->scroll_y != b->scroll_y || a->mosaic > 1 || b->mosaic > 1 ||
        (picture.main & (SHOW_1|SHOW_2)) != (SHOW_1|SHOW_2) || !field_ground_tiles.tiles ||
        !field_maps[0].cells || !field_maps[1].cells) return;
    half_w = SCREEN_WIDTH/2 + view.margin;
    half_h = SCREEN_LINES/2 + view.margin_rows;
    if (half_w*11/10 + 12 > W/2 || half_h > 132) return;
    if (!stage) {
        stage = calloc(1, sizeof *stage);
        if (!stage) return;
        stage->shader = nshvc_shader_load("fair");
        stage->sheet = nshvc_image_create(W, H+1, NSHVC_IMAGE_RGBA);
        for (int i = 0; i < 2; i++) stage->bands[i] = nshvc_draw_list_create();
    }
    if (!stage->shader.id || !stage->sheet.id || !stage->bands[0].id || !stage->bands[1].id) return;
    place = game.arrival.place;
    centre_x = (a->scroll_x + SCREEN_WIDTH/2) & MASK;
    centre_y = (a->scroll_y + SCREEN_LINES/2 + 1) & MASK;
    /* Keep triangle edges fixed to the map while the camera scrolls. */
    origin_x = (centre_x - W/2) & ~(STEP-1);
    origin_y = (centre_y - H/2) & ~(STEP-1);
    draw();
    showing = true;
    if (trace && last != place) fprintf(stderr, "truce: field %d\n", place);
}

bool fair_layer(unsigned layer, nshvc_layer *to)
{
    if (!showing || layer > LAYER_2) return false;
    to->draw_list = stage->bands[layer];
    to->draw_list_place = layer == LAYER_1 ? NSHVC_LIST_FRONT : NSHVC_LIST_BACK;
    if (layer == LAYER_1 && dialogue_is_open() && beside_on[NSHVC_LINE_SCROLL_Y]) {
        /* Inside the dialogue, give the frame back to the tile renderer.
           Layer 3 and the game's own line effects still draw the text. */
        to->tiles = field_ground_tiles.handle;
        to->map = field_maps[0].handle;
        to->tile_size = 8;
        to->wrap = 1;
        const s32 *middle = line_values[NSHVC_LINE_SCROLL_Y] + MARGIN_ROWS_MOST;
        const s32 *sides = beside_values[NSHVC_LINE_SCROLL_Y] + MARGIN_ROWS_MOST;
        bool off = false;
        for (int line = 0; line < SCREEN_LINES; line++) {
            bool frame = middle[line] != sides[line];
            unsigned row = line + picture_rows_above();
            if (view.margin && frame) {
                nshvc_line_from(row, 1, NSHVC_LINE_DRAW_LIST, NSHVC_LIST_OFF);
                nshvc_line_from(row, SCREEN_WIDTH, NSHVC_LINE_DRAW_LIST, NSHVC_LIST_FRONT);
            } else if (!view.margin && off != frame) {
                nshvc_line(row, NSHVC_LINE_DRAW_LIST, frame ? NSHVC_LIST_OFF : NSHVC_LIST_FRONT);
                off = frame;
            }
        }
    }
    return true;
}

void fair_project_sprite(nshvc_sprite *s)
{
    unsigned n = s->palette - FIELD_FIGURE_PALETTES;
    if (!showing || n >= FIELD_OBJECTS || s->tile < FIELD_FIGURE_TILES) return;
    const FieldObject *o = field_objects + n;
    int x = o->screen_x + field_slide_x - field_screen.shake_x;
    int y = o->screen_y + field_slide_y - field_screen.shake_y;
    int wx = centre_x + x - SCREEN_WIDTH/2, wy = centre_y + y - SCREEN_LINES/2;
    nshvc_vertex p = project(wx, wy, floor_z(wy));
    s->x += (int)floorf(p.x) - x - view.margin;
    s->y += (int)floorf(p.y) - y - picture_rows_above();
    s->x_sub = (s16)((p.x - floorf(p.x))*256);
    s->y_sub = (s16)((p.y - floorf(p.y))*256);
}
