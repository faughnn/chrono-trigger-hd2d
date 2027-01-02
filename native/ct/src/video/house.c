/*
 * Crono's house. Both rooms use local field coordinates, with the floor at
 * z=0. Geometry, the shadow cast through the window and the top-down height
 * map are built once. The field still supplies all the pigments each frame.
 */
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "video/house.h"
#include "video/village_art.h"

enum { PER_ROW = 32, RECORD = 6, MAX_FACES = 6144, MAP = 256 };
typedef struct Vec {
    float x, y, z;
} Vec;
typedef struct Room {
    uint32_t face[MAX_FACES][RECORD];
    uint32_t light[MAP][MAP];
    unsigned count;
} Room;
static Room attic, kitchen;
static Room *room;
static nshvc_mesh_vertex *vertices;
static unsigned limit;
static const HouseWindow *window;
static float ceiling;

const HouseWindow *house_window(int place)
{
    static const HouseWindow bedroom = {136, 73, 17, 48, 49};
    static const HouseWindow downstairs = {104, 52, 22, 16, 42};
    return place == BEDROOM ? &bedroom : &downstairs;
}

static const float pi = 3.14159265f;

static Vec pt(float x, float y, float z)
{
    return (Vec){x, y, z};
}
static Vec sub(Vec a, Vec b)
{
    return pt(a.x - b.x, a.y - b.y, a.z - b.z);
}
static float length(Vec v)
{
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}
static Vec cross(Vec a, Vec b)
{
    return pt(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static float clamp(float x, float lo, float hi)
{
    return fminf(hi, fmaxf(lo, x));
}
static uint32_t byte(float x)
{
    return (uint32_t)(clamp(x, 0, 255) + .5f);
}
static uint32_t rgba(float r, float g, float b, float a)
{
    return (byte(a) << 24) | (byte(r) << 16) | (byte(g) << 8) | byte(b);
}

/* Rasterise into two orthographic views. Red is the first obstruction
   seen from the window. Green is the height of furniture above the floor.
   Ignore the glass and the rear wall behind the casement. */
static Vec light_view(Vec p)
{
    float y = p.y - window->y;
    return pt(128 + 2 * (p.x - window->x + .36f * y), 32 + 2 * (p.z + .51f * y), p.y);
}

static void cast(Vec a, Vec b, Vec c, bool sun)
{
    if (sun) {
        a = light_view(a);
        b = light_view(b);
        c = light_view(c);
    }
    Vec ab = sub(b, a), ac = sub(c, a);
    float det = ab.x * ac.y - ab.y * ac.x;
    if (fabsf(det) < .001f) return;
    int x0 = fmaxf(0, fminf(a.x, fminf(b.x, c.x))), x1 = fminf(MAP - 1, fmaxf(a.x, fmaxf(b.x, c.x)));
    int y0 = fmaxf(0, fminf(a.y, fminf(b.y, c.y))), y1 = fminf(MAP - 1, fmaxf(a.y, fmaxf(b.y, c.y)));
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float dx = x + .5f - a.x, dy = y + .5f - a.y;
            float u = (dx * ac.y - dy * ac.x) / det, v = (dy * ab.x - dx * ab.y) / det;
            if (u < 0 || v < 0 || u + v > 1) continue;
            float d = a.z + u * ab.z + v * ac.z;
            uint32_t *p = &room->light[y][x];
            if (sun) {
                if (d > window->y + .5f && d < ((*p >> 16) & 255)) *p = (*p & 0xff00ffffu) | (byte(d) << 16);
            } else if (d > 2 && d > ((*p >> 8) & 255)) {
                *p = (*p & 0xffff00ffu) | (byte(d) << 8);
            }
        }
}

/* Each quad has its own UV cell. The six texels in its record contain
   the four positions and the two sets of texture coordinates. This lets
   the shader light a sloped roof, curtain or blanket in world space. */
static void panel(int k, Vec a, Vec b, Vec c, Vec d, float u, float v, float r, float s)
{
    unsigned n = room->count;
    if (n >= limit) return;
    room->count++;
    Vec p[] = {a, b, c, d};

    Vec normal = cross(sub(b, a), sub(c, a));
    float size = length(normal);
    if (size < .001f) {
        normal = cross(sub(d, c), sub(d, b));
        size = length(normal);
    }
    float side = (normal.y * .8f + normal.z * .6f < 0 ? -1 : 1) / fmaxf(size, .001f);
    float nx = normal.x * side, ny = normal.y * side, nz = normal.z * side;
    float ambient = clamp(.65f + .27f * nz + .12f * nx, .24f, 1);
    float sun = clamp((.36f * nx - ny + .51f * nz) * .85f, 0, 1);
    uint32_t *data = room->face[n];
    float attr[] = {ambient * 255, sun * 255, 0, 0};
    for (int i = 0; i < 4; i++) data[i] = rgba(p[i].x, p[i].y, p[i].z + 32, attr[i]);
    data[4] = rgba(u, r, v, s);
    data[5] = rgba(128 + 127 * nx, 128 + 127 * ny, 128 + 127 * nz, 255);
    const int order[] = {0, 1, 2, 2, 1, 3};
    for (int i = 0; i < 6; i++) {
        int j = order[i];
        vertices[n * 6 + i] =
            (nshvc_mesh_vertex){p[j].x, p[j].y, p[j].z, 128 * k + 1 + 64 * (j & 1), 128 * n + 1 + 64 * (j >> 1), 0};
    }
    if (k == WINDOW || k == BARK) return;
    cast(a, b, c, true);
    cast(c, b, d, true);
    cast(a, b, c, false);
    cast(c, b, d, false);
}

static void plane(int k, Vec a, Vec b, Vec c, Vec d)
{
    float w = 64, h = 64;
    if (!village_fitted(k)) {
        w = fmaxf(1, length(sub(b, a)));
        h = fmaxf(1, length(sub(c, a)));
    }
    panel(k, a, b, c, d, 0, 0, w, h);
}

static void inset(int k, float x, float y, float z, float w, float h)
{
    plane(k, pt(x - w / 2, y, z + h), pt(x + w / 2, y, z + h), pt(x - w / 2, y, z), pt(x + w / 2, y, z));
}
static void top(int k, float x, float y, float z, float w, float depth)
{
    plane(k, pt(x - w / 2, y - depth / 2, z), pt(x + w / 2, y - depth / 2, z), pt(x - w / 2, y + depth / 2, z),
          pt(x + w / 2, y + depth / 2, z));
}

/* Square section beams, including the stair stringers and carved backs. */
static void rail(int k, Vec a, Vec b, float width, float depth)
{
    Vec delta = sub(b, a);
    float scale = .5f * width / fmaxf(.001f, sqrtf(delta.x * delta.x + delta.z * delta.z));
    float x = delta.z * scale, z = -delta.x * scale;
    Vec ring[2][4];
    for (int j = 0; j < 2; j++) {
        Vec p = j ? b : a;
        for (int i = 0; i < 4; i++) {
            int sign = i == 1 || i == 2 ? 1 : -1;
            ring[j][i] = pt(p.x + sign * x, p.y + (i < 2 ? -.5f : .5f) * depth, p.z + sign * z);
        }
    }
    for (int i = 0; i < 4; i++) {
        int next = (i + 1) % 4;
        plane(k, ring[0][i], ring[1][i], ring[0][next], ring[1][next]);
    }
    for (int j = 0; j < 2; j++) plane(k, ring[j][0], ring[j][1], ring[j][3], ring[j][2]);
}
static void timber(int k, float x, float y, float z, float w, float d, float h)
{
    rail(k, pt(x - w / 2, y, z + h / 2), pt(x + w / 2, y, z + h / 2), h, d);
}

/* Chamfered tops and shaped turned wood. */
static void ledge(float x, float y, float z, float w, float d)
{
    timber(WALNUT, x, y, z - 2, w - .8f, d - .8f, 1.4f);
    timber(OAK_WOOD, x, y, z - .7f, w, d, .7f);
}
static void turn(int k, float x, float y, float z, float r, float end, float h, int steps)
{
    Vec a = pt(x + r, y, z), b = pt(x + end, y, z + h);
    for (int i = 1; i <= steps; i++) {
        float angle = i * 2 * pi / steps;
        Vec c = pt(x + r * cosf(angle), y + r * sinf(angle), z);
        Vec d = pt(x + end * cosf(angle), y + end * sinf(angle), z + h);
        plane(k, a, c, b, d);
        a = c;
        b = d;
    }
}
static void vase(int k, float x, float y, float z, float r, float h)
{
    turn(k, x, y, z, .64f * r, r, h * .61f, 8);
    turn(k, x, y, z + h * .61f, r, r * .79f, h * .39f, 8);
    turn(k, x, y, z + h, r * .86f, 0, .2f, 8);
}
static void spindle(float x, float y, float z, float h)
{
    turn(WALNUT, x, y, z, 1.55f, .96f, h * .53f, 6);
    turn(OAK_WOOD, x, y, z + h * .53f, 1.62f, 1.08f, h * .28f, 6);
    turn(WALNUT, x, y, z + h * .81f, 1.08f, 1.6f, h * .19f, 6);
}

/* Each run of boards shares the field's texture origin. In particular
   the vertical grain continues around the rug and into the stairwell. */
static void floorboards(int left, int right, int back, int end)
{
    timber(WALNUT, (left + right) * .5f, (back + end) * .5f, -9, right - left, end - back, 8.8f);
    panel(BARK, pt(left, back, 0), pt(right, back, 0), pt(left, end, 0), pt(right, end, 0), left, back, right, end);
}

static void fascia(int left, int right, int y)
{
    float centre = (left + right) * .5f;
    timber(OAK_WOOD, centre, y, -2, right - left, 1, 2);
    for (int i = left + 6; i < right - 2; i += 14) timber(WALNUT, i, y, -10, 4, 3, 8);
    timber(WALNUT, centre, y, -11, right - left, 2, 2);
}

/* Cut the side wall down to the height of the skirting board. */
static void return_wall(float x, float back, float end, float height)
{
    float y = back + 24;
    plane(PLASTER, pt(x, back, height), pt(x, y, height), pt(x, back, 0), pt(x, y, 0));
    timber(WALNUT, x, back, -6, 4, 4, height + 8);
    timber(WALNUT, x, y, -6, 3, 4, height + 8);
    for (int i = 0; i < 2; i++) {
        float a = x - 2 + i * 2;
        plane(i ? OAK_WOOD : WALNUT, pt(a, back, height), pt(a + 2, back, height), pt(a, y, height),
              pt(a + 2, y, height));
    }
    timber(WALNUT, x, (back + end) / 2, -8, 3, end - back, 13);
    timber(OAK_WOOD, x, (back + end) / 2, 5, 3.4f, end - back, 1);
}

/* The face of a cupboard, drawer, picture or wall retains the whole
   original print. Only the returns have to borrow a neighbouring finish. */
static void casework(int finish, float x, float front, float z, float w, float depth, float h)
{
    timber(WALNUT, x, front - .5f * depth, z, w, depth, h);
    inset(finish, x, front + .15f, z, w, h);
}

static void back_wall(float left, float right, float y, float height)
{
    float centre = (left + right) * .5f;
    casework(PLASTER, centre, y, 0, right - left, 5, height);
    timber(WALNUT, centre, y - 2, height, right - left + 1, 7, 2);
    timber(OAK_WOOD, centre, y + 1, height, right - left, 1, .8f);
}

/* The SNES window includes the curtains and the flowers. Keep the
   opening animation continuous over the folds, including when closed. */
static void casement(void)
{
    const HouseWindow *w = window;
    float x = w->x, y = w->y, low = w->sill, r = w->width * .5f;
    float high = low + w->height;
    if (room == &attic) {
        for (int i = 0; i < 24; i++) {
            float a = x - r + 2 * i, b = a + 2;
            float u = y + (i % 2) * .85f, v = y + ((i + 1) % 2) * .85f;
            panel(WINDOW, pt(a, u, high), pt(b, v, high), pt(a, u, low), pt(b, v, low), i * 64.f / 24, 0,
                  (i + 1) * 64.f / 24, 64);
        }
    } else {
        inset(WINDOW, x, y, low, w->width, w->height);
    }
    for (int sign = -1; sign <= 1; sign += 2) timber(OAK_WOOD, x + sign * (r + 1), y, low, 2, 4, w->height);
    timber(WALNUT, x, y, high, w->width + 4, 4, 2);
    ledge(x, y + 2, low, w->width + 2, 7);
}

/* Project a single cut of the artwork over a curved front. Keep the
   centre fairly flat so the design reads from a high camera angle. */
static void rounded(int finish, float x, float y, float z, float w, float h, float depth)
{
    const float t[] = {0, .13f, .8f, 1};
    const float width[] = {.31f, .5f, .48f, .29f};
    for (int i = 0; i < 3; i++) {
        float a = z + h * t[i], b = z + h * t[i + 1];
        float f = w * width[i], g = w * width[i + 1];
        for (int j = 0; j < 8; j++) {
            float u = j * .25f - 1, v = u + .25f;
            float m = y + depth * (1 - u * u * u * u), n = y + depth * (1 - v * v * v * v);
            panel(finish, pt(x + u * g, m, b), pt(x + v * g, n, b), pt(x + u * f, m, a), pt(x + v * f, n, a), j * 8,
                  64 * (1 - t[i + 1]), (j + 1) * 8, 64 * (1 - t[i]));
        }
    }
}

/* A few leaves break up the silhouette. Use the same plant for
   the small blades as for the centre of the canopy. */
static void foliage(float x, float y, float z, bool tall)
{
    int kind = tall ? LEAVES : MOSS;
    for (int i = 0; i < (tall ? 24 : 12); i++) {
        float a = i * 2.4f, dx = cosf(a), dy = sinf(a);
        float h = z + (tall ? i * 1.24f : (i % 5));
        float r = 6.7f + .8f * sinf(i * 6.9f);
        Vec base = pt(x, y, h), tip = pt(x + r * dx, y + r * dy, h + 3 + i % 3);
        Vec l = pt(x + 4 * dx - 1.7f * dy, y + 4 * dy + 1.7f * dx, h + 5);
        Vec m = pt(x + 4 * dx + 1.7f * dy, y + 4 * dy - 1.7f * dx, h + 5);
        plane(kind, base, l, m, tip);
    }
}

static void bed(void)
{
    /* Tall turned corner posts and a swept wooden crown, with the original
       embroidered cover draped down both sides in a single piece. */
    int x = 168;
    timber(WALNUT, x, 135, 5, 35, 55, 6);
    timber(LINEN, x, 135, 11, 31, 49, 2);
    for (int j = 0; j < 2; j++) {
        float y = j ? 161 : 112, h = j ? 13 : 21;
        inset(HEADBOARD, x, y + .5f, 4, 31, h - 4);
        timber(WALNUT, x, y - 1, 4, 32, 2, h - 4);
        for (int s = -1; s <= 1; s += 2) {
            float u = x + 16 * s;
            spindle(u, y, 0, h + 4);
            vase(OAK_WOOD, u, y, h + 4, 1.75f, 2);
            rail(OAK_WOOD, pt(u, y, h), pt(x, y, h + 3), 2, 3);
        }
    }
    for (int i = 0; i < 12; i++) {
        float a = pi * i / 12, b = pi * (i + 1) / 12;
        float f = x - 17.4f * cosf(a), g = x - 17.4f * cosf(b);
        float h = 10 + 6 * sinf(a), l = 10 + 6 * sinf(b);
        panel(QUILT, pt(f, 122, h), pt(g, 122, l), pt(f, 159, h), pt(g, 159, l), 64 * i / 12.f, 0, 64 * (i + 1) / 12.f,
              64);
    }
    timber(CUSHION, x, 116, 14, 22, 10, 2);
    top(LINEN_FOLD, x, 116, 16.2f, 22, 10);
    for (int j = 0; j < 2; j++) timber(LINEN, x, 123 + j * 2, 16.03f, 29, 2.2f, 1 - j * .4f);
}

static void library(void)
{
    /* Cabinet, two shelves and the little ship on the right. */
    casework(BOOKCASE, 176, 105, 0, 32, 19, 16);
    ledge(176, 95, 17, 33, 21);
    casework(SHELVES, 176, 84, 17, 32, 9, 36);
    ledge(176, 80, 54, 33, 11);
    for (int i = 0; i < 2; i++) ledge(176, 82, 19 + 14 * i, 32, 7);
    casework(TYPEWRITER, 168, 98, 17, 14, 8, 11);
    rounded(SHIP, 183, 96, 17, 13, 16, 2);
    /* A low row of drawers below the windowsill and the wastebasket. */
    casework(SILL, 136, 91, 0, 48, 18, 15);
    ledge(136, 82, 16, 48, 18);
    vase(LEATHER, 120, 103, 0, 6, 9);
    rounded(BASKET, 120, 106, 0, 13, 13, 3);
}

static void writing_desk(void)
{
    inset(WALL_PANELS, 88, 75.5f, 18, 48, 38);
    casework(FRAMED, 88, 78, 39, 12, 2, 14);
    rounded(ROUND_FRAME, 103.5f, 77, 42, 11, 13, 1);
    casework(CABINET, 72, 111, 0, 16, 23, 16);
    for (int side = -1; side <= 1; side += 2) spindle(110, 98 + 11 * side, 0, 17);
    ledge(88, 98, 17, 48, 27);
    top(DESK, 96, 98, 17.1f, 32, 26);
    casework(TRUNK, 72, 104, 17, 15, 11, 11);
    /* Spine and two tilted leaves of an open book. */
    for (int j = 0; j < 2; j++) {
        float x = 81 + 6.5f * j;
        panel(OPEN_BOOK, pt(x, 95, 19 - j), pt(x + 6.5f, 95, 18 + j), pt(x, 108, 19 - j), pt(x + 6.5f, 108, 18 + j),
              j * 32, 0, (j + 1) * 32, 64);
    }
    vase(BRASS, 103, 91, 17, 4, 3);
    rounded(DESK_LAMP, 103, 92, 18, 9, 14, 2);
    for (int s = -1; s <= 1; s += 2) {
        spindle(96 + 5 * s, 117, 0, 8);
        spindle(96 + 5 * s, 127, 0, 8);
    }
    ledge(96, 122, 8, 13, 12);
    casework(DESK_CHAIR, 96, 127, 5, 12, 2, 16);
}

static void loft(void)
{
    /* The notch at the foot of the bed and the narrow passage to the
       left of the stairs are both part of the original walkable outline. */
    floorboards(48, 192, 74, 144);
    floorboards(144, 192, 144, 160);
    floorboards(48, 128, 144, 176);
    floorboards(48, 80, 176, 208);
    fascia(48, 80, 208);
    fascia(128, 144, 144);
    fascia(144, 192, 160);
    back_wall(48, 112, 75, ceiling);
    back_wall(112, 160, 71, ceiling);
    back_wall(160, 192, 75, ceiling);
    return_wall(48, 75, 208, ceiling);
    return_wall(192, 75, 160, ceiling);
    casement();
    writing_desk();
    library();
    bed();
    for (int i = 0; i < 7; i++) {
        float z = -i * 2.5f;
        timber(WALNUT, 104, 178 + i * 4, z - 3, 48, 4, 3);
        top(STAIR_TREAD, 104, 178 + i * 4, z + .2f, 48, 4);
    }
    for (int i = 1; i < 6; i++) spindle(82 + 7 * i, 174, 0, 15);
    timber(OAK_WOOD, 104, 174, 15, 46, 4, 3);
    for (int i = 0; i < 2; i++) {
        int x = i ? 125 : 83;
        timber(WALNUT, x, 174, 0, 6, 6, 19);
        ledge(x, 174, 20, 7, 7);
    }
    timber(WALNUT, 104, 208, -20, 48, 3, 20);
    ledge(104, 208, 1, 48, 4);
}

static void scullery(void)
{
    /* A continuous run of five 16-dot bays. The front edges line up
       with the blocked map cells at y=80. Preserve the sink, taps,
       bottle and burners on the worktop above their matching fronts. */
    casework(FRIDGE, 56, 79, 0, 16, 22, 32);
    top(FRIDGE_TOP, 56, 68, 32.2f, 16, 22);
    casework(CUPBOARD, 56, 58, 33, 16, 9, 23);
    casework(CABINET, 80, 79, 0, 32, 22, 18);
    casework(OVEN, 104, 79, 0, 16, 22, 18);
    casework(DRAWERS, 120, 79, 0, 16, 22, 18);
    ledge(96, 68, 19, 64, 23);
    /* The tap is part of the continuous print. Lift its pixels off the
       counter without repeating the metal rim on the front edge. */
    for (int i = 0; i < 3; i++) {
        const float y[] = {56.5f, 58, 65, 79.5f};
        const float z[] = {19.3f, 23, 19.3f, 19.3f};
        const int v[] = {0, 8, 24, 64};
        panel(DRAINBOARD, pt(64, y[i], z[i]), pt(96, y[i], z[i]), pt(64, y[i + 1], z[i + 1]),
              pt(96, y[i + 1], z[i + 1]), 0, v[i], 64, v[i + 1]);
    }
    top(BURNERS, 104, 68, 19.2f, 16, 23);
    casework(TRUNK, 120, 74, 19, 14, 11, 12);
    casework(CHIMNEY, 72, 56, 20, 16, 8, 44);
    casework(CROCKERY, 88, 55, 20, 16, 7, 44);
    inset(WALL_PANELS, 120, 49, 20, 16, 44);
    for (int i = 0; i < 2; i++) ledge(88, 55, 22 + 15 * i, 16, 5);
    ledge(72, 56, 32, 17, 7);
    /* Tall houseplant at the far left and the apples on the floor. */
    vase(MARBLE, 40, 71, 0, 6, 9);
    rounded(PLANTER, 40, 74, 0, 11, 10, 3);
    rounded(PLANT, 40, 71, 8, 14, 39, 3);
    foliage(40, 73, 11, true);
    vase(LEATHER, 120, 88, 0, 6, 7);
    top(FRUIT, 120, 88, 8, 11, 10);
    rounded(FRUIT, 120, 91, 0, 14, 14, 2);
}

static void dining(void)
{
    top(CARPET, 80, 144, .45f, 64, 64);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) spindle(80 + 12 * i, 143 + 23 * j, 0, 14);
    timber(WALNUT, 80, 143, 11, 27, 49, 4);
    /* A rounded table with the checked carpet visible at every corner. */
    for (int i = 0; i < 5; i++) {
        float w = 32 - 2 * abs(i - 2);
        timber(OAK_WOOD, 80, 143, 14 + .35f * i, w, 52 + i * .6f, .37f);
    }
    top(TABLE_TOP, 80, 143, 15.9f, 30, 54);
    vase(LEATHER, 88, 141, 16, 5, 6);
    rounded(TABLE_PLANT, 88, 142, 16, 14, 15, 2);
    foliage(88, 143, 23, false);
    /* The red chair faces the table. The other chair backs onto the
       left wall, outside the carpet. */
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) {
            spindle(72 + 6 * i, 104 + 6 * j, 0, 8);
            spindle(40 + 6 * i, 138 + 6 * j, 0, 8);
        }
    ledge(72, 104, 8, 14, 13);
    top(SEAT_PAD, 72, 104, 8.2f, 13, 12);
    casework(RED_CHAIR, 72, 99, 8, 14, 2, 19);
    ledge(40, 138, 8, 14, 13);
    top(SEAT_PAD, 40, 138, 8.2f, 13, 12);
    timber(WALNUT, 34, 138, 8, 2, 13, 19);
    top(RED_CHAIR, 35, 138, 27.1f, 4, 14);
    plane(RED_CHAIR, pt(35.2f, 131, 27), pt(35.2f, 145, 27), pt(35.2f, 131, 8), pt(35.2f, 145, 8));
}

