/* Compile with src/video/present.c. No game data or GPU required. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "video/present.h"

static void walls(void)
{
    Survey s = {.right=12, .bottom=26};
    for (int x = 0; x < 12; x++) {
        s.flags[0][x] = s.flags[13][x] = s.flags[25][x] = FILL;
        s.flags[8][x] = s.flags[23][x] = WALK;
    }
    for (int y = 0; y < 14; y++) s.flags[y][0] = s.flags[y][11] = FILL;
    s.flags[0][3] = 0;                 /* no seed from a patch of black */
    s.flags[2][4] = OPENING;           /* open doorway */
    s.flags[6][5] = WALK;              /* isolated short column */
    s.flags[8][6] = 0;
    s.flags[7][6] = SKIRT;             /* trim still visible behind furniture */
    survey_room(&s,9);
    measure_walls(&s);
    assert(s.height == 56 && s.columns == 7 && s.agreeing == 7);
    assert(s.rise[1][3] == 0 && s.rise[1][4] == 0 && s.rise[1][5] == 0);
    assert(s.rise[1][6] == 56 && s.rise[7][6] == 8);
    assert(s.rise[0][7] == s.height && s.rise[13][7] == s.height);
    assert(s.rise[6][0] == s.height && s.rise[6][11] == s.height);
    assert(measured_rise(&s,64,28) == 36 && measured_rise(&s,64,64) == 0);
    assert(measured_rise(&s,-1,2) == 0 && measured_rise(&s,64,112) == 0);

    /* A second room uses the same layout and a different cap height. */
    s.top = 0;
    s.bottom = 26;
    survey_room(&s,22);
    measure_walls(&s);
    assert(s.height == 72 && s.columns == 12 && !s.rise[1][6]);
    memset(s.flags,0,sizeof s.flags);
    measure_walls(&s);
    assert(!s.height && !s.columns && !s.agreeing && !s.rise[16][5]);
}

static void backing(void)
{
    /* A residential border shares pigment 23 with the solid fill.
       Keep the trim and transparent opening, including across rows. */
    uint32_t edge[] = {0xff17a000,0xff15a000,0,0x4017a017,0x0000a000,0};
    assert(!mark_wall_ink(edge,3,0) && edge[4] == 0x0000a000);
    assert(!mark_wall_ink(edge,3,23));
    assert(edge[0] == 0xffffa000 && edge[3] == 0x40ffa017);
    assert(edge[1] == 0xff15a000 && edge[4] == 0x0000a000 && !edge[2]);
    uint32_t castle[] = {0xff5ba000,0xff5ba000,0xff5ba000,0xff5ba000};
    assert(mark_wall_ink(castle,2,91));
    for (int i = 0; i < 4; i++) assert(castle[i] == 0xffffa000);
}

static void fixtures(void)
{
    uint16_t bed[] = {365,366,367,381,382,383,397,398,399,413,414,415};
    uint16_t chair[] = {388,404};
    uint16_t table[] = {352,0,354,0,0,0,0,0,0,400,0,402};
    uint16_t window[] = {28,29,44,45};
    assert(present_fixture(bed,3,3,4).kind == COT);
    assert(!present_fixture(bed,3,2,4).kind && !present_fixture(bed,3,3,3).kind);
    bed[11] = 0;
    assert(!present_fixture(bed,3,3,4).kind);
    assert(present_fixture(chair,1,1,2).kind == SEAT);
    assert(present_fixture(table,3,3,4).kind == TABLE_SET);
    assert(present_fixture(window,2,2,2).kind == PANE);
    window[3] = 0;
    assert(!present_fixture(window,2,2,2).kind);
}

int main(void)
{
    assert(present_trim(106,90) && present_trim(37,21) && present_trim(317,66));
    assert(!present_trim(106,0) && !present_trim(317,0));
    walls();
    backing();
    fixtures();
    puts("Present OK: room separation, wall evidence, openings, trim, furniture and windows");
}
