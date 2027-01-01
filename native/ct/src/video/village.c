/*
 * Models for the two rooms and the fair. Dimensions are field dots. All
 * the geometry is built once, then shared by the visible instances. The
 * original field still owns the walk grid, entrances, actors and events.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "video/village.h"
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
    CEDAR,
    LAMP,
    FOUNTAIN,
    GARDEN,
    BELL_ARCH,
    PARAPET,
    BANQUET,
    PIER,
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
    unsigned count;
    nshvc_instance placed[64];
} ModelData;
static ModelData models[MODELS];
static nshvc_shader shader;
static nshvc_mesh_vertex *vertices;
static unsigned used;
enum { CAPACITY = 32768 };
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
    if (variant == 2) {
        for (int j = 0; j < 4; j++) crown(LEAVES, 0, 0, 16 + 13 * j, 10 - j, 16, j);
    } else {
        for (int j = 0; j < 7; j++) {
            float a = turn * j / 7 + variant;
            crown((j + variant) % 3 == 0 ? MOSS : LEAVES, 16 * sinf(a), 15 * cosf(a), 26 + (j * 13 % 9), 13 + j % 3,
                  12 + j % 4, j);
        }
        crown(LEAVES, -6, -2, 42, 19, 17, 3);
        crown(variant ? LEAVES : MOSS, 9, 3, 41, 15, 13, 7);
    }
}

static void lantern(float x, float y, float z, float size)
{
    block(BRASS, x, y, z, 6 * size, 6 * size, size);
    block(LANTERN, x, y, z + size, 4 * size, 4 * size, 7 * size);
    for (int i = -1; i <= 1; i += 2) block(IRON, x + i * 2 * size, y + 2 * size, z, .55f * size, size, 8 * size);
    band(IRON, x, y, z + 8 * size, 5 * size, size, 4 * size, 8);
    pot(BRASS, x, y, z + 12 * size, size, 2 * size);
}

static void lamp(void)
{
    block(MARBLE, 0, 0, 0, 9, 9, 3);
    block(IRON, 0, 0, 3, 6, 6, 6);
    band(IRON, 0, 0, 9, 1.9f, 1.1f, 30, 8);
    for (int i = 0; i < 3; i++) band(BRASS, 0, 0, 9 + 14 * i, 2.4f, 2.4f, 2, 8);
    lantern(0, 0, 39, 1.22f);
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
    block(MARBLE, 0, 0, 0, 46, 36, 4);
    block(WATER, 0, 0, 4, 42, 32, 1);
    for (int s = -1; s <= 1; s += 2) {
        block(MARBLE, 0, s * 17, 4, 46, 3, 4);
        block(MARBLE, s * 22, 0, 4, 3, 32, 4);
    }
    band(MARBLE, 0, 0, 4, 9, 4, 11, 12);
    band(MARBLE, 0, 0, 15, 4, 14, 5, 16);
    band(BRASS, 0, 0, 20, 14, 14, 1, 16);
    band(WATER, 0, 0, 21, 14, 0, .2f, 16);
    band(MARBLE, 0, 0, 21, 4, 2, 9, 12);
    pot(BRASS, 0, 0, 30, 3, 6);
    for (int i = 0; i < 12; i++) {
        float a = turn * i / 12;
        face(WATER, 14, arc(0, 0, 21, 14, 14, a), arc(0, 0, 21, 14, 14, a + .09f), arc(0, 0, 5, 15, 15, a),
             arc(0, 0, 5, 15, 15, a + .09f));
    }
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
        for (int i = 0; i < 8; i++) {
            float px = x + s * 3 * sinf(i * .81f);
            pot(LEAVES, px, 5, 12 + i * 3, 2, 3);
            pot(i % 2 ? PAPER : PETAL, px + s, 6.8f, 13 + i * 3, 1.2f, 2);
        }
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
    block(WALNUT, 0, 0, 46, 38, 5, 3);
    block(BRASS, 0, 0, 41, 3, 3, 5);
}

static void parapet(void)
{
    block(MARBLE, 0, 0, 0, 34, 8, 7);
    block(MARBLE, 0, 0, 7, 36, 10, 2);
    block(MARBLE, 0, 0, 17, 36, 10, 3);
    for (int i = -2; i <= 2; i++) {
        block(MARBLE, 7 * i, 0, 9, 4, 5, 2);
        block(MARBLE, 7 * i, 0, 11, 3, 4, 6);
    }
    for (int i = -1; i <= 1; i += 2) {
        block(MARBLE, i * 16, 0, 0, 6, 9, 21);
        block(MARBLE, i * 16, 0, 21, 8, 11, 2);
        pot(BRASS, i * 16, 0, 23, 2, 3);
    }
}

static void garden(void)
{
    block(BARK, 0, 0, 0, 34, 10, 4);
    for (int i = 0; i < 5; i++) {
        crown(i % 2 ? LEAVES : MOSS, 7 * i - 14, 0, 6, 6, 5, i);
        pot(i % 2 ? PETAL : PAPER, 7 * i - 14, 3, 9, 1.1f, 2);
        pot(PAPER, 7 * i - 12, -1, 10, .8f, 1.4f);
    }
}

/* The rooms are cut away on the camera side. The jambs, rafters and
   furniture have backs and sides so they hold up as the eye moves. */
