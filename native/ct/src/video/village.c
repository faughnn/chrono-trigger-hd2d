/*
 * Models for the two rooms and the fair. Dimensions are field dots. All
 * the geometry is built once, then shared by the visible instances. The
 * original field still owns the walk grid, entrances, actors and events.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "video/village.h"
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
    int ceiling;
    unsigned count;
    nshvc_instance placed[64];
    int cloth[64];
} ModelData;
static ModelData models[MODELS];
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

static void legs(float x, float y, float w, float d, float h)
{
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) block(WALNUT, x + i * (w * .5f - 2), y + j * (d * .5f - 2), 0, 3, 3, h);
    block(OAK_WOOD, x, y, h - 3, w, d, 3);
    block(WALNUT, x, y, h - 4, w - 2, d - 2, 1);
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

typedef struct Site {
    int type, x, y;
} Site;
static const Site south[] = {{PAVILION,304,482}, {PAVILION,512,482}, {ROSE_TENT,240,579}, {MARQUEE,696,449}};
static const Site north[] = {{ROSE_TENT,320,131}, {ROSE_TENT,592,147}};

/* The normal valance repeats the top two tiles one course lower.
   Side-facing stalls can share the fold between two lengths of cloth.
   Validate both columns so a script or a neighbouring tile cannot leave
   half a 3D canopy floating over its painted counterpart. */
static int awning(unsigned a, unsigned b, unsigned c, unsigned d)
{
    if ((a == 14 || a == 46) && (b == 15 || b == 47) && c == a+16 && d == b+16)
        return b == 15 ? SWEETS : WARES;
    if (b != a+1 || d != c+1) return -1;
    if (a == 10 && c == 26) return SIDE_STALL;
    if (a == 76 && c == 92) return WARES;
    if ((a == 74 || a == 122) && c == 90) return WARES;
    if (a == 124 && c == 92) return SIDE_STALL;
    return -1;
}

static void market(const Village *v, const Site *sites, unsigned n)
{
    Site stalls[64];
    int fabric[64];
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
                unsigned a = v->tile(i,j);
                if (!a) continue;
                int type = awning(a,v->tile(i+1,j),v->tile(i,j+1),v->tile(i+1,j+1));
                if (type < 0 || count == sizeof stalls / sizeof *stalls) continue;
                int x = (i+1)*16, y = j*16;
                /* Four courses including the counter. The mesh's front
                   edge lies 13 dots beyond its origin. Allow for a third
                   course of fabric before the goods on a long stall. */
                unsigned next = v->tile(i,j+2);
                bool long_side = next == 42 || next == 106 || next == 108;
                int height = long_side ? 80 : 64;
                fabric[count] = v->cloth ? v->cloth(x-16,y,count) : -1;
                patch(v,x,y+height/2,16,height/2,PAVING);
                stalls[count++] = (Site){type,x,y+height-13};
                i++;
            }
        }
    }
    for (unsigned i = 0; i < n; i++) {
        Site s = sites[i];
        put(v, s.type, s.x, s.y, s.type == MARQUEE ? 1.55f : 1);
    }
    for (unsigned i = 0; i < count; i++) {
        Site s = stalls[i];
        ModelData *m = models+s.type;
        unsigned before = m->count;
        put(v,s.type,s.x,s.y,1);
        if (m->count > before) m->cloth[before] = fabric[i];
    }
}

void village_place(const Village *v)
{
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
    for (int i = 0; i < MODELS; i++) {
        const ModelData *m = models + i;
        material.shader = (i == UPSTAIRS || i == KITCHEN) ? interior : shader;
        if (i >= SWEETS && i <= SIDE_STALL) {
            /* The shared stall mesh has no animated material. Its time
               slot can hold the address of this instance's live print. */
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
