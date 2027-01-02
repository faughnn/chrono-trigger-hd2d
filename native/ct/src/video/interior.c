/* Residential tile grammar. Reconstruct the supporting surfaces first,
   then place each fitting from its own evidence on the live backgrounds. */
#include "video/interior.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void place(RoomPlan *p, RoomKind kind, int x, int y, int w, int h)
{
    if (p->count == PROPS) { p->complete=false; return; }
    p->props[p->count++] = (Placement){kind,x*16,y*16,w*16,h*16};
    p->kinds[kind]++;
    if (kind==WINDOW_PANE) p->panes++;
    if (kind==LANTERN_WALL || kind==WRITING_DESK) p->lamps++;
    if (kind==DOOR_MAT) p->thresholds++;
}

static bool sequence(const uint16_t *row, int start, int n)
{
    for (int i=0; i<n; i++) if (row[i]!=start+i) return false;
    return true;
}

/* A high rail can also surround a hole on a single level. Require
   the return joint, a continuous diagonal with a separate walkable
   storey, and connections to both floors. Measure the vertical drop
   independently on intact clapboard columns beneath the long rail. */
static void gallery(const RoomTiles *m,RoomPlan *p,Placement f)
{
    int end=(f.x+f.w)/16,j=(f.y+f.h)/16;
    if (end+1>=m->width || j+5>=m->height || m->front[j][end-1]!=262 ||
        m->front[j+1][end-1]!=258 || m->front[j+1][end]!=321 ||
        m->front[j+1][end+1]!=322 || m->front[j+2][end-1]!=274 ||
        m->front[j+2][end]!=337 || m->front[j+2][end+1]!=338 ||
        !(m->levels[j][end] & (1<<3))) return;
    int n=1;
    while (end-n>0 && j+n+1<m->height && m->back[j+n+1][end-n-1]==319) {
        if (!(m->levels[j+n+1][end-n-1] & (1<<2))) return;
        n++;
    }
    n++; /* The foot post replaces the last diagonal tile. */
    if (n<4 || end-n<1 || j+n+1>=m->height || m->front[j+n][end-n]!=288 ||
        m->front[j+n+1][end-n]!=304 || !(m->levels[j+n][end-n-1] & (1<<3))) return;
    int last=-2, courses=0;
    bool adjoining=false;
    for (int i=f.x/16;i<end;i++) {
        unsigned head=m->back[j][i];
        if (!(m->levels[j-2][i] & (1<<1))) continue;
        int k=j+1;
        if (head==16 && m->back[j+1][i]==32 && m->back[j+2][i]==37) {
            k=j+3; /* Sconce above the continuous skirting. */
        } else if (head>=49 && head<=55) {
            while (k<m->height && m->back[k][i]==head+16*(k-j)) k++;
        }
        if (k-j<3) continue;
        if (courses && courses!=k-j) return;
        courses=k-j;
        if (i==last+1) adjoining=true;
        last=i;
    }
    /* This joint family has a two-tile rail above a three-course
       return. Reject a diagonal that cannot meet that landing. */
    if (!adjoining || courses!=3 || n!=courses+1) return;
    if (p->gallery.rise) { p->complete=false; return; }
    p->gallery=(Gallery){end*16,j*16,courses*16,n*16};
    place(p,GALLERY_STAIRS,end-n,j,n,n+2);
    place(p,RAILING,end,j+1,2,2);
}

/* An opened curtain replaces all three top rows. The window box
   below it identifies the same bay on either side of the change. */
static bool deep_sill(const RoomTiles *m,int x,int y)
{
    int i=x/16,j=y/16;
    return m->back[j][i]==61 || (m->back[j][i]==58 && j+3<m->height &&
           sequence(m->back[j+3]+i,106,3) && m->front[j+3][i]==0 &&
           m->front[j+3][i+1]==0 && m->front[j+3][i+2]==0);
}

/* A counter can turn at either end. Require a matching corner and
   post at the front and an unbroken run back to a cap or skirting. */
static void returns(const RoomTiles *m,RoomPlan *p,Placement f)
{
    int j=f.y/16;
    for (int side=0;side<2;side++) {
        int i=(f.x+side*(f.w-16))/16;
        if (m->back[j][i]!=350+side) continue;
        int k=j;
        while (k>0 && m->back[k-1][i]==346) k--;
        if (k>0 && m->back[k-1][i]==330) k--;
        else if (j-k<2 || k<2 || m->back[k-1][i]!=20 || m->back[k-2][i]!=4) continue;
        place(p,COUNTER_RETURN,i,k,1,j-k);
    }
}

