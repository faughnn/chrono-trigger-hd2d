#ifndef CT_VILLAGE_ART_H
#define CT_VILLAGE_ART_H

#include <stdint.h>

/* The shader reads a material and a diffuse level from the two 128-dot
   cells. Within each cell, coordinates measure distances along the face. */
enum Finish {
    OAK_WOOD,
    WALNUT,
    BRASS,
    MARBLE,
    LINEN,
    INDIGO,
    WINE,
    SAFFRON,
    TEAL,
    LEAVES,
    MOSS,
    BARK,
    LANTERN,
    PLASTER,
    WINDOW,
    LEATHER,
    WATER,
    RUG,
    PETAL,
    CUSHION,
    PAPER,
    IRON,
    VELVET,
    DRAPES,
    BLUE_DOME,
    ROSE_DOME,
    SIGNBOARD,
    MASK_FACE,
    PINK_CLOTH,
    ORANGE_CLOTH,
    SIDE_CLOTH,
    TRAY,
    DISHES,
    LINEN_FOLD,
    HEADBOARD,
    QUILT,
    FRAMED,
    CABINET,
    SHELVES,
    SOFA,
    OPEN_BOOK,
    TABLE_TOP,
    CLOCK,
    CARPET,
    WALL_PANELS,
    WALL_PICTURES,
    ROUND_FRAME,
    DRAWERS,
    TRUNK,
    DESK_LAMP,
    DESK,
    BOOKCASE,
    SHIP,
    TYPEWRITER,
    DESK_CHAIR,
    SILL,
    BASKET,
    FRIDGE,
    FRIDGE_TOP,
    DRAINBOARD,
    OVEN,
    BURNERS,
    CUPBOARD,
    CROCKERY,
    CHIMNEY,
    FRUIT,
    PLANT,
    PLANTER,
    TABLE_PLANT,
    RED_CHAIR,
    SEAT_PAD,
    SOFA_PAD,
    SOFA_ARM,
    STAIR_TREAD,
    LANDING,
    LANDING_WALL,
    PORTRAIT,
    THRESHOLD,
    FINISHES
};

static inline int village_fitted(int kind)
{
    return kind >= BLUE_DOME || kind == WINDOW;
}

/* The first 48 columns below the palette hold the ground swatches.
   The rest is one strip of artwork for the current field. */
enum { ART_HEIGHT = 64, ART_WIDTH = 928, ART_DIRECTORY = 160 };
typedef uint32_t (*VillageDot)(int x, int y);
void village_art(int scene, uint32_t *palette, VillageDot read_dot);

#endif
