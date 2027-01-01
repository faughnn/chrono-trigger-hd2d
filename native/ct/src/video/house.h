#ifndef CT_HOUSE_H
#define CT_HOUSE_H

#include "video/village.h"

/* In the bedroom the model starts one 256-dot page into the map. */
unsigned house_build(int place, nshvc_mesh_vertex *out, unsigned capacity);
void house_prepare(const Village *v);

#endif