bool room_plan(const RoomTiles *m, RoomPlan *p)
{
    *p=(RoomPlan){.complete=true,.ceiling=m->span};
    if (m->width<1 || m->width>BAYS || m->height<1 || m->height>BAYS || !m->span)
        return p->complete=false;
    for (int j=0; j<m->height; j++) {
        for (int i=0; i<m->width; i++) {
            int w=m->width-i, h=m->height-j;
            const uint16_t *a=m->front[j]+i, *b=m->back[j]+i;
            const uint16_t *below=j+1<m->height ? m->front[j+1]+i : NULL;
            const uint16_t *lower=j+1<m->height ? m->back[j+1]+i : NULL;
            /* Both rows of the counter must agree on orientation. */
            if (h>1 && w>=3 && b[1]==461 && lower[1]==477 &&
                ((b[0]==460 && b[2]==462) || (b[0]==462 && b[2]==460)) &&
                lower[0]==b[0]+16 && lower[2]==b[2]+16)
                place(p,COUNTER,i,j,3,2);
            /* The top is on the backing, with the two end posts on
               the front layer. A gap in either row breaks the run. */
            if (h>1 && (b[0]==350 || b[0]==331) && below[0]==347) {
                int n=1;
                while (n<w && b[n]==332 && lower[n]==348) n++;
                if (n>1 && n<w && below[n]==349 &&
                    (b[n]==351 || (b[0]==350 && b[n]==333)))
                    place(p,SHOP_COUNTER,i,j,n+1,2);
            }
            /* A narrow freestanding surface terminates in an end
               grain instead of turning across the room. */
            if (b[0]==330 && h>=3 && lower[0]==346) {
                int n=2;
                while (n<h && m->back[j+n][i]==346) n++;
                if (n<h && m->back[j+n][i]==329) place(p,COUNTER_RETURN,i,j,1,n+1);
            }
            if (h>1 && b[0]==463 && lower[0]==479) place(p,ICEBOX,i,j,1,2);
            if (h>1 && b[0]==392 && lower[0]==408) place(p,DRAWER,i,j,1,2);
            if (j>0 && h>1 && w>=2 && b[0]==14 && b[1]==15 && a[0]==424 && a[1]==441)
                place(p,WRITING_DESK,i,j,2,2);
            if (j>0 && h>=3 && w>=2 && b[0]==377 && b[1]==378 && lower[0]==393 && lower[1]==394 &&
                m->back[j+2][i]==409 && m->back[j+2][i+1]==410)
                place(p,SHELF,i,j,2,3);
            /* The workshop omits the plinth. Require its two
               upper courses as well as both bases, since 377/378
               alone can also belong to a taller cupboard. */
            if (m->tile_set==38 && h>=3 && w>=2 && sequence(b,361,2) &&
                sequence(lower,377,2) && sequence(m->back[j+2]+i,393,2) &&
                (h==3 || !sequence(m->back[j+3]+i,409,2)))
                place(p,LOW_SHELF,i,j,2,3);
            if (h>1 && b[0]==16 && lower[0]==32) place(p,LANTERN_WALL,i,j,1,2);
            if (h>=3 && ((a[0]==233 && b[0]==101) || (a[0]==234 && b[0]==100)) &&
                lower[0]==b[0]+16 && m->back[j+2][i]==b[0]+32)
                place(p,LANTERN_WALL,i,j,1,3);
            if (h>1 && w>=2 && sequence(b,28,2) && sequence(lower,44,2))
                place(p,WINDOW_PANE,i,j,2,2);
            if (h>=3 && w>=3 && (b[0]==58 || (m->tile_set!=38 && b[0]==61)) && sequence(b,b[0],3) &&
                sequence(lower,b[0]+16,3) && sequence(m->back[j+2]+i,b[0]+32,3))
                place(p,WINDOW_PANE,i,j,3,3);
            if (h>1 && b[0]==430 && lower[0]==446) place(p,WINDOW_PANE,i,j,1,2);
            if (h>=3 && w>=3 && sequence(a,365,3) && below[0]==381 && below[2]==383 &&
                m->front[j+2][i]==397 && m->front[j+2][i+2]==399) {
                /* A foreground divider can replace the last course. */
                if (h>=4 && (sequence(m->front[j+3]+i,413,3) ||
                    (!m->back[j+3][i] && m->front[j+3][i]==123)))
                    place(p,QUILTED_BED,i,j,3,m->front[j+3][i]==123 ? 3 : 4);
            }
            if (h>1 && a[0]==388 && below[0]==404) place(p,CHAIR,i,j,1,2);
            if (h>1 && a[0]==389 && below[0]==405) place(p,STOOL,i,j,1,2);
            if (h>1 && a[0]==387 && below[0]==403) place(p,RIGHT_CHAIR,i,j,1,2);
            /* The same chest can be printed on one plane or both. Its
               opening script advances the front tile from 510 to 511. */
            if (m->tile_set==2 && (a[0]==510 || a[0]==511 ||
                (!a[0] && (b[0]==510 || b[0]==511)))) place(p,CHEST,i,j,1,1);
            if (m->tile_set==38) {
                if ((a[0]==471 || a[0]==344) && (b[0]==161 || b[0]==163))
                    place(p,OPEN_BASKET,i,j,1,1);
                /* A drum may have a second course. A cable running
                   into a counter is not by itself a complete tank. */
                if (h>1 && (a[0]==406 || a[0]==439)) {
                    if (below[0]==422) place(p,LAB_DRUM,i,j,1,2);
                    else if (a[0]==406 && h>2 && below[0]==405 && m->front[j+2][i]==421)
                        place(p,LAB_DRUM,i,j,1,3);
                }
            }
            if (m->tile_set==2 && (a[0]==471 || (a[0]==453 && w>1 && a[1]==471)))
                place(p,OPEN_BASKET,i,j,1,1);
            if (m->tile_set==2 && a[0]==454 && h>=2) {
                int n=1;
                while (n<h && m->front[j+n][i]==470) n++;
                if (n<h && m->front[j+n][i]==469) place(p,CANE_JAR,i,j,1,n+1);
                else if (n>1 && n<h && m->front[j+n][i]==123 && !m->back[j+n][i])
                    place(p,CANE_JAR,i,j,1,n);
            }
            if (h>1 && a[0]==355 && below[0]==371) place(p,SIDE_CHAIR,i,j,1,2);
            if (h>=4 && a[0]==352 && m->front[j+3][i]==400) {
                for (int n=1;n<w && n<=6;n++) {
                    if (a[n]==354 && m->front[j+3][i+n]==402) {
                        place(p,DINING_TABLE,i,j,n+1,4);
                        break;
                    }
                }
            }
            if (h>=3 && a[0]==379 && below[0]==395 && m->front[j+2][i]==411)
                place(p,PLANT_POT,i,j,1,3);
            if (a[0]==455) place(p,BOWL,i,j,1,1);
            if (w>=3 && h>1 && sequence(a,457,3) && sequence(below,473,3)) {
                if (j>=2 && m->front[j-2][i+1]==267 && m->front[j-2][i+2]==423 &&
                    m->front[j-1][i+2]==438) place(p,CLOCK_PANEL,i,j-2,3,3);
                place(p,SOFA_SET,i,j,3,2);
            }
            if (w>=3 && h>=3 && a[0]==260 && below[0]==276 && below[1]==277 &&
                m->front[j+2][i+2]==294 && b[0]==303) place(p,STAIRS_UP,i,j,3,3);
            if (w>=3 && h>=3 && a[2]==258 && below[1]==273 && below[2]==274 &&
                m->front[j+2][i]==288 && b[2]==319) place(p,STAIRS_UP,i,j,3,3);
            /* The script swaps a single top joint when the party
               steps off the landing. The recess and lower rail stay. */
            bool well=w>=3 && h>=4 && (a[0]==270 || a[0]==320) && a[1]==321 &&
                (a[2]==322 || a[2]==271) && (below[0]==264 || below[0]==286) &&
                below[1]==265 && (below[2]==266 || below[2]==287) &&
                m->back[j+2][i+1]==50 && m->front[j+3][i+1]==321 &&
                (m->front[j+3][i]==320 || m->front[j+3][i]==360) &&
                (m->front[j+3][i+2]==322 || m->front[j+3][i+2]==357);
            /* A stair at the edge of a cropped floor has only the
               lower rail and the joint at the back of the recess. */
            if (w>=3 && h>=3 && sequence(below,320,3) && b[1]==50 &&
                lower[1]==284 && (a[2]==262 || a[2]==268) &&
                (lower[2]==278 || lower[2]==319) && m->front[j+2][i]==123)
                place(p,SHORT_LANDING,i,j,3,2);
            if (well) place(p,STAIRS_DOWN,i,j,3,4);
            else if (h>1 && a[0]==320 && below[0]==264) {
                int n=1;
                while (n<w && a[n]==321 && below[n]==265) n++;
                if (n<w && a[n]==322 && below[n]==266) place(p,RAILING,i,j,n+1,2);
            }
            /* The arch may be printed behind a moving leaf. Both
               halves of the leaf change together as the door opens. */
            if (h>=3 && w>=2 && ((a[0]==484 && a[1]==486) || (b[0]==484 && b[1]==486)) &&
                (below[0]==488 || below[0]==489) && below[1]==below[0]+2 &&
                m->front[j+2][i]==below[0]+4 && m->front[j+2][i+1]==below[0]+6)
                place(p,ARCH_DOOR,i,j,2,3);
            if (j>0 && a[0]==237 && b[0]==164) {
                int n=1;
                while (n<w && a[n]==238) n++;
                if (n<w && a[n]==239 && b[n]==164) place(p,DOOR_MAT,i,j,n+1,1);
            }
        }
    }
    for (int i=0,count=p->count;i<count;i++) {
        Placement f=p->props[i];
        if (f.kind==RAILING) gallery(m,p,f);
        if (f.kind==SHOP_COUNTER) returns(m,p,f);
    }
    if (p->lamps+p->panes+p->thresholds>ROOM_LIGHTS) p->complete=false;
    return p->complete;
}

#include "video/village_art.h"

/* A face addresses a rectangle on this instance's live print. Keeping
   the source address separate from the vertices lets a script repaint
   either layer without rebuilding the furniture. */
enum { GROUND=FINISHES, MASONRY, LINING, SETTING, RIM, RAIL_WOOD, FINISH_COUNT };
enum { AS_DRAWN, BACK, BOARDS, VOID, ARCH, DIVIDER };
typedef struct Cut { int x,y,w,h; } Cut;
typedef Point3 Vec;
static const float pi=3.14159265f;
static RoomMesh *out;
static Cut print[FINISH_COUNT];
static int lights, deck;

/* Map coordinates include the painted height of the facade. When a
   deck rises, move it forward by the same span to meet the wall head.
   Keep the source plane separate for the texture and contact maps. */
static int floor_at(Gallery g,int x,int y)
{
    return y<g.lip || (x>=g.joint && y<g.lip+g.rise) ? g.rise : 0;
}

float room_level(const RoomPlan *plan,int x,int y)
{
    Gallery g=plan->gallery;
    if (!g.rise) return 0;
    if (x>=g.joint-g.run && x<g.joint && y>=g.lip && y<g.lip+g.run+16)
        return (x-g.joint+g.run)*(float)g.rise/g.run;
    return floor_at(g,x,y);
}

