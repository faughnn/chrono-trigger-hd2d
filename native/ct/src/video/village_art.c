/*
 * All samples come from the active field, before any scenery is hidden.
 * Coordinates are in the original map's dots. The same addresses resolve
 * through the current cartridge's tile flips, animations and colour tables.
 */
#include <assert.h>
#include "video/village.h"
#include "video/village_art.h"

_Static_assert(ART_DIRECTORY + 2 * FINISHES <= ART_WIDTH, "Material directory too wide");

typedef struct Cut {
    int x, y, w, h;
} Cut;
typedef struct Print {
    int kind;
    Cut cut;
} Print;

/* Keep the room's finished surfaces in one piece, including the small
   painted details. Wood on the cut edges uses repeating strips. */
static const Print upstairs[] = {
    {OAK_WOOD, {350, 89, 15, 6}},     {WALNUT, {369, 85, 19, 4}},       {BRASS, {344, 53, 4, 5}},
    {LINEN, {418, 126, 12, 12}},      {BARK, {368, 120, 16, 16}},       {PLASTER, {352, 60, 12, 8}},
    {WINDOW, {368, 40, 48, 41}},      {LEATHER, {325, 99, 10, 5}},      {CUSHION, {415, 128, 12, 14}},
    {LINEN_FOLD, {411, 115, 26, 10}}, {QUILT, {408, 124, 32, 24}},      {HEADBOARD, {409, 147, 30, 13}},
    {WALL_PANELS, {320, 49, 48, 31}}, {ROUND_FRAME, {354, 49, 11, 12}}, {FRAMED, {338, 51, 12, 12}},
    {OPEN_BOOK, {337, 87, 13, 9}},    {SHELVES, {416, 56, 32, 28}},     {CABINET, {320, 96, 16, 16}},
    {TRUNK, {320, 81, 15, 13}},       {DESK, {336, 80, 32, 18}},        {DESK_LAMP, {355, 74, 9, 12}},
    {BOOKCASE, {416, 99, 32, 13}},    {SHIP, {433, 81, 13, 14}},        {TYPEWRITER, {417, 84, 14, 11}},
    {DESK_CHAIR, {346, 105, 12, 15}}, {SILL, {368, 84, 48, 12}},        {BASKET, {370, 97, 12, 14}},
    {STAIR_TREAD, {377, 182, 7, 5}}};

static const Print kitchen[] = {
    {OAK_WOOD, {68, 118, 22, 10}},      {WALNUT, {67, 117, 18, 8}},        {BRASS, {149, 102, 5, 5}},
    {MARBLE, {52, 55, 4, 5}},           {LEAVES, {36, 38, 9, 20}},         {MOSS, {82, 130, 10, 10}},
    {PLASTER, {142, 116, 16, 8}},       {WINDOW, {96, 16, 16, 31}},        {LEATHER, {117, 65, 8, 7}},
    {BARK, {48, 96, 16, 16}},           {LANTERN, {198, 42, 5, 6}},        {WALL_PANELS, {112, 16, 16, 32}},
    {WALL_PICTURES, {128, 96, 48, 34}}, {ROUND_FRAME, {162, 97, 10, 12}},  {FRAMED, {162, 113, 10, 10}},
    {CLOCK, {144, 96, 15, 16}},         {FRIDGE, {48, 51, 16, 26}},        {FRIDGE_TOP, {48, 40, 16, 11}},
    {CUPBOARD, {48, 24, 16, 16}},       {CHIMNEY, {64, 16, 16, 34}},       {CROCKERY, {80, 16, 16, 32}},
    {DRAINBOARD, {64, 49, 32, 16}},     {CABINET, {64, 65, 32, 14}},       {BURNERS, {96, 49, 16, 16}},
    {OVEN, {96, 65, 16, 14}},           {DRAWERS, {112, 64, 16, 15}},      {TRUNK, {113, 49, 14, 14}},
    {FRUIT, {113, 80, 14, 14}},         {PLANT, {33, 36, 13, 31}},         {PLANTER, {35, 67, 10, 10}},
    {TABLE_TOP, {65, 113, 30, 46}},     {TABLE_PLANT, {81, 128, 13, 14}},  {CARPET, {48, 112, 64, 64}},
    {RED_CHAIR, {65, 83, 14, 16}},      {SEAT_PAD, {66, 100, 12, 6}},      {SOFA, {135, 130, 34, 15}},
    {SOFA_PAD, {136, 145, 32, 9}},      {SOFA_ARM, {129, 137, 6, 14}},     {STAIR_TREAD, {145, 38, 6, 21}},
    {LANDING, {192, 32, 32, 48}},       {LANDING_WALL, {168, 32, 12, 36}}, {PORTRAIT, {179, 34, 11, 13}},
    {THRESHOLD, {160, 180, 32, 15}}};

