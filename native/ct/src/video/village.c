/*
 * Models for the two rooms and the fair. Dimensions are field dots. All
 * the geometry is built once, then shared by the visible instances. The
 * original field still owns the walk grid, entrances, actors and events.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "video/village.h"
#include "video/market.h"
#include "video/house.h"
#include "video/village_art.h"

enum Model {
    PAVILION,
    ROSE_TENT,
    MARQUEE,
    SWEETS,
    WARES,
    SIDE_STALL,
    OAK,
    LINDEN,
    FOUNTAIN,
    BELL_ARCH,
    BENCH,
    BALLOON_CART,
    BANQUET,
    PIER,
    LOG_POST,
    SIDE_TABLE,
    FAIR_POT,
    FAIR_MUG,
    FAIR_DISH,
    UPSTAIRS,
    KITCHEN,
    COPSE,
    MODELS
};

typedef struct P {
    float x, y, z;
} P;
typedef struct ModelData {
    nshvc_mesh mesh;
    int ceiling;
    unsigned count;
    nshvc_instance placed[64];
    int cloth[64];
} ModelData;
static ModelData models[MODELS];
/* Map origins for the lifted prints, in draw order within each family. */
static struct { int x,y; } stock_source[3][64];
static unsigned stock_count;
static nshvc_shader shader, interior;
static nshvc_mesh_vertex *vertices;
static unsigned used;
enum { CAPACITY = 40960 };
static const float turn = 6.28318530718f;

static P point(float x, float y, float z)
{
    return (P){x, y, z};
}
static float distance_of(P a, P b)
{
    float x = b.x - a.x, y = b.y - a.y, z = b.z - a.z;
    return sqrtf(x * x + y * y + z * z);
}

typedef struct UV {
    float u, v;
} UV;

static nshvc_mesh_vertex corner(P p, int kind, int light, UV at)
{
    return (nshvc_mesh_vertex){p.x, p.y, p.z, 128 * kind + 1 + at.u, 128 * light + 1 + at.v, 0};
}

static void wrap_face(int kind, int light, P a, P b, P c, P d, UV pa, UV pb, UV pc, UV pd)
{
    if (used + 6 > CAPACITY) {
        used = CAPACITY;
        return;
    }
    nshvc_mesh_vertex *p = vertices + used;
    p[0] = corner(a, kind, light, pa);
    p[1] = corner(b, kind, light, pb);
    p[2] = corner(c, kind, light, pc);
    p[3] = p[2];
    p[4] = p[1];
    p[5] = corner(d, kind, light, pd);
    used += 6;
}

/* A print spans the full panel, with 64 denoting its far edge. Other
   surfaces measure along the actual edge and repeat at the tile scale. */
static void face(int kind, int light, P a, P b, P c, P d)
{
    bool fit = village_fitted(kind);
    float w = fit ? 64 : fminf(125, fmaxf(distance_of(a, b), distance_of(c, d)));
    float h = fit ? 64 : fminf(125, fmaxf(distance_of(a, c), distance_of(b, d)));
    wrap_face(kind, light, a, b, c, d, (UV){0, 0}, (UV){w, 0}, (UV){0, h}, (UV){w, h});
}

static void front(int kind, float x, float y, float z, float w, float h)
{
    face(kind, 12, point(x - w / 2, y, z + h), point(x + w / 2, y, z + h), point(x - w / 2, y, z),
         point(x + w / 2, y, z));
}

static void cover(int kind, float x, float y, float z, float w, float h)
{
    face(kind, kind == CARPET ? 11 : 14, point(x - w / 2, y - h / 2, z), point(x + w / 2, y - h / 2, z),
         point(x - w / 2, y + h / 2, z), point(x + w / 2, y + h / 2, z));
}

/* Blocks sit on z, with their centre in plan at x,y. */
static void block(int k, float x, float y, float z, float w, float depth, float h)
{
    float l = x - w / 2, r = x + w / 2, b = y - depth / 2, f = y + depth / 2, t = z + h;
    P a = point(l, b, t), c = point(l, f, t), d = point(r, f, t), e = point(r, b, t);
    P p = point(l, b, z), q = point(l, f, z), s = point(r, f, z), u = point(r, b, z);
    face(k, 14, a, e, c, d);
    face(k, 9, c, d, q, s);
    face(k, 6, a, c, p, q);
    face(k, 12, d, e, s, u);
    face(k, 8, e, a, u, p);
}

static P arc(float x, float y, float z, float r, float d, float angle)
{
    return point(x + r * sinf(angle), y + d * cosf(angle), z);
}

/* Tapered bands, from the foot to the rim. */
static void band(int k, float x, float y, float z, float r, float top, float h, int n)
{
    for (int i = 0; i < n; i++) {
        float a = turn * i / n, b = turn * (i + 1) / n;
        face(k, 10 + 3 * sinf(a) - 2 * cosf(a), arc(x, y, z + h, top, top, a), arc(x, y, z + h, top, top, b),
             arc(x, y, z, r, r, a), arc(x, y, z, r, r, b));
    }
}

static void pot(int k, float x, float y, float z, float r, float h)
{
    band(k, x, y, z, r * .70f, r, h * .82f, 10);
    band(k, x, y, z + h * .82f, r, r * .79f, h * .18f, 10);
    band(k, x, y, z + h, r * .79f, 0, .1f, 10);
}

/* Rings of leaves get different radii on each branch. The texture adds
   the small leaves, while the crowns themselves break up the skyline. */
static UV branch_uv(P p, float x, float y, float z, int seed)
{
    return (UV){42 + (p.x - x) * .96f + seed * 3, 42 + (p.y - y) * .77f - (p.z - z) * .64f + seed};
}