static bool casting;
static Vec pt(float x,float y,float z) { return (Vec){x,y,z}; }
static Vec sub(Vec a, Vec b) { return pt(a.x-b.x,a.y-b.y,a.z-b.z); }
static uint32_t byte(float v) { return (uint32_t)fminf(255,fmaxf(0,v+.5f)); }
static uint32_t rgba(float r,float g,float b,float a)
{
    return (byte(a)<<24)|(byte(r)<<16)|(byte(g)<<8)|byte(b);
}
static uint32_t address(int x,int y)
{
    return rgba(x>>8,x&255,y>>8,y&255);
}
static void sample(int k,int x,int y,int w,int h)
{
    /* Some upper trims run off the edge of a cropped scroll area. */
    if (x<0) { w+=x; x=0; }
    if (y<0) { h+=y; y=0; }
    if (x+w>out->map.width*16) w=out->map.width*16-x;
    if (y+h>out->map.height*16) h=out->map.height*16-y;
    if (w<=0 || h<=0 || w>255 || h>255) { out->plan.complete=false; return; }
    print[k]=(Cut){x,y,w,h};
}

/* The height and contact maps use field dots, with no camera transform.
   A sloped quilt, table or stair can lie across more than one light. */
static void cast(Vec a,Vec b,Vec c)
{
    Vec p=sub(b,a), q=sub(c,a);
    float det=p.x*q.y-q.x*p.y;
    if (fabsf(det)<.001f) return;
    int x0=fmaxf(0,fminf(a.x,fminf(b.x,c.x))), x1=fminf(DOTS-1,fmaxf(a.x,fmaxf(b.x,c.x)));
    int y0=fmaxf(0,fminf(a.y,fminf(b.y,c.y))), y1=fminf(DOTS-1,fmaxf(a.y,fmaxf(b.y,c.y)));
    for (int j=y0;j<=y1;j++) for (int i=x0;i<=x1;i++) {
        float dx=i+.5f-a.x,dy=j+.5f-a.y;
        float u=(dx*q.y-dy*q.x)/det,v=(dy*p.x-dx*p.y)/det;
        if (u<0 || v<0 || u+v>1) continue;
        unsigned height=byte(a.z+p.z*u+q.z*v);
        uint32_t *pixel=out->sheet[j]+DOTS+i;
        if (height>(*pixel>>16)) *pixel=height<<16;
    }
}

static void panel(int k, Vec a, Vec b, Vec c, Vec d, float u, float v, float r, float s)
{
    unsigned n=out->panels;
    if (n==PANELS) { out->plan.complete=false; return; }
    out->panels++;
    uint32_t *data=out->sheet[RECORDS+n/128]+(n%128)*8;
    a.z+=deck; b.z+=deck; c.z+=deck; d.z+=deck;
    Vec *verts=out->corners[n];
    verts[0]=a; verts[1]=b; verts[2]=c; verts[3]=d;
    Vec p=sub(b,a),q=sub(c,a);
    Vec normal=pt(p.y*q.z-p.z*q.y,p.z*q.x-p.x*q.z,p.x*q.y-p.y*q.x);
    float scale=(normal.y*.8f+normal.z*.6f<0 ? -1 : 1)/
        fmaxf(.001f,sqrtf(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z));
    float nx=normal.x*scale,ny=normal.y*scale,nz=normal.z*scale;
    Cut tex=print[k];
    for (int j=0;j<4;j++) data[j]=rgba(verts[j].x*.5f,verts[j].y*.5f,verts[j].z+32,255);
    data[4]=address(tex.x,tex.y);
    data[5]=rgba(tex.w,tex.h,k==GROUND ? 1 : k==MASONRY ? 2 : k==WINDOW ? 3 :
        k==WALNUT ? 4 : k==LINING ? 5 : k==TABLE_TOP ? 6 :
        k==SETTING ? 7 : k==RIM ? 8 : k==RAIL_WOOD ? 9 : 0,255);
    data[6]=rgba(u,v,r,s);
    data[7]=rgba(255*(.65f+.27f*nz+.12f*nx),255*(.36f*nx-ny+.51f*nz)*.85f,nz*127+128,deck);
    if (k==SETTING || k==RIM) return;
    if (!casting || k==GROUND || k==WINDOW || k==MASONRY || k==LINING) return;
    cast(a,b,c); cast(c,b,d);
}

static void plane(int k,Vec a,Vec b,Vec c,Vec d)
{
    panel(k,a,b,c,d,0,0,64,64);
}
#include "video/joinery.h"

static void cover(int x,int y,int w,int h,int kind)
{
    int left=x<0 ? 0 : x, right=x+w>DOTS ? DOTS : x+w;
    if (right<=left) return;
    for (int row=y<0 ? 0 : y; row<y+h && row<DOTS; row++)
        memset(out->mask[row]+left,kind,(size_t)(right-left));
}

/* The aperture is attached to the wall, with a second record for its
   animated source. A lamp has zero width and no projected shaft. */
static void light(int x,int y,int z,int w,int h)
{
    if (lights>=ROOM_LIGHTS) { out->plan.complete=false; return; }
    uint32_t *data=out->sheet[PAINT+1]+3*lights++;
    data[0]=address(x,y);
    data[1]=rgba(z+deck,w,h,deck);
    /* The camera supplies data[2] each frame. */
}

/* Allow a cell of clearance where the painted headboard overlaps
   the window box. Its posts otherwise end up behind the glass. */
static bool above_bed(int x,int y,int w)
{
    for (int n=0;n<out->plan.count;n++) {
        Placement f=out->plan.props[n];
        if (f.kind==QUILTED_BED && f.y==y && x<f.x+f.w && x+w>f.x) return true;
    }
    return false;
}

static void glass(int x,int y,int w,int h)
{
    bool curtain=w==48 && deep_sill(&out->map,x,y);
    bool kitchen=w==16;
    int base=y+h+16;
    if (w==48 && !curtain && above_bed(x,y+h,w)) base-=8;
    int front=base-(curtain ? 23 : kitchen ? 12 : -1);
    int sill=curtain ? 17 : kitchen ? 22 : w==32 ? 24 : 14;
    int high=curtain ? 49 : kitchen ? 42 : w==32 ? 32 : h-3;
    int centre=x+w/2;
    int top_y=y+(w==48 ? 8 : 0);
    sample(WINDOW,x,top_y,w,h-(w==48 ? 7 : 0));
    light(centre,front,sill,w,high);

    for (int i=0;i<w;i+=2) {
        float a=front+.4f+(i%4 ? .8f : 0), b=front+.4f+(i%4 ? 0 : .8f);
        panel(WINDOW,pt(x+i,a,sill+high),pt(x+i+2,b,sill+high),pt(x+i,a,sill),pt(x+i+2,b,sill),
              64.f*i/w,0,64.f*(i+2)/w,64);
    }
    for (int i=-1;i<=1;i+=2) timber(OAK_WOOD,centre+i*(w/2+1),front,sill,2,4,high);
    casting=false;
    timber(WALNUT,centre,front,high+sill,w+4,4,2);
    casting=true;
    ledge(centre,front+2,sill,w+2,7);
    if (curtain) {
        sample(SILL,x,y+h+4,w,12);
        casework(SILL,centre,front+18,0,w,18,15);
        ledge(centre,front+9,16,w,18);
    }
}

static void seat(int x,int y,RoomKind kind)
{
    bool turned=kind==SIDE_CHAIR || kind==RIGHT_CHAIR;
    int side=kind==RIGHT_CHAIR ? 1 : -1;
    sample(SEAT_PAD,x+1,y+20,13,6);
    sample(RED_CHAIR,x+1,y+3,14,16);
    x+=8; y+=turned ? 26 : 24;
    for (int i=-1;i<=1;i+=2) for (int j=-1;j<=1;j+=2)
        spindle(x+6*i,y+6*j,0,8);
    ledge(x,y,8,14,13);
    top(SEAT_PAD,x,y,8.2f,13,12);
    if (turned) {
        int edge=x+5*side;
        timber(WALNUT,x+6*side,y,8,2,13,19);
        sample(RED_CHAIR,x+(side<0 ? -8 : 3),y-22,5,16);
        inset(RED_CHAIR,edge,y+7,8,5,19);
        sample(RED_CHAIR,x-7,y-23,14,16);
        plane(RED_CHAIR,pt(edge,y-7,27),pt(edge,y+7,27),pt(edge,y-7,8),pt(edge,y+7,8));
    } else if (kind==CHAIR) casework(RED_CHAIR,x,y-5,8,14,2,19);
}

