/* The field artist already drew the fronts of walls and trees. Sculpt in
   those same map dots, keeping the positions of every live tile and event.
   Only guardia_ground supports actors. Branches and furnishings rise above
   it and use the cartridge's per-tile priority for occlusion. */
#include "video/guardia.h"
#include <math.h>
#include <stdlib.h>

bool guardia_place(int scene)
{
    switch (scene) {
    case CLEARING: case CANYON: case FOREST: case HALL: case KING: case QUEEN:
    case EAST_STAIRS: case WEST_STAIRS: case NAVE: case GALLERY: case ORGAN:
    case PASSAGE: case SANCTUARY: case 199: case 200: case 201: case 202:
        return true;
    default:
        return false;
    }
}

static float unit(float x) { return fminf(1, fmaxf(0, x)); }

/* Rise away from the viewer. An eight-dot stair has a four-dot tread.
   At the ladders the pitch is continuous so the feet slide with the climb. */
static float stairs(int y, int foot, int span)
{
    int up = foot - y;
    if (up <= 0) return 0;
    if (up >= span) return span * .375f;
    return (up / 8 + unit((up % 8) * .25f)) * 3;
}

/* Each run has treads only inside the stringers. Across the adjoining
   masonry the same rise is a single plane, including beneath the rail. */
static float flight(int x, int y, int left, int right, int foot, int span)
{
    if (left <= x && x <= right) return stairs(y,foot,span);
    return .375f * span * unit((foot-y)/(float)span);
}

float guardia_ground(int scene, int x, int y)
{
    switch (scene) {
    case CLEARING: return 8 * unit((210-y)/160.f);
    case CANYON: {
        float rise = 37 * unit(((x > 380 ? 216 : 372)-y)/80.f);
        if (x >= 312 && x <= 392 && y < 104) {
            float u = (x - 312) / 80.f;
            rise -= 13 * u * (1-u);
        }
        return rise;
    }
    case FOREST: return 10 * unit((700-y)/500.f);
    case HALL:
        return flight(x,y,472,536,804,64) + flight(x,y,448,560,496,16)
            + (abs(x-504) < 76 ? 0 : flight(abs(x-504),y,80,128,384,64));
    case KING: return stairs(y,768,16);
    case QUEEN: return flight(x,y,640,688,768,16);
    case NAVE: return stairs(y,224,16) + stairs(y,176,16);
    case GALLERY: {
        if (y > 575) return 0;
        int u = abs(x-640);
        float centre = flight(x,y,608,672,208,72) + stairs(y,272,16);
        float wing = flight(u,y,200,248,528,104);
        return centre + (wing-centre)*unit((u-48)/36.f);
    }
    case ORGAN:
        if (y < 432) return 0;
        if (abs(x-352) < 96) return flight(x,y,320,384,672,96);
        return flight(abs(x-352),y,144,192,672,96);
    case PASSAGE: return 0;
    case SANCTUARY: return stairs(y,272,16) + stairs(y,320,16);
    default: return 0;
    }
}

typedef struct Tree { short x, y, radius; } Tree;

/* Centres of the interlocking crowns. The taper under each crown follows
   the trunk down to its roots. Long roots stay close to the walkable plane. */
static const Tree wood[] = {
    {41,4,58},{93,0,49},{147,3,44},{201,0,50},{248,-9,43},{382,-7,46},
    {435,-6,57},{490,6,47},{548,-5,51},{593,-2,49},{638,-5,49},
    {11,102,53},{35,92,42},{199,135,44},{243,133,51},{285,152,45},
    {332,147,51},{387,193,51},{437,175,48},{488,155,48},{541,155,51},
    {587,165,48},{630,162,55},{12,186,45},{14,356,52},{58,311,56},
    {107,299,49},{166,303,57},{201,281,44},{242,309,47},{171,497,45},
    {206,474,42},{241,427,46},{303,393,43},{343,394,43},{390,394,47},
    {427,394,42},{467,370,42},{511,352,41},{552,328,40},{523,455,42},
    {563,458,41},{607,456,47},{7,501,43},{17,600,55},{14,657,42},
    {64,738,53},{114,737,51},{168,743,49},{221,725,56},{246,585,54},
    {248,652,45},{367,570,47},{379,637,54},{423,587,56},{471,619,60},
    {446,714,49},{510,715,48},{571,729,56},{626,756,58}
};
static const Tree maples[] = {
    {12,25,61},{56,12,44},{109,2,47},{175,-5,44},{213,8,35},
    {25,81,56},{63,99,36},{11,179,45},{53,241,40},{22,279,46},
    {32,329,46},{49,362,31},{69,474,45},{125,466,49},{164,462,51},
    {211,493,38},{442,0,43},{481,34,41},{461,86,37},{508,66,34},
    {499,293,34},{483,397,41},{409,465,45},{454,508,35}
};
static const Tree grove[] = {
    {26,10,57},{46,39,41},{9,79,41},{167,5,39},{240,10,46},{251,67,36},
    {234,112,38},{251,164,45},{22,152,35},{12,204,36},{45,236,48},
    {85,231,45},{129,220,43},{171,226,39},{209,222,39},{249,218,40}
};

