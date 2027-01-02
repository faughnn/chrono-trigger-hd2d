/* A recording renderer for village.c. No cartridges or graphics device required. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "video/house.h"
#include "video/figure.h"
#include "video/village.h"
#include "video/village_art.h"

static unsigned created, capacity[64], writes, instances;
static uint32_t ground[464 * 928];
#define DOT(x, y) ground[(y) * 928 + (x)]
static bool left_table, right_table, used[64][FINISHES];
static unsigned bell_models, logs, basins, benches, carts, stalls;
static bool missing_rail, full_shelf, no_print;
static unsigned servings, dishes, side_tables;
static bool check_border;
static unsigned moved_tree, rear_tree;
static int location;
static unsigned front[64][64], back[64][64], roof_count;
static int roof_x, roof_y;
static bool missing_support;

static bool support(int x, int y)
{
    assert(x>=0 && x<128 && y>=0 && y<128);
    return !(missing_support && x==roof_x/8 && y==43);
}
static unsigned room_mesh[3];
static uint32_t art[ART_WIDTH * (ART_HEIGHT + 1)];

/* Simulate the indexed layer of a field. High priority and other channels
   must never be mistaken for part of the colour index. */
static uint32_t field_dot(int x, int y)
{
    assert(x >= 0 && x < 1024 && y >= 0 && y < 1024);
    return 0xff00a000u | ((x + 13 * y) & 127) << 16;
}

static uint32_t sample(int kind, int u, int v)
{
    const uint32_t *entry = art + ART_DIRECTORY + 2 * kind;
    int x = (entry[0] >> 8) & 65535;
    int w = (entry[1] >> 16) & 255, h = (entry[1] >> 8) & 255;
    assert(x >= 48 && x + w <= ART_WIDTH && h <= ART_HEIGHT);
    assert(u >= 0 && u < w && v >= 0 && v < h);
    assert((entry[1] & 255) == (unsigned)village_fitted(kind));
    return art[(v + 1) * ART_WIDTH + x + u];
}

/* Surfaces with painted details must not be cropped, mirrored or
   replaced with a repeating sample when the atlas is packed. */
static void check_print(int kind, int x, int y, int width, int height)
{
    uint32_t size = art[ART_DIRECTORY + 2 * kind + 1];
    assert(((size >> 16) & 255) == (unsigned)width && ((size >> 8) & 255) == (unsigned)height);
    for (int j = 0; j < height; j++)
        for (int i = 0; i < width; i++)
            assert(sample(kind, i, j) == art[(field_dot(x + i, y + j) >> 16) & 127]);
}

static void check_art(int place)
{
    memset(art, 0, sizeof art);
    for (int i = 0; i < 128; i++) art[i] = 0xff000000u + i;
    village_art(place, art, field_dot);
    for (int k = 0; k < FINISHES; k++) {
        uint32_t info = art[ART_DIRECTORY + 2 * k + 1];
        if (!info) continue;
        int w = (info >> 16) & 255, h = (info >> 8) & 255;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) assert((sample(k, x, y) & 0xffffff80u) == 0xff000000u);
    }
    if (place == BEDROOM) {
        check_print(WINDOW, 368, 40, 48, 41);
        check_print(SHELVES, 416, 56, 32, 28);
        check_print(OPEN_BOOK, 337, 87, 13, 9);
        uint32_t curtain = sample(WINDOW, 15, 12);
        assert(curtain == art[(383 + 13 * 52) & 127]);
        art[curtain & 127] = 0xff88aaccu;
        village_art(place, art, field_dot);
        assert(sample(WINDOW, 15, 12) == 0xff88aaccu);
    } else if (place == HOUSE) {
        check_print(WINDOW, 96, 16, 16, 31);
        check_print(DRAINBOARD, 64, 49, 32, 16);
        check_print(BURNERS, 96, 49, 16, 16);
        check_print(OVEN, 96, 65, 16, 14);
        check_print(WALL_PICTURES, 128, 96, 48, 34);
        /* Retain the painted dish. Only the raised plant and table
           should have plain boards and weave under them. */
        assert(sample(TABLE_TOP, 8, 24) == art[(73 + 13 * 137) & 127]);
        assert(sample(TABLE_TOP, 21, 24) == art[(86 + 13 * 117) & 127]);
        assert(sample(CARPET, 16, 24) == art[(61 + 13 * 136) & 127]);
        assert(sample(CARPET, 60, 53) == art[(108 + 13 * 165) & 127]);
    } else if (place == SOUTH) {
        assert(sample(BLUE_DOME, 26, 21) == art[(512 + 13 * 452) & 127]);
        assert(art[ART_WIDTH] == art[(368 + 13 * 448) & 127]);
    }
}

