/*
 * map.c: find places on the map.
 */

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>

#include "map.h"

/*
 * blockat returns the block of a tile, or -1 if the tile is not on the map.
 * They are numbered from north to south, column after column.
 *
 * ouo d60481a8 blockmanager.c CBlockManager_GetBlockIndex, 0x0042F265
 */
int
blockat(int x, int y)
{
	if (x < 0 || x >= MAPWIDTH || y < 0 || y >= MAPHEIGHT)
		return -1;
	return x / 8 * (MAPHEIGHT / 8) + y / 8;
}

/*
 * blockplace sets x and y to the place of the first tile of a block.
 *
 * ouo d60481a8 blockmanager.c CBlockManager_GetBlockOrigin, 0x0042F229
 */
void
blockplace(int block, int *x, int *y)
{
	*x = block / (MAPHEIGHT / 8) * 8;
	*y = block % (MAPHEIGHT / 8) * 8;
}

/*
 * inarea reports whether a tile is in an area.
 */
int
inarea(const Area *a, int x, int y)
{
	return x >= a->x && x - a->x < a->width &&
	    y >= a->y && y - a->y < a->height;
}

/*
 * parsearea reads an area such as 3328,2304,512x768, which starts at x 3328 and
 * y 2304. It returns -1 if the string is something else.
 */
int
parsearea(Area *a, const char *s)
{
	static const char after[] = ",,x";
	char *end;
	int i, *v[4];
	long long n;

	v[0] = &a->x;
	v[1] = &a->y;
	v[2] = &a->width;
	v[3] = &a->height;
	for (i = 0; i < 4; i++) {
		n = strtoll(s, &end, 10);
		if (!isdigit((unsigned char)*s) || *end != after[i] ||
		    n > INT_MAX)
			return -1;
		*v[i] = (int)n;
		s = end + 1;
	}
	return 0;
}