static void staircase(void)
{
    /* The top of the flight is detached from the kitchen. Keep the
       recess at x=128..144 open, even behind the clock wall. */
    back_wall(144, 224, 77, ceiling);
    inset(LANDING_WALL, 168, 77.3f, 0, 48, 58);
    inset(LANDING, 208, 77.3f, 0, 32, 58);
    casework(PORTRAIT, 184.5f, 79, 38, 11, 1.5f, 16);
    timber(WALNUT, 200, 78, 8, 3, 2, 26);
    ledge(200, 80, 32, 7, 7);
    vase(BRASS, 200, 80, 32, 3, 2);
    turn(LANTERN, 200, 80, 34, 1.8f, 0, 6, 8);
    for (int i = 0; i < 8; i++) {
        float x = 147 + i * 6, h = 40 - 5 * i;
        timber(WALNUT, x, 92, 0, 6, 29, h);
        top(STAIR_TREAD, x, 92, h + .1f, 6, 29);
        timber(OAK_WOOD, x + 2.7f, 92, h - 1, .9f, 29, 1.2f);
        spindle(x, 105, h, 11);
    }
    rail(OAK_WOOD, pt(146, 105, 52), pt(189, 105, 16), 3, 3.5f);
    for (int i = 0; i < 2; i++) {
        float x = i ? 189 : 146, h = i ? 20 : 56;
        timber(WALNUT, x, 105, 0, 5, 5, h);
        ledge(x, 105, h, 6, 6);
    }
}