static void crown(int k, float x, float y, float z, float r, float h, int seed)
{
    P prev[11], now[11];
    for (int j = 0; j <= 5; j++) {
        float t = turn * (j * .1f - .25f);
        for (int i = 0; i < 10; i++) {
            float a = turn * i / 10 + .25f * (j % 2);
            float radius = r * cosf(t) * (1 + .13f * sinf(i * 7.7f + seed + j * 4.6f));
            now[i] = arc(x, y, z + sinf(t) * h, radius, radius * .92f, a);
        }
        now[10] = now[0];
        if (j)
            for (int i = 0; i < 10; i++) {
                int light = 4 + j * 2 + 2 * sinf(turn * i / 10) - cosf(turn * i / 10);
                wrap_face(k, light, now[i], now[i + 1], prev[i], prev[i + 1], branch_uv(now[i], x, y, z, seed),
                          branch_uv(now[i + 1], x, y, z, seed), branch_uv(prev[i], x, y, z, seed),
                          branch_uv(prev[i + 1], x, y, z, seed));
            }
        for (int i = 0; i < 11; i++) prev[i] = now[i];
    }
}

static void copse(void)
{
    band(BARK, 0, 0, 0, 4, 2, 20, 7);
    crown(LEAVES, 0, 0, 21, 17, 14, 2);
    crown(MOSS, -5, 1, 29, 10, 10, 4);
    crown(LEAVES, 4, 2, 34, 11, 12, 1);
}

static void tree(int variant)
{
    band(BARK, 0, 0, 0, 5, 2, 34, 8);
    for (int i = 0; i < 5; i++) {
        float a = turn * i / 5 + variant;
        P p = arc(0, 0, 9, 1, 1, a), q = arc(0, 0, 29, 14, 14, a);
        face(BARK, 9, point(q.x - 1, q.y, q.z), point(q.x + 1, q.y, q.z), point(p.x - 2, p.y, p.z),
             point(p.x + 2, p.y, p.z));
    }
    for (int j = 0; j < 7; j++) {
        float a = turn * j / 7 + variant;
        crown((j + variant) % 3 == 0 ? MOSS : LEAVES, 16 * sinf(a), 15 * cosf(a), 26 + (j * 13 % 9), 13 + j % 3,
              12 + j % 4, j);
    }
    crown(LEAVES, -6, -2, 42, 19, 17, 3);
    crown(variant ? LEAVES : MOSS, 9, 3, 41, 15, 13, 7);
}

static void lantern(float x, float y, float z, float size)
{
    block(BRASS, x, y, z, 6 * size, 6 * size, size);
    block(LANTERN, x, y, z + size, 4 * size, 4 * size, 7 * size);
    for (int i = -1; i <= 1; i += 2) block(IRON, x + i * 2 * size, y + 2 * size, z, .55f * size, size, 8 * size);
    band(IRON, x, y, z + 8 * size, 5 * size, size, 4 * size, 8);
    pot(BRASS, x, y, z + 12 * size, size, 2 * size);
}

/* Map a side view of the original bell-shaped canopy onto the rings.
   The centre star faces the player. The back shares the front's fabric. */
static UV dome_uv(float angle, float radius, float middle, float drop)
{
    return (UV){32 + radius * sinf(angle), middle + drop * fabsf(cosf(angle))};
}

