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
    /* Both pillows sample the centre tile, including the two seam
       columns. Nothing on the plain fold can use that print. */
    int pillows=0;
    for (unsigned n=0;n<mesh.panels;n++) {
        const uint32_t *p=mesh.sheet[RECORDS+n/128]+(n%128)*8;
        if ((p[5]>>8 & 65535)!=(16*256+9)) continue;
        int x=(p[4]>>8)&65535,y=(p[4]>>24)+256*(p[4]&255);
        assert((x==80 && y==99) || (x==288 && y==131));
        pillows++;
    }
    assert(pillows==2);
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

static void casement(void)
{
    RoomTiles m=tiles();
    for (int closed=1;closed>=0;closed--) {
        for (int j=0;j<4;j++) for (int i=0;i<3;i++)
            m.back[2+j][4+i]=58+3*closed+16*j+i;
        assert(room_build(&mesh,&m));
        assert(mesh.plan.panes==1 && mesh.plan.ceiling==66);
        assert((mesh.sheet[PAINT+1][0]>>24)==73);
    }
    /* Some of the print overlaps a bed. The window needs a cell
       of setback only when the full headboard can be lifted. */
    for (int j=0;j<4;j++) for (int i=0;i<3;i++)
        m.front[5+j][4+i]=365+16*j+i;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.panes==1 && mesh.plan.ceiling==59);
    assert(mesh.plan.kinds[QUILTED_BED]==1);
    assert((mesh.sheet[PAINT+1][0]>>24)==89);
    m.front[7][6]=0;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[QUILTED_BED]);
    assert((mesh.sheet[PAINT+1][0]>>24)==97);
    m.front[1][12]=234;
    for (int k=0;k<3;k++) m.back[1+k][12]=100+16*k;
    assert(room_build(&mesh,&m) && mesh.plan.lamps==1);
    m.back[3][12]=0;
    assert(room_build(&mesh,&m) && !mesh.plan.lamps);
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

static void gallery(int end,int j)
{
    RoomTiles m=tiles();
    m.height=31;
    for (int i=end-7;i<end;i++) {
        int joint=i==end-7 ? 0 : i==end-1 ? 2 : 1;
        m.front[j-2][i]=320+joint;
        m.front[j-1][i]=264+joint;
        m.levels[j-2][i]=1<<1;
    }
    for (int i=end-7;i<end-5;i++)
        for (int k=0;k<3;k++) m.back[j+k][i]=50+16*k;
    m.front[j][end-1]=262;
    m.front[j+1][end-1]=258;
    m.front[j+2][end-1]=274;
    for (int i=0;i<2;i++) {
        m.front[j+1][end+i]=321+i;
        m.front[j+2][end+i]=337+i;
        m.back[j+2+i][end-2-i]=319;
        m.levels[j+2+i][end-2-i]=1<<2;
    }
    m.levels[j][end]=1<<3;
    m.front[j+4][end-4]=288;
    m.front[j+5][end-4]=304;
    m.levels[j+4][end-5]=1<<3;
    RoomPlan *p=&mesh.plan;
    assert(room_build(&mesh,&m));
    assert(p->kinds[GALLERY_STAIRS]==1 && p->kinds[RAILING]==2);
    assert(p->gallery.rise==48 && p->gallery.run==64);
    int x=end*16,y=j*16;
    assert(room_support(p,x-96,y-1)==48);
    assert(room_support(p,x-96,y)==0);
    for (int u=0;u<=64;u+=4) assert(room_support(p,x-64+u,y+40)==u*3/4);
    assert(room_support(p,x+8,y+47)==48);
    assert(room_support(p,x+8,y+48)==0);
    assert(room_support(p,x-8,y+88)==0);
    m.levels[j+3][end-3]=1<<1;
    assert(!room_build(&mesh,&m));
    assert(!p->gallery.rise);
    m.levels[j+3][end-3]=1<<2;
    m.front[j+2][end]=0;
    assert(!room_build(&mesh,&m));
    m.front[j+2][end]=337;
    m.levels[j][end]=1<<1;
    assert(!room_build(&mesh,&m));
    m.levels[j][end]=1<<3;
    m.back[j+2][end-7]=0;
    assert(!room_build(&mesh,&m));
    for (int k=0;k<3;k++) m.back[j+k][end-4]=50+16*k;
    assert(!room_build(&mesh,&m)); /* Two isolated columns. */
    m.back[j][end-5]=16;
    m.back[j+1][end-5]=32;
    m.back[j+2][end-5]=37;
    assert(room_build(&mesh,&m)); /* Continuous skirting under a lamp. */
}

