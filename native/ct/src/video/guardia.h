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

#endif