static void pavilion(int model)
{
    int stripe = model == PAVILION ? INDIGO : model == MARQUEE ? VELVET : WINE;
    int print = model == PAVILION ? BLUE_DOME : ROSE_DOME;
    enum { PANELS = 24 };
    for (int i = 0; i < PANELS; i++) {
        float a = turn * i / PANELS, b = turn * (i + 1) / PANELS;
        int sun = 12 + 2 * sinf(a) - cosf(a);
        float h = 38 - (i % 2) * 2, hn = 38 - ((i + 1) % 2) * 2;
        P top = point(0, 0, 66);
        P m = arc(0, 0, 59, 13, 11, a), l = arc(0, 0, 59, 13, 11, b);
        P p = arc(0, 0, 49, 24, 20, a), q = arc(0, 0, 49, 24, 20, b);
        P u = arc(0, 0, h, 29, 24, a), v = arc(0, 0, hn, 29, 24, b);
        P c = arc(0, 0, h - 4, 27, 22, a), d = arc(0, 0, hn - 4, 27, 22, b);
        UV tip = {32, 4}, ma = dome_uv(a, 12, 14, 6), mb = dome_uv(b, 12, 14, 6);
        UV pa = dome_uv(a, 24, 26, 10), pb = dome_uv(b, 24, 26, 10);
        UV ua = dome_uv(a, 29, 36, 19), ub = dome_uv(b, 29, 36, 19);
        wrap_face(print, sun + 1, top, top, m, l, tip, tip, ma, mb);
        wrap_face(print, sun + 1, m, l, p, q, ma, mb, pa, pb);
        wrap_face(print, sun, p, q, u, v, pa, pb, ua, ub);
        wrap_face(print, sun - 2, u, v, c, d, ua, ub, dome_uv(a, 27, 39, 21), dome_uv(b, 27, 39, 21));
        if (i >= 2 && i < PANELS - 2) {
            face(stripe, sun - 2, arc(0, 0, 36, 26, 21, a), arc(0, 0, 36, 26, 21, b), arc(0, 0, 0, 29, 23, a),
                 arc(0, 0, 0, 29, 23, b));
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        block(WALNUT, 14 * s, 19, 0, 2, 2, 35);
        block(BRASS, 14 * s, 19, 10, 3, 3, 2);
        lantern(16 * s, 21, 17, .6f);
    }
    block(WALNUT, 0, 22, 32, 31, 3, 11);
    if (model == MARQUEE)
        front(MASK_FACE, 0, 25, 24, 28, 25);
    else
        front(SIGNBOARD, 0, 25, 31, 32, 14);
    if (model == MARQUEE)
        for (int s = -1; s <= 1; s += 2) {
            band(VELVET, 21 * s, 0, 20, 10, 9, 24, 10);
            band(BRASS, 21 * s, 0, 43, 11, 11, 2, 10);
            band(INDIGO, 21 * s, 0, 45, 11, 0, 20, 10);
            pot(BRASS, 21 * s, 0, 64, 2, 4);
        }
    band(BRASS, 0, 0, 64, 2, 1, 13, 7);
    pot(BRASS, 0, 0, 77, 2, 3);
    face(stripe, 14, point(1, 0, 77), point(18, 2, 74), point(1, 0, 69), point(18, 2, 74));
}

static void stall(int model)
{
    int stripe = model == SWEETS ? WINE : model == SIDE_STALL ? TEAL : SAFFRON;
    for (int s = -1; s <= 1; s += 2) {
        block(WALNUT, 14 * s, 6, 0, 2, 2, 32);
        block(BRASS, 14 * s, 6, 23, 3, 3, 2);
        block(WALNUT, 14 * s, -8, 0, 2, 2, 39);
    }
    block(OAK_WOOD, 0, 7, 0, 29, 10, 9);
    block(WALNUT, 0, 7, 9, 33, 12, 2);
    block(stripe, 0, 12.5f, 2, 23, 1, 8);
    block(BRASS, 0, 13, 3, 23, 1, 1);
    int fabric = model == SWEETS ? PINK_CLOTH : model == WARES ? ORANGE_CLOTH : SIDE_CLOTH;
    for (int i = 0; i < 8; i++) {
        float x = -18 + i * 4.5f, y = x + 4.5f;
        float sag = sinf(turn * i / 16), next = sinf(turn * (i + 1) / 16);
        P a = point(x, -9, 39), b = point(y, -9, 39);
        P c = point(x, 0, 36 - 3 * sag), d = point(y, 0, 36 - 3 * next);
        P e = point(x, 12, 31 - 2 * sag), f = point(y, 12, 31 - 2 * next);
        P g = point(x, 12, 26 - 2 * sag), h = point(y, 12, 26 - 2 * next);
        float l = 8 * i, r = 8 * (i + 1);
        wrap_face(fabric, 13, a, b, c, d, (UV){l, 0}, (UV){r, 0}, (UV){l, 24}, (UV){r, 24});
        wrap_face(fabric, 14, c, d, e, f, (UV){l, 24}, (UV){r, 24}, (UV){l, 48}, (UV){r, 48});
        wrap_face(fabric, 11, e, f, g, h, (UV){l, 48}, (UV){r, 48}, (UV){l, 64}, (UV){r, 64});
    }
    for (int s = -1; s <= 1; s += 2) {
        block(BRASS, 13 * s, 12, 25, 1.3f, 1.3f, 3.8f);
        pot(SAFFRON, 13 * s, 12, 23, 1.1f, 2);
    }
    block(OAK_WOOD, 0, 7, 10, 33, 17, 1.4f);
    cover(model == SWEETS ? TRAY : DISHES, 0, 7, 11.5f, 32, 17);
}

static void fountain(void)
{
    block(MARBLE, 0, 0, 0, 64, 48, 4);
    block(WATER, 0, 0, 4, 58, 42, 1);
    for (int s = -1; s <= 1; s += 2) {
        block(MARBLE, 0, s * 22, 4, 64, 4, 4);
        block(MARBLE, s * 30, 0, 4, 4, 40, 4);
    }
    band(MARBLE, 0, 0, 4, 9, 4, 11, 12);
    band(MARBLE, 0, 0, 15, 4, 14, 5, 16);
    band(MARBLE, 0, 0, 20, 14, 14, 1, 16);
    band(WATER, 0, 0, 21, 14, 0, .2f, 16);
    band(MARBLE, 0, 0, 21, 4, 2, 9, 12);
    pot(MARBLE, 0, 0, 30, 5, 6);
    for (int i = 0; i < 12; i++) {
        float a = turn * i / 12;
        face(WATER, 14, arc(0, 0, 21, 14, 14, a), arc(0, 0, 21, 14, 14, a + .09f), arc(0, 0, 5, 15, 15, a),
             arc(0, 0, 5, 15, 15, a + .09f));
    }
}

/* Fold a source rectangle over a panel while keeping pixel UVs. */
static void impression(int kind,int light,P a,P b,P c,P d,float u,float v,float w,float h)
{
    wrap_face(kind,light,a,b,c,d,(UV){u,v},(UV){u+w,v},(UV){u,v+h},(UV){u+w,v+h});
}

/* Leave the bell itself to the animating field object. */
static void arch(void)
{
    for (int s = -1; s <= 1; s += 2) {
        float x = 22 * s;
        block(MARBLE, x, 0, 0, 15, 16, 5);
        block(MARBLE, x, 0, 5, 12, 12, 6);
        block(BRASS, x, 0, 11, 13, 13, 2);
        block(MARBLE, x, 0, 13, 9, 10, 26);
        block(MARBLE, x, 0, 39, 12, 13, 4);
        block(BRASS, x, 0, 43, 13, 14, 1.5f);
        block(MARBLE, x, 0, 44.5f, 15, 14, 3);
        /* The flower and stone relief is one live print per pier.
           The opening between them remains completely transparent. */
        float edge=s<0 ? -40 : 8;
        impression(PETAL,12,point(edge,8,47),point(edge+32,8,47),
                   point(edge,8.5f,0),point(edge+32,8.5f,0),s<0 ? 0 : 48,32,32,64);
    }
    for (int i = 0; i < 15; i++) {
        float a = turn * i / 30, b = turn * (i + .98f) / 30;
        float x = cosf(a), z = sinf(a), u = cosf(b), w = sinf(b);
        float r = i == 7 ? 29 : 26;
        P p = point(r * x, 5, 47 + r * z * .74f), q = point(r * u, 5, 47 + r * w * .74f);
        P c = point(18 * x, 5, 47 + 18 * z * .74f), d = point(18 * u, 5, 47 + 18 * w * .74f);
        face(i == 7 ? BRASS : MARBLE, 10 + i % 2, p, q, c, d);
        P e = p, f = q;
        e.y = -5;
        f.y = -5;
        face(MARBLE, 12 + 2 * cosf(a), e, f, p, q);
        face(MARBLE, 8, e, p, point(c.x, -5, c.z), c);
        face(MARBLE, 7, q, f, d, point(d.x, -5, d.z));
    }
    impression(PETAL,12,point(-24,5.5f,70),point(24,5.5f,70),
               point(-24,6,47),point(24,6,47),16,0,48,32);
    block(WALNUT, 0, 0, 46, 38, 5, 3);
    block(BRASS, 0, 0, 41, 3, 3, 5);
}

static void legs(float x, float y, float w, float d, float h)
{
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) block(WALNUT, x + i * (w * .5f - 2), y + j * (d * .5f - 2), 0, 3, 3, h);
    block(OAK_WOOD, x, y, h - 3, w, d, 3);
    block(WALNUT, x, y, h - 4, w - 2, d - 2, 1);
}

