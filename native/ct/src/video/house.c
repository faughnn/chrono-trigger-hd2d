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
static float window_x, window_y;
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
    float y = p.y - window_y;
    return pt(128 + 2 * (p.x - window_x + .46f * y), 32 + 2 * (p.z + .64f * y), p.y);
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
                if (d > window_y + .5f && d < ((*p >> 16) & 255)) *p = (*p & 0xff00ffffu) | (byte(d) << 16);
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
    float sun = clamp((.46f * nx - ny + .64f * nz) * .79f, 0, 1);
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

/* Square section beams, including the pitched rafters and stair stringers. */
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
static void candle(float x, float y, float z, float h)
{
    vase(BRASS, x, y, z, 1.92f, 1.4f);
    turn(LINEN, x, y, z + 1, .89f, .85f, h, 7);
    turn(LANTERN, x, y, z + h + 1, 1, 0, 3.8f, 6);
}

static void herb(float x, float y, float z, float r)
{
    vase(TEAL, x, y, z, r * .68f, r * 1.14f);
    for (int i = 0; i < 11; i++) {
        float angle = i * 2.4f, dx = cosf(angle), dy = sinf(angle);
        float h = z + r * (2.15f + .32f * (i % 4)), w = r * (.71f + .24f * (i % 3));
        Vec a = pt(x, y, z + r), b = pt(x + dx * w, y + dy * w, h - .5f * r);
        Vec c = pt(x + dx * w * .66f - dy * r * .29f, y + dy * w * .66f + dx * r * .29f, h);
        Vec d = pt(x + dx * w * .66f + dy * r * .29f, y + dy * w * .66f - dx * r * .29f, h);
        plane(i % 3 ? MOSS : TEAL, a, c, d, b);
    }
}

/* Broad planks, staggered joints, deep fascia and the cut ends of joists.
   Leave a stairwell open in the front of the upper floor. */
static void boards(int left, int right, int back, int end)
{
    timber(WALNUT, (left + right) * .5f, (back + end) * .5f, -10, right - left, end - back, 9.5f);
    int line = 0;
    for (int y = back; y < end; y += 8, line++) {
        int h = end - y < 8 ? end - y : 8;
        int x = left;
        while (x < right) {
            int stop = x + ((x == left) ? 22 + line * 23 % 42 : 62 + line % 3 * 9);
            if (stop > right - 13) stop = right;
            float w = stop - x - .35f;
            float offset = (x * 17 + line * 27) % 31;
            panel(BARK, pt(x, y, 0), pt(x + w, y, 0), pt(x, y + h - .4f, 0), pt(x + w, y + h - .4f, 0), offset, 0,
                  offset + w, h);
            x = stop;
        }
    }
    timber(OAK_WOOD, (left + right) * .5f, end, -3, right - left, 1.8f, 3.3f);
    for (int i = left + 5; i < right - 2; i += 14) timber(WALNUT, i, end, -13, 4, 5, 10);
    timber(WALNUT, (left + right) * .5f, end, -13, right - left + 1, 3, 2);
}

/* Tapered corner returns reveal the room from the front while the ends
   of the roof and the lower sill still have a silhouette from the side. */
static void return_wall(float x, int direction, float y, float end)
{
    for (int i = 0; i < 4; i++) {
        float a = y + (end - y) * i / 4, b = y + (end - y) * (i + 1) / 4;
        float h = 49 - 10 * i, n = h - 10;
        plane(PLASTER, pt(x, a, h), pt(x, b, n), pt(x, a, -8), pt(x, b, -8));
        timber(WALNUT, x, a, -8, 5, 5, h + 11);
        timber(OAK_WOOD, x + direction * 2.7f, a, 1, 1, 4, h - 1);
        for (int j = 0; j < 2; j++) {
            float u = x + (j ? 4 : -4);
            plane(j ? WALNUT : OAK_WOOD, pt(x, a, h + 2), pt(u, a, h + 2), pt(x, b, n + 2), pt(u, b, n + 2));
            plane(WALNUT, pt(u, a, h + 2), pt(u, b, n + 2), pt(u, a, -10), pt(u, b, -10));
        }
    }
    timber(WALNUT, x, end, -10, 8, 7, 23);
    ledge(x, end, 14, 9, 8);
    vase(BRASS, x, end, 14, 2, 2);
    timber(WALNUT, x + direction, (end + y) / 2, 1, 3, end - y, 6);
}