static void parlour(void)
{
    /* The clock wall is a separate projection in front of the steps. */
    casework(WALL_PICTURES, 152, 134, 4, 48, 5, 42);
    ledge(152, 131, 47, 48, 6);
    casework(CLOCK, 151.5f, 136, 27, 15, 1.7f, 19);
    rounded(ROUND_FRAME, 167, 135, 30, 10, 15, 1);
    casework(FRAMED, 167, 136, 13, 10, 1.7f, 12);
    /* Sweep the carved back along the three lobes of the original
       upholstery. Its crest sits just below the portraits. */
    static const float heights[] = {17, 22, 25, 25, 27, 31, 27, 25, 25, 22, 17};
    timber(WALNUT, 152, 148, 3, 40, 17, 5);
    for (int i = 0; i < 10; i++) {
        float u = 6.4f * i, x = 135 + 3.4f * i;
        float a = heights[i], b = heights[i + 1];
        panel(SOFA, pt(x, 140, a), pt(x + 3.4f, 140, b), pt(x, 140, 9), pt(x + 3.4f, 140, 9), u,
              (31 - (a + b) * .5f) * 3, u + 6.4f, 64);
        rail(OAK_WOOD, pt(x, 139.5f, a), pt(x + 3.4f, 139.5f, b), 1.6f, 2);
    }
    top(SOFA_PAD, 152, 148, 9, 34, 16);
    inset(SOFA_PAD, 152, 156.65f, 4, 33, 5);
    for (int i = -1; i <= 1; i += 2) {
        float x = 152 + i * 20;
        timber(LEATHER, x, 148, 3, 6, 16, 12);
        top(SOFA_ARM, x, 148, 15.15f, 6, 16);
        inset(SOFA_ARM, x, 156.2f, 4, 6, 11);
        spindle(x, 155, 0, 5);
    }
}