/* A dish on a table is not part of the wood. Both layers must
   agree before separating it. Keep the four corners, skirt and
   any unsupported print on the original surface. */
static bool supporting_print(unsigned b)
{
    return b==353 || (b>=368 && b<=370) || (b>=384 && b<=386) ||
        (b>=329 && b<=333) || b==346 || b==350 || b==351;
}

static void settings(Placement f,float centre,float depth,float base)
{
    const RoomTiles *m=&out->map;
    bool dining=f.kind==DINING_TABLE;
    int rows=dining ? 3 : f.kind==SHOP_COUNTER ? 1 : f.h/16;
    float pitch=depth/rows;
    for (int j=0;j<rows;j++) for (int dx=0;dx<f.w;dx+=16) {
        int x=f.x+dx,y=f.y+16*j,i=x/16,k=y/16;
        int tile=m->front[k][i];
        if (!supporting_print(m->back[k][i]) || out->setting[k][i]) continue;
        float cy=centre-depth/2+pitch*(j+.5f);
        /* Root the pair at its foot. The flowers may overhang
           a floor cell or cross a joint between two worktops. */
        if (tile==468 && m->tile_set==2 && k && m->front[k-1][i]==452) {
            out->setting[k][i]=out->setting[k-1][i]=27;
            if (!supporting_print(m->back[k-1][i])) cover(x,y-16,16,16,BACK);
            sample(SETTING,x,y-16,16,32);
            panel(SETTING,pt(x,cy-2,base+27),pt(x+16,cy-2,base+27),
                  pt(x,cy+1,base),pt(x+16,cy+1,base),0,0,64,64);
            continue;
        }
        if (tile==363 && m->tile_set==2) {
            out->setting[k][i]=15;
            sample(TABLE_PLANT,x+1,y,14,14);
            sample(MOSS,x+2,y+2,10,10);
            vase(LEATHER,x+8,cy,base,5,6);
            rounded(TABLE_PLANT,x+8,cy+1,base,14,15,2);
            foliage(x+8,cy+2,base+7,false);
            continue;
        }
        if (tile<424 || tile>466 || tile==452) continue;
        int rise=tile==464 || tile==466 || tile==437 ? 4 : 2;
        out->setting[k][i]=rise;
        sample(SETTING,x,y,16,16);
        print[RIM]=print[SETTING];
        /* Repeat the original alpha silhouette up to the lip. A
           rectangular side or caster would fill transparent holes. */
        for (int n=1;n<rise;n++) top(RIM,x+8,cy,base+n,16,16);
        top(SETTING,x+8,cy,base+rise,16,16);
    }
}

static void table(int x,int y,int w)
{
    int cx=x+w/2,cy=y+31;
    for (int i=-1;i<=1;i+=2) for (int j=-1;j<=1;j+=2)
        spindle(cx+(w/2-4)*i,cy+23*j,0,14);
    timber(WALNUT,cx,cy,11,w-5,49,4);
    for (int i=0;i<5;i++)
        timber(OAK_WOOD,cx,cy,14+.35f*i,w-2*abs(i-2),52+i*.6f,.37f);
    sample(TABLE_TOP,x+1,y+1,w-2,46);
    top(TABLE_TOP,cx,cy,15.9f,w-2,54);
}

static void counter(int x,int y)
{
    int sink=x+(out->map.back[y/16][x/16]==460 ? 16 : 0);
    int oven=x+(sink==x ? 32 : 0);
    sample(CABINET,sink,y+17,32,14);
    sample(OVEN,oven,y+17,16,14);
    sample(BURNERS,oven,y+1,16,14);
    sample(DRAINBOARD,sink,y+1,32,16);
    casework(CABINET,sink+16,y+31,0,32,22,18);
    casework(OVEN,oven+8,y+31,0,16,22,18);
    ledge(x+24,y+20,19,48,23);
    const float depths[]={8.5f,10,17,31.5f}, heights[]={19.3f,23,19.3f,19.3f};
    const int uv[]={0,8,24,64};
    for (int i=0;i<3;i++) {
        Vec a=pt(sink,y+depths[i],heights[i]),b=pt(sink+32,a.y,a.z);
        Vec c=pt(sink,y+depths[i+1],heights[i+1]),d=pt(sink+32,c.y,c.z);
        panel(DRAINBOARD,a,b,c,d,0,uv[i],64,uv[i+1]);
    }
    top(BURNERS,oven+8,y+20,19.3f,16,23);
}

static void couch(int x,int y)
{
    sample(SOFA,x+7,y+2,34,15);
    sample(SOFA_PAD,x+8,y+17,32,9);
    sample(SOFA_ARM,x+1,y+9,7,17);
    static const float heights[]={17,22,25,25,27,31,27,25,25,22,17};
    timber(WALNUT,x+24,y+20,3,40,17,5);
    for (int i=0;i<10;i++) {
        float u=6.4f*i,f=x+7+3.4f*i,a=heights[i],b=heights[i+1];
        panel(SOFA,pt(f,y+12,a),pt(f+3.4f,y+12,b),pt(f,y+12,9),pt(f+3.4f,y+12,9),u,
              (31-(a+b)*.5f)*3,u+6.4f,64);
        rail(OAK_WOOD,pt(f,y+11.5f,a),pt(f+3.4f,y+11.5f,b),1.6f,2);
    }
    top(SOFA_PAD,x+24,y+20,9,34,16);
    inset(SOFA_PAD,x+24,y+28.65f,4,33,5);
    for (int i=-1;i<=1;i+=2) {
        float u=x+24+i*20;
        timber(LEATHER,u,y+20,3,6,16,12);
        top(SOFA_ARM,u,y+20,15.15f,6,16);
        inset(SOFA_ARM,u,y+28.2f,4,6,11);
        spindle(u,y+27,0,5);
    }
}

static void stairs(int x,int y,bool down,bool short_well)
{
    bool reverse=!down && out->map.front[y/16][x/16+2]==258;
    if (down) {
        /* A short well has no upper balustrade to sample.
           Take the post and tread from the surviving lower row. */
        int rail_y=y+(short_well ? 48 : 0);
        sample(OAK_WOOD,x+10,rail_y+6,24,3);
        sample(WALNUT,x+10,rail_y+8,24,3);
        sample(STAIR_TREAD,x+41,y+38,7,5);
    } else {
        int post=x+(reverse ? 41 : 1);
        sample(OAK_WOOD,post,y+9,6,3);
        sample(WALNUT,post,y+10,6,4);
        sample(STAIR_TREAD,x+(reverse ? 41 : 1),y-10,6,21);
    }
    print[RAIL_WOOD]=print[OAK_WOOD];
    if (down) {
        cover(x,y+32,48,32,VOID);
        for (int i=0;i<7;i++) {
            float z=-2.5f*i;
            timber(WALNUT,x+24,y+34+4*i,z-3,48,4,3);
            top(STAIR_TREAD,x+24,y+34+4*i,z+.2f,48,4);
        }
        timber(WALNUT,x+24,y+64,-20,48,3,20);
        ledge(x+24,y+64,1,48,4);
        if (!short_well) {
            for (int i=0;i<7;i++) spindle(x+3+7*i,y+30,0,15);
            timber(RAIL_WOOD,x+24,y+30,15,46,4,3);
        }
    } else {
        for (int i=0;i<8;i++) {
            int u=x+3+(reverse ? 7-i : i)*6,h=40-5*i;
            timber(WALNUT,u,y+44,0,6,29,h);
            top(STAIR_TREAD,u,y+44,h+.1f,6,29);
            timber(RAIL_WOOD,u+(reverse ? -2.7f : 2.7f),y+44,h-1,1.1f,29,1.2f);
            spindle(u,y+57,h,11);
        }
        rail(RAIL_WOOD,pt(x+3,y+57,reverse ? 16 : 51),pt(x+45,y+57,reverse ? 51 : 16),3,3.5f);
        rail(RAIL_WOOD,pt(x+3,y+57,reverse ? 5 : 40),pt(x+45,y+57,reverse ? 40 : 5),2,3.5f);
    }
    for (int i=0;i<2;i++) {
        int u=x+3+42*i,h=down ? 19 : 56-36*(reverse ? 1-i : i),v=y+(down ? 30 : 57);
        if (short_well) { v=y+60; h=6; }
        timber(WALNUT,u,v,0,5,5,h);
        ledge(u,v,h,7,7);
    }
}

