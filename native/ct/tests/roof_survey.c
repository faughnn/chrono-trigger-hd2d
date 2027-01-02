/* Exercise the renderer's private detector on saved probe grids without
   exposing model internals or loading test data into the running game. */
#include "video/village.c"
#include <stdio.h>

static unsigned short upper_grid[64][64], lower[64][64];
static bool solid[128][128];
static unsigned tile(int x, int y) { return upper_grid[y][x]; }
static unsigned lining(int x, int y) { return lower[y][x]; }
static bool support(int x, int y) { return solid[y][x]; }

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    int scene = atoi(argv[1]);
    if (scene != SOUTH && scene != NORTH && scene != WEST) return 2;
    FILE *f = fopen(argv[2], "rb");
    int left, top, right, bottom, layout, set;
    if (!f || fscanf(f,"%d %d %d %d %d %d",&left,&top,&right,&bottom,&layout,&set) != 6 ||
        getc(f) != '\n' || left < 0 || top < 0 || right > 128 || bottom > 128 || set != 0) return 2;
    for (int j = top; j < bottom; j++) for (int i = left; i < right; i++) {
        unsigned char cell[69];
        if (fread(cell,1,sizeof cell,f) != sizeof cell) return 2;
        upper_grid[j/2][i/2] = cell[0]+256*cell[1];
        lower[j/2][i/2] = cell[2]+256*cell[3];
        if (cell[4] == 0) for (int k = 5; k < 69; k++)
            if (cell[k] >= 3) solid[j][i] = true;
    }
    fclose(f);
    Village v = {.scene=scene, .tile=tile, .lower=lining, .roof_support=support};
    Site sites[64];
    unsigned n = roofs(&v, sites, 64);
    for (unsigned i = 0; i < n; i++) printf("%d %d %d\n", sites[i].type,sites[i].x,sites[i].y);
    return 0;
}
