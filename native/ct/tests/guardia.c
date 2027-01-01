/* Compile with src/video/guardia.c. No game data or display needed. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "video/guardia.h"

static float relief(int scene, int x, int y)
{
    return guardia_surface(scene,x,y) - guardia_ground(scene,x,y);
}

int main(void)
{
    int scenes[] = {CLEARING, CANYON, FOREST, HALL, EAST_STAIRS, QUEEN, WEST_STAIRS,
                    KING, NAVE, GALLERY, ORGAN, PASSAGE, SANCTUARY, 199, 200, 201, 202};
    for (unsigned n = 0; n < sizeof scenes / sizeof *scenes; n++) {
        int scene = scenes[n];
        assert(guardia_place(scene));
        float low = 0, high = 0;
        for (int y = 0; y <= 1024; y += 4) {
            for (int x = 0; x <= 1024; x += 4) {
                float z = guardia_surface(scene,x,y);
                assert(isfinite(z));
                high = fmaxf(high,z);
                low = fminf(low,z);
            }
        }
        assert(low >= -12 && high > 12 && high < 160);
    }
    assert(!guardia_place(1) && !guardia_place(108) && !guardia_place(497));

    /* Bridge, stream, both ladder runs and the floor beneath the crowns. */
    assert(guardia_surface(CANYON,352,68) > guardia_surface(CANYON,372,136) + 32);
    assert(relief(CANYON,352,52) > 5 && relief(CANYON,352,68) == 0);
    assert(guardia_ground(CANYON,136,292) > guardia_ground(CANYON,136,372));
    assert(guardia_ground(CANYON,456,136) > guardia_ground(CANYON,456,216));
    assert(relief(CLEARING,136,144) == 0);
    assert(relief(FOREST,387,193) > 32 && relief(FOREST,312,735) == 0);

    /* Crest, tread and foot. The central corridor stays open. */
    assert(guardia_ground(HALL,504,740) > guardia_ground(HALL,504,804));
    assert(guardia_ground(HALL,504,796) == guardia_ground(HALL,504,800));
    assert(relief(HALL,504,760) == 0);
    assert(relief(QUEEN,696,686) > relief(QUEEN,648,686));
    assert(relief(QUEEN,680,755) == 0);

    /* Keep a clear aisle between the pews and the altar. */
    assert(relief(NAVE,88,304) > 8 && relief(NAVE,128,304) == 0);
    assert(relief(NAVE,128,120) > 12 && relief(NAVE,48,128) > 0);
    assert(relief(ORGAN,274,288) > 10 && relief(ORGAN,352,382) == 0);
    assert(relief(PASSAGE,128,768) == 0 && relief(PASSAGE,56,768) > 30);
    assert(relief(SANCTUARY,128,240) == 0);
    puts("Guardia surfaces OK");
    return 0;
}