static const Print lower[] = {
    {OAK_WOOD, {337, 463, 30, 6}},    {WALNUT, {343, 465, 17, 5}},      {BRASS, {382, 491, 5, 7}},
    {MARBLE, {367, 539, 25, 5}},      {LINEN, {300, 460, 6, 6}},        {INDIGO, {278, 471, 8, 21}},
    {WINE, {215, 566, 8, 23}},        {SAFFRON, {349, 429, 4, 14}},     {TEAL, {337, 568, 7, 13}},
    {LEAVES, {12, 467, 32, 32}},      {MOSS, {10, 402, 30, 32}},        {BARK, {268, 457, 5, 12}},
    {LANTERN, {382, 490, 5, 7}},      {WATER, {367, 518, 9, 12}},       {PETAL, {343, 428, 6, 9}},
    {PAPER, {371, 542, 6, 3}},        {IRON, {381, 516, 6, 15}},        {VELVET, {647, 413, 8, 20}},
    {BLUE_DOME, {486, 431, 52, 42}},  {ROSE_DOME, {214, 527, 52, 42}},  {SIGNBOARD, {288, 451, 32, 14}},
    {MASK_FACE, {684, 435, 24, 24}},  {PINK_CLOTH, {336, 417, 32, 30}}, {ORANGE_CLOTH, {400, 417, 32, 30}},
    {SIDE_CLOTH, {320, 562, 32, 29}}, {TRAY, {337, 448, 30, 18}},       {DISHES, {401, 448, 30, 18}}};

static const Print upper[] = {
    {OAK_WOOD, {465, 110, 29, 5}},     {WALNUT, {483, 112, 14, 4}},     {BRASS, {388, 109, 8, 5}},
    {MARBLE, {386, 107, 11, 4}},       {LINEN, {316, 108, 5, 4}},       {WINE, {294, 135, 8, 18}},
    {SAFFRON, {477, 81, 4, 11}},       {TEAL, {439, 75, 4, 9}},         {LEAVES, {238, 10, 30, 30}},
    {MOSS, {264, 8, 32, 32}},          {BARK, {373, 52, 7, 11}},        {LANTERN, {382, 115, 6, 6}},
    {PETAL, {438, 65, 8, 7}},          {PAPER, {365, 129, 6, 3}},       {IRON, {466, 106, 7, 6}},
    {ROSE_DOME, {566, 95, 52, 42}},    {SIGNBOARD, {304, 98, 32, 14}},  {PINK_CLOTH, {432, 33, 32, 30}},
    {ORANGE_CLOTH, {464, 65, 32, 30}}, {SIDE_CLOTH, {240, 97, 32, 30}}, {TRAY, {465, 96, 30, 18}},
    {DISHES, {513, 96, 30, 18}}};

/* Pieces (door panels, tent gores etc.) cover one face or a joined
   group of faces. Swatches such as wood and stone repeat at native size. */
static void print_on(uint32_t *palette, VillageDot read_dot, int u, Cut src, int kind)
{
    for (int j = 0; j < src.h; j++) {
        uint32_t *row = palette + (1 + j) * ART_WIDTH + u;
        for (int i = 0; i < src.w; i++) {
            int x = i, y = j;
            if (kind == TABLE_TOP && i >= 16 && j >= 14 && j < 31) {
                /* Continue the boards under the potted plant. Leave the
                   painted dish and place setting in their exact positions. */
                y = 4 + j % 8;
            } else if (kind == CARPET) {
                /* Extend only the hidden weave. Keep the checked hem all
                   the way around the rug, including below the table legs. */
                if (i >= 16 && i < 48) x = 9 + i % 6;
            }
            unsigned index = (read_dot(src.x + x, src.y + y) >> 16) & 127;
            row[i] = palette[index];
        }
    }
}

