/* Export the renderer's existing part bounds for the scene audit.
   These are authored references, distinct from room_survey.c detections. */
#include "video/guardia.h"
#include <stdio.h>

int main(void)
{
    static const char *const names[] = {
        [FITTING]="furniture", [BED_FRAME]="bed", [RAIL]="railing", [TABLE]="table",
        [VESSEL]="pot", [ALTAR]="altar", [PIPE_ORGAN]="organ"
    };
    puts("field,candidate,x,y,width,height");
    for (int id=0;id<496;id++) {
        unsigned count;
        const GuardiaPart *parts=guardia_parts(id,&count);
        for (unsigned i=0;i<count;i++) {
            const GuardiaPart *p=parts+i;
            if (p->kind>PIPE_ORGAN) continue;
            const char *name=names[p->kind];
            if (p->kind==FITTING && id==NAVE) name="pew";
            if (p->kind==FITTING && id==PASSAGE) name="column";
            printf("%d,%s,%d,%d,%d,%d\n",id,name,p->left,p->top,p->right-p->left,p->foot-p->top);
        }
    }
    return 0;
}