static void wall(float x, float y, float width, float height)
{
    block(PLASTER, x, y, 0, width, 4, height);
    for (int i = 0; i < 3; i++) block(WALNUT, x, y + 1, i == 0 ? 0 : i == 1 ? height * .72f : height - 3, width, 6, 3);
    int posts = (int)ceilf(width / 42);
    for (int i = 0; i <= posts; i++) block(WALNUT, x - width / 2 + i * width / posts, y + 2, 0, 3, 6, height + 1);
}

static void sides(float l, float r, float y, float end)
{
    for (int i = 0; i < 2; i++) {
        float x = i ? r : l;
        block(PLASTER, x, (y + end) / 2, 0, 4, end - y, 43);
        block(WALNUT, x, (y + end) / 2, 42, 6, end - y, 3);
        block(OAK_WOOD, x, (y + end) / 2, 3, 5, end - y, 3);
        for (int s = 0; s < 4; s++) block(WALNUT, x, y + (end - y) * s / 3, 0, 7, 5, 45);
    }
}

static void casement(float x, float y, float base)
{
    block(WALNUT, x, y, base - 2, 41, 4, 43);
    block(BRASS, x, y + 3, base + 39, 48, 2, 1.6f);
    block(WINDOW, x, y + 2, base, 36, 2, 38);
    for (int i = -1; i <= 1; i++) block(OAK_WOOD, x + 10 * i, y + 3, base, 1, 1, 38);
    block(WALNUT, x, y + 3, base + 24, 36, 1, 2);
    block(OAK_WOOD, x, y + 3, base - 3, 46, 9, 3);
    for (int s = -1; s <= 1; s += 2) {
        block(DRAPES, x + 19 * s, y + 4, base, 6, 4, 40);
        block(BRASS, x + 19 * s, y + 4, base + 13, 7, 5, 1.5f);
        pot(TEAL, x + 13 * s, y + 5, base, 3, 4);
        crown(MOSS, x + 13 * s, y + 5, base + 6, 3, 3, s);
    }
}

static void legs(float x, float y, float w, float d, float h)
{
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) block(WALNUT, x + i * (w * .5f - 2), y + j * (d * .5f - 2), 0, 3, 3, h);
    block(OAK_WOOD, x, y, h - 3, w, d, 3);
    block(WALNUT, x, y, h - 4, w - 2, d - 2, 1);
}