#define APPLY(sheet) apply(cuts, sheet, sizeof sheet / sizeof *sheet)
static void apply(Cut *cuts, const Print *set, unsigned count)
{
    for (unsigned i = 0; i < count; i++) cuts[set[i].kind] = set[i].cut;
}

void village_art(int scene, uint32_t *palette, VillageDot read_dot)
{
    Cut cuts[FINISHES] = {0};
    Cut paving = {368, 448, 16, 16}, grass = {336, 512, 16, 16};
    switch (scene) {
    case BEDROOM:
        APPLY(upstairs);
        break;
    case HOUSE:
        APPLY(kitchen);
        break;
    case SOUTH:
        APPLY(lower);
        break;
    case NORTH:
        APPLY(upper);
        paving = (Cut){384, 80, 16, 16};
        grass = (Cut){384, 176, 16, 16};
        break;
    case WEST:
    case EAST:
    case TELEPOD:
        paving = scene == WEST   ? (Cut){208, 112, 16, 16}
                 : scene == EAST ? (Cut){112, 160, 16, 16}
                                 : (Cut){112, 112, 16, 16};
        grass = (Cut){8, 16, 16, 16};
        cuts[LEAVES] = (Cut){4, 18, 26, 28};
        cuts[MOSS] = (Cut){12, 64, 26, 26};
        cuts[BARK] = (Cut){14, 57, 7, 9};
        cuts[MARBLE] = scene == WEST ? (Cut){96, 193, 16, 6} : (Cut){112, 124, 16, 8};
        cuts[LANTERN] = cuts[BRASS] = cuts[MARBLE];
        cuts[IRON] = (Cut){10, 56, 8, 8};
        if (scene == WEST) {
            cuts[BLUE_DOME] = (Cut){182, 15, 52, 42};
            cuts[INDIGO] = (Cut){182, 54, 8, 22};
            cuts[SIGNBOARD] = (Cut){192, 38, 32, 14};
            cuts[LINEN] = (Cut){206, 40, 5, 9};
            cuts[WALNUT] = (Cut){196, 71, 7, 7};
        } else if (scene == EAST) {
            cuts[OAK_WOOD] = (Cut){80, 72, 32, 16};
            cuts[WALNUT] = (Cut){79, 117, 16, 8};
            cuts[WINE] = cuts[SAFFRON] = (Cut){96, 148, 8, 8};
            cuts[TEAL] = (Cut){84, 165, 7, 8};
            cuts[RUG] = (Cut){66, 165, 8, 16};
            cuts[LINEN] = (Cut){69, 181, 9, 8};
        }
        break;
    case TENT:
        cuts[IRON] = (Cut){33, 99, 16, 10};
        cuts[BARK] = (Cut){71, 23, 13, 12};
        cuts[BRASS] = (Cut){84, 50, 8, 8};
        break;
    default:
        return;
    }
    if (scene != BEDROOM && scene != HOUSE && scene != TENT) {
        print_on(palette, read_dot, 0, paving, -1);
        print_on(palette, read_dot, 16, grass, -1);
    }
    int x = 48;
    for (int k = 0; k < FINISHES; k++) {
        Cut c = cuts[k];
        uint32_t *entry = palette + ART_DIRECTORY + 2 * k;
        entry[0] = entry[1] = 0;
        if (!c.w) continue;
        assert(c.w > 0 && c.h > 0 && c.h <= ART_HEIGHT && x + c.w <= ART_WIDTH);
        /* Split x over two channels. All stored values are exact bytes. */
        entry[0] = 0xff000000u | ((unsigned)x << 8);
        entry[1] = 0xff000000u | (c.w << 16) | (c.h << 8) | village_fitted(k);
        print_on(palette, read_dot, x, c, k);
        x += c.w;
    }
}
