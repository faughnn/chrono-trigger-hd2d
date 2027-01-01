#ifndef CT_TRUCE_H
#define CT_TRUCE_H

#include <stdbool.h>
#include "nshvc/nshvc.h"

void truce_input(const nshvc_input *input);      /* real updates only */
void truce_prepare(bool allow);
bool truce_layer(unsigned layer, nshvc_layer *to);
void truce_project_sprite(nshvc_sprite *sprite);

#endif