static void chair(float x, float y)
{
    legs(x, y, 13, 13, 9);
    block(LEATHER, x, y, 9, 12, 12, 2);
    for (int s = -1; s <= 1; s += 2) block(WALNUT, x + 5 * s, y + 6, 6, 2, 2, 15);
    block(OAK_WOOD, x, y + 6, 16, 12, 2, 4);
}

static void banquet(void)
{
    legs(0, 0, 52, 43, 10);
    block(RUG, 0, 0, 10, 21, 43, .5f);
    for (int i = -1; i <= 1; i += 2) {
        for (int j = -1; j <= 1; j += 2) {
            pot(LINEN, i * 17, j * 13, 10, 5, 1.5f);
            pot(j == 1 ? SAFFRON : WINE, i * 17, j * 13, 11.5f, 3, 2);
        }
        pot(TEAL, i * 8, 0, 10, 3, 5);
    }
    lantern(0, 0, 10.5f, .77f);
}

static void bookcase(float x, float y)
{
    block(WALNUT, x, y, 0, 30, 9, 42);
    for (int j = 0; j < 2; j++) {
        block(WALNUT, x, y + 5, 2 + j * 20, 27, 4, 19);
        front(SHELVES, x, y + 7.3f, 2 + j * 20, 27, 19);
        block(OAK_WOOD, x, y + 4, 1 + j * 20, 31, 9, 2);
    }
    block(OAK_WOOD, x, y + 2, 42, 32, 12, 3);
}

static void upstairs(void)
{
    wall(376, 81, 144, 63);
    sides(304, 448, 81, 208);
    casement(391, 87, 18);
    bookcase(430, 89);
    /* Bed, quilt and folded linen. */
    legs(424, 135, 32, 54, 10);
    block(WALNUT, 424, 109, 0, 33, 3, 23);
    block(OAK_WOOD, 424, 109, 22, 35, 4, 2);
    block(LINEN, 424, 136, 10, 30, 48, 5);
    block(PAPER, 424, 118, 15, 20, 9, 3);
    cover(LINEN_FOLD, 424, 118, 18.1f, 20, 9);
    block(CUSHION, 424, 142, 15, 31, 34, 2);
    cover(QUILT, 424, 142, 17.1f, 31, 34);
    block(LINEN, 424, 128, 17, 31, 5, 1);
    block(WALNUT, 424, 161, 4, 33, 3, 12);
    block(OAK_WOOD, 424, 163, 6, 25, 1, 7);
    block(OAK_WOOD, 424, 161, 16, 30, 4, 1);
    front(HEADBOARD, 424, 164.1f, 5, 28, 11);
    front(HEADBOARD, 424, 110.7f, 9, 29, 14);
    for (int s = -1; s <= 1; s += 2) {
        block(OAK_WOOD, 424 + s * 15, 161, 0, 3, 3, 18);
        pot(BRASS, 424 + s * 15, 161, 18, 2, 3);
    }
    legs(339, 96, 44, 18, 15);
    chair(341, 117);
    block(LEATHER, 334, 97, 15, 14, 9, 1);
    block(PAPER, 334, 97, 16, 12, 8, .5f);
    cover(OPEN_BOOK, 334, 97, 16.7f, 14, 10);
    lantern(352, 94, 15, .72f);
    block(OAK_WOOD, 315, 96, 0, 12, 18, 19);
    for (int i = 0; i < 3; i++) {
        block(WALNUT, 315, 105, 6 * i + 1, 11, 1, 5);
        front(CABINET, 315, 105.6f, 6 * i + 1, 11, 5);
    }
    /* Framed prints and a storage chest under the window. */
    block(BRASS, 332, 87, 32, 14, 2, 17);
    block(TEAL, 332, 88, 33, 12, 1, 15);
    front(FRAMED, 332, 89, 32, 14, 17);
    block(OAK_WOOD, 379, 94, 0, 24, 11, 10);
    block(WALNUT, 379, 94, 9, 25, 12, 3);
    block(BRASS, 379, 100, 7, 3, 2, 4);
    for (int i = -1; i <= 1; i += 2) block(WALNUT, 379 + i * 8, 94, 0, 1.5f, 13, 12);
    block(WALNUT, 430, 89, 45, 15, 6, 3);
    pot(TEAL, 438, 89, 45, 3, 5);
    pot(LEATHER, 437, 89, 49, 1.4f, 3);
    pot(MARBLE, 428, 90, 45, 2, 4);
    for (int i = 0; i < 6; i++) block(OAK_WOOD, 364, 204 - 5 * i, 0, 36, 4, 2 + i * .5f);
    for (int i = 0; i <= 6; i++) block(WALNUT, 340 + 7 * i, 173, 0, 2, 3, 14);
    block(OAK_WOOD, 361, 173, 14, 46, 4, 3);
    block(WALNUT, 340, 190, 0, 3, 34, 16);
}