static float canopy(const Tree *trees, int count, int x, int y, int height)
{
    float z = 0;
    for (int i = 0; i < count; i++) {
        int dx = x-trees[i].x, dy = y-trees[i].y, r = trees[i].radius;
        if (abs(dx) >= r || dy < -r || dy > r*2) continue;
        float u = (float)dx/r, v = (float)dy/r;
        float crown = unit(1-u*u-1.42f*v*v);
        float trunk = unit(1.02f-.54f*v) * unit(2-3*fabsf(u));
        z = fmaxf(z, fmaxf(crown, trunk*.74f));
    }
    return z * height;
}
#define TREES(a, h) canopy(a, sizeof(a)/sizeof(*a), x, y, h)

/* Each profile rises along the front, continues back over the top and
   tapers at the sides. The 4-dot bevels share vertices with the floor.
   Set top equal to back for an upright with no horizontal cap. */
static float profile(int x, int y, int left, int right, int back, int top, int foot, int height)
{
    if (y >= foot || y < back || x <= left || x >= right) return 0;
    float wall = unit((float)(foot-y)/(foot-top));
    float edge = unit(fminf(x-left, right-x)/6);
    return height * wall * edge * unit((y-back)/8.f);
}

/* The flags in the field describe which storeys connect. The sprite
   priority and the silhouettes come from the live cells. Only the folds
   and the support heights are authored here. */
#define UPRIGHT(x,y,r,b) {FITTING,x,y,r,b,y}
#define STONE(x,y,r,b) {MASONRY,x,y,r,b,y}
#define RUN(x,y,r,b) {RAIL,x,y,r,b,y}
static const GuardiaPart hall[] = {
    UPRIGHT(368,696,440,720), UPRIGHT(568,696,640,720),
    UPRIGHT(432,712,472,736), UPRIGHT(536,712,576,736),
    RUN(464,736,472,816), RUN(536,736,544,816),
    RUN(368,296,376,384), RUN(424,296,432,384),
    RUN(576,296,584,384), RUN(632,296,640,384),
    UPRIGHT(464,360,480,416), UPRIGHT(528,376,544,416),
    {FITTING,448,416,496,440,424}, {FITTING,512,416,560,440,424}
};
static const GuardiaPart queen[] = {
    {TABLE,608,688,640,736,720}, {VESSEL,608,688,624,704,688},
    {FITTING,576,688,592,720,696}, UPRIGHT(712,704,752,736),
    {BED_FRAME,664,656,696,720,704}
};
static const GuardiaPart nave[] = {
    {PIPE_ORGAN,32,96,64,160,96}, {ALTAR,96,112,160,144,132},
    UPRIGHT(64,296,112,320), UPRIGHT(144,296,192,320),
    UPRIGHT(64,344,112,368), UPRIGHT(144,344,192,368),
    UPRIGHT(64,392,112,416), UPRIGHT(144,392,192,416)
};
static const GuardiaPart gallery[] = {
    RUN(384,416,392,528), RUN(440,416,448,528),
    RUN(832,416,840,528), RUN(888,416,896,528),
    RUN(600,120,608,208), RUN(672,120,680,208),
    STONE(336,400,384,496), STONE(448,400,576,496),
    STONE(704,400,832,496), STONE(896,400,944,496)
};
static const GuardiaPart organ[] = {
    {MASONRY,48,544,152,640,576}, {MASONRY,256,544,312,640,576},
    {MASONRY,392,544,448,640,576}, {MASONRY,552,544,656,640,576},
    RUN(152,544,160,656), RUN(208,544,216,656),
    RUN(312,544,320,656), RUN(384,544,392,656),
    RUN(488,544,496,656), RUN(544,544,552,656),
    {PIPE_ORGAN,256,272,288,336,272}, {ALTAR,320,288,384,320,308},
    {SPIKES,256,352,448,368,352}, {SPIKES,256,368,448,384,368},
    {SPIKES,256,384,448,400,384}
};
static const GuardiaPart passage[] = {
    {DECK,88,640,168,864,864},
    {MASONRY,32,640,88,752,664}, {MASONRY,168,640,224,752,664},
    UPRIGHT(24,752,40,832), UPRIGHT(56,752,72,832),
    UPRIGHT(184,752,200,832), UPRIGHT(216,752,232,832)
};
static const GuardiaPart sanctuary[] = {
    {ALTAR,96,128,160,160,148}
};