nshvc_shader nshvc_shader_load(const char *name)
{
    if (strcmp(name, "house") == 0) return (nshvc_shader){2};
    assert(strcmp(name, "village") == 0);
    return (nshvc_shader){1};
}

nshvc_mesh nshvc_mesh_create(uint32_t size)
{
    assert(size && size <= 262144 && size % 3 == 0);
    created++;
    assert(created < sizeof capacity / sizeof *capacity);
    capacity[created] = size;
    return (nshvc_mesh){created};
}

void nshvc_mesh_write(nshvc_mesh model, const nshvc_mesh_vertex *v, uint32_t size)
{
    assert(model.id && model.id <= created && size == capacity[model.id]);
    for (unsigned i = 0; i < size; i++) {
        assert(isfinite(v[i].x) && isfinite(v[i].y) && isfinite(v[i].z));
        assert(v[i].u >= 0 && v[i].u < 128 * FINISHES);
        used[model.id][(int)v[i].u / 128] = true;
        /* No triangle may interpolate across two finishes or lighting levels. */
        assert(floorf(v[i].u / 128) == floorf(v[i - i % 3].u / 128));
        assert(floorf(v[i].v / 128) == floorf(v[i - i % 3].v / 128));
    }
    writes++;
}

void nshvc_draw_mesh(nshvc_draw_list list, nshvc_mesh model, const nshvc_view *view, const nshvc_instance *at,
                     uint32_t count, const nshvc_material *material)
{
    assert(list.id && model.id && model.id <= created && material->shader.id && count);
    assert(view->near > 0);
    if (location == BEDROOM || location == HOUSE) {
        assert(material->shader.id == 2 && count == 1);
        assert(at[0].x == (location == BEDROOM ? 256 : 0));
        assert(capacity[model.id] % 6 == 0);
        room_mesh[location] = model.id;
        /* Match every face to its record and check the normal entry. */
        for (unsigned i = 0; i < capacity[model.id] / 6; i++) {
            unsigned x = (i % 32) * 6, y = i / 32;
            assert(x + 5 < 192 && y < 192 && (DOT(x + 5, y) >> 24) == 255);
        }
    } else
        assert(material->shader.id == 1);
    for (int k = 0; k < FINISHES; k++)
        if (used[model.id][k]) {
            /* The southern cart uses a per-instance backing strip. */
            if (location==SOUTH && k==RUG) assert(material->inputs[2]<0 && used[model.id][PETAL]);
            else if (material->inputs[2]<0 && (k==LEATHER || k==PAPER)) {
                if (k==PAPER) side_tables++;
                else {
                    assert(count==1 && at[0].z>0);
                    servings++;
                    if (location==EAST) {
                        assert(at[0].x==168 && at[0].y==181 && at[0].z>10);
                        dishes++;
                    }
                }
            } else assert(art[ART_DIRECTORY + 2 * k + 1]);
        }
    for (unsigned i = 0; i < count; i++) {
        assert(at[i].size > 0 && isfinite(at[i].z));
        if (check_border && used[model.id][LEAVES]) {
            if (at[i].y==482 && at[i].x>=788) moved_tree++;
            if (at[i].y==434 && at[i].x==747) rear_tree++;
        }
        if (at[i].x==roof_x && at[i].y==roof_y && roof_x) roof_count++;
        if (location==SOUTH && at[i].x==168 && at[i].y==528) {
            assert(material->inputs[2]==-65);
            assert(used[model.id][RUG] && used[model.id][PETAL]);
            carts++;
        }
        if (location==SOUTH && at[i].x==464 && at[i].y==595) {
            assert(material->inputs[2]==-1);
            stalls++;
        }
        if (location==SOUTH && at[i].x==344 && at[i].y==374) benches++;
        if (location==SOUTH && at[i].x==384 && at[i].y==536) basins++;
        if (location==SOUTH && at[i].y==643 && (at[i].x==300 || at[i].x==308)) {
            assert(material->inputs[2]==-33);
            logs++;
        }
        /* There is only the arch on the lawn. Check both flanks,
           including the open paving beside the flowers. */
        if (location == NORTH && at[i].x >= 320 && at[i].x <= 464 &&
            at[i].y >= 150 && at[i].y <= 208) {
            assert(at[i].x == 392 && at[i].y == 173);
            bell_models++;
        }
        if (location == TELEPOD) assert(at[i].y < 0);
        if (at[i].x == 88 && at[i].y == 181) left_table = true;
        if (at[i].x == 168 && at[i].y == 181) right_table = true;
    }
    instances += count;
}