/* Follow the wooden crest in the 34 by 15 dot sofa front. Above that
   curve the field painting changes to wall boards. */
static void sofa(void)
{
    static const int top[] = {8, 5, 4, 3, 1, 0, 1, 3, 4, 5, 8};
    for (int i = 0; i < 10; i++) {
        float x = 132 + 4 * i, left = top[i], right = top[i + 1];
        P a = point(x, 148, 26 - left), b = point(x + 4, 148, 26 - right);
        P c = point(x, 142, a.z), d = point(x + 4, 142, b.z);
        float u = i * 6.4f, v = (i + 1) * 6.4f;
        wrap_face(SOFA, 12, a, b, point(x, 148, 11), point(x + 4, 148, 11), (UV){u, left * 64 / 15},
                  (UV){v, right * 64 / 15}, (UV){u, 64}, (UV){v, 64});
        face(OAK_WOOD, 13, c, d, a, b);
        face(VELVET, 8, d, c, point(x + 4, 142, 7), point(x, 142, 7));
    }
    legs(152, 150, 44, 16, 7);
    block(WINE, 152, 151, 7, 42, 14, 4);
    for (int s = -1; s <= 1; s += 2) {
        block(LEATHER, 152 + s * 20, 151, 4, 5, 15, 11);
        block(OAK_WOOD, 152 + s * 20, 145, 7, 3, 6, 11);
    }
}