/* Return the palette index of the solid fill in these 8-dot cells.
   Some corners contain both masonry and fill. Only the matching dots
   belong to the cap. A lower-layer fill behind an arch is an opening
   (e.g. gallery tiles 503 over 112), even when it has no door flag. */
unsigned guardia_wall_ink(int scene, unsigned front_cell, unsigned back_cell,
                          unsigned front_tile, unsigned back_tile, bool door)
{
    switch (scene) {
    case HALL: case QUEEN:
        if (front_cell == 689) return 91;
        break;
    case NAVE: case GALLERY: case ORGAN: case PASSAGE: case SANCTUARY:
        if (front_cell == 387 || front_cell == 386 ||
            front_cell == 498 || front_cell == 499) return 79;
        if (!door && front_tile == 0 && back_tile == 32 && back_cell == 387) return 79;
        break;
    default: break;
    }
    return 0;
}

/* MapOpenChest swaps these 16-dot pictures. The Chancellor's chest is
   script driven and has the same pictures without a chest table entry.
   The castle chest uses different art across two background layers. */
bool guardia_chest(int scene, unsigned tile, int x, int y, GuardiaPart *out)
{
    if (scene != GALLERY && scene != ORGAN && scene != SANCTUARY) return false;
    if (tile != 0x1fe && tile != 0x1ff) return false;
    *out = (GuardiaPart){tile == 0x1fe ? CHEST_LID : CHEST_OPEN,x,y,x+16,y+16,y+10};
    return true;
}

/* Rows of the cartridge picture wrapped over the curved cover, brass
   band and lock. Depth is measured back from the fixed front foot. */
const ChestFold *guardia_chest_folds(GuardiaKind kind, unsigned *count)
{
    static const ChestFold closed[] = {
        {0,13,11,166}, {3,8,14,178}, {5,5,14,170}, {9,1,11,145},
        {10,0,9,180}, {12,0,6,137}, {16,0,0,146}
    };
    static const ChestFold opened[] = {
        {0,10,15,170}, {4,10,9,169}, {6,9,7,106}, {9,2,7,110},
        {10,0,9,182}, {12,0,6,137}, {16,0,0,146}
    };
    *count = sizeof(closed)/sizeof(*closed);
    _Static_assert(sizeof closed == sizeof opened, "Chest profiles must share the same mesh");
    return kind == CHEST_OPEN ? opened : closed;
}

const GuardiaPart *guardia_parts(int scene, unsigned *count)
{
#define PARTS(a) *count = sizeof(a)/sizeof(*a); return a
    switch (scene) {
    case HALL: PARTS(hall);
    case QUEEN: PARTS(queen);
    case NAVE: PARTS(nave);
    case GALLERY: PARTS(gallery);
    case ORGAN: PARTS(organ);
    case PASSAGE: PARTS(passage);
    case SANCTUARY: PARTS(sanctuary);
    default: *count = 0; return NULL;
    }
#undef PARTS
}

/* Use the two priority bytes after transparency. BG1 wins ties. A hole
   in an ordinary cutout leaves the underlying tile on the field. Only a
   composite span is allowed to take its winning dot from either layer. */
enum GuardiaSource guardia_source(int scene, const GuardiaPart *part, int x,
                                  unsigned front, unsigned back, bool blocked)
{
    if (part->kind == SPIKES && !blocked) return KEEP_IN_FIELD;
    if (part->kind == TABLE) return back ? TAKE_BACK : KEEP_IN_FIELD;
    if (front && front >= back) return TAKE_FRONT;
    if (!back) return KEEP_IN_FIELD;
    if (scene == ORGAN && part->kind == MASONRY) return TAKE_BACK;
    if (part->kind == ALTAR && x >= part->left+16 && x < part->right-16) return TAKE_BACK;
    return KEEP_IN_FIELD;
}

