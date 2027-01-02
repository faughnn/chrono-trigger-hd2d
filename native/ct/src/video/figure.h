#ifndef CT_FIGURE_H
#define CT_FIGURE_H

#include "video/picture.h"

/* A field pose consists of 16 by 16 pieces. Read the tiles in display
   order, including the flips, for both colour and coverage. */
static inline unsigned figure_dot(const TileSet *set,const nshvc_sprite *s,int i,int j)
{
    int x=s->hflip ? 15-i : i, y=s->vflip ? 15-j : j;
    const Tile *t=set->tiles+s->tile+x/8+TILES_SENT*(y/8);
    return t->dots[y&7][x&7]&15;
}

/* Sprite selection precedes background priority. An earlier piece can
   win the pixel even when the background will then cover it. The low
   bands stay in the native list, so recover their silhouette BEFORE
   lifting a figure into the scene. The caller supplies unprojected
   picture coordinates and only the retained prefix of the list. */
static inline void figure_mask(const TileSet *set,unsigned first,const nshvc_sprite *list,
                               unsigned count,int x,int y,u16 rows[16])
{
    for (unsigned i=0;i<count;i++) {
        const nshvc_sprite *s=list+i;
        int dx=s->x-x,dy=s->y-y;
        if (dx<=-16 || dx>=16 || dy<=-16 || dy>=16 || s->priority>=2 ||
            s->tiles.id!=set->handle.id || s->width!=2 || s->height!=2 ||
            s->tile<first || s->tile+17u>=set->count) continue;
        for (int j=dy>0 ? dy : 0;j<16 && j<16+dy;j++)
            for (int k=dx>0 ? dx : 0;k<16 && k<16+dx;k++)
                if (figure_dot(set,s,k-dx,j-dy)) rows[j]|=1u<<k;
    }
}

#endif
