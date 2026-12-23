/*
 * tiledata.c: read tiledata.mul.
 *
 * The file has 512 groups of types of ground and then the groups of items. A
 * group is an unused number of 4 bytes and 32 records. The one of a type of
 * ground has its flags, its texture in 2 bytes, and its name. The one of an
 * item has its flags, its weight, 11 bytes that the tools do without, its
 * height and its name. Flags take 4 bytes, and from client 7.0.9.0 on 8, of
 * which the first 4 are as before.
 *
 * ouo d60481a8 load.c Terrain_LoadTileData, 0x004E1613
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tiledata.h"
#include "util.h"

/*
 * Sizes in bytes. A record has its flags on top of that.
 */
enum { LAND = 22, ITEM = 33 };

/*
 * The server has this many groups of items. Later clients have more.
 */
enum { NGROUP = 512 };

/*
 * countitems returns how many types of items are in a file of n bytes whose
 * flags take width bytes, or 0 if the size does not fit.
 */
static int
countitems(size_t n, size_t width)
{
	size_t ground, group;

	ground = 512 * (4 + 32 * (width + LAND));
	group = 4 + 32 * (width + ITEM);
	if (n < ground + NGROUP * group || (n - ground) % group != 0)
		return 0;
	return (int)((n - ground) / group * 32);
}

/*
 * readtiledata reads the types, or says why it cannot and exits.
 */
void
readtiledata(Tiledata *t, const char *path)
{
	Tile *tile;
	uint8_t *data, *p;
	size_t n, width;
	int i;

	data = readfile(path, &n);
	width = 4;
	t->n = countitems(n, width);
	if (t->n == 0) {
		width = 8;
		t->n = countitems(n, width);
	}
	if (t->n == 0)
		error("%s: %zu bytes are the wrong size", path, n);
	t->tile = check(calloc((size_t)t->n, sizeof t->tile[0]));
	p = data;
	for (i = 0; i < 512 * 32; i++) {
		if (i % 32 == 0)
			p += 4;
		p += width;
		t->texture[i] = get16(p);
		p += LAND;
	}
	for (i = 0; i < t->n; i++) {
		if (i % 32 == 0)
			p += 4;
		tile = &t->tile[i];
		tile->flags = get32(p);
		p += width;
		tile->weight = p[0];
		tile->height = p[12];
		memmove(tile->name, p + 13, 20);
		p += ITEM;
	}
	free(data);
}
