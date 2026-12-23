/*
 * ground.c: read map0.mul.
 *
 * It has the blocks of the map. One has an unused number of 4 bytes and 8 rows
 * of 8 tiles, each with its type in 2 bytes and its height in 1.
 *
 * ouo d60481a8 load.c Terrain_LoadMap, 0x004E1120
 */

#include <stdint.h>
#include <stdio.h>

#include "ground.h"
#include "util.h"

/*
 * The size of a block in bytes.
 */
enum { BLOCK = 4 + 8 * 8 * 3 };

/*
 * readground returns the contents of a map0.mul and sets nblock to the number
 * of its blocks, or says why it cannot and exits.
 */
uint8_t *
readground(const char *path, int *nblock)
{
	uint8_t *ground;
	size_t n;

	ground = readfile(path, &n);
	*nblock = (int)(n / BLOCK);
	return ground;
}

/*
 * landat returns the ground at a place, which is in a block of the map.
 */
Land
landat(const uint8_t *ground, int block, int x, int y)
{
	const uint8_t *p;
	Land l;

	p = ground + (size_t)block * BLOCK + 4;
	p += (size_t)(y % 8 * 8 + x % 8) * 3;
	l.type = get16(p);
	l.z = (int8_t)p[2];
	return l;
}
