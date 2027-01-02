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
#ifdef CT_MARKET_SETTINGS
    const char *names[]={"pot","mug","dish"};
    for (int k=FAIR_POT;k<=FAIR_DISH;k++) {
        const ModelData *m=models+k;
        for (unsigned j=0;j<m->count;j++) {
            fprintf(stderr,"%s[\"%s\",%d,%d]",first?"":",",names[k-FAIR_POT],
                    stock_source[k-FAIR_POT][j].x,stock_source[k-FAIR_POT][j].y);
            first=false;
        }
    }
    const int tables[]={BANQUET,SIDE_TABLE};
    for (int k=0;k<2;k++) {
        const ModelData *m=models+tables[k];
        for (unsigned j=0;j<m->count;j++) {
            nshvc_instance p=m->placed[j];
            fprintf(stderr,"%s[\"banquet\",%d,%d]",first?"":",",(int)p.x,(int)p.y);
            first=false;
        }
    }
#endif
#endif
}
