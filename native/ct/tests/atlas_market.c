/* Private probe. Read actual model origins, even when several stalls
   share their cloth. A static tile match alone does not count. */
#include <stdio.h>
#include "video/village.c"

void atlas_market(void)
{
#ifdef CT_MARKET_H
    bool first=true;
    const int kinds[]={SWEETS,WARES,SIDE_STALL,BALLOON_CART};
    for (unsigned k=0;k<sizeof kinds/sizeof *kinds;k++) {
        const ModelData *m=models+kinds[k];
        for (unsigned j=0;j<m->count;j++) {
            nshvc_instance p=m->placed[j];
            fprintf(stderr,"%s[\"%s\",%d,%d]",first?"":",",
                    kinds[k]==BALLOON_CART?"balloon-cart":"market-stall",(int)p.x,(int)p.y);
            first=false;
        }
    }
#endif
}