static void kitchen(void)
{
    wall(80, 61, 96, 59);
    wall(184, 68, 80, 54);
    sides(32, 224, 61, 192);
    casement(103, 67, 16);
    /* Worktop, copper range, cupboard fronts and crockery. */
    block(OAK_WOOD, 83, 72, 0, 84, 14, 16);
    block(WALNUT, 83, 72, 16, 86, 16, 3);
    for (int i = 0; i < 7; i++) {
        block(LEATHER, 47 + i * 12, 79, 2, 10, 2, 12);
        front(CABINET, 47 + i * 12, 80.1f, 2, 10, 12);
    }
    block(IRON, 66, 72, 19, 24, 13, 2);
    block(IRON, 68, 67, 22, 6, 6, 38);
    pot(IRON, 61, 73, 21, 6, 5);
    pot(BRASS, 74, 73, 21, 4, 7);
    for (int i = 0; i < 3; i++) pot(i ? LINEN : TEAL, 92 + i * 9, 74, 19, 3, 4);

    block(RUG, 80, 144, .2f, 64, 62, .3f);
    cover(CARPET, 80, 144, .61f, 64, 62);
    legs(80, 142, 32, 44, 14);
    cover(TABLE_TOP, 80, 142, 14.1f, 31, 43);
    chair(80, 104);
    chair(47, 141);

    pot(TEAL, 86, 139, 14.4f, 4, 6);
    crown(MOSS, 86, 139, 22, 6, 5, 1);
    for (int i = 0; i < 4; i++) pot(i % 2 ? PETAL : PAPER, 84 + i * 1.6f, 139 + (i % 2) * 2, 26, 1, 2);
    pot(MARBLE, 76, 151, 14.4f, 4, 1);
    pot(WINE, 76, 151, 15, 2, 3);
    lantern(75, 128, 14.4f, .7f);
    pot(TEAL, 41, 82, 0, 7, 11);
    crown(LEAVES, 41, 82, 23, 9, 17, 2);
    /* The stair flight slopes up towards the return wall. */
    for (int i = 0; i < 9; i++) block(OAK_WOOD, 151, 104 - i * 5, 0, 29, 5, 1 + i * 3);
    for (int i = 0; i < 5; i++) block(WALNUT, 142 + i * 11, 71 + i * 9, 0, 3, 3, 24 - i * 2);
    face(OAK_WOOD, 13, point(142, 71, 26), point(186, 107, 18), point(142, 71, 22), point(186, 107, 14));
    wall(153, 112, 46, 35);
    lantern(154, 118, 17, .75f);
    lantern(201, 74, 24, .84f);
    sofa();
    block(RUG, 191, 186, .2f, 34, 12, .3f);
    block(WALNUT, 193, 74, 41, 43, 6, 2);
    for (int i = 0; i < 4; i++) pot(i % 2 ? TEAL : LEATHER, 177 + i * 6, 74, 43, 2.4f, 5 + (i % 2) * 2);
    block(WALNUT, 148, 117, 30, 41, 5, 2);
    for (int i = 0; i < 3; i++) pot(i % 2 ? TEAL : MARBLE, 135 + i * 6, 117, 32, 2.6f, 4);
    block(BRASS, 183, 74, 16, 10, 1, 14);
    block(INDIGO, 183, 75, 17, 8, 1, 12);
    front(FRAMED, 183, 76, 16, 10, 14);
    front(CLOCK, 162, 117, 18, 13, 14);
    for (int i = 0; i < 5; i++) pot(WINE, 92 + i * 3, 72, 19, 1, 2);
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
    case CEDAR:
        tree(model - OAK);
        break;
    case LAMP:
        lamp();
        break;
    case FOUNTAIN:
        fountain();
        break;
    case GARDEN:
        garden();
        break;
    case BELL_ARCH:
        arch();
        break;
    case PARAPET:
        parapet();
        break;
    case BANQUET:
        banquet();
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
        upstairs();
        break;
    case KITCHEN:
        kitchen();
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
    if (!shader.id) return false;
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

/* These reserved palette slots identify the floor under a removed
   painting. Keep the two layers intact elsewhere, especially the bell,
   signs, pads and anything the event script animates. */
enum Ground { PAVING = 128, GRASS, BOARDS, DARK };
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
    int w = type <= MARQUEE ? 40 : type <= SIDE_STALL ? 24 : type <= CEDAR ? 35 : type == LAMP ? 7 : 28;
    int h = type <= MARQUEE ? 32 : type <= SIDE_STALL ? 17 : type <= CEDAR ? 28 : type == LAMP ? 7 : 17;
    if (type <= CEDAR) shade_floor(v, x - 15 * scale, y + 10 * scale, w * scale, h * scale, 170);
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

static void rooms(const Village *v)
{
    memset(v->dots, 0, sizeof *v->dots * v->stride * v->height);
    if (v->scene == BEDROOM) {
        patch(v, 376, 144, 72, 64, BOARDS);
        patch(v, 416, 186, 32, 24, 0);
        patch(v, 364, 191, 20, 17, DARK);
        put(v, UPSTAIRS, 0, 0, 1);
        shade_floor(v, 345, 96, 60, 35, 147);
        shade_floor(v, 419, 137, 32, 43, 189);
        shade_floor(v, 393, 89, 52, 13, 91);
        shade_floor(v, 357, 174, 37, 9, 142);
    } else {
        patch(v, 128, 127, 96, 65, BOARDS);
        patch(v, 192, 192, 16, 5, BOARDS);
        patch(v, 139, 79, 10, 19, DARK);
        put(v, KITCHEN, 0, 0, 1);
        shade_floor(v, 80, 74, 63, 29, 181);
        shade_floor(v, 149, 152, 34, 19, 183);
        shade_floor(v, 187, 78, 57, 14, 133);
        shade_floor(v, 75, 140, 31, 40, 167);
        shade_floor(v, 44, 139, 11, 14, 161);
    }
}

typedef struct Site {
    int type, x, y;
} Site;
static const Site south[] = {{PAVILION, 304, 482},   {PAVILION, 512, 482}, {ROSE_TENT, 240, 579}, {MARQUEE, 696, 449},
                             {SWEETS, 112, 413},     {WARES, 144, 413},    {SWEETS, 352, 444},    {WARES, 416, 444},
                             {SIDE_STALL, 336, 601}, {SWEETS, 464, 581},   {WARES, 496, 581},     {WARES, 432, 601}};
static const Site north[] = {{ROSE_TENT, 320, 131},  {ROSE_TENT, 592, 147}, {WARES, 144, 134},  {SWEETS, 176, 150},
                             {SIDE_STALL, 256, 134}, {SWEETS, 448, 86},     {WARES, 480, 102},  {SWEETS, 528, 102},
                             {SWEETS, 640, 134},     {WARES, 672, 150},     {SWEETS, 128, 219}, {WARES, 128, 251},
                             {SWEETS, 192, 235},     {WARES, 192, 267},     {WARES, 592, 235},  {SIDE_STALL, 592, 267}};

static void market(const Village *v, const Site *sites, unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        Site s = sites[i];
        if (s.type == MARQUEE)
            patch(v, s.x, s.y - 35, 55, 67, PAVING);
        else if (s.type <= ROSE_TENT)
            patch(v, s.x, s.y - 17, 32, 42, PAVING);
        else
            /* Allow for the taller painted side counters and include
               their front plinths in the replacement footprint. */
            patch(v, s.x, s.y - 9, 16, 41, PAVING);
    }
    for (unsigned i = 0; i < n; i++) {
        Site s = sites[i];
        put(v, s.type, s.x, s.y, s.type == MARQUEE ? 1.55f : 1);
    }
}

