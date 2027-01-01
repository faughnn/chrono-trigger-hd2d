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
        return stairs(y, 804, 64) + stairs(y, 484, 16) + stairs(y, 384, 64);
    case KING: case QUEEN: return stairs(y, 768, 16);
    case NAVE: return stairs(y, 220, 16) + stairs(y, 164, 16);
    case GALLERY:
        if (y > 575) return 0;
        if (abs(x-640) < 70) return stairs(y, 204, 72) + stairs(y, 272, 16);
        return stairs(y, 524, 104);
    case ORGAN:
        return y < 448 ? 0 : stairs(y, 668, 96);
    case PASSAGE: return stairs(y, 884, 24);
    case SANCTUARY: return stairs(y, 334, 64) + stairs(y, 208, 16);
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

static float castle(int scene, int x, int y)
{
    if (scene == HALL) {
        float z = profile(x,y,352,656,552,592,676,45);
        int u = abs(x-504);
        if (u > 36) z += profile(u,y,36,140,692,708,796,24);
        z += profile(x,y,424,584,232,268,404,76);
        z += profile(u,y,12,52,344,360,440,41);
        z += profile(u,y,32,156,32,76,184,66);
        return z;
    }
    if (scene == EAST_STAIRS || scene == WEST_STAIRS) {
        int base = y < 288 ? 144 : y < 544 ? 432 : 672;
        return profile(x,y,40,232,base-124,base-84,base,58)
            + profile(x,y,48,112,base+32,base+50,base+84,19);
    }
    /* The two wings use opposite halves of one layout. Both have a
       separate landing, a second doorway and a bed against the back wall. */
    int hall = scene == QUEEN ? 888 : 136, room = scene == QUEEN ? 672 : 368;
    int u = x-room;
    float z = profile(x,y,hall-116,hall+116,644,672,770,58);
    z += profile(x,y,room-108,room+108,560,592,688,45);
    z += profile(u,y,0,48,632,672,720,11);    /* frame and headboard */
    z += profile(u,y,4,44,652,704,720,6);     /* covers */
    z += profile(u,y,-84,-52,674,690,720,18); /* writing stand */
    z += profile(x,y,scene == QUEEN ? 584 : 80,scene == QUEEN ? 952 : 440,812,852,932,57);
    return z;
}

static float cathedral(int scene, int x, int y)
{
    if (scene == NAVE) {
        float z = profile(x,y,16,240,16,48,136,68);
        z += profile(x,y,92,164,104,116,148,19);
        z += profile(x,y,24,76,88,108,156,26);
        int u = abs(x-128);
        for (int i = 0; i < 3; i++)
            z += profile(u,y,12,68,288+i*48,300+i*48,324+i*48,16);
        return z;
    }
    if (scene == GALLERY) {
        int u = abs(x-640);
        float z = profile(x,y,312,968,580,620,676,41);
        z += profile(u,y,68,328,388,412,496,48);
        z += profile(u,y,68,328,274,320,380,36);
        z += profile(u,y,64,328,96,152,214,44);
        z += profile(x,y,560,720,4,36,88,32);
        return z;
    }
    if (scene == ORGAN) {
        float z = profile(x,y,32,664,16,48,108,42)
            + profile(x,y,24,680,188,236,300,42)
            + profile(x,y,24,680,424,460,516,34);
        z += profile(x,y,248,300,252,282,336,27);
        z += profile(x,y,312,388,280,292,320,21);
        return z;
    }
    if (scene == PASSAGE) {
        int u = abs(x-128);
        return profile(x,y,16,240,528,564,620,38)
            + profile(u,y,58,87,680,708,840,72);
    }
    if (scene == SANCTUARY) {
        return profile(x,y,12,244,20,60,144,61)
            + profile(x,y,92,164,116,132,164,20);
    }
    return profile(x,y,0,1024,y < 224 ? 14 : 268,y < 224 ? 56 : 300,y < 224 ? 116 : 356,40);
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
    case HALL: case KING: case QUEEN: case EAST_STAIRS: case WEST_STAIRS:
        return z + castle(scene,x,y);
    default: return z + cathedral(scene,x,y);
    }
}
