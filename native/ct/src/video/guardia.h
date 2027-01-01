#ifndef CT_GUARDIA_H
#define CT_GUARDIA_H

#include <stdbool.h>

enum {
    CANYON = 112, CLEARING = 113, FOREST = 119, HALL = 120, KING = 121, QUEEN = 122,
    NAVE = 129, GALLERY = 130, ORGAN = 131, PASSAGE = 132, SANCTUARY = 198,
    EAST_STAIRS = 468, WEST_STAIRS = 480
};

bool guardia_place(int scene);
float guardia_ground(int scene, int x, int y);
float guardia_surface(int scene, int x, int y);

/* Bounds in live map dots, exclusive at the right and foot. The lip
   divides a horizontal top from a standing face. */
typedef enum {
    FITTING, BED_FRAME, RAIL, TABLE, VESSEL, ALTAR, PIPE_ORGAN, SPIKES, MASONRY, DECK,
    CHEST_LID, CHEST_OPEN
} GuardiaKind;
typedef struct {
    GuardiaKind kind;
    int left, top, right, foot, lip;
} GuardiaPart;
enum { GUARDIA_WIDTH = 512, GUARDIA_HEIGHT = 256, GUARDIA_PARTS = 24, WALL_CAP = 168 };
/* The tile numbers here are specific to their source tilesets. */
unsigned guardia_wall_ink(int scene, unsigned front_cell, unsigned back_cell,
                          unsigned front_tile, unsigned back_tile, bool door);
bool guardia_chest(int scene, unsigned tile, int x, int y, GuardiaPart *out);
typedef struct { int row, depth, height, light; } ChestFold;
const ChestFold *guardia_chest_folds(GuardiaKind kind, unsigned *count);
typedef struct { int u, v; bool visible; } GuardiaCut;
enum GuardiaSource { KEEP_IN_FIELD, TAKE_FRONT, TAKE_BACK };
enum GuardiaSource guardia_source(int scene, const GuardiaPart *part, int x,
                                  unsigned front, unsigned back, bool blocked);
bool guardia_pack(const GuardiaPart *parts, unsigned count, GuardiaCut *cuts);
const GuardiaPart *guardia_parts(int scene, unsigned *count);
float guardia_height(int scene, const GuardiaPart *part, int y);

#endif
