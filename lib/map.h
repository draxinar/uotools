/*
 * map.h: the map of Britannia.
 */

/*
 * Its size in tiles.
 */
enum { MAPWIDTH = 6144, MAPHEIGHT = 4096 };

/*
 * The number of its blocks, which have 8 x 8 tiles.
 */
enum { MAPBLOCKS = MAPWIDTH / 8 * (MAPHEIGHT / 8) };

/*
 * A part of the map, in tiles.
 */
typedef struct Area Area;
struct Area {
	int x;
	int y;
	int width;
	int height;
};

int blockat(int x, int y);
void blockplace(int block, int *x, int *y);
int inarea(const Area *a, int x, int y);
int parsearea(Area *a, const char *s);
