/*
 * The opening's field maps. Keep the two sprite priority bands, the game's
 * window rows and the light in the house. The market casts its own shadows.
 * Nothing here is saved. The same picture can be drawn again after run-ahead.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "field/field.h"
#include "field/field_frame.h"
#include "field/field_objects.h"
#include "system/system.h"
#include "video/figure.h"
#include "video/guardia.h"
#include "video/house.h"
#include "video/interior.h"
#include "video/present.h"
#include "video/picture_lines.h"
#include "video/truce.h"
#include "video/village.h"
#include "video/village_art.h"

enum {
    W = ART_WIDTH,
    H = 464,
    STEP = 4,
    COLS = W / STEP + 1,
    ROWS = H / STEP + 1,
    ACTOR_SHEET = 256,
    AWNING = 32,
    MARKET_ROWS = 2 * AWNING + 16,
    BATCH = 8,
    MASK = FIELD_MAP_CELLS * 8 - 1
};

_Static_assert(GRID_SIDE == (int)FIELD_MAP_CELLS, "Survey dimensions must match the field");
_Static_assert(6*(ACTOR_SHEET/16)*(ACTOR_SHEET/16) <= 6*COLS*BATCH, "Actor triangle capacity");
_Static_assert(LEATHER == 15 && PAPER == 20, "See village.shade");
_Static_assert(TRAY == 31 && DISHES == 32, "See village.shade");
_Static_assert(TEAL == 8 && RUG == 17 && PETAL == 18, "See village.shade");
_Static_assert(BARK == 11 && PINK_CLOTH == 28 && SIDE_CLOTH == 30 && ART_HEIGHT == 64, "See village.shade");

typedef struct Stage {
    RoomMesh *residence;
    nshvc_image interior;
    nshvc_shader sunlight;
    bool built;
    nshvc_image actors;
    u32 frames[ACTOR_SHEET * ACTOR_SHEET];
    nshvc_image atlas;
    Survey room;
    uint8_t levels[GRID_SIDE/2][GRID_SIDE/2];
    bool wall[H/2+2][W/2+2];
    bool softened[FIELD_OBJECTS];
    u32 pixels[GUARDIA_WIDTH * (GUARDIA_HEIGHT+1)];
    GuardiaPart fittings[GUARDIA_PARTS];
    GuardiaCut cuts[GUARDIA_PARTS];
    nshvc_image sheet;
    nshvc_map letters;
    nshvc_shader shader;
    nshvc_draw_list bands[2];
    u32 ink[W * (H + 1 + ART_HEIGHT + MARKET_ROWS)];
    float z[ROWS][COLS];
    /* Fixed knots in field coordinates, with a final row at the map edge. */
    float relief[MASK / STEP + 2][MASK / STEP + 2];
    int relief_place;
    nshvc_vertex edge[2][COLS], faces[6 * COLS * BATCH];
} Stage;

static Stage *stage;
static const GuardiaPart *parts;
static unsigned part_count;
static int place, centre_x, centre_y, origin_x, origin_y, half_w, half_h;
static bool generated, projecting_cap;
static bool showing, medieval, outdoors, town, measured;
static int field_id, cap_height, windows;
static float floor_focus;
static int room_left, room_top, room_right, room_bottom;
static float pitch, tilt, zoom, eye_x, eye_y, side, forward;
static const float lens = 435;

bool fair_place(void)
{
    const FrameWork *work = system_frame_work_now();
    if (!work || work->run != FieldFrameWork) return false;
    switch (game.arrival.place) {
    case HOUSE: case BEDROOM: case SOUTH: case NORTH: case TENT:
    case WEST: case EAST: case TELEPOD:
        return true;
    default:
        return guardia_place(game.arrival.place) ||
            (game.story[STORY_PROGRESS] < 12 && present_place(game.arrival.place));
    }
}

