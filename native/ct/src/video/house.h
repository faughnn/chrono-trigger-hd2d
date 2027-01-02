#ifndef CT_HOUSE_H
#define CT_HOUSE_H

#include "video/village.h"

typedef struct HouseWindow {
    int x, y, sill, width, height;
} HouseWindow;

const HouseWindow *house_window(int place);

/* In the bedroom the model starts one 256-dot page into the map. */
unsigned house_build(int place, int height, nshvc_mesh_vertex *out, unsigned capacity);
void house_prepare(const Village *v);

#endif