static float level(float y)
{
    (void)y;
    return 0;
}

static bool damage_arch, damage_table;
static unsigned market_tile(int x, int y)
{
    if ((unsigned)x>=64 || (unsigned)y>=64) return 0;
    if (front[y][x]) return front[y][x];
    if (location==SOUTH && (y==22 || y==23) && x>=20 && x<=22) {
        if (damage_table && x==21 && y==23) return 0;
        return 480+16*(y-22)+x-20;
    }
    if (location==EAST && y==12 && ((x>=4 && x<=6) || (x>=9 && x<=11))) {
        if (damage_table && x==10) return 0;
        return 368+(x-4)%5;
    }
    if (location==NORTH && x>=22 && x<=26 && y>=6 && y<=11) {
        if (damage_arch && x==23 && y==11) return 0;
        if (y<8 ? (x==22 || x==26) : x==24) return 0;
        return 164+16*(y-6)+x-22;
    }
    /* A complete awning and an incomplete one at the same height. */
    if (y==30 && (x==23 || x==24)) return 177+x-23;
    if (y==31 && x>=22 && x<=25) return 192+x-22;
    if (y==37 && (x==28 || (x==29 && !missing_rail))) return 486+x-28;
    if (y < 34 || y > 35) return 0;
    if (x == 28 || x == 30) return y == 34 ? 46 : 62;
    if (x == 29) return y == 34 ? 47 : 63;
    return 0;
}

static int market_cloth(int x, int y, unsigned slot, int goods, int rows)
{
    if (x==296) {
        assert(!goods && !rows && slot==1);
        assert(x==296 && y==624);
        return 32;
    }
    if (y==400) {
        assert(x==96 && slot==0);
        assert((goods==32 && rows==32) || (goods==48 && rows==16));
        return 0;
    }
    assert(x==448 && y==544 && slot==0 && goods==32 && rows==16);
    return 0;
}

static unsigned market_cell(int i,int j)
{
    assert(i>=0 && i<128 && j>=0 && j<128);
    if (i<37 || i>39 || j<78 || j>80) return 0;
    /* The third post has a crown and trunk but no foot. */
    return j==78 ? 478 : j==79 ? 494 : i==39 ? 0 : 510;
}

static bool missing_corner;
static unsigned market_lower(int i,int j)
{
    if (back[j][i]) return back[j][i];
    if (location==EAST && j>=9 && j<=11 && ((i>=4 && i<=6) || (i>=9 && i<=11)))
        return 320+(j-9)*16+(i-4)%5;
    if (missing_corner && i==25 && j==34) return 0;
    if (i>=22 && i<=25 && j>=32 && j<=34) return 208+(j-32)*16+i-22;
    return 0;
}

static int market_layers(int x,int y,unsigned slot,int w,int h,bool backing)
{
    if (backing && location==SOUTH) {
        assert(x==144 && y==448 && slot==2 && w==48 && h==96);
        if (full_shelf) return -1;
    } else if (backing && location==NORTH) {
        assert(x==96 && y==160 && w==32 && h==64);
    } else if (backing) {
        assert(y==128 && w==48 && h==64);
        assert((x==64 && slot==0) || (x==144 && slot==6));
    } else if (location==SOUTH) {
        assert(x==320 && y==352 && w==48 && h==32 && (slot==2 || slot==11));
    } else assert(x==352 && y==96 && w==80 && h==96);
    return 32*slot;
}

static int stock(int x,int y,unsigned slot,int shelf,int row,int rows)
{
    if (location==EAST) {
        assert(x==160 && y==160 && shelf==208 && row==32 && !rows);
    } else if (shelf<0) {
        assert(!row && !rows);
        if (check_border) assert(x==736 && y==448);
        else assert(x==160 && y==432);
    } else assert(x==96 && y==432 && !shelf && !row && rows==32);
    return no_print ? -1 : (int)slot*16;
}

static void scene(int place, int x, int y)
{
    location = place;
    const Village v = {place, x, y, 928, 464, 928, ground, level, market_tile, market_cloth,
                       market_cell, field_dot, market_lower, market_layers, support, stock};
    memset(ground, 0, sizeof ground);
    instances = 0;
    check_art(place);
    village_place(&v);
    village_draw((nshvc_draw_list){1}, &(nshvc_view){.near = 1}, (nshvc_material){0});
    assert(instances);
}