static void downstairs(void)
{
    floorboards(32, 128, 48, 112);
    floorboards(176, 224, 77, 112);
    floorboards(32, 224, 112, 184);
    floorboards(48, 208, 184, 192);
    floorboards(160, 192, 192, 196);
    fascia(32, 48, 184);
    fascia(48, 160, 192);
    fascia(160, 192, 196);
    fascia(192, 208, 192);
    fascia(208, 224, 184);
    top(THRESHOLD, 176, 188, .4f, 32, 16);
    back_wall(32, 64, 48, ceiling);
    back_wall(64, 128, 48, ceiling);
    return_wall(32, 48, 184, ceiling);
    return_wall(224, 77, 184, ceiling);
    casement();
    scullery();
    dining();
    staircase();
    parlour();
}

unsigned house_build(int place, int height, nshvc_mesh_vertex *out, unsigned capacity)
{
    room = place == BEDROOM ? &attic : &kitchen;
    room->count = 0;
    limit = capacity / 6 < MAX_FACES ? capacity / 6 : MAX_FACES;
    vertices = out;
    window = house_window(place);
    ceiling = fmaxf(window->sill+window->height,height);
    for (int y = 0; y < MAP; y++)
        for (int x = 0; x < MAP; x++) room->light[y][x] = 0xffff0000u;
    if (place == BEDROOM)
        loft();
    else
        downstairs();
    vertices = NULL;
    if (room->count >= limit) return 0;
    /* Soft contact around the feet of furniture, separate from the
       silhouettes of the moving characters written by the field. */
    for (int y = 5; y < MAP - 5; y++)
        for (int x = 5; x < MAP - 5; x++) {
            unsigned sum = 0;
            for (int j = -5; j <= 5; j++)
                for (int i = -5; i <= 5; i++)
                    if (room->light[y + j][x + i] & 0xff00u) sum += (6 - abs(i)) * (6 - abs(j));
            room->light[y][x] |= sum * 255 / 1296;
        }
    return room->count * 6;
}

/* The field needs no ground triangles indoors. Use the sides of the
   sheet for face data and light, leaving its middle clear for actors. */
void house_prepare(const Village *v)
{
    const Room *data = v->scene == BEDROOM ? &attic : &kitchen;
    assert(v->stride >= 928 && v->height >= MAP);
    memset(v->dots, 0, sizeof *v->dots * v->stride * v->height);
    for (unsigned n = 0; n < data->count; n += PER_ROW)
        memcpy(v->dots + (n / PER_ROW) * v->stride, data->face[n], PER_ROW * sizeof data->face[0]);
    for (int y = 0; y < MAP; y++) memcpy(v->dots + y * v->stride + 672, data->light[y], sizeof data->light[0]);
}