/* Relief for the remaining painted scenery and animated props. */
typedef struct Rise {
    int scene, x, y, rx, ry, height;
    bool round;
} Rise;
static const Rise rises[] = {
    { SOUTH, 80, 424, 24, 32, 12, false },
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

/* Only solid enclosure cells from a known tileset seed a divider. Read
   the palette index from the cell itself. Palette changes during a fade
   must never change the silhouette or the measured span. */
static bool divider(const Cell *c)
{
    switch (place_record->tile_set) {
    case 2: case 38: return c->tile == 737;
    case 4: return c->tile == 689;
    default: return false;
    }
}

static void survey(void)
{
    Survey *s = &stage->room;
    s->left = room_left/8;
    s->top = room_top/8;
    s->right = room_right/8;
    s->bottom = room_bottom/8;
    if (town) memset(stage->levels,0,sizeof stage->levels);
    for (int j = s->top; j < s->bottom; j++) {
        for (int i = s->left; i < s->right; i++) {
            int k = j*FIELD_MAP_CELLS+i;
            const Cell *a = field_maps[0].cells+k;
            unsigned back = field_map.tiles[LAYER_2][j/2][i/2];
            GroundLevel ground = MapGroundAtSpot((TileSpot){i/2,j/2},
                (Place){(i*8+4)*STEP_DOT,(j*8+4)*STEP_DOT}).level;
            if (town && !ground.apart) stage->levels[j/2][i/2]|=1<<ground.height;
            unsigned flags = 0;
            if (field_map.ground[j/2][i/2].door || field_map.exits[j/2][i/2] != NO_EXIT) flags |= OPENING;
            if (divider(a) && !(flags & OPENING)) flags |= FILL;
            if (!ground.apart && ground.height > HEIGHT_CLOSED && ground.height < HEIGHT_ANY) flags |= WALK;
            /* The matching left and right stair joints terminate the
               same wainscot as the straight bottom row. */
            if (town && j/2 > room_top/16 &&
                present_trim(back,field_map.tiles[LAYER_2][j/2-1][i/2])) {
                /* A diagonal walkable half reaches into this metatile.
                   The trim underneath ends at its full lower edge. */
                flags &= ~WALK;
                if (j&1) flags |= SKIRT;
            }
            if (a->priority && a->tile != 256) flags |= CROWN;
            s->flags[j][i] = flags;
        }
    }
    if (town) survey_room(s,centre_y/8);
    measure_walls(s);
}

/* Repeated upper art on a closed footprint stands above its backing.
   Keep the walk plane independent. A canopy may also cover an open path. */
static float surface(int x, int y)
{
    if (medieval) return guardia_surface(place,x,y);
    if (place == 32) {
        /* The bridge deck is the walkable strip. Drop the river away
           from both rails, including where the banks widen. */
        int i = x/8, j = y/8;
        const Survey *s = &stage->room;
        if (i < s->left || i >= s->right || j < s->top || j >= s->bottom) return 0;
        if (s->flags[j][i] & WALK) return 0;
        if (s->flags[j][i] & CROWN) return 9;
        return -24;
    }
    if (place == 20) {
        const Survey *s = &stage->room;
        float z = 0;
        for (int j = -2; j <= 2; j++) {
            for (int i = -2; i <= 2; i++) {
                int col = x/8+i, row = y/8+j;
                if (col < s->left || col >= s->right || row < s->top || row >= s->bottom) continue;
                int f = s->flags[row][col];
                z += ((f & CROWN) ? 36 : (f & WALK) ? 0 : 14)*(3-abs(i))*(3-abs(j));
            }
        }
        return z/81;
    }
    return fminf(measured_rise(&stage->room,x,y),fmaxf(0,cap_height-2));
}

static void build_stage(void)
{
    int left = origin_x, top = origin_y;
    if (measured && !medieval) {
        for (int j = 0; j < ROWS; j++) {
            for (int i = 0; i < COLS; i++) {
                stage->z[j][i] = surface(left+i*STEP,top+j*STEP);
            }
        }
        return;
    }
    if (medieval) {
        if (stage->relief_place != place) {
            for (int j = 0; j*STEP <= MASK+1; j++)
                for (int i = 0; i*STEP <= MASK+1; i++)
                    stage->relief[j][i] = guardia_surface(place, i*STEP, j*STEP);
            stage->relief_place = place;
        }
        for (int j = 0; j < ROWS; j++) {
            int y = top + j*STEP;
            for (int i = 0; i < COLS; i++) {
                int x = left + i*STEP;
                if (outdoors) {
                    int u = x < room_left ? room_left : x > room_right ? room_right : x;
                    int v = y < room_top ? room_top : y > room_bottom ? room_bottom : y;
                    stage->z[j][i] = stage->relief[v/STEP][u/STEP];
                } else stage->z[j][i] = (unsigned)x <= MASK+1 && (unsigned)y <= MASK+1 ?
                    stage->relief[y/STEP][x/STEP] : 0;
            }
        }
        return;
    }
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

static u32 tile_dot(const Cell *c, int x, int y)
{
    const Tile *tile = field_ground_tiles.tiles + c->tile;
    int col = (x & 7) ^ (c->hflip ? 7 : 0), row = (y & 7) ^ (c->vflip ? 7 : 0);
    unsigned dot = tile->dots[row][col];
    if (!dot) return 0;
    return (c->priority ? 0xff000000u : 0x40000000u) | ((16 * c->palette + dot) << 16);
}

/* Red holds the live palette index. Green is skylight and blue the contact
   shadow. Alpha selects the band's priority. Map rows beyond MASK belong to
   the original dialogue window and must never wrap into the scenery. */
static u32 dot_at(int x, int y)
{
    /* The camera can see past the trees at the edge of a map. Continue
       the outside strip of foliage into the unfocused margin. Never wrap
       to the other bank or the Gate tiles kept below the clearing. */
    if (place==SOUTH || place==NORTH) {
        /* Border trees can now leave a gap beside a loose pot. Mirror
           the outer cell only, never the nearby goods or another map. */
        int left=field_map.limits.left*16, right=(field_map.limits.right+1)*16;
        if (x<left) x=left+(left-1-x)%8;
        if (x>=right) x=right-1-(x-right)%8;
    }
    if (outdoors) {
        if (x < room_left) x = room_left + (room_left-1-x)%24;
        if (x >= room_right) x = room_right-1 - (x-room_right)%24;
        if (y < room_top) y = room_top + (room_top-1-y)%20;
        if (y >= room_bottom) y = room_bottom-1 - (y-room_bottom)%20;
    }
    if ((medieval || measured) && (x < room_left || x >= room_right || y < room_top || y >= room_bottom)) return 0;
    if (place == TENT && (y < 0 || y >= 224)) return 0;

    int at = ((y & MASK) >> 3) * FIELD_MAP_CELLS + ((x & MASK) >> 3);
    const Cell *a = field_maps[0].cells + at, *b = field_maps[1].cells + at;
    if (b->priority > a->priority) {
        const Cell *swap = a;
        a = b;
        b = swap;
    }
    for (int i = 0; i < 2; i++) {
        const Cell *c = i ? b : a;
        u32 dot = tile_dot(c,x,y);
        if (dot) {
            /* The mesh is depth-tested with the lower ground. A painted
               canopy in the upper list would slice straight through it. */
            if (place == WEST || place == EAST ||
                (place == NORTH && (y < 328 || x < 100 || x > 690)) ||
                (place == SOUTH && (y >= 548 || y <= 383 || x < 94 || x > 650)))
                dot = (dot & 0x00ffffff) | 0x40000000;
            return dot;
        }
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
    if (place == BEDROOM && !generated) {
        unsigned light = 0;
        for (int y = 44; y < 72; y += 2) {
            for (int x = 382; x < 402; x += 2) {
                unsigned c = stage->ink[W*H + (dot_at(x,y) >> 16 & 127)];
                light += (c >> 8) & 255;
            }
        }
        stage->ink[W*H + 128] = 0xff000000u | (light / 140);
    }
    if (!measured) village_art(place, stage->ink + W*H, dot_at);
    if (!generated && (place == HOUSE || place == BEDROOM)) return;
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
            u32 light = (parts || measured) ? (u32)(160 + 15 * unit(slope / 3) - 19 * unit(-slope / 3) - 25 * unit(shade))
                              : (u32)(160 + 32 * unit(slope / 3) - 36 * unit(-slope / 3) - 48 * unit(shade));
            for (int k = 0; k < STEP; k++) {
                stage->ink[y * W + x + k] = dot_at(origin_x + x + k, origin_y + y) | (light << 8);
            }
        }
    }
}

/* Each recognised pane supplies a source for the light on both the
   backing and the extracted objects. Coordinates are relative to the
   field, so the shaft stays attached during a scroll. */
static void furnishings(void)
{
    for (int y = room_top; y < room_bottom; y += 16) {
        for (int x = room_left; x < room_right; x += 16) {
            for (int layer = 0; layer < 2; layer++) {
                Fixture f = present_fixture(&field_map.tiles[layer][y/16][x/16],MAP_SIDE,
                    (room_right-x)/16,(room_bottom-y)/16);
                if (f.kind == UNMATCHED) continue;
                if (layer == LAYER_2 && f.kind == PANE && windows < 8) {
                    int u = x+8*f.width, v = y+8*f.height;
                    stage->ink[W*H+132+windows++] = 0xff000000u | ((u/4)<<16) | ((v/4)<<8) | f.width;
                }
                if (layer != LAYER_1 || f.kind == PANE || part_count >= GUARDIA_PARTS) continue;
                int foot = y+16*f.height;
                stage->fittings[part_count++] = (GuardiaPart){
                    FITTING,x,y,x+16*f.width,foot,foot-(f.kind == SEAT ? 21 : 13)};
            }
        }
    }
    stage->ink[W*H+131] = 0xff000000u | windows;
}

/* The atlas is rebuilt from the two live tile maps. A small transparent
   gutter keeps a defocused sample out of its neighbour on the shelf. */
static bool arrange_parts(void)
{
    windows = 0;
    if (part_count > GUARDIA_PARTS) return false;
    if (part_count) memcpy(stage->fittings,parts,part_count * sizeof *parts);
    if (measured && town) furnishings();
    if (!part_count) return true;
    parts = stage->fittings;
    /* Scan only the current field. Other rooms can occupy unused rows of
       the map buffer. Re-evaluate the live IDs on every event update. */
    for (int y = room_top; !town && y < room_bottom; y += 16) {
        for (int x = room_left; x < room_right; x += 16) {
            unsigned tile = field_map.tiles[LAYER_1][y/16][x/16];
            GuardiaPart chest;
            if (!guardia_chest(place,tile,x,y,&chest)) continue;
            if (part_count == GUARDIA_PARTS) return false;
            stage->fittings[part_count++] = chest;
        }
    }
    if (!stage->atlas.id)
        stage->atlas = nshvc_image_create(GUARDIA_WIDTH, GUARDIA_HEIGHT+1, NSHVC_IMAGE_RGBA);
    if (!stage->atlas.id) return false;
    return guardia_pack(parts,part_count,stage->cuts);
}

/* The linen is in the second background. Part of the altar is there too.
   These spans need a continuation of the adjacent paving or carpet once
   the art moves. Never fill the black space between rooms. */
static u32 under_part(const GuardiaPart *p, int x, int y, u32 back)
{
    if (p->kind == MASONRY && place == ORGAN)
        return y < 576 ? back : dot_at(x,642+(y&7));
    if (p->kind == TABLE) return dot_at(592+(x&15),y);
    if (p->kind == ALTAR) return dot_at(x,p->foot+(y&7));
    if (back) return back;
    if (p->kind == CHEST_LID || p->kind == CHEST_OPEN) return dot_at(x,y+16);
    if (place == QUEEN && p->left == 576) return dot_at(x+16,y);
    if (p->kind == PIPE_ORGAN) return dot_at(x,p->foot+(y&7));
    return 0;
}

static void separate_parts(int left, int right)
{
    memset(stage->softened,0,sizeof stage->softened);
    memset(stage->pixels,0,sizeof stage->pixels);
    u32 *palette = stage->pixels + GUARDIA_WIDTH*GUARDIA_HEIGHT;
    memcpy(palette,stage->ink+W*H,128*sizeof *palette);
    if (town) memcpy(palette+131,stage->ink+W*H+131,(windows+1)*sizeof *palette);
    /* Keep the same focus and lighting in atlas and field coordinates. */
    palette[128] = 0xff000000u | ((centre_x >> 8) << 16) | ((centre_x & 255) << 8);
    palette[129] = 0xff000000u | ((centre_y >> 8) << 16) | ((centre_y & 255) << 8);
    for (unsigned i = 0; i < part_count; i++) {
        const GuardiaPart *p = parts+i;
        GuardiaCut *cut = stage->cuts+i;
        bool chest = p->kind == CHEST_LID || p->kind == CHEST_OPEN;
        unsigned folds = 0, fold = 0;
        const ChestFold *lid = chest ? guardia_chest_folds(p->kind,&folds) : NULL;
        for (int y = p->top; y < p->foot; y++) {
            if ((unsigned)(y-origin_y) >= H || y < room_top || y >= room_bottom) continue;
            while (fold+1 < folds && y-p->top >= lid[fold+1].row) fold++;
            for (int x = p->left; x < p->right; x++) {
                int col = x-origin_x;
                if (col < left || col >= right || x < room_left || x >= room_right) continue;
                /* Both switches change the live passability of the spike
                   lanes. Leave retracted points flush with the paving. */
                bool blocked = false;
                if (p->kind == SPIKES) {
                    GroundLevel ground = MapGroundAtSpot((TileSpot){x/16,y/16},
                        (Place){x*STEP_DOT,y*STEP_DOT}).level;
                    blocked = !ground.apart && ground.height == HEIGHT_CLOSED;
                }
                int at = (y >> 3)*FIELD_MAP_CELLS + (x >> 3);
                u32 front = tile_dot(&field_maps[0].cells[at],x,y);
                u32 back = tile_dot(&field_maps[1].cells[at],x,y);
                enum GuardiaSource source = guardia_source(place,p,x,front >> 24,back >> 24,blocked);
                /* Some rooms put the bedspread or the middle of the
                   table on BG2, and the place settings on BG1. */
                unsigned under = field_map.tiles[LAYER_2][y/16][x/16];
                bool fabric = town && ((under >= 368 && under <= 370) ||
                    (under >= 384 && under <= 386) || under == 382 || under == 398);
                if (fabric && back && source == KEEP_IN_FIELD) source = TAKE_BACK;
                if (source == KEEP_IN_FIELD) continue;
                u32 dot = source == TAKE_FRONT ? front : back;
                int offset = (y-origin_y)*W + col;
                u32 *ground = stage->ink + offset;
                if (p->kind != VESSEL) {
                    u32 below = under_part(p,x,y,back);
                    if (fabric) {
                        int row = p->foot-1;
                        int pos = (row/8)*FIELD_MAP_CELLS + x/8;
                        below = tile_dot(&field_maps[1].cells[pos],x,row);
                    }
                    /* A tile exposed under an object must not cover the
                       object or introduce a new foreground over an actor. */
                    if (below) below = (below & 0x00ff0000) | 0x40000000;
                    *ground = below | (*ground & 0xffff);
                }
                int light = y < p->lip ? 176 : 151;
                if (chest) light = lid[fold].light - (x >= p->right-3 ? 32 : 0);
                if (p->kind == DECK) light = 164;
                if (p->kind == MASONRY) light = 143;
                if (p->kind == RAIL || p->kind == SPIKES) light = 180;
                if (p->kind == TABLE) {
                    float u = (x-614)/10.f, v = (y-703)/4.f;
                    light -= (int)(80*unit(1-u*u-v*v));
                }
                int dst = (cut->v+y-p->top)*GUARDIA_WIDTH + cut->u+x-p->left;
                stage->pixels[dst] = dot | (light << 8);
                if (chest && x < p->left+5)
                    stage->pixels[dst+20] = dot | (95 << 8);
                cut->visible = true;
                if (p->kind == DECK || p->kind == VESSEL) continue;
                /* Project the opaque silhouette only. Short, dark contact
                   shadows below the feet taper towards the light. */
                int dx = 2 + (p->foot-y)/9;
                int dy = 2 + (p->foot-y)/12;
                if (chest) { dx = 2 + (p->foot-y)/3; dy = 3; }
                if (col-dx >= left && y-origin_y+dy < H) {
                    u32 *shadow = ground+dy*W-dx;
                    unsigned value = 147 - (dx < 10 ? dx : 10)*9;
                    if ((*shadow & 255) < value) *shadow = (*shadow & ~255u) | value;
                }
            }
        }
    }
}

/* One footprint per person, including passers-by. Use the same on-screen
   spot as SpriteListBuild and FieldSpritesShow, even during a camera pan. */
static void shadows(void)
{
    bool seen[FIELD_OBJECTS] = {false};
    bool inside = generated || place == BEDROOM || place == HOUSE;
    for (unsigned i = 0; i < SPRITES; i++) {
        const Sprite *part = picture.sprites + i;
        unsigned n = part->palette - FIELD_FIGURE_PALETTES;
        if (!part->shown || n >= FIELD_OBJECTS || seen[n]) continue;
        seen[n] = true;
        const FieldObject *o = field_objects + n;
        if (o->jumps || o->type > OBJECT_PERSON || (!o->solid && o->type == OBJECT_PERSON)) continue;
        int cx = centre_x - origin_x - SCREEN_WIDTH / 2 + o->screen_x + field_slide_x - field_screen.shake_x;
        int cy = centre_y - origin_y - SCREEN_LINES / 2 + o->screen_y + field_slide_y - field_screen.shake_y;
        /* Actor shadows stay in the middle of the house sheet. */
        if (!generated && inside && (cx < 210 || cx >= 656)) continue;
        for (int y = -2; y <= (inside ? 17 : 5); y++) {
            if ((unsigned)(cy + y) >= H) continue;
            for (int x = -14; x <= 8; x++) {
                if ((unsigned)(cx + x) >= W) continue;
                float u = (x + y * 1.6f) / 8, v = (y - 1) / 3.5f;
                u32 *texel = &stage->ink[(cy + y) * W + cx + x];
                if (place == PASSAGE) {
                    const GuardiaPart *p = parts; /* The crossing is first. */
                    int u = cx+x+origin_x-p->left, v = cy+y+origin_y-p->top;
                    if (u >= 0 && u < p->right-p->left && v >= 0 && v < p->foot-p->top) {
                        GuardiaCut cut = stage->cuts[0];
                        texel = stage->pixels+(cut.v+v)*GUARDIA_WIDTH+cut.u+u;
                    }
                }
                float density = (inside ? 208 : 135) * unit(1 - u * u - v * v);
                if (inside) {
                    float long_x = (x + .36f * y) / 6, long_y = (y - 8) / 10.f;
                    density = fmaxf(density, 104 * unit(1 - long_x * long_x - long_y * long_y));
                }
                unsigned dark = (unsigned)density;
                if ((*texel & 255) < dark) *texel = (*texel & ~255u) | dark;
            }
        }
    }
}

static nshvc_vertex project(float x, float y, float z)
{
    float v = y - origin_y;
    float dz = z - floor_focus;
    /* The source UV already includes the vertical faces. Bring the high
       vertices forward as the walls rise, keeping the original footprint. */
    bool cut=generated && projecting_cap;
    if (measured && !medieval && !generated) y += (parts ? .8f : .69f)*dz;
    if (medieval) y += (parts ? .8f : place == FOREST || place == CLEARING ? .48f : .72f) * dz;
    float dx = (x - eye_x) * forward + (y - eye_y) * side;
    float dy = (y - eye_y) * forward - (x - eye_x) * side;
    /* Preserve the full survey in world space. Only the cutaway
       silhouette and its depth use the narrow edge seen by the camera.
       High black pixels on the original floor would cut across the
       raised rear wall if their depth were left uncut. */
    bool gallery=generated && stage->residence->plan.gallery.rise;
    if (cut) {
        dz*=.04f;
        if (gallery) {
            float base=room_level(&stage->residence->plan,x-room_left,y-room_top);
            dy+=forward*base;
            dx+=side*base;
            dz+=base;
        }
    }
    float depth = tilt * dy + pitch * dz;
    float w = 1 - (cut ? tilt*dy : depth) / (gallery ? 1450 : lens);
    /* Use the distance to the floor line for the painted rise. */
    if (parts || (measured && !medieval && !generated)) {
        float rise = parts ? .8f : .69f;
        w = 1 - tilt * (dy - rise*dz*forward) / 850;
        dx -= (rise*side + .009f)*dz;
        dy -= .010f*dz;
    }
    return (nshvc_vertex){.x = half_w + zoom * dx / w,
                          .y = SCREEN_LINES / 2 + picture_rows_above() + zoom * (pitch * dy - tilt * dz) / w,
                          .z = 0.5f - depth / (900 * w),
                          .w = w,
                          .u = x - origin_x,
                          .v = v};
}

/* Learn partial borders from the tileset. Each 16-dot pattern that
   contains a solid cell also identifies its matching corners and trim.
   Those 8-dot cells recur in thin partitions without a solid neighbour.
   Inherit only the fill pigment, never the height or the whole palette. */
static void border_inks(u8 *inks)
{
    const MapTile *tiles = map_tile_set(place_record->tile_set);
    for (unsigned i = 0; i < SET_TILES; i++) {
        const Cell *cells = tiles[i].cells;
        for (int j = 0; j < 4; j++) {
            const Cell *fill = cells+j;
            if (!divider(fill)) continue;
            unsigned ink = (tile_dot(fill,0,0)>>16)&127;
            for (int k = 0; k < 4; k++) {
                const Cell *c = cells+k;
                if (c->priority && c->palette == fill->palette && c->tile < FIELD_SIDE_TILES)
                    inks[c->tile] = ink;
            }
            break;
        }
    }
}

/* Only solid cells seed measured geometry. Black backing can extend
   beyond the cap, especially at exits and the lower edge of the map. */
static void outline(int left)
{
    u8 inks[FIELD_SIDE_TILES] = {0};
    if (measured || place_record->tile_set == 4) border_inks(inks);
    memset(stage->wall,0,sizeof stage->wall);
    for (int j = 0; j < H; j += 2) {
        int y = origin_y+j;
        if (y < room_top || y >= room_bottom) continue;
        for (int i = left; i < W-left; i += 2) {
            int x = origin_x+i;
            if (x < room_left || x >= room_right) continue;
            int at = (y/8)*FIELD_MAP_CELLS + x/8;
            const Cell *a = field_maps[0].cells+at;
            unsigned ink = measured ? 0 : guardia_wall_ink(place,a->tile,
                field_maps[1].cells[at].tile,field_map.tiles[LAYER_1][y/16][x/16],
                field_map.tiles[LAYER_2][y/16][x/16],field_map.ground[y/16][x/16].door);
            bool raised = measured ? (stage->room.flags[y/8][x/8] & FILL) != 0 : ink != 0;
            if (!ink && a->priority && a->tile < FIELD_SIDE_TILES) ink = inks[a->tile];
            if (!ink) continue;
            bool solid = mark_wall_ink(stage->ink+j*W+i,W,ink);
            stage->wall[1+j/2][1+i/2] = raised && solid;
        }
    }

    /* Contact shade only. Preserve the backing's priority so a party
       crossing the near wall disappears through the original opening. */
    for (int j = 0; j < H; j += 2) {
        for (int i = left; i < W-left; i += 2) {
            int row = 1+j/2, col = 1+i/2;
            if (stage->wall[row][col]) continue;
            for (int d = 1; d <= 8; d++) {
                if ((row>d && stage->wall[row-d][col]) ||
                    (row+d<=H/2 && stage->wall[row+d][col]) ||
                    (col>d && stage->wall[row][col-d]) || (col+d<=W/2 && stage->wall[row][col+d])) {
                    unsigned dark = (9-d)*(9-d)*2;
                    u32 *s = stage->ink+j*W+i;
                    s[0] |= dark; s[1] |= dark; s[W] |= dark; s[W+1] |= dark;
                    break;
                }
            }
        }
    }
}

/* The solid divider is black ink at every depth. Its cap and sides
   still write depth and hide the neighbouring room. */
static void wall_quad(unsigned *n, nshvc_vertex a, nshvc_vertex b, nshvc_vertex c,
                      nshvc_vertex d)
{
    if (*n + 6 > COUNT(stage->faces)) {
        nshvc_draw_tris(stage->bands[generated ? LAYER_2 : LAYER_1],stage->faces,*n,NULL);
        *n = 0;
    }
    nshvc_vertex *v = stage->faces + *n;
    a.colour = b.colour = c.colour = d.colour = 0xff000000u;
    v[0] = a; v[1] = b; v[2] = c;
    v[3] = c; v[4] = b; v[5] = d;
    *n += 6;
}

static void walls(int left)
{
    unsigned n = 0;
    for (int j = 1; j <= H/2; j++) {
        int y = origin_y+2*(j-1);
        for (int i = 1+left/2; i <= (W-left)/2; i++) {
            if (!stage->wall[j][i]) continue;
            int x = origin_x+2*(i-1);
            /* Combine consecutive top faces into strips. Expose side
               faces only on the boundary, including the near edge. */
            int end = i;
            while (end < (W-left)/2 && stage->wall[j][end+1]) end++;
            int right = origin_x+end*2;
            wall_quad(&n,project(x,y,cap_height),project(right,y,cap_height),
                         project(x,y+2,cap_height),project(right,y+2,cap_height));
            for (; i <= end; i++, x += 2) {
                static const int dx[] = {0,1,0,-1}, dy[] = {-1,0,1,0};
                static const int ends[] = {0,1,3,2,0};
                for (int k = 0; k < 4; k++) {
                    if (stage->wall[j+dy[k]][i+dx[k]]) continue;
                    int next_x = x+2*dx[k], next_y = y+2*dy[k];
                    if (next_x < room_left || next_x >= room_right ||
                        next_y < room_top || next_y >= room_bottom) continue;
                    /* An invisible exit trigger in the black margin
                       has no exposed side. Do not frame it as a pit. */
                    if (measured && (stage->room.flags[next_y/8][next_x/8] & OPENING) &&
                        divider(field_maps[0].cells+(next_y/8)*FIELD_MAP_CELLS+next_x/8)) continue;
                    nshvc_vertex top[2], foot[2];
                    for (int e = 0; e < 2; e++) {
                        int v = ends[k+e], u = x+(v&1)*2, w = y+(v/2)*2;
                        foot[e] = project(u,w,surface(u,w));
                        top[e] = project(u,w,cap_height);
                        top[e].z -= .0002f;
                    }
                    wall_quad(&n,top[0],top[1],foot[0],foot[1]);
                }
            }
            i--;
        }
    }
    if (n) nshvc_draw_tris(stage->bands[generated ? LAYER_2 : LAYER_1],stage->faces,n,NULL);
}

static void draw_parts(nshvc_material m)
{
    m.image = stage->atlas;
    m.inputs[7] = GUARDIA_HEIGHT;
    for (unsigned i = 0; i < part_count; i++) {
        const GuardiaPart *p = parts+i;
        const GuardiaCut *cut = stage->cuts+i;
        if (!cut->visible) continue;
        m.inputs[3] = p->left-cut->u;
        m.inputs[4] = p->top-cut->v;
        int rows[] = {p->top, p->kind == BED_FRAME ? 676 : p->top, p->lip, p->foot};
        unsigned row_count = COUNT(rows);
        const ChestFold *lid = NULL;
        if (p->kind == CHEST_LID || p->kind == CHEST_OPEN)
            lid = guardia_chest_folds(p->kind,&row_count);
        nshvc_vertex *v = stage->faces, above[2];
        unsigned n = 0;
        for (unsigned row = 0; row < row_count; row++) {
            int y = lid ? p->top+lid[row].row : rows[row];
            if (!lid && row && y == rows[row-1]) continue;
            float z, at = y, side_offset = 0;
            if (lid) {
                z = guardia_ground(place,p->left+8,p->foot)+1+lid[row].height;
                /* The lid supplies its own depth, undo the compensation
                   for a painted face that project() normally applies. */
                at = p->foot-lid[row].depth-.8f*lid[row].height;
                side_offset = .27f*lid[row].depth;
            } else z = guardia_height(place,p,y);
            nshvc_vertex a = project(p->left+side_offset,at,z), b = project(p->right+side_offset,at,z);
            /* The upper landing and deck meet the backing exactly.
               Offset only depth to prevent coplanar z fighting. */
            if (place == PASSAGE) { a.z -= .0002f; b.z -= .0002f; }
            a.u = cut->u;
            b.u = cut->u + p->right-p->left;
            a.v = b.v = cut->v + y-p->top;
            if (lid && row && lid[row-1].depth != lid[row].depth) {
                /* Close the visible end with the chest's own wooden
                   side and metal corner, wrapped down to the floor. */
                float floor = guardia_ground(place,p->left+8,p->foot)+1;
                nshvc_vertex caps[2] = {above[1],b}, feet[2];
                for (int k = 0; k < 2; k++) {
                    int d = lid[row-1+k].depth;
                    feet[k] = project(p->right+.27f*d,p->foot-d,floor);
                    caps[k].u = feet[k].u = cut->u+20 + d*.31f;
                    caps[k].v = cut->v+9;
                    feet[k].v = cut->v+16;
                }
                v[n++] = caps[0]; v[n++] = caps[1]; v[n++] = feet[0];
                v[n++] = feet[0]; v[n++] = caps[1]; v[n++] = feet[1];
            }
            if (row) {
                v[n++] = above[0]; v[n++] = above[1]; v[n++] = a;
                v[n++] = a; v[n++] = above[1]; v[n++] = b;
            }
            above[0] = a; above[1] = b;
        }
        for (int band = 0; band < 2; band++) {
            m.inputs[0] = band == LAYER_1;
            nshvc_draw_tris(stage->bands[band],v,n,&m);
        }
    }
}

/* The window dimensions drive both the shadow projection and the
   visible shaft of light. The next slot holds the lamp's screen position. */
static void house_lights(bool loft)
{
    const HouseWindow *w = house_window(place);
    stage->ink[W * H + 129] = ((unsigned)w->height << 24) | (w->x << 16) | (w->y << 8) | w->sill;
    stage->ink[W * H + 130] = 0xff000000u | w->width;
    nshvc_vertex p = loft ? project(359, 93, 26) : project(200, 80, 36);
    int sx = (int)fmaxf(0, p.x * 4 + .5f), sy = (int)fmaxf(0, p.y * 4 + .5f);
    stage->ink[W * H + 131] = 0xff000000u | ((unsigned)sx << 12) | (unsigned)sy;
}

/* Copy from the actual four cells of each awning before replacing
   the stall footprint. Mixed stripes and mirrored patterns stay local. */
static int market_cloth(int x, int y, unsigned slot, int goods, int rows)
{
    if (slot >= W/AWNING) return -1;
    int address = slot*AWNING;
    u32 *palette = stage->ink+W*H;
    for (int j = 0; j < AWNING; j++) {
        u32 *row = palette+(1+ART_HEIGHT+j)*W+address;
        for (int i = 0; i < AWNING; i++) {
            u32 dot = dot_at(x+i,y+j);
            row[i] = palette[(dot>>16)&127];
            /* A second shelf at the same address contains the whole
               display between the valance and the counter trim. */
            if (rows) {
                dot=dot_at(x+i,y+goods+j*rows/AWNING);
                row[AWNING*W+i]=palette[(dot>>16)&127];
            }
        }
    }
    return address;
}

/* Pack whole 32-row strips side by side. Keep the two layers in
   separate strips so a moving or removed setting leaves bare wood. */
static int market_layers(int x,int y,unsigned slot,int w,int h,bool backing)
{
    int start=slot*AWNING,span=w*(h/AWNING);
    int layers=backing ? 2 : 1;
    if (h%AWNING || x<0 || y<0 || x+w>1024 || y+h>1024 || start+span*layers>W) return -1;
    u32 *palette=stage->ink+W*H;
    for (int l=0;l<layers;l++) for (int j=0;j<h;j++) {
        u32 *row=palette+(1+ART_HEIGHT+j%AWNING)*W+start+span*l+(j/AWNING)*w;
        for (int i=0;i<w;i++) {
            int cell=(y+j)/8*FIELD_MAP_CELLS+(x+i)/8;
            u32 dot=tile_dot(field_maps[l].cells+cell,x+i,y+j);
            if (!l && (dot>>24)<(tile_dot(field_maps[1].cells+cell,x+i,y+j)>>24)) dot=0;
            row[i]=dot ? palette[(dot>>16)&127] : 0;
        }
    }
    return start;
}

/* Keep a separate 16-dot print per visible serving. Remove the flat
   copy only after the winning pixels have been packed successfully. */
static int market_stock(int x,int y,unsigned slot,int shelf,int row,int rows)
{
    if (slot>=W/16 || x<0 || y<0 || x+16>1024 || y+16>1024) return -1;
    int start=slot*16;
    u32 *palette=stage->ink+W*H;
    u32 *cloth=palette+(1+ART_HEIGHT)*W;
    bool visible=false;
    for (int j=0;j<16;j++) for (int i=0;i<16;i++) {
        int cell=(y+j)/8*FIELD_MAP_CELLS+(x+i)/8;
        u32 dot=tile_dot(field_maps[0].cells+cell,x+i,y+j);
        u32 back=tile_dot(field_maps[1].cells+cell,x+i,y+j);
        if ((dot>>24)<(back>>24)) dot=0;
        cloth[(2*AWNING+j)*W+start+i]=dot ? palette[(dot>>16)&127] : 0;
        visible|=dot!=0;
    }
    if (!visible) return -1;
    if (shelf>=0) {
        if (rows) {
            /* The counter print stretches one or two source rows to
               32 dots. Reuse its exact sampling phase for the repair. */
            for (int j=0;j<AWNING;j++) {
                int v=j*rows/AWNING-row;
                if (v<0 || v>=16) continue;
                for (int i=0;i<16;i++) {
                    int cell=(y+v)/8*FIELD_MAP_CELLS+(x+i)/8;
                    u32 dot=tile_dot(field_maps[1].cells+cell,x+i,y+v);
                    cloth[(AWNING+j)*W+shelf+i]=palette[(dot>>16)&127];
                }
            }
        } else {
            /* Dining uses a transparent strip above a solid tabletop. */
            for (int j=row;j<row+16;j++)
                memset(cloth+(j%AWNING)*W+shelf+(j/AWNING)*48,0,16*sizeof(u32));
        }
    }
    return start;
}

static unsigned market_cell(int i,int j)
{
    return field_maps[0].cells[j*FIELD_MAP_CELLS+i].tile;
}

static u32 market_back(int x,int y)
{
    const Cell *cell=field_maps[1].cells+(y/8)*FIELD_MAP_CELLS+x/8;
    return tile_dot(cell,x,y);
}

static unsigned market_lower(int i,int j)
{
    return field_map.tiles[LAYER_2][j][i];
}

static unsigned market_tile(int x, int y)
{
    const ScrollLimits *r = &field_map.limits;
    if (x < r->left || x > r->right || y < r->top || y > r->bottom ||
        x >= MAP_SIDE || y >= MAP_SIDE) return 0;
    return field_map.tiles[LAYER_1][y][x];
}

/* Sample the shape at the actual 8-dot cell. A priority flag on a
   transparent tile or a walkable overhang alone cannot support a roof. */
static bool market_support(int i, int j)
{
    int x = i/2, y = j/2;
    GroundLevel g = MapGroundAtSpot((TileSpot){x,y},(Place){(8*i+4)*STEP_DOT,(8*j+4)*STEP_DOT}).level;
    if (g.apart || g.height != HEIGHT_CLOSED || field_map.ground[y][x].door ||
        field_map.exits[y][x] != NO_EXIT) return false;
    for (int k = 0; k < 2; k++) {
        const Cell *c = field_maps[k].cells + j*FIELD_MAP_CELLS + i;
        if (!c->priority) continue;
        for (int v = 0; v < 8; v++) for (int u = 0; u < 8; u++)
            if (tile_dot(c,u,v)) return true;
    }
    return false;
}

static bool build_room(void)
{
    RoomTiles map = {.width=(room_right-room_left)/16,.height=(room_bottom-room_top)/16,
                     .span=stage->room.height,.tile_set=place_record->tile_set};
    if (map.width>BAYS || map.height>BAYS) return false;
    if (!stage->residence) {
        stage->residence=calloc(1,sizeof *stage->residence);
        if (!stage->residence) return false;
        stage->interior=nshvc_image_create(SHEET,LINES,NSHVC_IMAGE_RGBA);
        stage->sunlight=nshvc_shader_load("interior");
    }
    if (!stage->interior.id || !stage->sunlight.id) return false;
    for (int j=0;j<map.height;j++) for (int i=0;i<map.width;i++) {
        int x=room_left/16+i,y=room_top/16+j;
        map.front[j][i]=field_map.tiles[LAYER_1][y][x];
        map.back[j][i]=field_map.tiles[LAYER_2][y][x];
        map.levels[j][i]=stage->levels[y][x];
    }
    RoomMesh *r=stage->residence;
    if (memcmp(&map,&r->map,sizeof map)) {
        stage->built=room_build(r,&map);
        if (getenv("CT_TRUCE_TRACE") && stage->built) {
            Gallery g=r->plan.gallery;
            if (g.rise) fprintf(stderr,"gallery: field %d joint %d lip %d rise %d run %d\n",
                               field_id,g.joint,g.lip,g.rise,g.run);
            for (int i=0;i<r->plan.count;i++) {
                Placement f=r->plan.props[i];
                fprintf(stderr,"fixture: %d kind %d at %d %d size %d %d\n",field_id,f.kind,f.x,f.y,f.w,f.h);
            }
        }
    }
    return stage->built;
}

/* Signed screen coordinates use the same two 16-bit channels as a
   source address. The offset also covers the margins outside the view. */
static u32 screen_point(float x,float y)
{
    unsigned a=(unsigned)fmaxf(0,x+512), b=(unsigned)fmaxf(0,y+512);
    return (a<<8)|((b&255)<<24)|(b>>8);
}

/* Source texels stay live even when the tile numbers do not change.
   In particular the opening curtains are animated by the game. */
static float room_paint(RoomMesh *r,int left)
{
    memset(stage->z,0,sizeof stage->z);
    paint(left,W-left);
    outline(left);
    shadows();
    memcpy(r->sheet[PAINT],stage->ink+W*H,128*sizeof(u32));
    for (int j=0;j<r->map.height*16;j++) for (int i=0;i<r->map.width*16;i++) {
        int x=room_left+i,y=room_top+j,s=x-origin_x,t=y-origin_y;
        u32 dot=(s>=left && s<W-left && t>=0 && t<H) ? stage->ink[t*W+s] : dot_at(x,y);
        u32 back=tile_dot(field_maps[1].cells+(y/8)*FIELD_MAP_CELLS+x/8,x,y);
        r->sheet[j][i]=(dot&0xffff0000u)|((back>>8)&0xff00u);
        /* Preserve the real transparent silhouette of the raised
           print even where the wood uses the same palette index. */
        u32 raised=0;
        if (r->setting[j/16][i/16]) {
            u32 front=tile_dot(field_maps[0].cells+(y/8)*FIELD_MAP_CELLS+x/8,x,y);
            if ((front>>24)>=(back>>24)) raised=(front>>8)&0xff00u;
        }
        r->sheet[j][DOTS+i]=(r->sheet[j][DOTS+i]&0xffff0000u)|raised|(dot&255);
    }
    room_reveal(r);
    /* Supply the same camera to the shader for clipped triangles
       with no usable interpolated screen position. */
    r->sheet[PAINT][128]=screen_point(eye_x-room_left,eye_y-room_top);
    r->sheet[PAINT][129]=screen_point(side*4096,pitch*4096);
    r->sheet[PAINT][130]=screen_point(half_w,SCREEN_LINES/2+picture_rows_above());
    r->sheet[PAINT][131]=r->plan.gallery.rise;
    for (int i=0;i<r->plan.panes+r->plan.lamps+r->plan.thresholds;i++) {
        u32 *record=r->sheet[PAINT+1]+3*i;
        int x=(record[0]>>8)&65535,y=((record[0]&255)<<8)|(record[0]>>24);
        int z=((record[1]>>16)&255)+(record[1]&255)/2;
        nshvc_vertex p=project(x+room_left,y+room_top+(record[1]>>24),z);
        record[2]=screen_point(p.x,p.y);
    }
    for (int i=0;i<r->plan.count;i++) {
        Placement f=r->plan.props[i];
        if (f.kind!=WINDOW_PANE || r->map.back[f.y/16][f.x/16]!=61) continue;
        unsigned light=0;
        for (int y=f.y+12;y<f.y+40;y+=2) for (int x=f.x+14;x<f.x+34;x+=2) {
            unsigned c=r->sheet[PAINT][(r->sheet[y][x]>>16)&127];
            light+=(c>>8)&255;
        }
        float gate=unit((light/(140.f*255)-.48f)/.36f);
        return gate*gate*(3-2*gate);
    }
    return 1;
}

static void draw_room(int left,int width,int height,float t)
{
    RoomMesh *r=stage->residence;
    float gate=room_paint(r,left);
    nshvc_image_write(stage->interior,r->sheet);
    for (int band=0;band<2;band++) {
        nshvc_material m={.image=stage->interior,.shader=stage->sunlight,
            .inputs={band==LAYER_1,r->plan.panes+r->plan.lamps+r->plan.thresholds,t,gate,zoom,width,height,PAINT}};
        nshvc_draw_list_clear(stage->bands[band],width,height);
        unsigned n=0;
        for (unsigned i=0;i<r->panels;i++) {
            if (band==LAYER_1 && (r->sheet[RECORDS+i/128][(i%128)*8+5]&255)!=1) continue;
            int deck=r->sheet[RECORDS+i/128][(i%128)*8+7]>>24;
            nshvc_vertex corner[4];
            for (int j=0;j<4;j++) {
                Point3 p=r->corners[i][j];
                corner[j]=project(room_left+p.x,room_top+p.y+deck,p.z);
                corner[j].u=(i%128)*128+1+64*(j&1);
                corner[j].v=(i/128)*128+1+64*(j/2);
            }
            static const int order[]={0,1,2,2,1,3};
            for (int j=0;j<6;j++) stage->faces[n++]=corner[order[j]];
            if (n==sizeof stage->faces/sizeof stage->faces[0]) {
                nshvc_draw_tris(stage->bands[band],stage->faces,n,&m);
                n=0;
            }
        }
        if (n) nshvc_draw_tris(stage->bands[band],stage->faces,n,&m);
    }
    projecting_cap=true;
    walls(left);
    projecting_cap=false;
}

static void draw(void)
{
    int width = half_w * 2, height = half_h * 2;
    bool indoor = generated || place == BEDROOM || place == HOUSE;
    bool market = place == NORTH || place == SOUTH;
    /* The house has a slightly off-axis lens. Its target moves
       independently of the field origin. Actors share the same transform. */
    bool loft = generated ? stage->residence->plan.kinds[STAIRS_DOWN] != 0 : place == BEDROOM;
    float yaw = indoor ? (loft ? -.064f : .046f) : 0;
    eye_x = centre_x - (loft ? 6 : 0);
    eye_y = centre_y - (loft ? 14 : indoor ? 8 : 0);
    if (indoor && field_party.members[0] < FIELD_OBJECTS) {
        const FieldObject *lead = field_objects + field_party.members[0];
        float offset = fminf(1, fmaxf(-1, (lead->x / 16.f - centre_x) / 74));
        eye_x += 2 * offset;
        yaw += .027f * offset;
    }
    if (!generated && measured && !medieval) {
        yaw = .022f;
        eye_y -= 4;
    }
    if (medieval) {
        yaw = place == QUEEN ? -.047f : place == KING ? .047f :
            place == CANYON ? -.033f : place == FOREST ? .036f : .012f;
        eye_y -= 5;
        if (outdoors) {
            eye_y += 30 * unit((room_top + 154 - centre_y) / 42.f);
            eye_y -= 12 * unit((centre_y - room_bottom + 148) / 36.f);
        }
    }
    floor_focus = medieval ? guardia_ground(place,centre_x,centre_y) : floor_z(centre_y);
    forward = cosf(yaw);
    side = sinf(yaw);
    pitch = indoor ? .682f : market ? FAIR_PITCH : .90f;
    if (medieval) pitch = place == FOREST || place == CANYON ? .794f : .754f;
    if (parts) pitch = .768f;
    if (generated && stage->residence->plan.gallery.rise) pitch=.74f;
    else if (generated && stage->residence->map.height>16) pitch=.77f;
    if (!generated && measured && !medieval) pitch = outdoors ? .81f : .765f;
    tilt = sqrtf(1 - pitch * pitch);
    zoom = indoor ? fminf(loft ? 1.085f : 1.015f, half_w / (loft ? 110.f : 130.f)) : market ? 1.045f : 1.04f;
    /* A fixed camera on a one-screen room cannot scroll to
       recover a near chair or bed lost to perspective. Fit the
       occupied edges, leaving wider scrolling rooms unrestricted. */
    if (generated && !loft && stage->residence->map.width<=16) {
        const RoomPlan *plan=&stage->residence->plan;
        for (int j=0;j<plan->count;j++) {
            Placement f=plan->props[j];
            if (f.y+f.h>126 && (f.x<=16 || f.x+f.w>=240))
                zoom=fminf(zoom,.925f);
        }
    }
    if (medieval) zoom = place == CLEARING ? 1.16f : place == NAVE || place == SANCTUARY ? 1.04f : 1.095f;
    if (!generated && measured && !medieval) zoom = 1.074f;
    if (parts) zoom = place == QUEEN ? 1.114f : 1.077f;
    int left = ((W / 2 - half_w * 13 / 10 - 8) / STEP) * STEP;
    float t = game.time.frames/60.0f + game.time.seconds + game.time.minute_ones*60;
    if (generated) { draw_room(left,width,height,t); return; }
    nshvc_material m = { .image = stage->sheet, .shader = stage->shader,
        .inputs = { 0, place, t, origin_x, origin_y, width, height, H } };
    if (!indoor) build_stage();
    paint(left, W-left);
    Village village = {place, origin_x, origin_y, W, H, W, stage->ink, floor_z, market_tile,
                       market_cloth, market_cell, market_back, market_lower, market_layers, market_support, market_stock};
    village_place(&village);
    if (cap_height) outline(left);
    if (parts) separate_parts(left,W-left);
    shadows();
    if (parts) nshvc_image_write(stage->atlas,stage->pixels);
    if (indoor) house_lights(loft);
    nshvc_image_write(stage->sheet, stage->ink);
    for (int band = 0; band < 2; band++) nshvc_draw_list_clear(stage->bands[band], width, height);
    unsigned count = 0;
    for (int j = 0; !indoor && j < ROWS; j++) {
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
    if (parts) draw_parts(m);
    if (cap_height) walls(left);
    /* The model eye matches project(), including the depth of the terrace. */
    nshvc_view camera = {
        .eye = {eye_x - side * tilt * lens, eye_y + forward * tilt * lens, floor_focus + pitch * lens},
        .rot = {forward, side, 0, -side * pitch, forward * pitch, -tilt, side * tilt, -forward * tilt, -pitch},
        .f = zoom * lens,
        .cx = half_w,
        .cy = SCREEN_LINES / 2 + picture_rows_above(),
        .near = 1,
        .depth_a = .5f + lens / 900,
        .depth_b = lens * lens / 900,
        .depth_max = 1};
    m.inputs[0] = W / 2;
    if (indoor) {
        const HouseWindow *pane = house_window(place);
        nshvc_vertex w = project(pane->x + (loft ? 256 : 0), pane->y, pane->sill + .5f * pane->height);
        m.inputs[0] = zoom;
        m.inputs[3] = w.x;
        m.inputs[4] = w.y;
    }
    village_draw(stage->bands[LAYER_2], &camera, m);
}

void fair_prepare(bool allow, bool trace)
{
    int last = showing ? field_id : -1;
    showing = false;
    generated = false;
    const Layer *a = picture.layer, *b = a+1;
    /* The nave and the gallery draw their actors and floor on the sub
       screen. The stained glass is composited over them by layer 3. */
    unsigned floor_mask = SHOW_1 | SHOW_2;
    bool sub_floor = (game.arrival.place == NAVE || game.arrival.place == GALLERY ||
                      game.arrival.place == PASSAGE) && (picture.sub & floor_mask) == floor_mask;
    if (!allow || !fair_place() || picture.off || !picture.brightness || picture.mode != 1 ||
        picture.ground.on || picture.figure_count || picture.mode7.tiles || field_screen.waves[LAYER_2] ||
        picture.sprite_tiles != &field_sprite_tiles || a->map != field_maps || b->map != field_maps+1 ||
        a->tiles != &field_ground_tiles || b->tiles != a->tiles || a->scroll_x != b->scroll_x ||
        a->scroll_y != b->scroll_y || a->mosaic > 1 || b->mosaic > 1 ||
        (!sub_floor && (picture.main & floor_mask) != floor_mask) || !field_ground_tiles.tiles ||
        !field_maps[0].cells || !field_maps[1].cells) return;
    half_w = SCREEN_WIDTH/2 + view.margin;
    half_h = SCREEN_LINES/2 + view.margin_rows;
    if (half_w*13/10 + 12 > W/2 || half_h > 132 || !village_ready()) return;
    if (!stage) {
        stage = calloc(1, sizeof *stage);
        if (!stage) return;
        stage->shader = nshvc_shader_load("fair");
        stage->letters = nshvc_map_create(FIELD_MAP_CELLS, FIELD_MAP_ROWS);
        if (stage->letters.id) {
            static const Cell blank[FIELD_MAP_CELLS * FIELD_WINDOW_ROWS];
            nshvc_map_write(stage->letters, 0, 0, FIELD_MAP_CELLS, FIELD_WINDOW_ROWS, blank);
        }
        stage->sheet = nshvc_image_create(W, H+1+ART_HEIGHT+MARKET_ROWS, NSHVC_IMAGE_RGBA);
        for (int i = 0; i < 2; i++) stage->bands[i] = nshvc_draw_list_create();
    }
    if (!stage->shader.id || !stage->sheet.id || !stage->bands[0].id || !stage->bands[1].id) return;
    field_id = game.arrival.place;
    /* Different event scripts share the same underlying layout. Reuse
       the established architecture without changing the loaded field. */
    place = field_id;
    if (present_place(field_id)) {
        if (place_record->layout == place_records[FOREST].layout) place = FOREST;
        if (place_record->layout == place_records[HALL].layout) place = HALL;
    }
    centre_x = (a->scroll_x + SCREEN_WIDTH/2) & MASK;
    centre_y = (a->scroll_y + SCREEN_LINES/2 + 1) & MASK;
    /* Keep triangle edges fixed to the map while the camera scrolls. */
    origin_x = (centre_x - W/2) & ~(STEP-1);
    origin_y = (centre_y - H/2) & ~(STEP-1);
    medieval = guardia_place(place);
    town = place_record->tile_set == 2 || place_record->tile_set == 38;
    measured = present_place(field_id);
    outdoors = place == CLEARING || place == FOREST || place == CANYON || place == 20 || place == 32;
    if (medieval || measured || town) {
        /* Several floors occupy adjacent rectangles in the same tile map.
           Follow the game's changing scroll limits when the stairs turn. */
        const ScrollLimits *r = &field_map.limits;
        room_left = r->left * 16;
        room_right = (r->right+1) * 16;
        room_top = r->top * 16;
        room_bottom = (r->bottom+1) * 16;
        if (room_right > MASK+1 || room_bottom > MASK+1 ||
            room_right <= room_left || room_bottom <= room_top) return;
        /* The landing maps contain all three floors, one below another. */
        if (place == EAST_STAIRS || place == WEST_STAIRS) {
            room_top = centre_y < 288 ? 0 : centre_y < 552 ? 288 : 552;
            room_bottom = centre_y < 288 ? 288 : centre_y < 552 ? 552 : 800;
        }
    }
    parts = guardia_parts(place,&part_count);
    if (measured || town) {
        survey();
        if (measured && town) {
            room_top = (stage->room.top/2)*16;
            room_bottom = ((stage->room.bottom+1)/2)*16;
        }
    }
    generated = town && !getenv("CT_TRUCE_REFERENCE") && build_room();
    if (generated) {
        const RoomPlan *p=&stage->residence->plan;
        parts=NULL;
        part_count=0;
        measured=true;
        cap_height=p->ceiling+p->gallery.rise;
        windows=p->panes;
        if (trace && last!=field_id)
            fprintf(stderr,"interior: field %d fixtures %d faces %u windows %d lamps %d\n",
                field_id,p->count,stage->residence->panels,p->panes,p->lamps);
    } else {
        if (!arrange_parts()) return;
        cap_height = parts ? WALL_CAP : 0;
    }
    if (measured || town) {
        if (!generated && (place == HOUSE || place == BEDROOM)) {
            if (!village_ceiling(place,stage->room.height)) return;
        } else if (!generated && measured && !outdoors) {
            cap_height = stage->room.height + (place == HALL ? 64 : 0);
        }
        if (trace && last != field_id) {
            int cap = cap_height;
            if (!generated && (place == HOUSE || place == BEDROOM)) {
                const HouseWindow *w = house_window(place);
                cap = (int)fmaxf(stage->room.height,w->sill+w->height);
            }
            fprintf(stderr, "survey: field %d layout %d span %d columns %d agreeing %d cap %d panes %d parts %u\n",
                field_id,place_record->layout,stage->room.height,stage->room.columns,
                stage->room.agreeing,cap,windows,part_count);
        }
    }
    draw();
    showing = true;
    if (trace && last != field_id) fprintf(stderr, "truce: field %d\n", field_id);
}

bool fair_layer(unsigned layer, nshvc_layer *to)
{
    if (!showing) return false;
    /* Painted awning shadows and the Cathedral's shafts of light would
       move out of alignment with their projected sources. Keep only the
       reserved window rows on those maps. */
    if (layer == LAYER_3 && ((measured && town) || place == SOUTH || place == NORTH || place == NAVE || place == GALLERY ||
                             place == PASSAGE || place == ORGAN || place == SANCTUARY) && stage->letters.id &&
        picture.layer[layer].map == field_maps + layer && picture.layer[layer].tiles == &field_over_tiles) {
        const Layer *from = picture.layer + layer;
        to->tiles = field_over_tiles.handle;
        to->tile_size = 8;
        to->map = stage->letters;
        to->scroll_x = from->scroll_x;
        to->scroll_y = from->scroll_y - picture_rows_above();
        to->wrap = 1;
        if (dialogue_is_open())
            nshvc_map_write(stage->letters, 0, FIELD_WINDOW_ROWS, FIELD_MAP_CELLS, FIELD_WINDOW_ROWS_COUNT,
                            field_maps[layer].cells + FIELD_WINDOW_ROWS * FIELD_MAP_CELLS);
        return true;
    }
    if (layer > LAYER_2) return false;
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

/* Sprite sampling is indexed and the engine composites the two halves
   independently. Diffuse a fraction of each colour into its neighbours
   in a private display palette. Transparent edges, tile numbers and the
   original priority bits stay intact. Never soften the party or dialogue. */
static void soften(nshvc_sprite *sprite, unsigned n, int y)
{
    if (field_objects[n].type != OBJECT_PERSON || dialogue_is_open() ||
        sprite->tiles.id != field_sprite_tiles.handle.id || !field_sprite_tiles.tiles) return;
    float d = unit((fabsf(y-0.5f*SCREEN_LINES)-42)/80);
    if (!d) return;
    if (!stage->softened[n]) {
        unsigned sum[16][3] = {0}, count[16] = {0};
        const u16 *colours = picture.more_colours+16*n;
        for (unsigned i = 0; i < SPRITES; i++) {
            const Sprite *s = picture.sprites+i;
            if (!s->shown || s->palette != sprite->palette || s->set ||
                s->tile < FIELD_FIGURE_TILES || s->tile+17u >= field_sprite_tiles.count) continue;
            for (int k = 0; k < 4; k++) {
                const Tile *t = field_sprite_tiles.tiles+s->tile+(k&1)+(k/2)*16;
                for (int row = 0; row < 8; row++) {
                    for (int x = 0; x < 8; x++) {
                        unsigned a = t->dots[row][x] & 15;
                        if (!a) continue;
                        for (int j = 0; j < 2; j++) {
                            int u = x+j, v = row+1-j;
                            if (u == 8 || v == 8) continue;
                            unsigned b = t->dots[v][u] & 15;
                            if (!b) continue;
                            for (int c = 0; c < 3; c++) {
                                sum[a][c] += (colours[b] >> (5*c)) & 31;
                                sum[b][c] += (colours[a] >> (5*c)) & 31;
                            }
                            count[a]++; count[b]++;
                        }
                    }
                }
            }
        }
        u16 soft[16] = {0};
        float mix = .58f*d*d*(3-2*d);
        for (int i = 1; i < 16; i++) {
            for (int c = 0; c < 3; c++) {
                int value = (colours[i] >> (5*c)) & 31;
                float average = count[i] ? (float)sum[i][c]/count[i] : value;
                soft[i] |= (u16)(value + mix*(average-value) + .5f) << (5*c);
            }
        }
        nshvc_palette_write(128 + 16*(SPRITE_PALETTES+n),16,soft);
        stage->softened[n] = true;
    }
    sprite->palette = SPRITE_PALETTES+n;
}

static nshvc_vertex footing(int x, int y)
{
    int wx = centre_x + x - SCREEN_WIDTH/2, wy = centre_y + y - SCREEN_LINES/2;
    float z = medieval ? guardia_ground(place,wx,wy) : floor_z(wy);
    if (generated) {
        const RoomPlan *plan=&stage->residence->plan;
        z=room_support(plan,wx-room_left,wy-room_top);
        return project(wx,wy+room_level(plan,wx-room_left,wy-room_top),z);
    }
    if (!generated && place == BEDROOM && wx > 401 && wx < 441 && wy >= 112 && wy < 158) z = 14 * unit((wx - 401) / 12.f);
    return project(wx, wy, z);
}

void fair_project_sprite(nshvc_sprite *s)
{
    unsigned n = s->palette - FIELD_FIGURE_PALETTES;
    /* Priorities 0 and 1 sit behind both field backgrounds. A script
       can reveal them through a screen-space window, as at the Gate. */
    if (!showing || s->priority < 2 || n >= FIELD_OBJECTS || s->tile < FIELD_FIGURE_TILES) return;
    const FieldObject *o = field_objects + n;
    int x = o->screen_x + field_slide_x - field_screen.shake_x;
    int y = o->screen_y + field_slide_y - field_screen.shake_y;
    if (parts) soften(s,n,y);
    nshvc_vertex p = footing(x,y);
    s->x += (int)floorf(p.x) - x - view.margin;
    s->y += (int)floorf(p.y) - y - picture_rows_above();
    s->x_sub = (s16)((p.x - floorf(p.x))*256);
    s->y_sub = (s16)((p.y - floorf(p.y))*256);
}

/* Painted fields already have two background priorities and per-body-part
   sprite priority. A built model, however, can be on either side of an
   actor within the SAME band. Submit upright, cut-out figures to that
   model's depth buffer. UI, effects and non-field sprites stay native. */
unsigned fair_draw_actors(nshvc_sprite *list, unsigned count)
{
    enum { ACROSS = ACTOR_SHEET/16 };
    if (!showing || medieval || !field_sprite_tiles.tiles ||
        !(picture.main & SHOW_SPRITES) || count > ACROSS*ACROSS) return count;
    if (!generated) switch (place) {
    case HOUSE: case BEDROOM: case SOUTH: case NORTH: case TENT:
    case WEST: case EAST: break;
    default: return count;
    }
    if (!stage->actors.id)
        stage->actors = nshvc_image_create(ACTOR_SHEET,ACTOR_SHEET,NSHVC_IMAGE_RGBA);
    if (!stage->actors.id) return count;
    unsigned left = 0, used = 0;
    for (unsigned i = 0; i < count; i++) {
        const nshvc_sprite *s = list+i;
        unsigned n = s->palette - FIELD_FIGURE_PALETTES;
        if (s->priority < 2 || n >= FIELD_OBJECTS || field_objects[n].type > OBJECT_PERSON ||
            s->tiles.id != field_sprite_tiles.handle.id || s->tile < FIELD_FIGURE_TILES ||
            s->tile+17u >= field_sprite_tiles.count || s->width != 2 || s->height != 2) {
            list[left++] = *s;
            continue;
        }
        const FieldObject *o = field_objects+n;
        int sx=o->screen_x+field_slide_x-field_screen.shake_x;
        int sy=o->screen_y+field_slide_y-field_screen.shake_y;
        nshvc_vertex foot = footing(sx,sy);
        /* Undo the foot translation for a pose crossing a doorway.
           Use the original priority at each dot of the arch. */
        const RoomMesh *room=generated && s->priority==2 ? stage->residence : NULL;
        int px=sx+s->x-(int)floorf(foot.x),py=sy+s->y-(int)floorf(foot.y);
        int local_x=centre_x+px-SCREEN_WIDTH/2-room_left;
        int local_y=centre_y+py-SCREEN_LINES/2-room_top;
        u16 covered[16]={0};
        figure_mask(&field_sprite_tiles,FIELD_FIGURE_TILES,list,left,
                    px+view.margin,py+picture_rows_above(),covered);
        const u16 *palette = picture.more_colours+16*n;
        int u = (used%ACROSS)*16, v = (used/ACROSS)*16;
        for (int j = 0; j < 16; j++) {
            for (int k = 0; k < 16; k++) {
                unsigned index=figure_dot(&field_sprite_tiles,s,k,j),c=palette[index];
                if (covered[j] & (1u<<k)) index=0;
                if (room && room->plan.kinds[ARCH_DOOR] && room_overhead(room,local_x+k,local_y+j))
                    index=0;
                stage->frames[(v+j)*ACTOR_SHEET+u+k] = !index ? 0 : 0xff000000u |
                    ((c&31)*255/31 << 16) | (((c>>5)&31)*255/31 << 8) | ((c>>10)&31)*255/31;
            }
        }
        /* Along a vertical at fixed ground coordinates each screen dot
           up is pitch/(tilt*zoom) dots nearer. Use a single plane through
           the feet for the whole pose, including jumps and tall hats. */
        nshvc_vertex corners[4];
        for (int j = 0; j < 4; j++) {
            int dx = (j&1)*16, dy = (j/2)*16;
            float y = s->y+s->y_sub/256.f+dy;
            float depth = (foot.y-y)*pitch/(tilt*zoom);
            corners[j] = (nshvc_vertex){.x=s->x+s->x_sub/256.f+dx, .y=y,
                .z=foot.z-(depth+2)/900, .u=u+dx, .v=v+dy};
        }
        /* Earlier entries win ties in SpriteListBuild. */
        static const int order[] = {0,1,2,2,1,3};
        nshvc_vertex *dst = stage->faces+6*(count-1-used++);
        for (int j = 0; j < 6; j++) dst[j] = corners[order[j]];
    }
    if (used) {
        nshvc_image_write(stage->actors,stage->frames);
        nshvc_material m = {.image=stage->actors};
        nshvc_draw_tris(stage->bands[LAYER_2],stage->faces+6*left,6*used,&m);
    }
    return left;
}