/* Move the family away from every authored position. Breaking one
   support, one side or the lower print must leave the painting intact. */
static void check_roofs(void)
{
    static const unsigned blue[6][4] = {
        {0,6,7,8}, {21,0,0,24}, {37,0,0,40}, {53,120,121,56}, {69,70,71,72}, {85,0,0,88}
    };
    static const unsigned red[6][4] = {
        {0,2,3,4}, {17,18,19,20}, {33,162,163,36}, {49,104,105,52}, {65,66,67,68}, {81,0,0,84}
    };
    for (int type=0; type<3; type++) {
        unsigned left=5+type*3, top=19;
        memset(front,0,sizeof front);
        memset(back,0,sizeof back);
        for (int j=0; j<6; j++)
            memcpy(front[top+j]+left, type==2 ? red[j] : blue[j], sizeof blue[0]);
        if (type==1) {
            front[top+4][left+1]=66;
            front[top+4][left+2]=67;
        }
        back[top+3][left+1]=type==2 ? 50 : 54;
        back[top+3][left+2]=back[top+3][left+1]+1;
        roof_x=(left+2)*16;
        roof_y=(top+4)*16+(type==2 ? 3 : type==1 ? 2 : 0);
        int scene_id = type==0 ? WEST : type==1 ? SOUTH : NORTH;
        roof_count=0;
        scene(scene_id,0,0);
        assert(roof_count==1 && DOT(roof_x,roof_y-16));
        missing_support=true;
        scene(scene_id,0,0);
        assert(roof_count==1 && !(DOT(roof_x,roof_y-16)>>16));
        missing_support=false;
        back[top+3][left+1]=0;
        scene(scene_id,0,0);
        assert(roof_count==1);
        back[top+3][left+1]=back[top+3][left+2]-1;
        front[top+5][left+3]=0;
        scene(scene_id,0,0);
        assert(roof_count==1);
    }
    memset(front,0,sizeof front);
    memset(back,0,sizeof back);
    for (int k=0;k<3;k++) {
        front[19][7+k]=139+k;
        front[24][7+k]=98+k;
        front[25][7+k]=114+k;
        front[26][7+k]=133+k;
        for (int row=1; row<=4; row++) back[19+row][7+k]=139+k+16*row;
    }
    for (int row=1; row<=7; row++) {
        front[19+row][6]=138+16*row;
        front[19+row][10]=142+16*row;
    }
    roof_x=136;
    roof_y=401;
    roof_count=0;
    scene(SOUTH,0,0);
    assert(roof_count==1);
    front[26][8]=0;
    scene(SOUTH,0,0);
    assert(roof_count==1 && !(DOT(roof_x,roof_y-16)>>16));
}

static void check_cart(void)
{
    static const unsigned print[6][3]={
        {0,101,102},{0,117,118},{359,358,0},{375,374,492},{506,507,508},{493,494,495}
    };
    memset(front,0,sizeof front);
    memset(back,0,sizeof back);
    for (int j=0;j<6;j++) memcpy(front[28+j]+9,print[j],sizeof print[j]);
    back[31][9]=490;
    back[31][10]=491;
    scene(SOUTH,0,320);
    assert(carts==1 && DOT(152,488-320)>>16);
    assert(!(DOT(152,448-320)>>16) && !(DOT(184,488-320)>>16));
    full_shelf=true;
    scene(SOUTH,0,320);
    assert(carts==1 && !(DOT(152,488-320)>>16));
    full_shelf=false;
    back[31][10]=0;
    scene(SOUTH,0,320);
    assert(carts==1 && !(DOT(152,488-320)>>16));
    back[31][10]=491;
    front[33][10]=0;
    scene(SOUTH,0,320);
    assert(carts==1 && !(DOT(152,488-320)>>16));
    memset(front,0,sizeof front);
    memset(back,0,sizeof back);
}

static void check_settings(void)
{
    memset(front,0,sizeof front);
    memset(back,0,sizeof back);
    damage_table=false;
    front[10][10]=391;
    scene(EAST,0,0);
    assert(dishes==1);
    damage_table=true;
    scene(EAST,0,0);
    assert(dishes==1);
    damage_table=false;
    no_print=true;
    scene(EAST,0,0);
    assert(dishes==1);
    no_print=false;
    front[10][10]=0;
    scene(EAST,0,0);
    assert(dishes==1);
    for (int j=0;j<4;j++) {
        int row=j==0 ? 0 : j==3 ? 2 : 1;
        back[10+j][6]=320+16*row;
        back[10+j][7]=322+16*row;
    }
    front[14][6]=368;
    front[14][7]=370;
    scene(NORTH,0,0);
    assert(side_tables==1);
    back[12][7]=0;
    scene(NORTH,0,0);
    assert(side_tables==1);
    memset(front,0,sizeof front);
    memset(back,0,sizeof back);
}