static void banquet(void)
{
    legs(0,0,47,45,10);
    impression(RUG,13,point(-24,-24,10.1f),point(24,-24,10.1f),
               point(-24,24,10.1f),point(24,24,10.1f),0,16,48,48);
    /* The dishes and their rims share one alpha silhouette. Include
       the quarter tile overhanging the rear of the table. */
    for (int h=11;h<=13;h++)
        impression(TEAL,h==13 ? 13 : 8,point(-24,-24,h),point(24,-24,h),
                   point(-24,24,h),point(24,24,h),0,6,48,58);
}

/* Fold a serving over a horizontal rim and the curved front. Keep
   the original transparent outline, including the offset mug handle. */
static void vessel(int model)
{
    float h=model==FAIR_DISH ? 3 : model==FAIR_POT ? 9 : 7;
    float seam=model==FAIR_DISH ? 13 : 10;
    float front=seam*.5f;
    for (int i=0;i<8;i++) {
        float a=i*2-8,b=a+2;
        float ya=front-2*a*a/64,yb=front-2*b*b/64;
        impression(LEATHER,14,point(a,-front,h),point(b,-front,h),
                   point(a,ya,h),point(b,yb,h),2*i,0,2,seam);
        impression(LEATHER,10+.42f*i,point(a,ya,h),point(b,yb,h),
                   point(a*.88f,ya-1,0),point(b*.88f,yb-1,0),2*i,seam,2,16-seam);
    }
}

static void build_model(int model)
{
    used = 0;
    switch (model) {
    case PAVILION:
    case ROSE_TENT:
    case MARQUEE:
        pavilion(model);
        break;
    case SWEETS:
    case WARES:
    case SIDE_STALL:
        stall(model);
        break;
    case OAK:
    case LINDEN:
        tree(model - OAK);
        break;
    case FOUNTAIN:
        fountain();
        break;
    case BELL_ARCH:
        arch();
        /* Match the projected clearance to the print from the
           crown to the supporting foot. The hanging bell is a live
           actor, so a low lintel would cut off its upper half. */
        for (unsigned i=0;i<used;i++)
            vertices[i].z*=77*FAIR_PITCH/(70*sqrtf(1-FAIR_PITCH*FAIR_PITCH));
        break;
    case BENCH:
        legs(0,0,47,12,8);
        impression(PETAL,12,point(-24,-6,16),point(24,-6,16),
                   point(-24,-5,8),point(24,-5,8),0,0,48,10);
        impression(PETAL,14,point(-24,-5,8.2f),point(24,-5,8.2f),
                   point(-24,7,8.2f),point(24,7,8.2f),0,10,48,10);
        impression(PETAL,10,point(-24,7,8.2f),point(24,7,8.2f),
                   point(-24,7,0),point(24,7,0),0,20,48,12);
        break;
    case BALLOON_CART:
        /* Two separate layers share the top of the cart. Fold the
           backing boards down to the wheels and stand the pots on
           them. Keep the outline of the balloon on its own plane. */
        impression(RUG,13,point(-24,-12,26),point(8,-12,26),
                   point(-24,4,26),point(8,4,26),0,48,32,16);
        impression(PETAL,13,point(8,-12,26),point(24,-12,26),
                   point(8,4,26),point(24,4,26),32,48,16,16);
        impression(PETAL,13,point(-24,4,26),point(24,4,26),
                   point(-24,12,26),point(24,12,26),0,64,48,8);
        impression(PETAL,11,point(-24,12,26),point(24,12,26),
                   point(-24,12,0),point(24,12,0),0,72,48,24);
        impression(PETAL,13,point(-25,-3,60),point(5,-3,60),
                   point(-25,2,26),point(5,2,26),0,32,32,32);
        impression(PETAL,13,point(-12,-7,91),point(18,-7,91),
                   point(-12,-3,60),point(18,-3,60),16,0,32,32);
        break;
    case FAIR_POT: case FAIR_DISH: case FAIR_MUG:
        vessel(model);
        break;
    case SIDE_TABLE:
        legs(0,0,31,60,10);
        impression(PAPER,13,point(-16,-32,10.1f),point(16,-32,10.1f),
                   point(-16,32,10.1f),point(16,32,10.1f),0,0,32,64);
        break;
    case BANQUET:
        banquet();
        break;
    case LOG_POST:
        /* Wrap the eight source dots across the near half. The
           crown uses the end grain above the vertical wood. */
        for (int i=0;i<10;i++) {
            float a=turn*i/10,b=turn*(i+1)/10;
            float u=4+3.45f*sinf(a),v=4+3.45f*sinf(b);
            P left=arc(0,0,18,3.98f,3.98f,a),right=arc(0,0,18,3.98f,3.98f,b);
            wrap_face(BARK,11+2*sinf(a),left,right,arc(0,0,0,4,4,a),arc(0,0,0,4,4,b),
                      (UV){u,5},(UV){v,5},(UV){u,19},(UV){v,19});
            P centre=point(0,0,18.55f);
            wrap_face(BARK,14,left,right,centre,centre,(UV){u,3+2*cosf(a)},(UV){v,3+2*cosf(b)},
                      (UV){4,3},(UV){4,3});
        }
        break;
    case PIER:
        block(IRON, 0, 0, 0, 13, 13, 5);
        block(BARK, 0, 0, 5, 10, 10, 31);
        block(BRASS, 0, 0, 8, 11, 11, 2);
        block(BRASS, 0, 0, 32, 11, 11, 2);
        block(IRON, 0, 0, 36, 13, 13, 4);
        pot(IRON, 0, 0, 40, 5, 6);
        break;
    case UPSTAIRS:
    case KITCHEN:
        used = house_build(model == UPSTAIRS ? BEDROOM : HOUSE, 0, vertices, CAPACITY);
        break;
    case COPSE:
        copse();
        break;
    }
    if (!used || used >= CAPACITY) return;
    models[model].mesh = nshvc_mesh_create(used);
    if (models[model].mesh.id) nshvc_mesh_write(models[model].mesh, vertices, used);
}

