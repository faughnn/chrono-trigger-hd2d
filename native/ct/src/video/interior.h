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
    /* Union of connected levels at the four 8-dot cell centres. */
    uint8_t levels[BAYS][BAYS];
    int width, height, span, tile_set;
} RoomTiles;

typedef enum RoomKind {
    QUILTED_BED, CHAIR, SIDE_CHAIR, STOOL, DINING_TABLE, SOFA_SET,
    COUNTER, ICEBOX, DRAWER, PLANT_POT, BOWL, WRITING_DESK, SHELF,
    WINDOW_PANE, LANTERN_WALL, STAIRS_UP, STAIRS_DOWN, RAILING, DOOR_MAT,
    CLOCK_PANEL, ARCH_DOOR, SHOP_COUNTER, GALLERY_STAIRS,
    COUNTER_RETURN, RIGHT_CHAIR, CANE_JAR, OPEN_BASKET, SHORT_LANDING, LOW_SHELF,
    CHEST, LAB_DRUM, KINDS
} RoomKind;
typedef struct Placement {
    RoomKind kind;
    int x,y,w,h;
} Placement;
typedef struct Gallery {
    int joint, lip, rise, run;
} Gallery;
typedef struct RoomPlan {
    Gallery gallery;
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
    /* Only these source cells are split into a bare support and
       separate foreground print. Values give the print height. */
    uint8_t setting[BAYS][BAYS];
    int floor_x,floor_y;
} RoomMesh;
bool room_plan(const RoomTiles *map, RoomPlan *plan);
bool room_build(RoomMesh *mesh, const RoomTiles *map);
void room_reveal(RoomMesh *mesh);
bool room_overhead(const RoomMesh *mesh, int x, int y);
float room_level(const RoomPlan *plan, int x, int y);
float room_support(const RoomPlan *plan, int x, int y);
#endif