static void desk(int x,int y)
{
    sample(DESK,x,y,32,18);
    sample(OPEN_BOOK,x+1,y+7,13,9);
    sample(DESK_LAMP,x+19,y-6,9,12);
    sample(DESK_CHAIR,x+10,y+25,12,12);
    if (x>=16) sample(TRUNK,x-16,y+1,15,13);
    for (int i=-1;i<=1;i+=2) spindle(x+30,y+18+11*i,0,17);
    bool chest=x>=16 && out->map.front[y/16][x/16-1]==427;
    ledge(x+(chest ? 8 : 16),y+18,17,chest ? 48 : 32,27);
    top(DESK,x+16,y+18,17.1f,32,26);
    if (chest)
        casework(TRUNK,x-8,y+24,17,15,11,11);
    for (int j=0;j<2;j++) {
        float u=x+1+6.5f*j;
        panel(OPEN_BOOK,pt(u,y+15,19-j),pt(u+6.5f,y+15,18+j),pt(u,y+28,19-j),
              pt(u+6.5f,y+28,18+j),j*32,0,(j+1)*32,64);
    }
    vase(BRASS,x+23,y+11,17,4,3);
    rounded(DESK_LAMP,x+23,y+12,18,9,14,2);
    light(x+23,y+13,26,0,0);
    if (y/16+2<out->map.height && sequence(out->map.front[y/16+1]+x/16,390,2) &&
        sequence(out->map.front[y/16+2]+x/16,406,2)) {
        cover(x,y+16,32,32,BACK);
        for (int i=-1;i<=1;i+=2) for (int j=-1;j<=1;j+=2) spindle(x+16+5*i,y+42+5*j,0,8);
        ledge(x+16,y+42,8,13,12);
        casework(DESK_CHAIR,x+16,y+47,5,12,2,16);
    }
}