bool village_ready(void)
{
    static bool ready, attempted;
    if (attempted) return ready;
    attempted = true;
    shader = nshvc_shader_load("village");
    interior = nshvc_shader_load("house");
    if (!shader.id || !interior.id) return false;
    vertices = malloc(CAPACITY * sizeof *vertices);
    if (!vertices) return false;
    ready = true;
    for (int i = 0; i < MODELS; i++) {
        build_model(i);
        if (!models[i].mesh.id) ready = false;
    }
    free(vertices);
    vertices = NULL;
    return ready;
}

/* Keep the hand-built room's openings and furniture. The measured cap
   sets the beams and wall returns together. Their face count is fixed. */
bool village_ceiling(int place, int height)
{
    ModelData *m = models+(place == BEDROOM ? UPSTAIRS : KITCHEN);
    if (m->ceiling == height) return true;
    nshvc_mesh_vertex *v = malloc(CAPACITY * sizeof *v);
    if (!v) return false;
    unsigned n = house_build(place,height,v,CAPACITY);
    if (n) {
        nshvc_mesh_write(m->mesh,v,n);
        m->ceiling = height;
    }
    free(v);
    return n != 0;
}

/* These reserved palette slots identify the floor under a removed
   painting. Keep the two layers intact elsewhere, especially the bell,
   signs, pads and anything the event script animates. */
enum Ground { PAVING = 128, GRASS };
static void patch(const Village *v, int x, int y, int rx, int ry, int surface)
{
    int l = x - rx - v->x, r = x + rx - v->x, t = y - ry - v->y, b = y + ry - v->y;
    if (l < 0) l = 0;
    if (t < 0) t = 0;
    if (r > v->width) r = v->width;
    if (b > v->height) b = v->height;
    uint32_t dot = surface ? 0x4000a000u | ((uint32_t)surface << 16) : 0;
    for (int j = t; j < b; j++)
        for (int i = l; i < r; i++) v->dots[j * v->stride + i] = dot;
}

static void shade_floor(const Village *v, int x, int y, int w, int h, int amount)
{
    for (int j = -h; j <= h; j++) {
        int row = y + j - v->y;
        if (row < 0 || row >= v->height) continue;
        float dy = (float)j / h;
        for (int i = -w; i <= w; i++) {
            int col = x + i - v->x;
            if (col < 0 || col >= v->width) continue;
            float dx = (float)i / w;
            float a = 1 - dx * dx - dy * dy;
            if (a <= 0) continue;
            uint32_t *p = v->dots + row * v->stride + col;
            unsigned shadow = amount * a;
            if ((*p & 255) < shadow) *p = (*p & ~255u) | shadow;
        }
    }
}

static void put(const Village *v, int type, int x, int y, float scale)
{
    if (type < UPSTAIRS && (x < v->x - 64 || x > v->x + v->width + 64 || y < v->y - 56 || y > v->y + v->height + 56))
        return;
    ModelData *m = models + type;
    if (m->count >= sizeof m->placed / sizeof *m->placed) return;
    m->placed[m->count++] = (nshvc_instance){x, y, v->floor_z(y) + .18f, scale};
    if (type == UPSTAIRS || type == KITCHEN) return;
    if (type == LOG_POST) {
        shade_floor(v,x-3,y+3,7,5,158);
        shade_floor(v,x,y,5,4,195);
        return;
    }
    int w = type <= MARQUEE ? 40 : type <= SIDE_STALL ? 24 : type <= LINDEN ? 35 : 28;
    int h = type <= MARQUEE ? 32 : type <= SIDE_STALL ? 17 : type <= LINDEN ? 28 : 17;
    if (type <= LINDEN) shade_floor(v, x - 15 * scale, y + 10 * scale, w * scale, h * scale, 170);
    shade_floor(v, x - 8 * scale, y + 3 * scale, w * scale, h * scale, 182);
    shade_floor(v, x, y, w * scale * .72f, h * scale * .72f, 168);
}

static void grove(const Village *v, int x, int y, int end, int distance)
{
    for (int i = x; i <= end; i += distance) {
        int k = (i * 17 + y * 13) & 31;
        put(v, k % 2 ? OAK : LINDEN, i, y + k % 11, .83f + .011f * k);
    }
}

typedef struct Site {
    int type, x, y;
} Site;
/* A roof can extend onto a path or into another high-priority run.
   Start on the fabric seam. Require both outer edges down to the
   supports, and a pair of solid foreground columns in the middle.
   The back layer sometimes carries the centre under a shop sign. */
static bool dome(const Village *v, int i, int j, unsigned seam, Site *site)
{
    if (!v->lower || !v->roof_support || i < 1 || i+2 >= 64 || j+5 >= 64) return false;
    bool blue = seam == 6;
    if (v->tile(i+1,j) != seam+1 || v->tile(i+2,j) != seam+2) return false;
    for (unsigned row = 1; row <= 5; row++) {
        unsigned edge = seam-1 + 16*row;
        if (v->tile(i-1,j+row) != edge || v->tile(i+2,j+row) != edge+3) return false;
    }
    unsigned hem = blue ? 120 : 104, liner = blue ? 54 : 50;
    unsigned base = v->tile(i,j+4);
    if (base != 66 && !(blue && base == 70)) return false;
    for (int k = 0; k < 2; k++) {
        if (v->tile(i+k,j+3) != hem+k || v->tile(i+k,j+4) != base+k ||
            v->lower(i+k,j+3) != liner+k) return false;
    }
    int x = (i+1)*16;
    for (int y = j*2+3; y < j*2+8; y++)
        if (!v->roof_support(x/8-1,y) || !v->roof_support(x/8,y)) return false;
    /* Put the mesh origin just inside the hem. The open variant has
       no inset. The source print and foot stay tied to this run. */
    int inset = base == 70 ? 0 : blue ? 2 : 3;
    *site = (Site){blue ? PAVILION : ROSE_TENT, x, (j+4)*16+inset};
    return true;
}

/* The larger mask tent has three central columns and an open exit.
   A fragment of its crest is also visible at a scroll boundary. */
