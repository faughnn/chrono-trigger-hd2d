/* Infer wall faces from runs of original map cells. Distances are in
   source dots, before perspective, zoom, camera yaw and screen shake. */
#include "video/present.h"
#include <string.h>

/* A 2 by 2 sample can be solid enough to extrude or contain only
   partial backing. Mark each matching dot as unlit (index 255 in
   fair.shade), leaving its priority and the other pigments alone. */
bool mark_wall_ink(uint32_t *dots, int stride, unsigned ink)
{
    if (!ink) return false;
    bool solid = true;
    for (int k = 0; k < 4; k++) {
        uint32_t *dot = dots+(k/2)*stride+(k&1);
        if (((*dot>>16)&255) == ink) *dot |= 0x00ff0000u;
        else solid = false;
    }
    return solid;
}

bool present_place(int scene)
{
    switch (scene) {
    case 3: case 4: case 9: case 10:               /* Lucca's house */
    case 12: case 13: case 14: case 15: case 16: case 17: case 18: /* Truce */
    case 19: case 20: case 21: case 32:            /* forest, castle, bridge */
    case 50: case 51: case 52: case 53: case 54: case 55: case 56: /* Porre */
        return true;
    default: return false;
    }
}

/* The repeated wall courses in sets 2 and 38 end at the skirting,
   stair joint, window apron or base of a post. The latter three can be
   covered by a bed even where the full trim is still present on BG2. */
bool present_trim(unsigned tile, unsigned above)
{
    if (tile == 317 || tile == 318) return above == 66;
    bool base = (tile >= 80 && tile <= 87) || (tile >= 106 && tile <= 108) ||
                (tile >= 128 && tile <= 133) || tile == 37;
    return base && tile == above+16;
}

enum { SHORTEST = 4, TALLEST = 16 };

/* Count down from a solid cap. Stop on the first walkable half tile or
   the bottom of known wall trim. The latter remains visible behind some
   furniture. A door or another cap interrupts the run. */
static int span(const Survey *s, int x, int top)
{
    for (int y = top; y < s->bottom && y-top <= TALLEST; y++) {
        unsigned tile = s->flags[y][x];
        if (tile & (FILL | OPENING)) break;
        if (tile & WALK) return y-top;
        if (tile & SKIRT) return y-top+1;
    }
    return 0;
}

void measure_walls(Survey *s)
{
    int votes[TALLEST+1] = {0};
    int best = 0;
    s->columns = 0;
    memset(s->rise,0,sizeof s->rise);
    for (int y = s->top+1; y < s->bottom; y++) {
        int lengths[GRID_SIDE] = {0};
        for (int x = s->left; x < s->right; x++) {
            if (!(s->flags[y-1][x] & FILL) || (s->flags[y][x] & FILL)) continue;
            int n = span(s,x,y);
            if (n >= SHORTEST && n <= TALLEST) lengths[x] = n;
        }
        /* Require adjacent columns to agree. One blocked chair, partial
           slope or the gap beside a door cannot set the room height. */
        for (int x = s->left; x < s->right; x++) {
            int n = lengths[x];
            if (!n || ((x == s->left || lengths[x-1] != n) &&
                       (x+1 == s->right || lengths[x+1] != n))) continue;
            votes[n]++;
            s->columns++;
            for (int j = 0; j < n; j++) {
                s->rise[y+j][x] = (n-j)*8;
            }
        }
    }
    for (int i = SHORTEST; i <= TALLEST; i++) {
        if (votes[i] > votes[best]) best = i;
    }
    s->agreeing = votes[best];
    s->height = best*8;
    if (!best) return;
    /* Carry the measured ceiling round the perimeter, including the near
       edge. Never run the count upwards from a foreground wall. */
    for (int y = s->top; y < s->bottom; y++) {
        for (int x = s->left; x < s->right; x++) {
            if (s->flags[y][x] & FILL) s->rise[y][x] = s->height;
            if (s->rise[y][x] > s->height) s->rise[y][x] = s->height;
        }
    }
}

/* Soften one sample across columns, including small gaps behind a
   fitting. The black cap itself is drawn separately with vertical sides. */
float measured_rise(const Survey *s, int x, int y)
{
    if (x < s->left*8 || y < s->top*8 || x >= s->right*8 || y >= s->bottom*8) return 0;
    int i = x/8, j = y/8;
    float sum = 0;
    for (int k = -1; k <= 1; k++) {
        if (i+k < s->left || i+k >= s->right) continue;
        int a = s->rise[j][i+k], b = s->rise[j+1][i+k];
        sum += (k == 0 ? 2 : 1)*(a*(8-y%8) + b*(y%8));
    }
    return sum/32;
}

/* Pattern matching uses the original 16-dot metatiles. Neighbour checks
   distinguish a window from an isolated pane, and bed or table components
   from the same material used as trim. Never cross the scroll boundary. */
Fixture present_fixture(const uint16_t *tiles, int stride, int width, int height)
{
    Fixture none = {0};
    if (width < 1 || height < 2) return none;
    const uint16_t *below = tiles+stride;
    switch (tiles[0]) {
    case 28:
        if (width >= 2 && tiles[1]==29 && below[0]==44 && below[1]==45)
            return (Fixture){PANE,2,2};
        break;
    case 58:
        if (height >= 3 && width >= 3 && tiles[1]==59 && tiles[2]==60 && below[1]==75)
            return (Fixture){PANE,3,3};
        break;
    case 16:
        if (below[0]==32) return (Fixture){PANE,1,2};
        break;
    case 388:
        if (below[0]==404) return (Fixture){SEAT,1,2};
        break;
    case 365:
        if (height >= 4 && width >= 3 && tiles[1]==366 && tiles[2]==367 &&
            tiles[3*stride]==413 && tiles[3*stride+2]==415)
            return (Fixture){COT,3,4};
        break;
    case 352:
        if (height < 4 || tiles[3*stride]!=400) break;
        for (int i = 1; i < width && i <= 6; i++) {
            if (tiles[i]==354 && tiles[3*stride+i]==402)
                return (Fixture){TABLE_SET,i+1,4};
        }
        break;
    }
    return none;
}

/* A layout can contain several unrelated rooms even inside one scroll
   rectangle. A complete unbroken band of fill separates their samples.
   Leave one row of that band as the seed for the next measurement. */
void survey_room(Survey *s, int row)
{
    if (row < s->top || row >= s->bottom) return;
    for (int j = s->top; j < s->bottom; j++) {
        int i = s->left;
        while (i < s->right && (s->flags[j][i] & FILL)) i++;
        if (i < s->right) continue;
        if (j < row) s->top = j;
        if (j > row) s->bottom = j+1;
    }
}