static void door(void)
{
    RoomTiles m=tiles();
    for (int i=0;i<2;i++) m.back[2][4+i]=484+2*i;
    for (int open=0;open<=1;open++) {
        for (int j=0;j<2;j++) for (int i=0;i<2;i++)
            m.front[3+j][4+i]=488+open+4*j+2*i;
        assert(room_build(&mesh,&m));
        assert(mesh.plan.kinds[ARCH_DOOR]==1);
        mesh.sheet[32][66]=0xff090600;
        mesh.sheet[32][67]=0x40090600;
        mesh.sheet[32][68]=0xff000000;
        mesh.sheet[31][66]=0xff030100;
        room_reveal(&mesh);
        assert(room_overhead(&mesh,66,32)==open);
        assert(room_overhead(&mesh,66,31)==open);
        assert(!room_overhead(&mesh,67,32));
        assert(!room_overhead(&mesh,68,32));
        assert(!room_overhead(&mesh,-1,32));
    }
    m.front[4][5]--;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[ARCH_DOOR]);
}

static void shop_turn(int x,int y,bool right)
{
    RoomTiles m=tiles();
    m.tile_set=2;
    int corner=x+(right ? 3 : 0);
    m.back[y][x]=right ? 331 : 350;
    m.back[y][x+3]=right ? 351 : 333;
    m.front[y+1][x]=347;
    m.front[y+1][x+3]=349;
    for (int i=1;i<=2;i++) {
        m.back[y][x+i]=332;
        m.back[y+1][x+i]=348;
    }
    m.back[y-1][corner]=m.back[y-2][corner]=346;
    if (right) {
        m.back[y-3][corner]=20;
        m.back[y-4][corner]=4;
    } else m.back[y-3][corner]=330;
    m.front[y-1][corner]=452;
    m.front[y][corner]=468;
    m.front[y][x+1]=464;
    m.front[y][x+2]=72;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[COUNTER_RETURN]==1);
    assert(room_support(&mesh.plan,corner*16+8,y*16-4)>15);
    assert(mesh.setting[y-1][corner]==27 && mesh.setting[y][corner]==27);
    assert(mesh.setting[y][x+1]==4 && !mesh.setting[y][x+2]);
    /* Damage the joint and then the print. Neither the old support
       height nor either half of the bouquet may survive a rebuild. */
    m.back[y-2][corner]=0;
    m.front[y-1][corner]=0;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[SHOP_COUNTER]==1 && !mesh.plan.kinds[COUNTER_RETURN]);
    assert(!mesh.setting[y-1][corner] && !mesh.setting[y][corner]);
    assert(!room_support(&mesh.plan,corner*16+8,y*16-4));
}

static void counter_ends(void)
{
    RoomTiles m=tiles();
    m.tile_set=2;
    for (int i=3;i<=7;i+=4) {
        m.back[2][i]=330;
        m.back[3][i]=346;
        m.back[4][i]=i==3 ? 350 : 351;
        m.front[5][i]=i==3 ? 347 : 349;
    }
    for (int i=4;i<7;i++) {
        m.back[4][i]=332;
        m.back[5][i]=348;
    }
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[SHOP_COUNTER]==1 && mesh.plan.kinds[COUNTER_RETURN]==2);
    m.back[4][3]=329;
    m.front[3][3]=452;
    m.front[4][3]=468;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[SHOP_COUNTER] && mesh.plan.kinds[COUNTER_RETURN]==1);
    assert(mesh.setting[4][3]==27 && !room_support(&mesh.plan,56,80));
    m.back[3][3]=0;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[COUNTER_RETURN] && !mesh.setting[4][3]);
}

