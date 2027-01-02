#ifndef CT_MARKET_H
#define CT_MARKET_H
#define CT_MARKET_SETTINGS 1

#include <stdbool.h>

/* The live renderer and static survey supply the same bounded tile
   readers for the fair tileset. Zero denotes a cell outside the window. */
typedef unsigned (*MarketTile)(int column,int row);
enum { CANDY_CLOTH, GOODS_CLOTH, SIDE_FOLD };
typedef struct StallPrint {
    int cloth,height,goods,rows;
} StallPrint;

/* The normal valance repeats the top two tiles one course lower.
   Side-facing stalls can share the fold between two lengths of cloth.
   Validate both columns so a script or a neighbouring tile cannot leave
   half a 3D canopy floating over its painted counterpart. */
static int awning(unsigned a, unsigned b, unsigned c, unsigned d)
{
    if ((a == 14 || a == 46) && (b == 15 || b == 47) && c == a+16 && d == b+16)
        return b == 15 ? CANDY_CLOTH : GOODS_CLOTH;
    if (b != a+1 || d != c+1) return -1;
    if (a == 10 && c == 26) return SIDE_FOLD;
    if (a == 76 && c == 92) return GOODS_CLOTH;
    if ((a == 74 || a == 122) && c == 90) return GOODS_CLOTH;
    if (a == 124 && c == 92) return SIDE_FOLD;
    return -1;
}

/* Find the foot independently of the canopy colour. Some displays
   have two rows of goods and some have a third row of fabric instead. */
static bool stall_print(MarketTile tile,int i,int j,StallPrint *print)
{
    unsigned a=tile(i,j);
    if (!a || i+1>=64 || j+3>=64) return false;
    int cloth=awning(a,tile(i+1,j),tile(i,j+1),tile(i+1,j+1));
    if (cloth<0) return false;
    unsigned next=tile(i,j+2);
    int seam=(next==42 || next==106 || next==108) ? 3 : 2;
    if (seam==3 && tile(i+1,j+2)!=next+1) return false;
    for (int foot=3;foot<=4 && j+foot<64;foot++) {
        unsigned rail=tile(i,j+foot);
        if ((rail==486 || rail==488) && tile(i+1,j+foot)==rail+1) {
            if (seam>=foot) return false;
            *print=(StallPrint){cloth,16*(foot+1),16*seam,16*(foot-seam)};
            return true;
        }
    }
    return false;
}

/* The long tables have a centre column. A shorter one uses the same
   corner tiles with its end posts side by side and a second middle row. */
static inline int banquet_width(MarketTile tile,MarketTile lower,int i,int j)
{
    if (i<0 || j<1 || i+1>=64 || j+3>=64 || lower(i,j)!=320) return 0;
    int width=lower(i+1,j)==321 ? 3 : 2;
    int height=6-width;
    if (i+width>64 || j+height>=64) return 0;
    for (int u=0;u<width;u++) {
        unsigned end=u==width-1 ? 2 : u;
        if (tile(i+u,j+height)!=368+end) return 0;
        for (int k=0;k<height;k++) {
            int row=!k ? 0 : k==height-1 ? 2 : 1;
            if (lower(i+u,j+k)!=320u+16*row+end) return 0;
        }
    }
    return width;
}

/* The same pots and balloon occur without a cart. Require the axle,
   the complete front and the boards underneath both pots. Leave the
   neighbouring paving and loose pot outside the print alone. */
static bool balloon_cart(MarketTile tile,MarketTile lower,int i,int j)
{
    if (i+2>=64 || j+5>=64) return false;
    if (tile(i,j+4)!=506) return false;
    for (int u=0;u<3;u++) {
        if (tile(i+u,j+4)!=506u+u || tile(i+u,j+5)!=493u+u) return false;
        if (u==2) continue;
        if (tile(i+1+u,j)!=101u+u || tile(i+1+u,j+1)!=117u+u ||
            tile(i+u,j+2)!=359u-u || tile(i+u,j+3)!=375u-u ||
            lower(i+u,j+3)!=490u+u) return false;
    }
    return tile(i+2,j+3)==492;
}

#endif
