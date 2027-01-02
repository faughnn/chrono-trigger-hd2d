/* Compare a controller-state selector with the real world renderer.
   Only compiled into the headless study executable. */
/* World and field scripts give distinct values to the same enum name. */
#define OBJECT_LEADER WORLD_LEADER_VALUE
#include "world/world_map.h"
#include "world/world_people.h"
#undef OBJECT_LEADER
#define atlas_log log_frame
#include "atlas_probe.c"
#undef atlas_log

void atlas_log(int tick, const char *path)
{
    log_frame(tick, path);
    bool control = world_map.main_state == WORLD_WALKS && game.travel.guidance == LED_BY_PAD &&
                   game.travel.by == BY_FOOT;
    bool layers = picture.layer[0].map == world_layer_maps && picture.layer[1].map == world_layer_maps+1 &&
                  (picture.main & (SHOW_1 | SHOW_2)) == (SHOW_1 | SHOW_2);
    fprintf(stderr, "transition: %d %d %d %d\n", tick, !picture.off && picture.brightness, layers, control);
}