static void cut_landing(void)
{
    RoomTiles m=tiles();
    m.tile_set=2;
    int x=4,y=6;
    for (int i=x;i<x+3;i++) {
        m.back[y-2][i]=m.back[y-1][i]=m.back[y][i]=50;
        m.front[y+1][i]=320+i-x;
        m.front[y+2][i]=123;
        m.back[y+2][i]=0;
    }
    m.front[y][x+2]=262;
    m.back[y+1][x+1]=284;
    m.back[y+1][x+2]=278;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[SHORT_LANDING]==1);
    /* No column can project a full-height wall through the well. */
    for (unsigned n=0;n<mesh.panels;n++) for (int i=0;i<4;i++) {
        Point3 p=mesh.corners[n][i];
        if (p.x>x*16+3 && p.x<(x+3)*16-3 && p.y>y*16+1 && p.y<(y+2)*16) assert(p.z<30);
    }
    m.front[y+2][x]=0;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[SHORT_LANDING]);
}

static void loose_fittings(void)
{
    RoomTiles m=tiles();
    m.tile_set=2;
    m.front[4][3]=454;
    m.front[5][3]=470;
    m.front[6][3]=469;
    m.front[5][5]=453;
    m.front[5][6]=471;
    m.front[3][11]=387;
    m.front[4][11]=403;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[RIGHT_CHAIR]==1 && mesh.plan.kinds[OPEN_BASKET]==2);
    assert(mesh.plan.kinds[CANE_JAR]==1);
    m.front[6][3]=123;
    m.back[6][3]=0;
    m.front[4][11]=0;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[CANE_JAR]==1 && !mesh.plan.kinds[RIGHT_CHAIR]);
    m.tile_set=38;
    assert(room_build(&mesh,&m));
    /* Set 38 shares the single basket on boards. Neither the paired
       left half nor the residential jar carries over to the workshop. */
    assert(!mesh.plan.kinds[CANE_JAR] && mesh.plan.kinds[OPEN_BASKET]==1);
    m.back[5][6]=0;
    assert(room_build(&mesh,&m) && !mesh.plan.kinds[OPEN_BASKET]);
    for (int k=0;k<3;k++) for (int i=0;i<2;i++) m.back[3+k][12+i]=361+16*k+i;
    assert(room_build(&mesh,&m));
    assert(mesh.plan.kinds[LOW_SHELF]==1 && !mesh.plan.kinds[SHELF]);
    m.back[6][12]=409;
    m.back[6][13]=410;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[LOW_SHELF] && mesh.plan.kinds[SHELF]==1);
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

static void chests_and_drums(void)
{
    RoomTiles m=tiles();
    m.tile_set=2;
    m.front[3][3]=m.back[3][3]=510;
    m.back[3][5]=510;
    m.front[4][7]=511;
    m.front[4][8]=233;
    m.back[4][8]=510;
    assert(room_build(&mesh,&m) && mesh.plan.kinds[CHEST]==3);
    unsigned panels=mesh.panels;
    m.front[3][3]=511;
    assert(room_build(&mesh,&m) && mesh.plan.kinds[CHEST]==3);
    assert(mesh.panels!=panels);
    m.tile_set=38;
    m.front[3][10]=m.front[3][11]=406;
    m.front[4][10]=m.front[4][11]=405;
    m.front[5][10]=421;
    m.front[5][11]=405; /* cable behind a counter */
    m.front[6][13]=439;
    m.front[7][13]=422;
    m.back[7][15]=161;
    m.front[7][15]=344;
    m.front[7][16]=471;
    assert(room_build(&mesh,&m));
    assert(!mesh.plan.kinds[CHEST] && mesh.plan.kinds[LAB_DRUM]==2);
    assert(mesh.plan.kinds[OPEN_BASKET]==2);
    m.front[5][10]=m.front[7][13]=0;
    assert(room_build(&mesh,&m) && !mesh.plan.kinds[LAB_DRUM]);
}

int main(void)
{
    chests_and_drums();
    kitchen(1,2,false);
    kitchen(18,6,true);
    bedroom();
    casement();
    landing();
    gallery(9,8);
    gallery(18,19);
    door();
    shop();
    shop_turn(1,5,false);
    shop_turn(16,10,true);
    counter_ends();
    cut_landing();
    loose_fittings();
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
