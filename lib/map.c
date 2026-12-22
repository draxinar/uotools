/*
 * map.c: find places on the map.
 */

#include "map.h"

/*
 * blockat returns the block of a tile. They are numbered from north to south,
 * column after column.
 *
 * ouo d60481a8 blockmanager.c CBlockManager_GetBlockIndex, 0x0042F265
 */
int
blockat(int x, int y)
{
	return x / 8 * (MAPHEIGHT / 8) + y / 8;
}
