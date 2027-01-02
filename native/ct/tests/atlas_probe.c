/* Only linked by tools/atlas_capture.py. Read the actual surface and live
   layers after draw, before another input changes the state. */
#include "video/fair.c"
#include "atlas_part.h"
#include "system/quick_save.h"

/* This executable runs only in the capture harness's private save
   directory. The regular game never links this hook. */
void atlas_restore(void)
{
    if (!quick_save_make() || !quick_save_can_load() || !quick_save_load()) exit(74);
    fprintf(stderr,"atlas restored\n");
}

extern void atlas_market(void);
extern bool atlas_world(int x, int y, float *height);

static int atlas_layer(unsigned x, unsigned y)
{
    int winner=0;
    for (int i=1;i>=0;i--) {
        const Layer *l=&picture.layer[i];
        const TileMap *m=l->map;
        if (!m || !m->cells || !l->tiles || !l->tiles->tiles) continue;
        unsigned u=(x+l->scroll_x)&0xffff, v=(y+l->scroll_y+1)&0xffff;
        const Cell *c=m->cells+(v/8%m->height)*m->width+u/8%m->width;
        if (c->tile>=l->tiles->count) continue;
        const Tile *t=l->tiles->tiles+c->tile;
        if (!t->dots[(v&7)^(c->vflip?7:0)][(u&7)^(c->hflip?7:0)]) continue;
        int rank=2*c->priority+2-i;
        if (rank>winner) winner=rank;
    }
    return winner;
}

/* Source-space inspection plane. R is the winning background band,
   G is signed support or terrain height plus 64, B is the solid cap. */
static void atlas_plane(int tick, const char *path, bool world)
{
    char name[1200];
    snprintf(name,sizeof name,"%s/%d.ppm",path,tick);
    FILE *f=fopen(name,"wb");
    if (!f) exit(73);
    fprintf(f,"P6\n256 224\n255\n");
    for (int y=0;y<224;y++) for (int x=0;x<256;x++) {
        float z=0;
        bool wall=false;
        if (world) {
            atlas_world(x,y,&z);
        } else {
            int u=centre_x-128+x,v=centre_y-112+y;
            int a=u-origin_x,b=v-origin_y;
            if (a>=0 && a<W && b>=0 && b<H) {
                wall=cap_height>0 && stage->wall[1+b/2][1+a/2];
                z=generated ? room_support(&stage->residence->plan,u-room_left,v-room_top)
                            : stage->z[b/STEP][a/STEP];
                if (wall) z=cap_height;
            }
        }
        putc(atlas_layer(x,y),f);
        putc((int)fmaxf(0,fminf(255,roundf(z)+64)),f);
        putc(wall?255:0,f);
    }
    if (fclose(f)) exit(73);
}

void atlas_log(int tick, const char *path)
{
    float z;
    bool world=atlas_world(0,0,&z);
    const RoomPlan *plan=showing && generated ? &stage->residence->plan : NULL;
    int sx=picture.layer[0].scroll_x,sy=picture.layer[0].scroll_y+1;
    fprintf(stderr,"atlas: {\"tick\":%d,\"field\":%d,\"story\":%d,\"scroll\":[%d,%d],"
            "\"dialogue\":%d,\"brightness\":%d,\"layers\":[%d,%d],\"margins\":[%d,%d],"
            "\"mode\":\"%s\",\"cap\":%d,\"span\":%d,\"ceiling\":%d,\"rise\":%d,\"boxes\":[",
            tick,game.arrival.place,game.story[0],sx,sy,dialogue.step,picture.brightness,
            picture.main,picture.sub,view.margin,view.margin_rows,
            showing ? (generated?"room":"field") : world?"world":"original",
            showing?cap_height:0,showing && measured?stage->room.height:0,
            plan?plan->ceiling:0,plan?plan->gallery.rise:0);
    if (plan) {
        for (int i=0;i<plan->count;i++) {
            Placement p=plan->props[i];
            fprintf(stderr,"%s[%d,%d,%d,%d,%d]",i?",":"",room_left+p.x-sx,room_top+p.y-sy,p.w,p.h,p.kind);
        }
    } else if (showing && parts) {
        for (unsigned i=0;i<part_count;i++) {
            GuardiaPart p=parts[i];
            fprintf(stderr,"%s[%d,%d,%d,%d,%d]",i?",":"",p.left-sx,p.top-sy,
                    p.right-p.left,p.foot-p.top,KINDS+p.kind);
        }
    }
    fprintf(stderr,"],\"authored\":[");
    if (showing && !plan && parts) {
        bool first=true;
        for (unsigned i=0;i<part_count;i++) {
            const GuardiaPart *p=parts+i;
            const char *name=atlas_part_name(game.arrival.place,p->kind);
            /* draw_parts skips empty cuts, even for known rectangles. */
            if (!name || !stage->cuts[i].visible) continue;
            fprintf(stderr,"%s[\"%s\",%d,%d,%d,%d]",first?"":",",name,
                    p->left-sx,p->top-sy,p->right-p->left,p->foot-p->top);
            first=false;
        }
    }
    fprintf(stderr,"],\"market\":[");
    if (showing && (game.arrival.place==5 || game.arrival.place==439 || game.arrival.place==7)) atlas_market();
    fprintf(stderr,"],\"actors\":[");
    if (showing) {
        bool seen[FIELD_OBJECTS]={false},first=true;
        for (unsigned i=0;i<SPRITES;i++) {
            const Sprite *part=picture.sprites+i;
            unsigned n=part->palette-FIELD_FIGURE_PALETTES;
            if (!part->shown || n>=FIELD_OBJECTS || seen[n]) continue;
            const FieldObject *o=field_objects+n;
            seen[n]=true;
            fprintf(stderr,"%s[%d,%d,%u]",first?"":",",o->screen_x+field_slide_x-field_screen.shake_x,
                    o->screen_y+field_slide_y-field_screen.shake_y,n);
            first=false;
        }
    }
    fprintf(stderr,"]}\n");
    if (showing || world) atlas_plane(tick,path,world);
}
