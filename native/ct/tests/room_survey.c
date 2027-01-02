/* Inventory possible fittings in converted, unscripted place records.
   This uses the game's own layer, ground and room readers. A candidate
   is evidence for replay, never proof of access or measured height. */
#include "data/own_files.h"
#include "field/field_map.h"
#include "video/interior.h"
#include "video/market.h"
#include <stdio.h>
#include <string.h>

FieldMap field_map;
static const char *path;

/* The standalone reader has no engine asset mount. */
OwnFile *own_file_open(const char *name)
{
    return strcmp(name,"game.dat") ? NULL : (OwnFile *)fopen(path,"rb");
}

size_t own_file_read(OwnFile *file,void *to,size_t bytes)
{
    return fread(to,1,bytes,(FILE *)file);
}

void own_file_close(OwnFile *file)
{
    fclose((FILE *)file);
}

#define NAME(k) [k]=#k
static const char *const names[KINDS]={
    NAME(QUILTED_BED), NAME(CHAIR), NAME(SIDE_CHAIR), NAME(STOOL), NAME(DINING_TABLE), NAME(SOFA_SET),
    NAME(COUNTER), NAME(ICEBOX), NAME(DRAWER), NAME(PLANT_POT), NAME(BOWL), NAME(WRITING_DESK), NAME(SHELF),
    NAME(WINDOW_PANE), NAME(LANTERN_WALL), NAME(STAIRS_UP), NAME(STAIRS_DOWN), NAME(RAILING), NAME(DOOR_MAT),
    NAME(CLOCK_PANEL), NAME(ARCH_DOOR), NAME(SHOP_COUNTER), NAME(GALLERY_STAIRS), NAME(COUNTER_RETURN),
    NAME(RIGHT_CHAIR), NAME(CANE_JAR), NAME(OPEN_BASKET), NAME(SHORT_LANDING), NAME(LOW_SHELF),
    NAME(CHEST), NAME(LAB_DRUM)
};
#undef NAME

static unsigned levels(int x,int y)
{
    unsigned mask=0;
    for (int dy=4;dy<16;dy+=8) for (int dx=4;dx<16;dx+=8) {
        SpotGround ground=MapGroundAtSpot((TileSpot){x,y},(Place){dx*STEP_DOT,dy*STEP_DOT});
        if (!ground.level.apart) mask|=1u<<ground.level.height;
    }
    return mask;
}

static unsigned front(int i,int j) { return field_map.tiles[0][j][i]; }
static unsigned back(int i,int j) { return field_map.tiles[1][j][i]; }

static void market(int id,const PlaceRecord *r,const PlaceLayout *layout,ScrollLimits limits)
{
    memset(field_map.tiles,0,sizeof field_map.tiles);
    for (int j=limits.top;j<=limits.bottom;j++) for (int i=limits.left;i<=limits.right;i++)
        for (int l=0;l<2;l++) field_map.tiles[l][j][i]=
            layout_tiles[layout->tiles[l]+j*layout->sizes[l].columns+i];
    for (int j=limits.top;j<=limits.bottom;j++) for (int i=limits.left;i<=limits.right;i++) {
        StallPrint print;
        int width=banquet_width(front,back,i,j);
        if (width)
            printf("%d,%d,0,banquet,%d,%d,%d,%d\n",id,r->layout,i*16,j*16,width*16,(7-width)*16);
        if (balloon_cart(front,back,i,j))
            printf("%d,%d,0,balloon-cart,%d,%d,48,96\n",id,r->layout,i*16,j*16);
        if (stall_print(front,i,j,&print)) {
            printf("%d,%d,0,market-stall,%d,%d,32,%d\n",id,r->layout,i*16,j*16,print.height);
            i++;
        }
    }
}

static bool scan(int id)
{
    const PlaceRecord *r=place_records+id;
    if (r->layout>=PLACE_LAYOUTS) return false;
    const PlaceLayout *layout=place_layouts+r->layout;
    int width=layout->sizes[0].columns,height=layout->sizes[0].rows;
    ScrollLimits limits=r->no_limits ? (ScrollLimits){0,width-1,0,height-1} : r->limits;
    int columns=limits.right-limits.left+1;
    if (columns<1 || limits.top>limits.bottom || width>MAP_SIDE || height>MAP_SIDE ||
        limits.right>=width || limits.bottom>=height || width!=layout->sizes[1].columns ||
        height!=layout->sizes[1].rows || layout->own_2 || layout->half_speed_2) return false;

    if (r->tile_set==0) {
        market(id,r,layout,limits);
        return true;
    }
    if (columns>BAYS) return false;

    /* Some scripts select several different rooms from one tall map.
       Overlap by half a window. Only emit starts in the owned rows. */
    for (int top=limits.top;top<=limits.bottom;top+=BAYS/2) {
        int rows=limits.bottom-top+1;
        bool last=rows<=BAYS;
        /* The plan recognizer requires a nonzero span but never uses
           its magnitude for identification. Do not construct a mesh. */
        RoomTiles map={.width=columns,.height=last ? rows : BAYS,.tile_set=r->tile_set,.span=1};
        for (int j=0;j<map.height;j++) for (int i=0;i<columns;i++) {
            int x=limits.left+i,y=top+j,offset=y*width+x;
            map.front[j][i]=layout_tiles[layout->tiles[0]+offset];
            map.back[j][i]=layout_tiles[layout->tiles[1]+offset];
            field_map.ground[y][x]=ground_kinds[layout_ground[layout->ground+offset]];
            map.levels[j][i]=levels(x,y);
        }
        RoomPlan plan;
        if (!room_plan(&map,&plan)) return false;
        for (int n=0;n<plan.count;n++) {
            Placement f=plan.props[n];
            if (!last && f.y/16>=BAYS/2) continue;
            if (!names[f.kind]) return false;
            printf("%d,%d,%d,%s,%d,%d,%d,%d\n",id,r->layout,r->tile_set,names[f.kind],
                   limits.left*16+f.x,top*16+f.y,f.w,f.h);
        }
        if (last) break;
    }
    return true;
}

int main(int argc,char **argv)
{
    if (argc!=2) {
        fprintf(stderr,"usage: %s path/to/game.dat\n",argv[0]);
        return 2;
    }
    path=argv[1];
    data_load();
    data_bind_field_places();
    data_bind_field_numbers();
    int eligible=0,skipped=0;
    puts("field,layout,tileset,candidate,x,y,width,height");
    for (int id=0;id<PLACES;id++) {
        unsigned set=place_records[id].tile_set;
        if (set!=0 && set!=2 && set!=38) continue;
        eligible++;
        if (!scan(id)) {
            fprintf(stderr,"Check field %d manually. Unsupported bounds, scrolling or plan.\n",id);
            skipped++;
        }
    }
    fprintf(stderr,"%d of %d places use residential or fair sets, %d skipped. Static candidates only.\n",
            eligible,PLACES,skipped);
    return skipped!=0;
}