static bool marquee(const Village *v, int i, int j, Site *site)
{
    if (!v->lower || !v->roof_support || i < 2 || i+4 >= 64 || j+7 >= 64) return false;
    for (int k = 0; k < 3; k++) {
        if (v->tile(i+k,j) != 139u+k || v->tile(i+k,j+5) != 98u+k ||
            v->tile(i+k,j+6) != 114u+k || v->tile(i+k,j+7) != 133u+k) return false;
        for (int row = 1; row <= 4; row++)
            if (v->lower(i+k,j+row) != 139u+k+16*row) return false;
    }
    for (int row = 1; row <= 7; row++) {
        if (v->tile(i-1,j+row) != 138u+16*row || v->tile(i+3,j+row) != 142u+16*row) return false;
    }
    int x = i*16+24;
    for (int y = j*2; y < j*2+13; y++)
        if (!v->roof_support(x/8-1,y) || !v->roof_support(x/8,y)) return false;
    *site = (Site){MARQUEE, x, (j+6)*16+1};
    return true;
}

static unsigned roofs(const Village *v, Site *sites, unsigned limit)
{
    unsigned count = 0;
    if (!v->tile) return 0;
    for (int j = 0; j < 64; j++) for (int i = 0; i < 64; i++) {
        unsigned seam = v->tile(i,j);
        Site s;
        if (seam == 139 && v->scene == SOUTH) {
            if (!marquee(v,i,j,&s)) continue;
        } else if (seam == 2 || seam == 6) {
            if ((seam == 6 && v->scene == NORTH) || (seam == 2 && v->scene == WEST)) continue;
            if (!dome(v,i,j,seam,&s)) continue;
        } else continue;
        if (count < limit) sites[count++] = s;
    }
    return count;
}

/* Keep the sky and shadow channels while exposing the lower layer. */
static void reveal(const Village *v,int x,int y,int w,int h)
{
    for (int b=y;b<y+h;b++) for (int a=x;a<x+w;a++) {
        int u=a-v->x,t=b-v->y;
        if (u<0 || t<0 || u>=v->width || t>=v->height) continue;
        uint32_t *dot=v->dots+t*v->stride+u;
        *dot=v->back(a,b)|(*dot&65535);
    }
}

/* A 16-dot tile can hold two staggered posts, half a post or
   foliage. Resolve complete vertical runs at cell resolution. Use
   one eight-dot print per variant and preserve broken runs in place. */
static unsigned palisade(const Village *v,unsigned slot)
{
    if (!v->cell || !v->back || !v->cloth) return slot;
    int prints[3][2]={{-1,-1},{-1,-1},{-1,-1}};
    ModelData *post=models+LOG_POST;
    for (int j=0;j<126;j++) for (int i=0;i<128;i++) {
        int x=i*8,y=j*8;
        if (x+8<v->x || x>=v->x+v->width || y+24<v->y || y>=v->y+v->height) continue;
        unsigned head=v->cell(i,j);
        int k=head==478 ? 0 : head==477 ? 1 : head==447 ? 2 : -1;
        if (k<0) continue;
        unsigned body=v->cell(i,j+1),foot=v->cell(i,j+2);
        if (!((body==494 && (foot==510 || foot==495)) || (body==479 && foot==495))) continue;
        int *address=&prints[k][body==479];
        if (*address<0) *address=v->cloth(x,y,slot++,0,0);
        if (*address<0 || post->count>=sizeof post->placed/sizeof *post->placed) continue;
        reveal(v,x,y,8,24);
        post->cloth[post->count]=*address;
        put(v,LOG_POST,x+4,y+19,1);
    }
    return slot;
}

static unsigned carts(const Village *v,unsigned slot)
{
    if (!v->tile || !v->lower || !v->layers || !v->back) return slot;
    for (int j=0;j<59;j++) for (int i=0;i<62;i++) {
        if (!balloon_cart(v->tile,v->lower,i,j)) continue;
        int x=i*16,y=j*16;
        int print=v->layers(x,y,slot,48,96,true);
        if (print<0) continue;
        ModelData *cart=models+BALLOON_CART;
        unsigned before=cart->count;
        put(v,BALLOON_CART,x+24,y+80,1);
        if (cart->count==before) continue;
        slot+=9;
        cart->cloth[before]=print;
        reveal(v,x+16,y,32,32);
        reveal(v,x,y+32,32,16);
        patch(v,x+16,y+56,16,8,PAVING);
        reveal(v,x+32,y+48,16,16);
        reveal(v,x,y+64,48,32);
    }
    return slot;
}

/* At the foot of the stairs the two short runs are wooden benches.
   A clipped last course in the adjacent view is not another bench. */
static void benches(const Village *v,unsigned slot)
{
    if (!v->tile || !v->layers || !v->back) return;
    for (int j=0;j<63;j++) for (int i=0;i<62;i++) {
        if (v->tile(i,j)!=480) continue;
        bool whole=true;
        for (int u=0;u<3;u++)
            if (v->tile(i+u,j)!=480u+u || v->tile(i+u,j+1)!=496u+u) whole=false;
        if (!whole) continue;
        int x=i*16,y=j*16;
        int print=v->layers(x,y,slot,48,32,false);
        if (print<0) continue;
        slot+=2;
        ModelData *bench=models+BENCH;
        unsigned before=bench->count;
        put(v,BENCH,x+24,y+22,1);
        if (bench->count==before) continue;
        bench->cloth[before]=print;
        reveal(v,x,y,48,32);
    }
}

/* The fountain's upper stem and rim are on the front layer.
   The basin occupies three whole courses of the backing layer. */
static void basin(const Village *v)
{
    if (!v->tile || !v->lower) return;
    for (int j=1;j<61;j++) for (int i=0;i<61;i++) {
        if (v->tile(i,j)!=192 || v->tile(i+1,j-1)!=177 || v->tile(i+2,j-1)!=178) continue;
        bool whole=true;
        for (int u=0;u<4;u++) {
            if (v->tile(i+u,j)!=192u+u) whole=false;
            for (int k=1;k<=3;k++)
                if (v->lower(i+u,j+k)!=192u+16*k+u) whole=false;
        }
        if (!whole) continue;
        int x=i*16+32,y=j*16+40;
        patch(v,x,y-48,16,8,GRASS);
        patch(v,x,y-8,32,32,GRASS);
        put(v,FOUNTAIN,x,y,1);
    }
}

/* A missing rail, a clipped table or an empty foreground keeps the
   original printed setting. Position a raised item on its own support. */
