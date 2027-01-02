/* Capture the same play state as the visual atlas plus source-space
   measurements. Only the test executable includes this file. */
#define atlas_log log_frame
#include "atlas_probe.c"
#undef atlas_log

void atlas_log(int tick, const char *path)
{
    log_frame(tick, path);
    if (!showing) return;
    char name[1200];
    snprintf(name, sizeof name, "%s/%d.grid", path, tick);
    FILE *f = fopen(name, "wb");
    if (!f) exit(73);
    const ScrollLimits *r = &field_map.limits;
    int x0 = r->left*2, x1 = (r->right+1)*2, y0 = r->top*2, y1 = (r->bottom+1)*2;
    if (x1 > GRID_SIDE || y1 > GRID_SIDE || x1 <= x0 || y1 <= y0) exit(65);
    fprintf(f, "%d %d %d %d %d %d\n", x0, y0, x1, y1, place_record->layout, place_record->tile_set);
    for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) {
        int x = i/2, y = j/2, index = j*FIELD_MAP_CELLS + i;
        const Cell *a = field_maps[0].cells + index, *b = field_maps[1].cells + index;
        GroundLevel g = MapGroundAtSpot((TileSpot){x,y},(Place){(8*i+4)*STEP_DOT,(8*j+4)*STEP_DOT}).level;
        int flags = (g.apart ? 4 : g.height) | (divider(a) ? 8 : 0);
        if (field_map.ground[y][x].door || field_map.exits[y][x] != NO_EXIT) flags |= 16;
        int front = field_map.tiles[LAYER_1][y][x], back = field_map.tiles[LAYER_2][y][x];
        putc(front & 255,f); putc(front >> 8,f);
        putc(back & 255,f); putc(back >> 8,f);
        putc(flags,f);
        for (int v = 0; v < 8; v++) for (int u = 0; u < 8; u++) {
            bool first = tile_dot(a,u,v) != 0, second = tile_dot(b,u,v) != 0;
            int rank = first ? 2 + 2*a->priority : 0;
            if (second && 1 + 2*b->priority > rank) rank = 1 + 2*b->priority;
            putc(rank,f);
        }
    }
    /* Picture sprite coordinates precede the HD camera transform. */
    for (int i = 0; i < SPRITES; i++) {
        const Sprite *s = picture.sprites + i;
        unsigned n = s->palette - FIELD_FIGURE_PALETTES;
        if (!s->shown || n >= FIELD_OBJECTS || s->set || s->tile < FIELD_FIGURE_TILES ||
            s->tile+17u >= field_sprite_tiles.count || field_objects[n].type > OBJECT_PERSON) continue;
        int size = s->large ? picture.sprite_large : picture.sprite_small;
        if ((s->wide ? s->wide*8 : size) != 16 || (s->high ? s->high*8 : size) != 16) continue;
        fprintf(f,"%u %d %d %d ",n,s->x,s->y,s->priority);
        for (int j = 0; j < 16; j++) {
            unsigned mask = 0;
            for (int k = 0; k < 16; k++) {
                int x = s->hflip ? 15-k : k, y = s->vflip ? 15-j : j;
                const Tile *t = field_sprite_tiles.tiles + s->tile + x/8 + (y/8)*16;
                if (t->dots[y&7][x&7]) mask |= 1u << k;
            }
            fprintf(f,"%04x", mask);
        }
        putc('\n',f);
    }
    if (fclose(f)) exit(73);
}