static void check_stocks(void)
{
    /* A second course of goods and a longer valance put the counter
       at the same height, but require different source rectangles. */
    damage_table=true;
    missing_rail=true;
    unsigned before=stalls;
    scene(SOUTH,0,112);
    assert(stalls==before && !(DOT(464,550-112)>>16));
    front[25][6]=10; front[25][7]=11;
    front[26][6]=26; front[26][7]=27;
    front[29][6]=488; front[29][7]=489;
    scene(SOUTH,0,0);
    assert(DOT(110,430)>>16);
    unsigned previous=servings;
    front[27][6]=400;
    front[27][10]=401;
    back[27][6]=470;
    back[27][10]=469;
    scene(SOUTH,0,0);
    assert(servings==previous+2);
    back[27][6]=0;
    back[27][10]=470;
    scene(SOUTH,0,0);
    assert(servings==previous+2);
    memset(back,0,sizeof back);
    front[27][10]=0;
    front[27][6]=42; front[27][7]=43;
    scene(SOUTH,0,0);
    assert(DOT(110,430)>>16);
    front[27][7]=0;
    scene(SOUTH,0,0);
    assert(!(DOT(110,430)>>16));
    front[27][7]=43;
    front[29][7]=0;
    scene(SOUTH,0,0);
    assert(!(DOT(110,430)>>16));
    missing_rail=false;
    memset(front,0,sizeof front);
    /* Clear the near crown without moving the tree behind the pot.
       A counter backing alone cannot displace either tree. */
    check_border=true;
    front[28][46]=401;
    back[28][46]=272;
    scene(SOUTH,0,320);
    assert(moved_tree==1 && rear_tree==1);
    back[28][46]=471;
    scene(SOUTH,0,320);
    assert(moved_tree==1 && rear_tree==2);
    check_border=false;
    memset(front,0,sizeof front);
    memset(back,0,sizeof back);
}

static void check_figures(void)
{
    Tile tiles[20]={0};
    TileSet set={.tiles=tiles,.handle={1},.count=20};
    tiles[2].dots[1][0]=1;
    tiles[19].dots[6][7]=2;
    nshvc_sprite list[2]={
        {.x=100,.y=30,.width=2,.height=2,.tiles={1},.tile=2,.priority=0},
        {.x=99,.y=29,.width=2,.height=2,.tiles={1},.tile=2,.priority=1,.hflip=true,.vflip=true}
    };
    u16 mask[16]={0};
    figure_mask(&set,2,list,1,100,30,mask);
    for (int j=0;j<16;j++) assert(mask[j]==(j==1 ? 1 : j==14 ? 32768 : 0));
    figure_mask(&set,2,list,2,100,30,mask);
    assert(mask[13]==(1<<14) && !mask[0]);
    /* Ignore later pieces, other tile sets and invalid footprints. */
    memset(mask,0,sizeof mask);
    list[0].priority=2;
    list[1].tiles.id=2;
    figure_mask(&set,2,list,2,100,30,mask);
    list[0].priority=0;
    list[0].tile=3;
    list[1].tiles.id=1;
    list[1].height=1;
    figure_mask(&set,2,list,2,100,30,mask);
    for (int j=0;j<16;j++) assert(!mask[j]);
}

static void check_light(void)
{
    /* Neither the contact map nor the window shadow should be empty.
       Leave room between the two data regions for live actor shadows. */
    unsigned occluded = 0, clear = 0, contact = 0;
    for (int y = 0; y < 256; y++) {
        for (int x = 0; x < 256; x++) {
            uint32_t value = DOT(672 + x, y);
            if (((value >> 16) & 255) == 255)
                clear++;
            else
                occluded++;
            if (value & 255) contact++;
        }
        for (int x = 192; x < 672; x++) assert(!DOT(x, y));
    }
    assert(occluded && clear && contact);
}

static unsigned height_at(int x, int y)
{
    return (DOT(672 + x, y) >> 8) & 255;
}

