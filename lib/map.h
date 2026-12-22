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

int blockat(int x, int y);