static void furnish(Placement f)
{
    int x=f.x,y=f.y,w=f.w,h=f.h,c=x+w/2;
    /* Rails use the grain of their own post and handrail. Do not
       carry that stain into the next piece of furniture. */
    Cut oak=print[OAK_WOOD],walnut=print[WALNUT];
    switch (f.kind) {
    case QUILTED_BED:
        /* Keep the two red piping columns on the pillow. The narrow
           folded hem and cushion sides need plain linen, otherwise
           the border repeats in horizontal streaks across the bed. */
        sample(HEADBOARD,x+9,y+8,30,11);
        sample(QUILT,x+9,y+28,30,h==48 ? 19 : 22);
        sample(LINEN_FOLD,x+16,y+19,16,9);
        sample(CUSHION,x+19,y+21,10,5);
        sample(LINEN,x+18,y+32,12,8);
        cover(x,y,w,h,BACK);
        for (int u=x;u<x+w;u+=16) {
            int tile=out->map.back[y/16][u/16];
            if (tile>=106 && tile<=108) cover(u,y,16,16,BOARDS);
        }
        /* Allow the foot posts to clear the last solid floor dot. */
        bed_frame(c,y+(h==48 ? -16 : 0),h==48 ? 6 : 0);
        break;
    case RIGHT_CHAIR: case SIDE_CHAIR: case CHAIR: case STOOL:
        cover(x,y,w,h,BACK);
        seat(x,y,f.kind);
        break;
    case DINING_TABLE:
        cover(x,y,w,h,BACK);
        table(x,y,w);
        settings(f,y+31,54,15.9f);
        break;
    case COUNTER_RETURN: {
        /* Extend to the lip only at a joint. Never carry the
           freestanding end into the neighbouring exit. */
        int depth=h+(out->map.back[(y+h)/16-1][x/16]==329 ? 0 : 10);
        int centre=y+depth/2;
        cover(x,y,w,h,BOARDS);
        timber(WALNUT,c,centre,0,w-2,depth,14);
        ledge(c,centre,15,w,depth);
        sample(TABLE_TOP,x,y,w,h);
        top(TABLE_TOP,c,centre,15.2f,w,depth);
        settings(f,centre,depth,15.2f);
        break;
    }
    case SHOP_COUNTER:
        cover(x,y,w,h,BOARDS);
        sample(CABINET,x,y+16,w,16);
        sample(TABLE_TOP,x,y,w,16);
        casework(CABINET,c,y+31,0,w,22,14);
        ledge(c,y+20,15,w,23);
        top(TABLE_TOP,c,y+20,15.2f,w,23);
        settings(f,y+20,23,15.2f);
        break;
    case COUNTER:
        cover(x,y,w,h,BOARDS);
        counter(x,y);
        break;
    case ICEBOX:
        cover(x,y,w,h,BOARDS);
        sample(FRIDGE,x+1,y+3,13,28);
        sample(FRIDGE_TOP,x,y-8,16,8);
        casework(FRIDGE,c,y+31,0,16,22,32);
        top(FRIDGE_TOP,c,y+20,32.2f,16,22);
        break;
    case DRAWER:
        cover(x,y,w,h,BOARDS);
        sample(DRAWERS,x,y+17,16,14);
        casework(DRAWERS,c,y+31,0,16,22,18);
        ledge(c,y+20,19,16,23);
        if (out->map.front[y/16][x/16]==426) {
            sample(TRUNK,x,y,16,15);
            casework(TRUNK,c,y+26,19,14,11,12);
        }
        break;
    case PLANT_POT:
        cover(x,y,w,h,BACK);
        sample(PLANT,x+1,y+4,13,31);
        sample(LEAVES,x+4,y+6,9,20);
        sample(PLANTER,x+3,y+35,10,10);
        vase(MARBLE,c,y+39,0,6,9);
        rounded(PLANTER,c,y+42,0,11,10,3);
        rounded(PLANT,c,y+39,8,14,39,3);
        foliage(c,y+41,11,true);
        break;
    case CHEST: {
        int upper=out->map.front[y/16][x/16], lower=out->map.back[y/16][x/16];
        bool opened=(upper ? upper : lower)==511;
        cover(x,y,w,h,lower==510 || lower==511 ? BOARDS : BACK);
        /* Split the live bands across the lid and the latching face.
           Only the sides of the box borrow the adjacent wood grain. */
        int hinge=opened ? 8 : 10;
        timber(WALNUT,c,y+9,0,15,10,7);
        sample(TRUNK,x,y+hinge,16,16-hinge);
        inset(TRUNK,c,y+14.2f,0,16,7);
        if (opened) {
            sample(TRUNK,x,y,16,5);
            inset(TRUNK,c,y+4,7,16,6);
            sample(TRUNK,x,y+5,16,3);
            top(TRUNK,c,y+9,7.1f,16,10);
        } else {
            const float z[]={7,9.3f,10,9.3f,7};
            sample(TRUNK,x,y,16,hinge);
            for (int j=0;j<4;j++) {
                float a=y+4+j*2.55f,b=a+2.55f;
                panel(TRUNK,pt(x,a,z[j]),pt(x+16,a,z[j]),pt(x,b,z[j+1]),pt(x+16,b,z[j+1]),
                      0,16*j,64,16*(j+1));
                for (int side=x;side<=x+16;side+=16)
                    plane(WALNUT,pt(side,a,z[j]),pt(side,b,z[j+1]),pt(side,a,7),pt(side,b,7));
            }
        }
        break;
    }
    case LAB_DRUM: {
        /* Bend the full live face around the near half of the unit.
           The socket remains at the foot where the floor cable begins. */
        cover(x,y,w,h,BACK);
        float centre=y+h-7;
        sample(TRUNK,x,y+2,16,10);
        turn(TRUNK,c,centre,0,6,6,h-9,12);
        top(TRUNK,c,centre,h-8,13,12);
        sample(TRUNK,x,y+6,16,h-6);
        for (int j=0;j<8;j++) {
            float a=(j-4)*pi/8,b=(j-3)*pi/8;
            float ax=c+7.7f*sinf(a),bx=c+7.7f*sinf(b);
            float ay=centre+6.6f*cosf(a),by=centre+6.6f*cosf(b);
            panel(TRUNK,pt(ax,ay,h-8),pt(bx,by,h-8),pt(ax,ay,0),pt(bx,by,0),
                  32+32*sinf(a),0,32+32*sinf(b),64);
        }
        break;
    }
    case OPEN_BASKET: case CANE_JAR: {
        Cut leather=print[LEATHER];
        int foot=y+h-6;
        cover(x,y,w,h,BACK);
        sample(LEATHER,x+2,y+h-10,12,8);
        sample(BASKET,x+1,y+h-15,14,11);
        vase(LEATHER,c,foot,0,6,10);
        top(BASKET,c,foot,10,13,10);
        if (f.kind==CANE_JAR) {
            sample(BASKET,x,y,w,h-12);
            inset(BASKET,c,foot,9,w,h-12);
        }
        print[LEATHER]=leather;
        break;
    }
    case BOWL:
        cover(x,y,w,h,BACK);
        sample(FRUIT,x+3,y,10,10);
        vase(LEATHER,c,y+8,0,6,7);
        top(FRUIT,c,y+8,8,11,10);
        rounded(FRUIT,c,y+11,0,14,14,2);
        break;
    case CLOCK_PANEL:
        cover(x,y,w,h,BOARDS);
        sample(WALL_PICTURES,x,y,48,34);
        sample(CLOCK,x+16,y,15,16);
        sample(ROUND_FRAME,x+34,y,11,12);
        sample(FRAMED,x+33,y+18,13,10);
        casework(WALL_PICTURES,c,y+38,4,48,5,42);
        ledge(c,y+35,47,48,6);
        casework(CLOCK,c,y+40,27,15,1.7f,19);
        rounded(ROUND_FRAME,c+15,y+39,30,10,15,1);
        casework(FRAMED,c+15,y+40,13,10,1.7f,12);
        break;
    case SOFA_SET:
        cover(x,y,w,h,BACK);
        couch(x,y);
        break;
    case WRITING_DESK:
        cover(x,y,w,h,BOARDS);
        desk(x,y);
        break;
    case LOW_SHELF:
        cover(x,y,w,h,BOARDS);
        sample(BOOKCASE,x,y+32,32,16);
        sample(SHELVES,x,y,32,32);
        casework(BOOKCASE,c,y+47,0,32,18,16);
        ledge(c,y+38,16,33,19);
        casework(SHELVES,c,y+40,17,32,11,32);
        ledge(c,y+35,50,33,13);
        break;
    case SHELF:
        sample(BOOKCASE,x,y+35,32,13);
        sample(SHELVES,x,y-16,32,28);
        sample(SHIP,x+17,y+17,13,14);
        sample(TYPEWRITER,x+2,y+20,13,12);
        cover(x,y,w,h,BOARDS);
        casework(BOOKCASE,c,y+41,0,32,19,16);
        ledge(c,y+31,17,33,21);
        casework(SHELVES,c,y+20,17,32,9,36);
        ledge(c,y+16,54,33,11);
        for (int i=0;i<2;i++) ledge(c,y+18,19+i*14,32,7);
        if (out->map.front[y/16+1][x/16]==356 && out->map.front[y/16+1][x/16+1]==362) {
            casework(TYPEWRITER,x+8,y+34,17,14,8,11);
            rounded(SHIP,x+23,y+32,17,13,16,2);
        }
        break;
    case WINDOW_PANE:
        glass(x,y,w,h);
        break;
    case LANTERN_WALL:
        /* The flame is already in the wall print. Centre its light
           and bracket on the same upright course. */
        light(c,y+48,2*(out->plan.gallery.rise ? out->plan.gallery.rise : out->plan.ceiling)/3,0,0);
        break;
    case SHORT_LANDING:
        cover(x,y,w,h,VOID);
        stairs(x,y-32,true,true);
        break;
    case STAIRS_UP: case STAIRS_DOWN:
        cover(x,y,w,h,BOARDS);
        stairs(x,y,f.kind==STAIRS_DOWN,false);
        break;
    case GALLERY_STAIRS: {
        Gallery g=out->plan.gallery;
        int rear=y+g.rise,front=rear+g.rise;
        int steps=g.run/8;
        sample(STAIR_TREAD,x+w-31,y+33,6,14);
        sample(OAK_WOOD,x+w+3,y+21,12,3);
        sample(WALNUT,x+w+3,y+24,12,3);
        print[RAIL_WOOD]=print[OAK_WOOD];
        sample(LANDING_WALL,x+w-32,y+h-32,16,16);
        cover(x,rear,w,h-g.rise-16,BOARDS);
        cover(x,y+h-16,16,16,BOARDS);
        for (int i=0;i<steps;i++) {
            int u=x+4+8*i;
            float z=(float)(i+1)*g.rise/steps;
            timber(WALNUT,u,(rear+front)/2-3,0,8,g.rise-6,z);
            for (float a=0;a<z-1;a+=16)
                inset(LANDING_WALL,u,front-5.8f,a,8,fminf(16,z-a));
            top(STAIR_TREAD,u,(rear+front)/2-3,z+.15f,8,g.rise-6);
            timber(RAIL_WOOD,u-3.5f,(rear+front)/2-3,z-1,1,g.rise-6,1.3f);
            spindle(u,front-5,z,15);
        }
        rail(RAIL_WOOD,pt(x,front-5,18),pt(x+w,front-5,18+g.rise),3,4);
        rail(RAIL_WOOD,pt(x,front-5,3),pt(x+w,front-5,3+g.rise),3,4);
        timber(WALNUT,x+3,front-5,0,5,5,23);
        ledge(x+3,front-5,23,7,7);
        break;
    }
    case RAILING:
        cover(x,y,w,h,BACK);
        sample(OAK_WOOD,x+10,y+5,16,3);
        sample(WALNUT,x+10,y+9,16,3);
        print[RAIL_WOOD]=print[OAK_WOOD];
        for (int u=x+4;u<x+w;u+=8) spindle(u,y+26,0,15);
        timber(RAIL_WOOD,c,y+26,15,w,4,3);
        for (int i=-1;i<=1;i+=2) {
            timber(WALNUT,c+i*(w/2-3),y+26,0,5,5,19);
            ledge(c+i*(w/2-3),y+26,20,7,7);
        }
        break;
    case ARCH_DOOR: {
        bool open=out->map.front[y/16+1][x/16]==489;
        /* Leave a half-course under the divider. The door needs
           clearance for an upright pose as the actor steps inside. */
        int height=deck ? h+8 : h;
        sample(LANDING,x,y,w,h);
        cover(x,y,w,h,VOID);
        /* The opening has depth. Recess just the dark interior,
           leaving the arch and jambs at the face of the wall. */
        int back=open ? y+22 : y+h;
        if (open) {
            cover(x,y,w,16,ARCH);
            cover(x,y-16,w,16,DIVIDER);
        }
        float lintel=deck ? height-14 : height*2.f/3;
        panel(LANDING,pt(x,y+h,height),pt(x+w,y+h,height),pt(x,y+h,lintel),pt(x+w,y+h,lintel),
              0,0,64,21);
        /* Only the opening recedes. A solid jamb extended back at
           full height would project through the floor above it. */
        int recess=y+h-back;
        panel(LANDING,pt(x,back,lintel-recess),pt(x+w,back,lintel-recess),
              pt(x,y+h,0),pt(x+w,y+h,0),0,21,64,64);
        if (open)
            panel(LANDING,pt(x,y+h,lintel),pt(x+w,y+h,lintel),
                  pt(x,back,lintel-recess),pt(x+w,back,lintel-recess),28,32,36,48);
        for (int i=-1;i<=1;i+=2) timber(WALNUT,c+15*i,y+h-1,0,2,3,height);
        timber(WALNUT,c,y+h-1,height,w,3,2);
        break;
    }
    case DOOR_MAT:
        light(c,y+4,0,0,1);
        sample(THRESHOLD,x,y-12,w,15);
        top(THRESHOLD,c,y-4,.4f,w,16);
        break;
    case KINDS: break;
    }
    print[OAK_WOOD]=oak;
    print[WALNUT]=walnut;
}