static void serving(const Village *v,int x,int y,int shelf,int row,int rows,float centre,float z)
{
    if (!v->stock || x<v->x-16 || x>=v->x+v->width || y<v->y-16 || y>=v->y+v->height) return;
    unsigned tile=v->tile(x/16,y/16);
    if (rows) {
        if (!v->lower) return;
        unsigned back=v->lower(x/16,y/16);
        if (!((back>=454 && back<=457) || (back>=470 && back<=473))) return;
    }
    int kind;
    if (tile==401) kind=FAIR_POT;
    else if (tile==384 || tile==400 || tile==110 || tile==126) kind=FAIR_MUG;
    else if (tile==79 || tile==95 || tile==127 || tile==391) kind=FAIR_DISH;
    else return;
    ModelData *m=models+kind;
    if (m->count>=64) return;
    int address=v->stock(x,y,stock_count,shelf,row,rows);
    if (address<0) return;
    stock_count++;
    unsigned n=m->count++;
    stock_source[kind-FAIR_POT][n].x=x;
    stock_source[kind-FAIR_POT][n].y=y;
    m->placed[n]=(nshvc_instance){x+8,centre,z,rows==32 ? .76f : 1};
    m->cloth[n]=address;
    if (shelf<0) {
        reveal(v,x,y,16,16);
        shade_floor(v,x+7,y+13,8,4,162);
    }
}

static bool loose_print(const Village *v,int i,int j)
{
    if (!v->lower || !v->tile || (unsigned)i>=64 || (unsigned)j>=64) return false;
    unsigned tile=v->tile(i,j);
    if (tile!=401 && tile!=384 && tile!=400) return false;
    unsigned b=v->lower(i,j);
    /* Reject a counter or a damaged display. Only paving, a stair
       tread and the nine ground mat tiles accept loose goods. */
    return b==256 || b==257 || b==272 || b==273 || b==346 ||
           (b>=467 && b<=469) || (b>=483 && b<=485) || (b>=499 && b<=501);
}

/* A perimeter crown reaches 31 dots sideways and projects towards
   the rear. Keep the whole 16-dot print clear of that silhouette.
   Read the map, independent of clipping or available print slots. */
static void border_tree(const Village *v,int kind,int side,int x,int y,float scale)
{
    int radius=(int)ceilf(31*scale);
    int left=(x-radius)/16, right=(x+radius)/16;
    /* Only the trunk reaches the foot. Keep trees behind the item
       in place so the outer edge of the map stays covered. */
    int top=(y-(int)ceilf(76*scale))/16, bottom=(y+8)/16;
    for (int j=top;j<=bottom;j++) for (int i=left;i<=right;i++) {
        if (!loose_print(v,i,j)) continue;
        int edge=i*16+8+side*(radius+8);
        if (side*(edge-x)>0) x=edge;
    }
    put(v,kind,x,y,scale);
}

static void loose_goods(const Village *v)
{
    if (!v->back || !v->lower || !v->tile || !v->stock) return;
    for (int j=0;j<64;j++) for (int i=0;i<64;i++) {
        if (!loose_print(v,i,j)) continue;
        int y=j*16+11;
        serving(v,i*16,j*16,-1,0,0,y,v->floor_z(y)+.2f);
    }
}

/* Only the broad tables have a print extending above the first row. */
static void dining(const Village *v,unsigned slot)
{
    if (!v->lower || !v->tile || !v->layers) return;
    for (int j=1;j<61;j++) for (int i=0;i<63;i++) {
        int width=banquet_width(v->tile,v->lower,i,j);
        if (!width) continue;
        int x=i*16,y=j*16,half=width*8,depth=(6-width)*8;
        int print=v->layers(x,width==3 ? y-16 : y,slot,2*half,64,true);
        if (print<0) continue;
        slot+=width*2;
        int kind=width==3 ? BANQUET : SIDE_TABLE;
        ModelData *table=models+kind;
        unsigned before=table->count;
        put(v,kind,x+half,y+depth+13,1);
        if (table->count==before) continue;
        table->cloth[before]=print;
        int trim=width==3 ? 0 : 8;
        patch(v,x+half,y+depth+trim,half,depth+16-trim,PAVING);
        if (width==3) {
            for (int a=0;a<48;a+=16) for (int b=0;b<48;b+=16)
                serving(v,x+a,y+b,print+a,16+b,0,y+21+b,table->placed[before].z+10.2f);
        }
    }
}

static void belfry(const Village *v,unsigned slot)
{
    if (!v->tile || !v->layers || !v->back) return;
    for (int j=0;j<59;j++) for (int i=0;i<60;i++) {
        if (v->tile(i+1,j)!=165) continue;
        bool whole=true;
        for (int u=0;u<5;u++) {
            for (int k=0;k<6;k++) {
                if (k<2 ? (u==0 || u==4) : u==2) continue;
                if (v->tile(i+u,j+k)!=164u+16*k+u) whole=false;
            }
        }
        if (!whole) continue;
        int x=i*16,y=j*16;
        int print=v->layers(x,y,slot,80,96,false);
        if (print<0) continue;
        slot+=8;
        ModelData *arch=models+BELL_ARCH;
        unsigned before=arch->count;
        put(v,BELL_ARCH,x+40,y+77,1);
        if (arch->count==before) continue;
        arch->cloth[before]=print;
        reveal(v,x+16,y,48,32);
        reveal(v,x,y+32,32,64);
        reveal(v,x+48,y+32,32,64);
    }
}