/* Gables of different heights over the window alcove and chimney bay. */
static void gable(float left, float peak, float right, float y, float eave, float high)
{
    for (int s = -1; s <= 1; s += 2) {
        float x = s < 0 ? left : right;
        plane(PLASTER, pt(x, y, eave), pt(peak, y, high), pt(x, y, 0), pt(peak, y, 0));
        rail(WALNUT, pt(x - s * 2, y + 2, eave + 1), pt(peak, y + 2, high + 1), 6, 9);
        rail(OAK_WOOD, pt(x - s * 2, y + 7, eave - 1), pt(peak, y + 7, high - 1), 1.25f, 1);
        timber(WALNUT, x, y, 0, 5, 8, eave + 2);
        timber(OAK_WOOD, x, y + 4, 0, 2, 1, eave);
        rail(WALNUT, pt(x, y + 3, eave - 21), pt(x - s * 20, y + 3, eave), 3.7f, 4);
        for (int i = 1; i <= 3; i++) {
            float a = i * .23f;
            timber(WALNUT, x + (peak - x) * a, y + 1, eave, 2, 4, (high - eave) * a);
        }
    }
    timber(WALNUT, (left + right) * .5f, y + 2, eave - 2, right - left + 2, 6, 4);
    timber(WALNUT, (left + right) * .5f, y + 1, 0, right - left, 4, 11);
    timber(OAK_WOOD, (left + right) * .5f, y + 3, 10, right - left, 2, 2);
    timber(WALNUT, peak, y + 1, eave, 4, 5, high - eave + 3);
}

static void casement(void)
{
    float x = window_x, y = window_y;
    float low = room == &attic ? 16 : 21;
    /* A recessed, round-topped light, with continuous cartridge UVs
       across the fan and panes. The sill stands proud of the curtain. */
    inset(WINDOW, x, y, low, 38, 32);
    for (int i = 0; i < 14; i++) {
        float a = pi * i / 14, b = pi * (i + 1) / 14;
        Vec o = pt(x, y, low + 32);
        Vec p = pt(x + 19 * cosf(a), y, low + 32 + 12 * sinf(a));
        Vec q = pt(x + 19 * cosf(b), y, low + 32 + 12 * sinf(b));
        panel(WINDOW, p, q, o, o, 32 + 31 * cosf(a), 2, 32 + 31 * cosf(b), 10);
        rail(OAK_WOOD, p, q, 2.4f, 3.2f);
        if (i % 3 == 1) rail(BRASS, o, p, .82f, 1.5f);
    }
    for (int i = -2; i <= 2; i++)
        timber(i % 2 == 0 ? WALNUT : OAK_WOOD, x + 9.4f * i, y + 1, low, i % 2 == 0 ? 1.5f : .82f, 1.8f, 32);
    for (int i = 0; i < 3; i++)
        timber(i == 2 ? WALNUT : OAK_WOOD, x, y + 1, low + 11 + i * 10.4f, 39, 2, i == 2 ? 2 : 1);
    ledge(x, y + 3, low, 52, 10);
    for (int side = -1; side <= 1; side += 2) {
        /* Pleats gather at a brass tie and flare over the sill. */
        for (int j = 0; j < 9; j++) {
            float a = j / 9.f, b = (j + 1) / 9.f;
            Vec p[2][3];
            for (int i = 0; i < 2; i++) {
                float f = i ? b : a, fold = 1.4f * ((j + i) % 2);
                p[i][0] = pt(x + side * (14 + 12 * f), y + 3 + fold, low + 39);
                p[i][1] = pt(x + side * (19 + 5 * f), y + 4 + fold, low + 11);
                p[i][2] = pt(x + side * (16 + 10 * f), y + 4 + fold, low + .4f + fold);
            }
            for (int i = 0; i < 2; i++) plane(DRAPES, p[0][i], p[1][i], p[0][i + 1], p[1][i + 1]);
        }
        timber(BRASS, x + 21.5f * side, y + 5, low + 10, 7, 3, 1.6f);
        vase(BRASS, x + side * 25, y + 4, low + 38, 2, 3);
    }
    timber(WALNUT, x, y + 3, low + 39, 50, 2, 1.8f);
    herb(x + 13, y + 6, low, 3.6f);
}

static void picture_frame(int image, float x, float y, float z, float w, float h)
{
    timber(WALNUT, x, y, z, w + 3, 2, h + 3);
    inset(BRASS, x, y + 1.1f, z + 1, w + 1, h + 1);
    inset(image, x, y + 1.3f, z + 1.5f, w, h);
}