/* The board print is the common material on hidden faces. Prefer a
   completely empty square. Never sample the chair or a window as wood. */
static bool boards(const RoomTiles *map)
{
    static const int candidates[]={163,162,161,179,181,182,183,193,194,195,198,199};
    for (unsigned k=0;k<sizeof candidates/sizeof *candidates;k++) {
        for (int j=0;j<map->height;j++) for (int i=0;i<map->width;i++) {
            if (map->back[j][i]!=candidates[k] || map->front[j][i]) continue;
            out->floor_x=16*i; out->floor_y=16*j;
            for (int n=0;n<FINISH_COUNT;n++) sample(n,16*i,16*j,16,16);
            return true;
        }
    }
    return false;
}

/* The same rear courses also appear behind opaque corner cells.
   Omit these concealed runs before lifting them out of the print. */
static bool cut_edge(unsigned n)
{
    return n==126 || n==127 || (n>=138 && n<=141) || n==206 || n==207;
}

static bool facing(unsigned n)
{
    return (n>0 && n<=133 && n!=14 && n!=15 && n!=30 && n!=31 && n!=46 && n!=47) ||
        (n>=428 && n<=431) || (n>=444 && n<=447) || n==480 || n==481 || n==496 || n==497 ||
        n==269 || n==268 || n==285 || n==284 || n==317 || n==318 || n==377 || n==378;
}

/* Set 38 reuses the curtain and sill numbers as floor under
   workbenches. Even neighbouring numbers can match a pane there. */
static bool course(const RoomTiles *m,int i,int j)
{
    if (cut_edge(m->front[j][i])) return false;
    int n=m->back[j][i];
    if (m->tile_set==38 && ((n>=61 && n<=63) || n==78 || n==95)) return false;
    return facing(n);
}

/* Find continuous rear wall courses. A folded surface uses one shared
   floor line per column. Source art can sit above either side of it. */
static void shell(const RoomTiles *m)
{
    Gallery g=out->plan.gallery;
    int columns[BAYS][BAYS]={0};
    int clipped[BAYS][BAYS]={0};
    for (int i=0;i<m->width;i++) {
        for (int j=0;j<m->height;j++) {
            if (!course(m,i,j)) continue;
            int k=j+1;
            while (k<m->height && k-j<5 && course(m,i,k) && k*16!=g.lip) k++;
            if (k-j>=2) columns[j][i]=(k-j)*16;
            j=k-1;
        }
    }
    for (int n=0;n<out->plan.count;n++) {
        const Placement *f=out->plan.props+n;
        int i=f->x/16,j=f->y/16;
        /* A printed stairwell shows the back of a recess through
           the opening. It cannot be lifted as another rear wall. */
        if (f->kind==SHORT_LANDING) {
            /* The painted recess can be part of an uninterrupted
               wall run beginning ABOVE the detected stair. Terminate
               that run before it closes the well from the front. */
            for (int a=i;a<i+3;a++) for (int b=j-1;b>=0 && j-b<5;b--) {
                int depth=(j-b)*16;
                if (columns[b][a]>depth) clipped[b][a]=columns[b][a]=depth;
            }
        }
        if (f->kind==STAIRS_DOWN || f->kind==SHORT_LANDING || f->kind==CLOCK_PANEL) {
            for (int b=j;b<j+f->h/16;b++)
                for (int a=i;a<i+3;a++) columns[b][a]=0;
        }
        if (f->kind==DRAWER && j>=2 && columns[j-2][i]==32 &&
            m->front[j-1][i]==425 && m->front[j][i]==441)
            columns[j-2][i]=48;
        if (f->kind==STAIRS_UP && j>0) {
            for (int a=i;a<i+3;a++) columns[j-1][a]=45;
        }
        if (f->kind==WINDOW_PANE && f->w==32) {
            for (int a=i;a<i+2;a++) columns[j][a]=48;
        }
        if (f->kind==WINDOW_PANE && f->w==48 && deep_sill(m,f->x,f->y)) {
            for (int a=i;a<i+3;a++) columns[j][a]=39;
        }
        if (f->kind==WINDOW_PANE && f->w==48 && !deep_sill(m,f->x,f->y) &&
            above_bed(f->x,f->y+f->h,f->w)) {
            for (int a=i;a<i+3;a++) columns[j][a]=56;
        }
        if (f->kind==WINDOW_PANE && f->w==16) {
            /* The short window can be at either end of a run of
               overhead cupboards. Stop before a taller neighbouring
               bay or an opening, even on the same rear wall. */
            for (int dir=-1;dir<=1;dir+=2) {
                for (int a=i+dir;a>=0 && a<m->width && columns[j][a];a+=dir) {
                    int tile=m->back[j][a];
                    if (columns[j][a]==48) columns[j][a]=32;
                    if ((tile<428 || tile>431) && tile!=480 && tile!=481) break;
                }
            }
        }
        if (f->kind==LOW_SHELF) {
            for (int a=i;a<i+2;a++) {
                columns[j][a]=0;
                if (j>0 && columns[j-1][a]) columns[j-1][a]=45;
            }
        }
        if (f->kind==WRITING_DESK || f->kind==SHELF) {
            for (int a=i;a<i+2;a++) {
                int start=j;
                while (start && !columns[start][a] && j-start<4) start--;
                if (columns[start][a]) columns[start][a]=f->y-16*start+(f->kind==SHELF ? 11 : -5);
            }
        }
    }
    /* Align the heads of a wall with the supported work surface
       behind the writing desk, including the adjoining drawer. */
    for (int n=0;n<out->plan.count;n++) {
        const Placement *f=out->plan.props+n;
        if (f->kind!=WRITING_DESK) continue;
        int j=f->y/16-2,i=f->x/16;
        if (j<0) continue;
        for (int a=i;a>=0 && columns[j][a];a--) columns[j][a]=27;
    }
    /* The stair cuts through the clapboard print and obscures
       the last course. Complete the wall up to the landing. */
    if (g.rise) {
        for (int i=(g.joint-g.run)/16;i<g.joint/16;i++)
            columns[g.lip/16][i]=g.rise;
    }
    /* Leave floor underneath every fold. If the floor line moves forward
       behind an object, the adjacent unprinted boards close the seam. */
    for (int j=0;j<m->height;j++) for (int i=0;i<m->width;i++) {
        int length=columns[j][i];
        if (!length) continue;
        int x=i*16,y=j*16,base=y+length;
        int source=0;
        while (j+source<m->height && source<5 && course(m,i,j+source)) source++;
        deck=floor_at(g,x,y);
        int height=out->plan.ceiling;
        if (g.rise && (y==g.lip || (x>=g.joint && y==g.lip+g.rise))) {
            height=g.rise;
            source=height/16;
        }
        if (clipped[j][i] || (deck && base==g.lip)) source=length/16;
        if (deck && j>0 && (m->front[j-1][i]==171 || m->front[j-1][i]==188))
            height=length;
        if (!source) continue;
        if (length==56 && m->back[j][i]>=58 && m->back[j][i]<=60) {
            /* Use only the siding where the window itself is lifted. */
            sample(MASONRY,x,y+32,16,16);
        } else if (g.rise && y==g.lip && x>=g.joint-g.run && x<g.joint) {
            /* The nearest unbroken boards from this wall continue
               behind the staircase where the original steps were. */
            int u=i;
            while (u>0 && (m->back[j+2][u]<81 || m->back[j+2][u]>82)) u--;
            sample(MASONRY,u ? u*16 : x,y,16,16*source);
        } else if ((m->back[j][i]==28 || m->back[j][i]==29) && j+2<m->height) {
            /* The raised window covers the upper courses. Underneath,
               only use the skirting, never a second painted window. */
            source=1;
            sample(MASONRY,x,y+32,16,16);
        } else {
            if (length==45 && j+2<m->height) source=3;
            sample(MASONRY,x,y,16,16*source);
        }
        /* Cupboards and windows share the full height of their
           course. Retain the upper moulding on the live print. */
        inset(MASONRY,x+8,base,0,16,height);
        cover(x,y,16,length,VOID);
        if (length<16*source) cover(x,base,16,16*source-length,BOARDS);
        timber(WALNUT,x+8,base-1,height-2,16,4,2);
        /* Connect changes in setback with vertical end panels. */
        for (int side=0;side<2;side++) {
            int adj=i+(side ? 1 : -1),next=0;
            if (adj>=0 && adj<m->width)
                for (int row=j>3 ? j-3 : 0;row<m->height && row<=j+3;row++)
                    if (columns[row][adj] && floor_at(g,adj*16,row*16)==deck) next=16*row+columns[row][adj];
            if (next && next<=base) continue;
            int edge=x+side*16;
            int end=next ? next : base+21;
            sample(LINING,x,y,16,16*source);
            plane(LINING,pt(edge,base,height),pt(edge,end,height),pt(edge,base,0),pt(edge,end,0));
            timber(WALNUT,edge,base,0,2,3,height);
            timber(WALNUT,edge,end,0,2,3,height);
            if (!next && (adj<0 || adj>=m->width || !m->back[j][adj])) {
                int row=(base+15)/16;
                while (row<m->height && m->back[row][i] && m->front[row][i]!=123 &&
                       !cut_edge(m->front[row][i]) &&
                       (adj<0 || adj>=m->width || !m->back[row][adj] ||
                        cut_edge(m->front[row][adj]))) row++;
                int depth=row*16-base;
                if (depth>24) {
                    timber(WALNUT,edge,base+depth/2,-6,3,depth,11);
                    timber(OAK_WOOD,edge,base+depth/2,5,3.4f,depth,1);
                }
            }
        }
    }
    for (int j=1;j<m->height;j++) for (int i=0;i<m->width;i++) {
        if (m->front[j][i]!=123 || !m->back[j-1][i]) continue;
        int x=i*16+8,y=j*16;
        deck=floor_at(g,x,y);
        timber(WALNUT,x,y-1,-9,16,2,9);
        timber(OAK_WOOD,x,y,-2,16,1,2);
    }
    /* Short strips keep the source coordinates exact on wide maps. */
    for (int y=0;y<m->height*16;) {
        int h=m->height*16-y;
        if (h>128) h=128;
        if (y<g.lip && y+h>g.lip) h=g.lip-y;
        if (y<g.lip+g.rise && y+h>g.lip+g.rise) h=g.lip+g.rise-y;
        for (int x=0;x<m->width*16;) {
            int w=m->width*16-x;
            if (w>128) w=128;
            if (x<g.joint && x+w>g.joint) w=g.joint-x;
            deck=floor_at(g,x,y);
            sample(GROUND,x,y,w,h);
            top(GROUND,x+w/2,y+h/2,0,w,h);
            x+=w;
        }
        y+=h;
    }
}