static void market(const Village *v)
{
    Site sites[64];
    unsigned n = roofs(v, sites, sizeof sites / sizeof *sites);
    Site stalls[64];
    int fabric[64];
    StallPrint display[64];
    unsigned count = 0;
    for (unsigned i = 0; i < n; i++) {
        Site s = sites[i];
        if (s.type == MARQUEE)
            patch(v, s.x, s.y - 35, 55, 67, PAVING);
        else
            patch(v, s.x, s.y - 17, 32, 42, PAVING);
    }
    if (v->tile) {
        for (int j = 0; j < 63; j++) {
            for (int i = 0; i < 63; i++) {
                static const int models_by_cloth[]={SWEETS,WARES,SIDE_STALL};
                StallPrint print;
                if (count==sizeof stalls/sizeof *stalls || !stall_print(v->tile,i,j,&print)) continue;
                int type=models_by_cloth[print.cloth];
                int x=(i+1)*16,y=j*16,height=print.height;
                fabric[count]=v->cloth ? v->cloth(x-16,y,count,print.goods,print.rows) : -1;
                if (fabric[count]<0) continue;
                patch(v,x,y+height/2,16,height/2,PAVING);
                display[count]=print;
                stalls[count++] = (Site){type,x,y+height-13};
                i++;
            }
        }
    }
    for (unsigned i = 0; i < n; i++) {
        Site s = sites[i];
        put(v, s.type, s.x, s.y, s.type == MARQUEE ? 1.55f : 1);
    }
    if (v->scene==SOUTH) benches(v,carts(v,palisade(v,count)));
    if (v->scene==NORTH) {
        belfry(v,count);
        dining(v,count+8);
    }
    for (unsigned i = 0; i < count; i++) {
        Site s = stalls[i];
        ModelData *m = models+s.type;
        unsigned before = m->count;
        put(v,s.type,s.x,s.y,1);
        if (m->count==before) continue;
        m->cloth[before]=fabric[i];
        StallPrint p=display[i];
        for (int a=0;a<32;a+=16) for (int b=0;b<p.rows;b+=16) {
            float centre=s.y+7+17*((b+8.f)/p.rows-.5f);
            serving(v,s.x-16+a,s.y+13-p.height+p.goods+b,fabric[i]+a,b,p.rows,
                    centre,m->placed[before].z+11.7f);
        }
    }
}

void village_place(const Village *v)
{
    stock_count=0;
    for (int i = 0; i < MODELS; i++) models[i].count = 0;
    switch (v->scene) {
    case BEDROOM:
    case HOUSE:
        house_prepare(v);
        put(v, v->scene == BEDROOM ? UPSTAIRS : KITCHEN, v->scene == BEDROOM ? 256 : 0, 0, 1);
        break;
    case SOUTH:
        patch(v, 384, 190, 490, 114, GRASS);
        patch(v, 384, 274, 34, 30, PAVING);
        grove(v, 0, 272, 340, 36);
        grove(v, 430, 272, 775, 36);
        patch(v, 129, 745, 220, 41, GRASS);
        patch(v, 646, 745, 221, 41, GRASS);
        patch(v, 384, 755, 35, 41, PAVING);
        market(v);
        loose_goods(v);
        basin(v);
        for (int s = -1; s <= 1; s += 2) {
            for (int j = 0; j < 7; j++)
                border_tree(v, j % 2 ? LINDEN : OAK, s, 384 + s * (363 - (j > 4 ? 34 : 0)), 386 + 48 * j, 1.14f);
        }
        grove(v, 52, 757, 323, 37);
        grove(v, 450, 753, 752, 37);
        grove(v, 56, 781, 330, 31);
        grove(v, 442, 778, 752, 31);
        break;
    case NORTH:
        patch(v, 384, -70, 500, 70, GRASS);
        patch(v, 167, 40, 198, 40, GRASS);
        patch(v, 600, 30, 176, 30, GRASS);
        grove(v, 0, -12, 350, 35);
        grove(v, 435, -12, 770, 35);
        grove(v, 0, 66, 195, 31);
        grove(v, 225, 45, 343, 29);
        grove(v, 286, -54, 542, 36);
        patch(v, 392, -24, 24, 25, PAVING);
        grove(v, 450, 40, 730, 33);
        market(v);
        loose_goods(v);
        for (int s = -1; s <= 1; s += 2) {
            for (int j = 0; j < 6; j++)
                border_tree(v, j % 2 ? OAK : LINDEN, s, 384 + s * 360, 79 + 37 * j, 1);
        }
        break;
    case EAST:
    case WEST:
        if (v->scene == WEST) {
            Site sites[64];
            unsigned n = roofs(v, sites, sizeof sites / sizeof *sites);
            for (unsigned i = 0; i < n; i++) {
                patch(v, sites[i].x, sites[i].y-16, 32, 40, PAVING);
                put(v, sites[i].type, sites[i].x, sites[i].y, 1);
            }
        } else {
            dining(v,0);
        }
        for (int j = 0; j < 6; j++) {
            put(v, LINDEN, 10, j * 39, 1);
            put(v, OAK, 247, j * 39, 1);
        }
        break;
    case TENT:
        for (int i = -1; i <= 1; i += 2) {
            put(v, PIER, 128 + i * 58, 74, 1);
            put(v, PIER, 128 + i * 76, 154, .84f);
        }
        break;
    case TELEPOD:
        /* Extend the treeline beyond the map only. Inside the clearing
           the live foreground already silhouettes both machines against
           the trees, including their animated tops. */
        patch(v, 128, -80, 420, 80, GRASS);
        grove(v, -70, -24, 389, 35);
        break;
    }
}

void village_draw(nshvc_draw_list list, const nshvc_view *view, nshvc_material material)
{
    for (int i = 0; i < MODELS; i++) {
        const ModelData *m = models + i;
        material.shader = (i == UPSTAIRS || i == KITCHEN) ? interior : shader;
        if ((i >= SWEETS && i <= SIDE_STALL) || i==LOG_POST || i==BANQUET || i==BELL_ARCH ||
            i==BENCH || i==BALLOON_CART || (i>=SIDE_TABLE && i<=FAIR_DISH)) {
            /* These models have no animated material. The time
               slot holds the address of this instance's live print. */
            nshvc_material stall = material;
            for (unsigned j = 0; j < m->count; j++) {
                stall.inputs[2] = -1-m->cloth[j];
                nshvc_draw_mesh(list,m->mesh,view,m->placed+j,1,&stall);
            }
        } else if (m->count) nshvc_draw_mesh(list, m->mesh, view, m->placed, m->count, &material);
    }
}

/* The smaller world scale needs fewer branches than the field trees. */
void village_forest(nshvc_draw_list list, const nshvc_view *view, nshvc_material m, const nshvc_instance *trees,
                    unsigned count)
{
    if (!count || !village_ready()) return;
    m.shader = shader;
    m.inputs[0] = 0;
    m.inputs[7] = m.inputs[1];
    m.inputs[1] = 496;
    nshvc_draw_mesh(list, models[COPSE].mesh, view, trees, count, &m);
}