/* Keep a four-dot margin around each cutout for the focus filter. */
bool guardia_pack(const GuardiaPart *parts, unsigned count, GuardiaCut *cuts)
{
    if (count > GUARDIA_PARTS) return false;
    int u = 4, v = 4, bottom = v;
    for (unsigned i = 0; i < count; i++) {
        const GuardiaPart *p = parts+i;
        int w = p->right-p->left, h = p->foot-p->top;
        if (p->kind == CHEST_LID || p->kind == CHEST_OPEN) w += 9;
        if (w <= 0 || h <= 0) return false;
        if (u+w+4 > GUARDIA_WIDTH) { u = 4; v = bottom; }
        if (u+w+4 > GUARDIA_WIDTH || v+h+4 > GUARDIA_HEIGHT) return false;
        cuts[i] = (GuardiaCut){u, v, false};
        if (bottom < v+h+8) bottom = v+h+8;
        u += w+8;
    }
    return true;
}

/* The projection advances a raised vertex by .8 map dots per unit.
   A 5:4 rise thus gives a front face constant world depth. */
float guardia_height(int scene, const GuardiaPart *part, int y)
{
    int x = (part->left + part->right)/2;
    float base = guardia_ground(scene,x,part->foot);
    if (part->kind == RAIL) {
        float a = guardia_ground(scene,x,part->top);
        return base + 9 + (a-base)*(part->foot-y)/(part->foot-part->top);
    }
    if (part->kind == DECK) return 0;
    if (scene == PASSAGE && part->kind == MASONRY)
        return guardia_surface(scene,x,y);
    if (part->kind == VESSEL) base += 20;
    if (scene == PASSAGE && part->kind != DECK) base -= 34;
    if (part->kind == BED_FRAME && y < 676)
        base += 1.25f * (676-y); /* bedstead behind the covers */
    return base + 1 + 1.25f*(part->foot - (y < part->lip ? part->lip : y));
}

static float wall(int y, int foot, int span)
{
    return 1.15f * span * unit((foot-y)/(float)span);
}

static float interior(int scene, int x, int y)
{
    switch (scene) {
    case HALL:
        if (y < 248) return wall(y,184,88);
        if (y < 552) return wall(y,400,100) * unit((88-abs(x-504))/16.f);
        return wall(y,672,96) * unit((y-552)/20.f);
    case QUEEN:
        if (y >= 816) return wall(y,928,84);
        return x < 768 ? wall(y,672,88) : wall(y,768,92);
    case NAVE: return wall(y,128,88);
    case GALLERY:
        if (y > 576) return wall(y,672,72);
        return wall(y,84,64);
    case ORGAN:
        return y < 192 ? wall(y,104,72) : y < 432 ? wall(y,296,72) : wall(y,512,68);
    case PASSAGE:
        if (y < 640) return wall(y,620,72);
        /* The stepped rail sits on the landing all the way to the
           bridge. The drop only starts below the bottom crossbar. */
        return -34 * unit((y-664)/88.f) * unit((864-y)/32.f);
    case SANCTUARY: return wall(y,128,88);
    default: return 0;
    }
}

static float castle(int scene, int x, int y)
{
    if (scene == EAST_STAIRS || scene == WEST_STAIRS) {
        int base = y < 288 ? 144 : y < 544 ? 432 : 672;
        return profile(x,y,40,232,base-124,base-84,base,58)
            + profile(x,y,48,112,base+32,base+50,base+84,19);
    }
    int u = x-368;
    return profile(x,y,20,252,644,672,770,58)
        + profile(x,y,260,476,560,592,688,45)
        + profile(u,y,0,48,632,672,720,11)
        + profile(u,y,4,44,652,704,720,6)
        + profile(u,y,-84,-52,674,690,720,18)
        + profile(x,y,80,440,812,852,932,57);
}

float guardia_surface(int scene, int x, int y)
{
    float z = guardia_ground(scene,x,y);
    switch (scene) {
    case CLEARING: return z + TREES(grove, 28);
    case CANYON: {
        /* The stream falls behind the bridge and winds past both cliffs. */
        int centre = y < 88 ? 352 : y < 240 ? 372 : 380;
        int distance = abs(x-centre);
        float ravine = unit((46-distance)/22.f);
        if (y >= 48 && y <= 88) {
            float rail = unit((abs(y-68)-10)/6.f);
            return z + 10 * rail * unit((44-distance)/8.f);
        }
        z = z * (1-ravine) - 12 * ravine;
        z += profile(x,y,88,116,72,80,100,10) + profile(x,y,268,292,232,240,260,10);
        return z + TREES(maples, 32);
    }
    case FOREST: return z + TREES(wood, 43);
    case KING: case EAST_STAIRS: case WEST_STAIRS:
        return z + castle(scene,x,y);
    case 199: case 200: case 201: case 202:
        return z + profile(x,y,0,1024,y < 224 ? 14 : 268,y < 224 ? 56 : 300,y < 224 ? 116 : 356,40);
    default: return z + interior(scene,x,y);
    }
}