bool room_build(RoomMesh *mesh,const RoomTiles *map)
{
    out=mesh;
    out->map=*map;
    out->panels=0;
    if (!room_plan(map,&out->plan) || !boards(map)) return false;
    /* Never flatten an unresolved multi-storey hall. */
    if (map->height>20 && !out->plan.gallery.rise) {
        out->plan.complete=false;
        return false;
    }
    lights=0;
    memset(out->sheet,0,sizeof out->sheet);
    memset(out->mask,0,sizeof out->mask);
    memset(out->setting,0,sizeof out->setting);
    for (int i=0;i<out->plan.count;i++) {
        Placement f=out->plan.props[i];
        if (f.kind!=WINDOW_PANE) continue;
        int lintel=f.w==48 && deep_sill(map,f.x,f.y) ? 66 : f.w==16 ? 64 : f.w==32 ? 56 : f.h+11;
        if (out->plan.ceiling<lintel) out->plan.ceiling=lintel;
    }
    casting=false;
    shell(map);
    casting=true;
    for (int i=0;i<out->plan.count;i++) {
        Placement f=out->plan.props[i];
        deck=floor_at(out->plan.gallery,f.x+f.w/2,f.y);
        furnish(f);
    }
    return out->plan.complete && lights==out->plan.panes+out->plan.lamps+out->plan.thresholds;
}

void room_reveal(RoomMesh *m)
{
    for (int y=0;y<m->map.height*16;y++) for (int x=0;x<m->map.width*16;x++) {
        uint32_t dot=m->sheet[y][x];
        unsigned value=(dot>>16)&255;
        uint32_t priority=dot&0xff000000u;
        /* A cut edge has its own solid depth. Leaving the original
           top strip on the high plane can slice the lifted wall. */
        if (!m->map.back[y/16][x/16] && m->map.front[y/16][x/16]==155)
            priority=0x40000000;
        switch (m->mask[y][x]) {
        case AS_DRAWN: case DIVIDER: break;
        case ARCH:
        case VOID: value=0; break;
        case BACK: {
            unsigned tile=m->map.back[y/16][x/16];
            bool cloth=tile==353 || (tile>=368 && tile<=370) || (tile>=384 && tile<=386) || tile==382 || tile==398;
            value=cloth ? 0 : (dot>>8)&255;
            priority=0x40000000;
            if (value) break;
        }
        /* fall through */
        case BOARDS:
            value=(m->sheet[m->floor_y+y%16][m->floor_x+x%16]>>8)&255;
            priority=0x40000000;
            break;
        }
        m->sheet[y][x]=priority|(dot&0xffff00u)|value;
    }
}

/* In a doorway the actor can occupy the same projected position
   on both sides of the wall. The two high courses still mask pose
   pixels in the original coordinates, including the cut between rooms. */
bool room_overhead(const RoomMesh *m,int x,int y)
{
    if ((unsigned)x>=DOTS || (unsigned)y>=DOTS) return false;
    int mask=m->mask[y][x];
    return (mask==ARCH || mask==DIVIDER) && (m->sheet[y][x]>>24)>128 &&
           (m->sheet[y][x]&0xff0000u);
}

/* Identify the support from the two-dimensional foot position. The
   playable aisle and the tiles behind the register stay at floor level. */
float room_support(const RoomPlan *plan, int x, int y)
{
    float z=room_level(plan,x,y);
    for (int i=0;i<plan->count;i++) {
        Placement f=plan->props[i];
        int u=x-f.x,v=y-f.y;
        if (f.kind==QUILTED_BED && u>1 && u<41 && v>=f.h-48 && v<f.h-2)
            return z+14*fminf(1,(u-1)/12.f);
        if (f.kind==COUNTER_RETURN && u>=0 && u<f.w && v>=0 && v<f.h) return z+15.2f;
        if (f.kind==SHOP_COUNTER && u>=0 && u<f.w && v>=9 && v<20)
            return z+15.2f;
    }
    return z;
}
