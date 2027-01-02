#ifndef CT_PRESENT_H
#define CT_PRESENT_H

#include <stdbool.h>
#include <stdint.h>

/* Eight-dot samples, in field coordinates. Keep the inputs independent
   of both the game's mutable map and the graphics backend. */
enum { GRID_SIDE = 128, FILL = 1, WALK = 2, SKIRT = 4, OPENING = 8, CROWN = 16 };
typedef struct Survey {
    int left, top, right, bottom;
    int height, columns, agreeing;
    uint8_t flags[GRID_SIDE][GRID_SIDE];
    uint8_t rise[GRID_SIDE+1][GRID_SIDE+1];
} Survey;

typedef struct Fixture {
    enum { UNMATCHED, PANE, SEAT, COT, TABLE_SET } kind;
    int width, height;
} Fixture;
Fixture present_fixture(const uint16_t *tiles, int stride, int width, int height);
bool present_trim(unsigned tile, unsigned above);
bool present_place(int scene);
void survey_room(Survey *s, int row);
void measure_walls(Survey *s);
float measured_rise(const Survey *s, int x, int y);
bool mark_wall_ink(uint32_t *dots, int stride, unsigned ink);
#endif