static void seat(float x, float y, int facing)
{
    for (int a = -1; a <= 1; a += 2)
        for (int b = -1; b <= 1; b += 2) {
            float h = b == 1 ? 21 : 8;
            timber(WALNUT, x + 5 * (facing ? b : a), y + 5 * (facing ? a : b), 0, 1.7f, 1.7f, h);
        }
    ledge(x, y, 8, 13, 12);
    timber(WINE, x, y, 8, 11, 10, 1.6f);
    for (int i = 0; i < 2; i++)
        timber(OAK_WOOD, x + (facing ? 5 : 0), y + (facing ? 0 : 5), 13 + i * 5, facing ? 2 : 12, facing ? 12 : 2,
               2.8f);
}

static void bed(void)
{
    /* Tall turned corner posts and a swept wooden crown, with the original
       embroidered cover draped down both sides in a single piece. */
    int x = 168;
    timber(WALNUT, x, 135, 5, 35, 55, 6);
    timber(LINEN, x, 135, 11, 33, 51, 3);
    for (int j = 0; j < 2; j++) {
        float y = j ? 161 : 108, h = j ? 14 : 24;
        inset(HEADBOARD, x, y + .5f, 4, 31, h - 4);
        timber(WALNUT, x, y - 1, 4, 32, 2, h - 4);
        for (int s = -1; s <= 1; s += 2) {
            float u = x + 16 * s;
            spindle(u, y, 0, h + 4);
            vase(BRASS, u, y, h + 4, 2.2f, 3);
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
    for (int j = 0; j < 2; j++) timber(LINEN, x, 123 + j * 2, 15.9f, 29, 2.2f, 1 - j * .4f);
}

static void library(void)
{
    timber(WALNUT, 177, 80, 0, 32, 8, 47);
    for (int i = 0; i < 3; i++) {
        inset(SHELVES, 177, 84.5f, 5 + 13 * i, 28, 12);
        ledge(177, 83, 5 + 13 * i, 32, 9);
    }
    for (int i = -1; i <= 1; i += 2) timber(OAK_WOOD, 177 + i * 15, 84, 0, 1.8f, 4, 46);
    ledge(177, 81, 47, 35, 11);
    vase(TEAL, 184, 81, 47, 3, 6);
    candle(169, 81, 47, 4);
    timber(WALNUT, 79, 91, 0, 19, 16, 16);
    for (int j = 0; j < 3; j++) {
        inset(CABINET, 79, 99.3f, 1 + 5 * j, 18, 4.7f);
        vase(BRASS, 79, 100, 2 + 5 * j, 1.1f, 1);
    }
    for (int j = -1; j <= 1; j += 2) spindle(102, 90 + j * 7, 0, 16);
    ledge(88, 91, 17, 45, 19);
    /* Spine and two tilted leaves of an open book. */
    for (int j = 0; j < 2; j++) {
        float x = 79 + 8 * j;
        panel(OPEN_BOOK, pt(x, 87, 18.7f - j), pt(x + 8, 87, 17.7f + j), pt(x, 97, 18.7f - j), pt(x + 8, 97, 17.7f + j),
              j * 32, 0, (j + 1) * 32, 64);
    }
    candle(101, 89, 17, 7);
    candle(98, 92, 17, 3.6f);
    for (int i = 0; i < 3; i++) timber(i == 1 ? WINE : INDIGO, 73 + i % 2, 91, 17 + i * 2, 9, 9, 1.95f);
    seat(88, 112, 0);
    picture_frame(FRAMED, 84, 74, 30, 13, 16);
    picture_frame(FRAMED, 68, 74, 27, 9, 10);
    /* Travel chest beneath the window. */
    timber(LEATHER, 132, 90, 0, 23, 11, 9);
    ledge(132, 90, 11, 25, 12);
    for (int i = -1; i <= 1; i += 2) timber(BRASS, 132 + 8 * i, 96, 0, 1.4f, 1.2f, 10);
    timber(BRASS, 132, 96, 5, 3, 1, 3);
}

/* A small oil lamp, suspended from a projecting bracket near the eaves. */
static void hanging(float x, float y, float end, float z)
{
    rail(WALNUT, pt(x, y, z + 22), pt(end, y, z + 22), 2.6f, 3);
    rail(OAK_WOOD, pt(x, y, z + 12), pt(end, y, z + 22), 1.6f, 1.8f);
    timber(IRON, end, y, z + 11, .85f, .85f, 11);
    turn(BRASS, end, y, z, 2.1f, 4.2f, 2, 8);
    turn(LANTERN, end, y, z + 2, 3.2f, 3.6f, 6, 8);
    for (int i = -1; i <= 1; i++) timber(IRON, end + 3.1f * i, y + 2.6f, z + 1, .65f, .7f, 8);
    turn(IRON, end, y, z + 8, 5.1f, 1, 3, 8);
    vase(BRASS, end, y, z + 11, 1.5f, 1.5f);
}

static void loft(void)
{
    boards(42, 199, 70, 168);
    boards(42, 88, 168, 210);
    gable(42, 135, 199, 69, 46, 74);
    return_wall(42, 1, 70, 210);
    return_wall(199, -1, 70, 168);
    casement();
    library();
    bed();
    /* Descending stairs and a dogleg balustrade around the opening. */
    for (int i = 0; i < 8; i++) {
        float z = -i * 2.8f;
        timber(WALNUT, 108, 172 + i * 5, z - 3, 40, 5, 3);
        ledge(108, 172 + i * 5, z + .4f, 40, 5.3f);
    }
    for (int i = 0; i <= 6; i++) {
        spindle(87 + 7 * i, 169, 0, 14);
        if (i < 6) spindle(87, 176 + 6 * i, 0, 14);
    }
    timber(OAK_WOOD, 108, 169, 14, 45, 3, 2);
    timber(OAK_WOOD, 87, 190, 14, 3, 43, 2);
    for (int i = 0; i < 2; i++) {
        int x = i ? 129 : 87;
        timber(WALNUT, x, 169, 0, 4, 4, 18);
        vase(BRASS, x, 169, 18, 2, 3);
    }
    herb(55, 146, 0, 7);
    hanging(42, 128, 54, 30);
    timber(WALNUT, 42, 128, 1, 4, 5, 51);
    herb(189, 158, 0, 4);
    /* Narrow corner dresser and a lamp beside the landing. */
    timber(WALNUT, 55, 97, 0, 13, 19, 20);
    ledge(55, 97, 21, 15, 20);
    inset(CABINET, 55, 107, 3, 12, 15);
    vase(TEAL, 55, 96, 21, 3.7f, 7);
    candle(52, 102, 21, 3);
}

static void range(void)
{
    timber(MARBLE, 53, 64, 0, 24, 17, 21);
    timber(IRON, 53, 64, 20, 26, 19, 3);
    timber(WALNUT, 53, 73, 3, 17, 2, 14);
    inset(IRON, 53, 74.2f, 4, 15, 12);
    for (int i = 0; i < 5; i++) {
        float x = 48 + 2.6f * i;
        turn(LANTERN, x, 75, 5, 1.4f, 0, 3 + i % 3 * 1.6f, 5);
        timber(IRON, x - .9f, 76, 4, .65f, 1, 7);
    }
    ledge(53, 66, 33, 32, 20);
    for (int j = 0; j < 4; j++) {
        /* Stagger the joints of the tapering stone hood. */
        int w = 28 - j * 5;
        timber(IRON, 53, 60, 33 + j * 6, w, 11.5f, 6);
        for (int x = 0; x < w;) {
            int stop = x + (!x && j % 2 ? 5 : 10);
            if (stop > w - 3) stop = w;
            timber(MARBLE, 53 + (x + stop - w) * .5f, 60, 33 + j * 6, stop - x - .5f, 12, 5.45f);
            x = stop;
        }
    }
    timber(IRON, 53, 58, 56, 11, 10, 16);
    timber(MARBLE, 53, 58, 69, 13, 11, 3);
    vase(IRON, 56, 67, 23, 5, 6);
    vase(BRASS, 46, 68, 23, 3, 4);
    timber(WALNUT, 101, 64, 0, 61, 15, 16);
    for (int i = 0; i < 4; i++) {
        inset(CABINET, 79 + i * 14.5f, 71.8f, 1, 14, 13);
        timber(BRASS, 79 + i * 14.5f, 72.5f, 10, 3, 1, 1);
    }
    ledge(101, 64, 17, 62, 18);
    for (int i = 0; i < 4; i++) vase(i % 2 ? INDIGO : LINEN, 80 + 5 * i, 67, 17, 2.4f, 3.8f);
    vase(TEAL, 115, 67, 17, 4, 6);
    ledge(80, 60, 39, 17, 6);
    for (int i = 0; i < 3; i++) vase(i == 1 ? MARBLE : TEAL, 75 + i * 5, 60, 39, 2, 5 - i);
    herb(38, 89, 0, 8);
}

static void dining(void)
{
    top(CARPET, 80, 144, .68f, 66, 64);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) spindle(80 + 13 * i, 141 + 18 * j, 0, 14);
    timber(WALNUT, 80, 141, 11, 28, 40, 4);
    /* Bevel the lip and keep the original tabletop continuous. */
    for (int i = 0; i < 5; i++) {
        float w = 33 - 2 * abs(i - 2);
        timber(OAK_WOOD, 80, 141, 14 + .35f * i, w, 42 + i * .6f, .37f);
    }
    top(TABLE_TOP, 80, 141, 15.9f, 32, 43);
    seat(80, 103, 0);
    seat(48, 142, 1);
    for (int i = 0; i < 2; i++) {
        float x = 75 + i * 9, y = 150 - i * 18;
        turn(MARBLE, x, y, 16, 3.5f, 5, 1, 10);
        turn(LINEN, x, y, 17, 5, 0, .1f, 10);
        vase(i ? PETAL : WINE, x, y, 17, 2.6f, 2.5f);
        vase(INDIGO, x + 6, y - 2, 16, 1.72f, 3);
    }
    herb(84, 142, 16, 4);
    candle(74, 128, 16, 6);
    candle(77, 130, 16, 4);
}

static void parlour(void)
{
    /* Newel, steps and strings rise along the far wall. */
    for (int i = 0; i < 10; i++) {
        float x = 182 - i * 5, y = 100 - i * 3.3f, z = i * 4;
        timber(WALNUT, x, y, 0, 5.1f, 23, z + 3.8f);
        ledge(x, y, z + 4, 5.7f, 25);
        if (i % 2 == 0) spindle(x, y + 11, z + 4, 16);
    }
    rail(OAK_WOOD, pt(183, 112, 19), pt(136, 81, 56), 2.6f, 3);
    timber(WALNUT, 183, 112, 0, 4, 4, 22);
    vase(BRASS, 183, 112, 22, 2.3f, 3);
    /* Stair cheek, family photographs and the mantel clock. */
    timber(PLASTER, 151, 117, 0, 46, 5, 32);
    for (int i = 0; i < 3; i++) timber(WALNUT, 130 + 21 * i, 119, 0, 3, 4, 32);
    ledge(151, 117, 34, 48, 8);
    picture_frame(CLOCK, 151, 121, 20, 12, 13);
    picture_frame(FRAMED, 137, 121, 14, 9, 10);
    candle(167, 117, 34, 5);
    vase(TEAL, 135, 117, 34, 2, 4);
    /* Split the red upholstered back along the original carved profile. */
    timber(WALNUT, 152, 150, 3, 40, 16, 4);
    for (int i = 0; i < 10; i++) {
        float u = 6.4f * i, x = 132 + 4 * i;
        float a = 16 + 9 * sinf(i * pi / 10), b = 16 + 9 * sinf((i + 1) * pi / 10);
        panel(SOFA, pt(x, 147, a), pt(x + 4, 147, b), pt(x, 147, 7), pt(x + 4, 147, 7), u, 3, u + 6.4f, 64);
        rail(OAK_WOOD, pt(x, 146, a), pt(x + 4, 146, b), 1.85f, 4);
    }
    for (int i = -1; i <= 1; i += 2) {
        float x = 152 + i * 19;
        timber(VELVET, 152 + i * 8.6f, 152, 7, 17, 13, 4);
        timber(LEATHER, x, 151, 2, 4, 15, 12);
        vase(BRASS, x, 158, 12, 1.7f, 2);
        spindle(x, 157, 0, 6);
    }
    picture_frame(FRAMED, 202, 60, 21, 13, 18);
    ledge(202, 61, 18, 28, 9);
    herb(210, 61, 18, 3);
    candle(194, 61, 18, 6);
    top(RUG, 192, 185, .52f, 30, 13);
}
static void downstairs(void)
{
    boards(26, 230, 54, 197);
    gable(26, 104, 135, 52, 47, 74);
    gable(135, 184, 230, 52, 42, 61);
    return_wall(26, 1, 54, 197);
    return_wall(230, -1, 54, 197);
    casement();
    range();
    dining();
    parlour();
    hanging(230, 126, 217, 29);
    timber(WALNUT, 230, 126, 1, 4, 5, 50);
    herb(36, 171, 0, 6);
    /* Low front rails leave the way out clear. */
    for (int i = 0; i < 2; i++) {
        float x = i ? 213 : 171;
        timber(WALNUT, x, 196, 0, 5, 6, 9);
        ledge(x, 196, 10, 7, 8);
    }
    timber(WALNUT, 99, 197, 0, 146, 3, 3);
    timber(OAK_WOOD, 99, 197, 3, 146, 4, 1);
}

unsigned house_build(int place, nshvc_mesh_vertex *out, unsigned capacity)
{
    room = place == BEDROOM ? &attic : &kitchen;
    room->count = 0;
    limit = capacity / 6 < MAX_FACES ? capacity / 6 : MAX_FACES;
    vertices = out;
    window_x = place == BEDROOM ? 135 : 104;
    window_y = place == BEDROOM ? 75 : 58;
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
