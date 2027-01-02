/* Shared woodworking primitives for the reference mesh and tile-driven
   rooms. Both builders provide their own plane and panel writers. */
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

/* The face of a cupboard, drawer, picture or wall retains the whole
   original print. Only the returns have to borrow a neighbouring finish. */
static void casework(int finish, float x, float front, float z, float w, float depth, float h)
{
    timber(WALNUT, x, front - .5f * depth, z, w, depth, h);
    inset(finish, x, front + .15f, z, w, h);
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

static void bed_frame(float x, float y0, float trim)
{
    /* Tall turned corner posts and a swept wooden crown, with the original
       embroidered cover draped down both sides in a single piece. */
    timber(WALNUT, x, y0 + 39 - trim/2, 5, 35, 55 - trim, 6);
    timber(LINEN, x, y0 + 39 - trim/2, 11, 31, 49 - trim, 2);
    for (int j = 0; j < 2; j++) {
        float y = j ? y0 + 65 - trim : y0 + 16, h = j ? 13 : 21;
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
        panel(QUILT, pt(f, y0 + 26, h), pt(g, y0 + 26, l), pt(f, y0 + 63 - trim, h), pt(g, y0 + 63 - trim, l), 64 * i / 12.f, 0, 64 * (i + 1) / 12.f,
              64);
    }
    timber(CUSHION, x, y0 + 20, 14, 22, 10, 2);
    top(LINEN_FOLD, x, y0 + 20, 16.2f, 22, 10);
    for (int j = 0; j < 2; j++) timber(LINEN, x, y0 + 27 + j * 2, 16.03f, 29, 2.2f, 1 - j * .4f);
}