void village_place(const Village *v)
{
    for (int i = 0; i < MODELS; i++) models[i].count = 0;
    switch (v->scene) {
    case BEDROOM:
    case HOUSE:
        rooms(v);
        break;
    case SOUTH:
        patch(v, 384, 190, 490, 114, GRASS);
        patch(v, 384, 274, 34, 30, PAVING);
        grove(v, 0, 272, 340, 36);
        grove(v, 430, 272, 775, 36);
        patch(v, 129, 745, 220, 53, GRASS);
        patch(v, 646, 745, 221, 53, GRASS);
        patch(v, 384, 755, 35, 41, PAVING);
        market(v, south, sizeof south / sizeof *south);
        patch(v, 384, 529, 48, 31, GRASS);
        put(v, FOUNTAIN, 384, 537, 1);
        for (int i = -1; i <= 1; i += 2) put(v, GARDEN, 384 + i * 34, 506, .72f);
        for (int s = -1; s <= 1; s += 2) {
            put(v, PARAPET, 384 + s * 58, 355, 1.14f);
            put(v, PARAPET, 384 + s * 99, 355, 1.14f);
            put(v, LAMP, 384 + s * 58, 672, 1);
            put(v, LAMP, 384 + s * 62, 527, .87f);
            put(v, GARDEN, 384 + s * 67, 494, .85f);
            put(v, GARDEN, 384 + s * 78, 689, 1.1f);
            put(v, CEDAR, 384 + s * 89, 692, .78f);
            put(v, CEDAR, 384 + s * 155, 470, .92f);
            for (int j = 0; j < 7; j++)
                put(v, j % 2 ? LINDEN : OAK, 384 + s * (363 - (j > 4 ? 34 : 0)), 386 + 48 * j, 1.14f);
        }
        grove(v, 52, 715, 323, 37);
        grove(v, 450, 717, 752, 37);
        grove(v, 56, 756, 330, 31);
        grove(v, 442, 756, 752, 31);
        break;
    case NORTH:
        patch(v, 384, -70, 500, 70, GRASS);
        patch(v, 167, 40, 198, 40, GRASS);
        patch(v, 600, 30, 176, 30, GRASS);
        patch(v, 392, 132, 32, 28, PAVING);
        patch(v, 392, 184, 48, 24, GRASS);
        put(v, BELL_ARCH, 392, 173, 1);
        for (int i = -1; i <= 1; i += 2) put(v, GARDEN, 392 + i * 32, 193, .63f);
        grove(v, 0, -12, 350, 35);
        grove(v, 435, -12, 770, 35);
        grove(v, 0, 66, 195, 31);
        grove(v, 225, 45, 343, 29);
        grove(v, 286, -54, 542, 36);
        patch(v, 392, -24, 24, 25, PAVING);
        grove(v, 450, 40, 730, 33);
        market(v, north, sizeof north / sizeof *north);
        for (int s = -1; s <= 1; s += 2) {
            put(v, PARAPET, 392 + s * 59, 266, .94f);
            put(v, PARAPET, 392 + s * 104, 266, .89f);
            put(v, LAMP, 392 + s * 69, 196, .92f);
            put(v, LAMP, 392 + s * 60, 289, .93f);
            put(v, GARDEN, 392 + s * 58, 256, .80f);
            put(v, GARDEN, 392 + s * 53, 154, .74f);
            put(v, CEDAR, 392 + s * 54, 163, .67f);
            for (int j = 0; j < 6; j++) put(v, j % 2 ? OAK : LINDEN, 384 + s * 360, 79 + 37 * j, 1);
        }
        break;
    case EAST:
    case WEST:
        if (v->scene == WEST) {
            patch(v, 208, 48, 32, 40, PAVING);
            put(v, PAVILION, 208, 64, 1);
        } else {
            for (int i = -1; i <= 1; i += 2) {
                patch(v, 128 + i * 40, 176, 24, 32, PAVING);
                put(v, BANQUET, 128 + i * 40, 181, .96f);
            }
        }
        for (int j = 0; j < 6; j++) {
            put(v, LINDEN, 10, j * 39, 1);
            put(v, OAK, 247, j * 39, 1);
        }
        put(v, LAMP, 56, 159, .82f);
        put(v, LAMP, 200, 159, .82f);
        break;
    case TENT:
        for (int i = -1; i <= 1; i += 2) {
            put(v, PIER, 128 + i * 58, 74, 1);
            put(v, PIER, 128 + i * 76, 154, .84f);
        }
        break;
    case TELEPOD:
        patch(v, 128, -80, 420, 80, GRASS);
        patch(v, 128, 16, 195, 16, GRASS);
        grove(v, -70, 6, 389, 35);
        grove(v, 42, 27, 222, 38);
        for (int j = 0; j < 5; j++) {
            put(v, OAK, 8, 43 + j * 35, .88f);
            put(v, LINDEN, 247, 43 + j * 35, .88f);
        }
        put(v, LAMP, 49, 177, .79f);
        put(v, LAMP, 207, 177, .79f);
        break;
    }
}

void village_draw(nshvc_draw_list list, const nshvc_view *view, nshvc_material material)
{
    material.shader = shader;
    for (int i = 0; i < MODELS; i++) {
        const ModelData *m = models + i;
        if (m->count) nshvc_draw_mesh(list, m->mesh, view, m->placed, m->count, &material);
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