static void check_kitchen(unsigned model)
{
    const HouseWindow *w = house_window(HOUSE);
    assert(w->x == 104 && w->width == 16);
    assert(used[model][FRIDGE] && used[model][DRAINBOARD] && used[model][OVEN] && used[model][FRUIT]);
    assert(used[model][WALL_PICTURES] && used[model][STAIR_TREAD] && used[model][CARPET]);
    /* Sample the projected furniture heights in field coordinates.
       Keep the staircase separate from the kitchen and the exit clear. */
    assert(height_at(56, 70) > height_at(72, 70) && height_at(72, 70) >= 18);
    assert(!height_at(136, 88));
    assert(height_at(150, 90) > height_at(185, 90) && height_at(185, 90));
    assert(height_at(80, 148) >= 15 && !height_at(112, 148));
    assert(height_at(152, 132) >= 40 && height_at(152, 148) >= 8);
    assert(!height_at(176, 188));
}

int main(void)
{
    assert(village_ready());
    const unsigned models = created;
    assert(models && writes == models);
    scene(BEDROOM, -80, -112);
    check_light();
    assert(room_mesh[BEDROOM] && used[room_mesh[BEDROOM]][QUILT]);
    unsigned top = room_mesh[BEDROOM];
    scene(HOUSE, -336, -112);
    check_light();
    assert(room_mesh[HOUSE] && room_mesh[HOUSE] != top && used[room_mesh[HOUSE]][SOFA]);
    check_kitchen(room_mesh[HOUSE]);
    scene(BEDROOM, -80, -104);
    assert(room_mesh[BEDROOM] == top);
    check_light();
    printf("House OK: %u bedroom faces, %u downstairs faces\n", capacity[top] / 6, capacity[room_mesh[HOUSE]] / 6);
    scene(SOUTH, -80, 320);
    assert(DOT(384 + 80, 537 - 320));
    assert(DOT(464 + 80, 558 - 320));
    assert(!DOT(496 + 80, 558 - 320));
    assert(logs==2 && basins==1 && benches==1 && stalls==1);
    /* Keep the native backing. Contact can change the low byte. */
    assert((DOT(300+80,636-320)>>16)==(field_dot(300,636)>>16));
    assert(!(DOT(316+80,636-320)>>16));
    missing_corner=damage_table=true;
    scene(SOUTH, -80, 320);
    assert(logs==4 && basins==1 && benches==1);
    damage_table=false;
    assert(!(DOT(384+80,537-320)>>16));
    scene(NORTH, -80, -64);
    assert(bell_models == 1);
    /* A shadow may change the low byte. Leave the live grass and
       flower tiles in place outside the two bases. */
    assert(!(DOT(392 + 80, 173 + 64) >> 16));
    assert(!(DOT(345 + 80, 165 + 64) >> 16) && !(DOT(438 + 80, 165 + 64) >> 16));
    assert(DOT(368 + 80, 173 + 64) >> 16 && DOT(416 + 80, 173 + 64) >> 16);
    scene(WEST, -336, -112);
    scene(TELEPOD, -336, -112);
    /* No replacement patches inside the clearing. Cast shadows can
       reach the leaves but must stop before the first machinery row. */
    for (int y = 0; y < 112; y++)
        for (int x = 32; x < 224; x++)
            assert((DOT(x + 336, y + 112) & (y < 32 ? 0xffffff00u : 0xffffffffu)) == 0);
    scene(TENT, -336, -112);
    left_table = right_table = false;
    scene(EAST, -336, -112);
    assert(left_table && right_table);
    /* Replace both painted tables, leaving the space between them free. */
    assert(DOT(336 + 88, 112 + 180) && DOT(336 + 168, 112 + 180));
    assert(!DOT(336 + 128, 112 + 180));
    left_table=right_table=false;
    damage_table=damage_arch=true;
    scene(EAST,-80,0);
    assert(left_table && !right_table);
    scene(NORTH,-80,-64);
    assert(bell_models==1);
    check_roofs();
    check_figures();
    check_cart();
    check_settings();
    check_stocks();
    assert(village_ready() && created == models && writes == models);
    /* Remeasurement reuses the meshes. Repeating an unchanged
       measurement should not upload any more geometry. */
    assert(village_ceiling(HOUSE,72) && village_ceiling(BEDROOM,64));
    assert(village_ceiling(HOUSE,72) && village_ceiling(BEDROOM,64));
    assert(writes == models + 2 && created == models);
    printf("Truce models OK: %u shared models, eight field maps\n", models);
    return 0;
}
