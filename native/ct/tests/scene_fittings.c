/* Export the renderer's existing part bounds for the scene audit.
   These are authored references, distinct from room_survey.c detections. */
#include "atlas_part.h"
#include <stdio.h>

int main(void)
{
    puts("field,candidate,x,y,width,height");
    for (int id=0;id<496;id++) {
        unsigned count;
        const GuardiaPart *parts=guardia_parts(id,&count);
        for (unsigned i=0;i<count;i++) {
            const GuardiaPart *p=parts+i;
            const char *name=atlas_part_name(id,p->kind);
            if (!name) continue;
            printf("%d,%s,%d,%d,%d,%d\n",id,name,p->left,p->top,p->right-p->left,p->foot-p->top);
        }
    }
    return 0;
}
