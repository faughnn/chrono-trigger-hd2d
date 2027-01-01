/* Compile with src/video/guardia.c. No game data or display needed. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "video/guardia.h"

static float relief(int scene, int x, int y)
{
    return guardia_surface(scene,x,y) - guardia_ground(scene,x,y);
}

static const GuardiaPart *part_at(int scene, GuardiaKind kind, int x, int y)
{
    unsigned n;
    const GuardiaPart *parts = guardia_parts(scene,&n);
    for (unsigned i = 0; i < n; i++) {
        const GuardiaPart *p = parts+i;
        if (p->kind == kind && p->left <= x && x < p->right && p->top <= y && y < p->foot)
            return p;
    }
    return NULL;
}

static void check_layers(int scene)
{
    unsigned n;
    const GuardiaPart *p = guardia_parts(scene,&n);
    GuardiaCut cuts[GUARDIA_PARTS];
    bool layered = scene == HALL || scene == QUEEN || (scene >= NAVE && scene <= PASSAGE)
        || scene == SANCTUARY;
    assert((p != NULL) == layered && (n != 0) == layered);
    assert(guardia_pack(p,n,cuts));
    for (unsigned i = 0; i < n; i++) {
        assert(p[i].left >= 0 && p[i].right <= 1024 && p[i].left < p[i].right);
        assert(p[i].top >= 0 && p[i].foot <= 1024 && p[i].top < p[i].foot);
        assert(p[i].top <= p[i].lip && p[i].lip <= p[i].foot);
        int right = cuts[i].u+p[i].right-p[i].left, bottom = cuts[i].v+p[i].foot-p[i].top;
        assert(cuts[i].u >= 4 && cuts[i].v >= 4);
        assert(right+4 <= GUARDIA_WIDTH && bottom+4 <= GUARDIA_HEIGHT);
        for (unsigned j = 0; j < i; j++) {
            assert(right+8 <= cuts[j].u || bottom+8 <= cuts[j].v ||
                cuts[j].u+p[j].right-p[j].left+8 <= cuts[i].u ||
                cuts[j].v+p[j].foot-p[j].top+8 <= cuts[i].v);
        }
        float base = guardia_height(scene,p+i,p[i].foot);
        float top = guardia_height(scene,p+i,p[i].lip);
        assert(isfinite(base) && isfinite(top));
        if (p[i].kind != RAIL)
            assert(fabsf(.8f*(top-base) - (p[i].foot-p[i].lip)) < .001f);
    }
}

int main(void)
{
    int scenes[] = {CLEARING, CANYON, FOREST, HALL, EAST_STAIRS, QUEEN, WEST_STAIRS,
                    KING, NAVE, GALLERY, ORGAN, PASSAGE, SANCTUARY, 199, 200, 201, 202};
    for (unsigned n = 0; n < sizeof scenes / sizeof *scenes; n++) {
        int scene = scenes[n];
        assert(guardia_place(scene));
        check_layers(scene);
        float low = 0, high = 0;
        for (int y = 0; y <= 1024; y += 4) {
            for (int x = 0; x <= 1024; x += 4) {
                float z = guardia_surface(scene,x,y);
                assert(isfinite(z));
                high = fmaxf(high,z);
                low = fminf(low,z);
            }
        }
        assert(low >= (scene == PASSAGE ? -34 : -12) && high > 12 && high < 160);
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
    assert(guardia_ground(HALL,410,796) != guardia_ground(HALL,410,800));
    assert(part_at(HALL,RAIL,468,750) && part_at(HALL,RAIL,540,750));
    assert(part_at(HALL,FITTING,472,368) != part_at(HALL,FITTING,536,380));
    assert(relief(QUEEN,688,686) == 0 && relief(QUEEN,648,686) == 0);
    assert(relief(QUEEN,680,755) == 0);
    const GuardiaPart *table = part_at(QUEEN,TABLE,616,696);
    const GuardiaPart *pot = part_at(QUEEN,VESSEL,616,696);
    assert(table && pot && guardia_height(QUEEN,table,704) == guardia_height(QUEEN,pot,704));
    assert(guardia_source(QUEEN,table,612,64,64,false) == TAKE_BACK);
    assert(guardia_source(QUEEN,pot,612,64,64,false) == TAKE_FRONT);
    assert(guardia_source(QUEEN,pot,612,0,64,false) == KEEP_IN_FIELD);
    assert(guardia_source(QUEEN,pot,612,64,255,false) == KEEP_IN_FIELD);
    assert(part_at(QUEEN,BED_FRAME,688,686) && part_at(QUEEN,FITTING,720,724));
    assert(part_at(QUEEN,FITTING,36*16,43*16));

    /* No raised floor under pews, organs, spikes or between the rugs. */
    assert(part_at(NAVE,FITTING,88,304) && !part_at(NAVE,FITTING,128,304));
    assert(relief(NAVE,88,304) == 0 && relief(NAVE,128,304) == 0);
    assert(part_at(NAVE,ALTAR,128,120) && part_at(NAVE,PIPE_ORGAN,48,128));
    const GuardiaPart *altar = part_at(NAVE,ALTAR,128,120);
    assert(guardia_source(NAVE,altar,128,0,64,true) == TAKE_BACK);
    assert(guardia_source(NAVE,altar,96,0,64,true) == KEEP_IN_FIELD);
    assert(guardia_source(NAVE,altar,108,255,64,true) == TAKE_FRONT);
    assert(part_at(ORGAN,PIPE_ORGAN,274,288) && part_at(ORGAN,SPIKES,352,382));
    const GuardiaPart *spikes = part_at(ORGAN,SPIKES,352,382);
    assert(guardia_source(ORGAN,spikes,352,64,64,true) == TAKE_FRONT);
    assert(guardia_source(ORGAN,spikes,352,64,64,false) == KEEP_IN_FIELD);
    assert(relief(ORGAN,274,316) == 0 && relief(ORGAN,352,382) == 0);
    const GuardiaPart *deck = part_at(PASSAGE,DECK,128,768);
    assert(deck && guardia_height(PASSAGE,deck,768) == guardia_ground(PASSAGE,128,768));
    assert(relief(PASSAGE,128,768) == -34 && part_at(PASSAGE,FITTING,56,768));
    for (int y = 160; y <= 240; y++)
        assert(guardia_surface(SANCTUARY,128,y) == guardia_ground(SANCTUARY,128,240));
    assert(part_at(SANCTUARY,FITTING,56,152) && part_at(SANCTUARY,FITTING,200,152));
    puts("Guardia surfaces and layers OK");
    return 0;
}
