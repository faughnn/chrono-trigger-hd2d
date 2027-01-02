#ifndef CT_VILLAGE_H
#define CT_VILLAGE_H

#include <stdbool.h>
#include "nshvc/nshvc.h"

enum { HOUSE = 1, BEDROOM = 2, SOUTH = 5, WEST = 6, EAST = 7, TELEPOD = 8, TENT = 434, NORTH = 439 };

/* Vertical projection of one unit of ground depth at the fair. */
#define FAIR_PITCH .765f

typedef struct Village {
    int scene, x, y, width, height, stride;
    uint32_t *dots;
    float (*floor_z)(float y);
    unsigned (*tile)(int column, int row);
    int (*cloth)(int x, int y, unsigned slot, int goods, int rows);
    unsigned (*cell)(int column, int row);
    uint32_t (*back)(int x, int y);
    unsigned (*lower)(int column, int row);
    int (*layers)(int x, int y, unsigned slot, int w, int h, bool backing);
    bool (*roof_support)(int cell_x, int cell_y);
    /* Copy a visible item, then restore its support on the packed shelf.
       A negative shelf means the object sits on the field itself. */
    int (*stock)(int x,int y,unsigned slot,int shelf,int row,int rows);
} Village;

bool village_ready(void);
bool village_ceiling(int place, int height);
void village_place(const Village *v);
void village_draw(nshvc_draw_list list, const nshvc_view *view, nshvc_material material);
void village_forest(nshvc_draw_list list, const nshvc_view *view, nshvc_material m, const nshvc_instance *trees,
                    unsigned count);

#endif
