#ifndef CT_ATLAS_PART_H
#define CT_ATLAS_PART_H

#include <stddef.h>
#include "video/guardia.h"

/* Static bounds and replay evidence must use exactly the same family. */
static const char *atlas_part_name(int scene, GuardiaKind kind)
{
    static const char *const names[] = {
        [FITTING]="furniture", [BED_FRAME]="bed", [RAIL]="railing", [TABLE]="table",
        [VESSEL]="pot", [ALTAR]="altar", [PIPE_ORGAN]="organ"
    };
    if (kind>PIPE_ORGAN) return NULL;
    if (kind==FITTING && scene==NAVE) return "pew";
    if (kind==FITTING && scene==PASSAGE) return "column";
    return names[kind];
}
#endif
