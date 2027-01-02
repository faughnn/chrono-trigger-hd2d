/* A synthetic room. No location number, field script or game data. */
#include "video/interior.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static RoomMesh mesh;

static RoomTiles tiles(void)
{
    RoomTiles map={.width=22,.height=14,.span=56};
    for (int j=0;j<map.height;j++)
        for (int i=0;i<map.width;i++) map.back[j][i]=163;
    return map;
}

static void kitchen(int x,int y,bool reverse)
{
    RoomTiles m=tiles();
    for (int i=0;i<3;i++) {
        unsigned n=reverse ? 2-i : i;
        m.back[y][x+i]=460+n;
        m.back[y+1][x+i]=476+n;
    }
    m.back[y-2][x]=430;
    m.back[y-1][x]=446;
    m.back[y-2][x+2]=430;
    m.back[y-1][x+2]=446;
    m.front[y+3][x]=388;
    m.front[y+4][x]=404;
    assert(room_build(&mesh,&m));
    RoomPlan *p=&mesh.plan;
    assert(p->panes==2 && p->ceiling==64);
    assert(p->kinds[COUNTER]==1 && p->kinds[CHAIR]==1);
    assert(p->props[2].x==x*16 && p->props[2].y==y*16);
    assert(mesh.panels>100 && mesh.panels<PANELS);
    int oven=16*(x+(reverse ? 2 : 0));
    int back=y*16+20;
    assert((mesh.sheet[back][DOTS+oven+7]>>16)>=19);
    int chair=(y+3)*16;
    int col=x*16;
    /* Remove a high chair print, revealing the live lower colour.
       Another high pixel beside it must keep both pigment and priority. */
    mesh.sheet[chair][col]=0xff090600;
    mesh.sheet[chair][col-1]=0xff030100;
    room_reveal(&mesh);
    assert(mesh.sheet[chair][col]==0x40090606);
    assert(mesh.sheet[chair][col-1]==0xff030103);
    mesh.sheet[chair][col]=0xff090700;
    room_reveal(&mesh);
    assert(mesh.sheet[chair][col]==0x40090707);
    m.back[y+1][x+1]=0;
    m.front[y+4][x]=0;
    assert(room_build(&mesh,&m));
    assert(!p->kinds[CHAIR] && !p->kinds[COUNTER]);
    assert(!mesh.mask[chair][col]);
    assert(!(mesh.sheet[back][DOTS+oven+7]>>16));
}

static void bedroom(void)
{
    RoomTiles m=tiles();
    for (int j=0;j<4;j++) for (int i=0;i<3;i++) {
        m.front[j+5][i+4]=365+j*16+i;
        m.front[j+7][i+17]=365+j*16+i;
        if (j<3) m.back[j+1][i+4]=61+j*16+i;
    }
    assert(room_build(&mesh,&m));
    assert(mesh.plan.ceiling==66 && mesh.plan.panes==1);
    m.tile_set=38;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.panes && mesh.plan.ceiling==56);
    assert(!mesh.mask[16][64]);
    m.tile_set=2;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[QUILTED_BED]==2);
    assert(room_support(&mesh.plan,88,120)==14);
    assert(room_support(&mesh.plan,296,152)==14);
    assert(!room_support(&mesh.plan,63,120));
    assert((mesh.sheet[120][DOTS+88]>>16)>=15);
    assert((mesh.sheet[152][DOTS+296]>>16)>=15);
    m.front[6][4]=0;
    m.back[3][5]=0;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[QUILTED_BED]==1);
    assert(!mesh.plan.panes && mesh.plan.ceiling==56);
    assert(!mesh.mask[120][88]);
}

static void landing(void)
{
    RoomTiles m=tiles();
    int x=4,y=6;
    for (int i=0;i<3;i++) {
        m.front[y][x+i]=320+i;
        m.front[y+1][x+i]=264+i;
        m.front[y+3][x+i]=320+i;
        m.back[y+2][x+i]=50;
    }
    m.front[y][x]=270;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[STAIRS_DOWN]==1);
    unsigned count=mesh.panels;
    m.front[y][x]=320;
    assert(room_build(&mesh,&m));
    assert(mesh.panels==count);
    assert(mesh.plan.kinds[STAIRS_DOWN]==1 && !mesh.plan.kinds[RAILING]);
    m.front[y+3][x+1]=0;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[STAIRS_DOWN] && mesh.plan.kinds[RAILING]==1);
    m.height=31;
    assert(!room_build(&mesh,&m));
}

static void shop(void)
{
    RoomTiles m=tiles();
    m.back[3][2]=350;
    m.front[4][2]=347;
    for (int i=3;i<7;i++) {
        m.back[3][i]=332;
        m.back[4][i]=348;
    }
    m.back[3][7]=333;
    m.front[4][7]=349;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[SHOP_COUNTER]==1);
    assert(room_support(&mesh.plan,80,63)>15);
    assert(!room_support(&mesh.plan,80,47));
    assert(!room_support(&mesh.plan,80,80));
    assert(!room_support(&mesh.plan,31,63));
    m.back[4][6]=0;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[SHOP_COUNTER]);
}

int main(void)
{
    kitchen(1,2,false);
    kitchen(18,6,true);
    bedroom();
    landing();
    shop();
    RoomTiles m=tiles();
    m.width=BAYS+1;
    assert(!room_build(&mesh,&m));
    m=tiles();
    m.span=0;
    assert(!room_build(&mesh,&m));
    m=tiles();
    memset(m.back,0,sizeof m.back);
    assert(!room_build(&mesh,&m));
    m=tiles();
    memset(m.front,0,sizeof m.front);
    for (int i=0;i<m.width;i++) {
        m.back[1][i]=430;
        m.back[2][i]=446;
    }
    assert(!room_build(&mesh,&m));
    puts("Interior geometry and live backing OK");
    return 0;
}
