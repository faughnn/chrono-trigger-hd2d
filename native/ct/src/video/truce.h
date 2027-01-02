#ifndef CT_TRUCE_H
#define CT_TRUCE_H

#include <stdbool.h>
#include "nshvc/nshvc.h"

void truce_input(const nshvc_input *input);      /* real updates only */
void truce_prepare(bool allow);
bool truce_layer(unsigned layer, nshvc_layer *to);
void truce_project_sprite(nshvc_sprite *sprite);

/* The house and the fair use field objects, not the world map's sprite table. */
bool fair_place(void);
void fair_prepare(bool allow, bool trace);
bool fair_layer(unsigned layer, nshvc_layer *to);
void fair_project_sprite(nshvc_sprite *sprite);
unsigned fair_draw_actors(nshvc_sprite *list, unsigned count);

#endif
