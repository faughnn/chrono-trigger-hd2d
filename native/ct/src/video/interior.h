#ifndef CT_INTERIOR_H
#define CT_INTERIOR_H

#include <stdbool.h>
#include <stdint.h>

/* Coordinates are local to the live scroll rectangle. The plan has no
   story location, camera, script addresses or texture coordinates. */
enum { BAYS = 32, DOTS = BAYS*16, PROPS = 128, ROOM_LIGHTS = 16,
       PANELS = 8192, SHEET = 1024, RECORDS = DOTS, PAINT = RECORDS+PANELS/128,
       LINES = PAINT+2 };
typedef struct RoomTiles {
    uint16_t front[BAYS][BAYS], back[BAYS][BAYS];
    int width, height, span, tile_set;
} RoomTiles;

typedef enum RoomKind {
    QUILTED_BED, CHAIR, SIDE_CHAIR, STOOL, DINING_TABLE, SOFA_SET,
    COUNTER, ICEBOX, DRAWER, PLANT_POT, BOWL, WRITING_DESK, SHELF,
    WINDOW_PANE, LANTERN_WALL, STAIRS_UP, STAIRS_DOWN, RAILING, DOOR_MAT,
    CLOCK_PANEL, ARCH_DOOR, SHOP_COUNTER, KINDS
} RoomKind;
typedef struct Placement {
    RoomKind kind;
    int x,y,w,h;
} Placement;
typedef struct RoomPlan {
    Placement props[PROPS];
    int count, panes, lamps, thresholds, ceiling;
    int kinds[KINDS];
    bool complete;
} RoomPlan;

typedef struct Point3 { float x,y,z; } Point3;
typedef struct RoomMesh {
    RoomTiles map;
    RoomPlan plan;
    Point3 corners[PANELS][4];
    unsigned panels;
    /* R and G retain both live prints. B holds the revealed backing.
       A selects the two native priorities. The right half holds light. */
    uint32_t sheet[LINES][SHEET];
    uint8_t mask[DOTS][DOTS];
    int floor_x,floor_y;
} RoomMesh;
bool room_plan(const RoomTiles *map, RoomPlan *plan);
bool room_build(RoomMesh *mesh, const RoomTiles *map);
void room_reveal(RoomMesh *mesh);
float room_support(const RoomPlan *plan, int x, int y);
#endif
