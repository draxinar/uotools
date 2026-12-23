/*
 * treefill.c: put a fruit tree on each fruit tree of the map.
 *
 * The trees of the map are only part of its picture. One picks fruit from an
 * item, for which the server has the script fruittree.m.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../lib/itemres.h"
#include "../lib/map.h"
#include "../lib/region.h"
#include "../lib/save.h"
#include "../lib/statics.h"
#include "../lib/tiledata.h"
#include "../lib/util.h"
#include "item.h"

const char progname[] = "treefill";

static Statics statics;
static Tiledata tiledata;
static Itemres itemres;
static Save *world;

static void
usage(void)
{
	fprintf(stderr, "usage: treefill staidx0.mul statics0.mul "
	    "tiledata.mul itemres.mul\n");
	exit(2);
}

/*
 * puttree puts an item on a tree of the map, whose block starts at x, y.
 */
static void
puttree(const Static *s, int x, int y)
{
	Object *o;

	o = additem(world, kindof(&tiledata, s->type), s->type, x + s->x,
	    y + s->y, s->z);
	if (s->hue != 0)
		addstring(o, format("hue=%d", s->hue));
	addresources(o, &itemres, s->type);
	fasten(o, tiledata.tile[s->type].weight);
}

int
main(int argc, char *argv[])
{
	const Static *s;
	int block, i, x, y;

	if (getopt(argc, argv, "") != -1 || argc - optind != 4)
		usage();
	argv += optind;
	readstatics(&statics, argv[0], argv[1], MAPBLOCKS);
	readtiledata(&tiledata, argv[2]);
	readitemres(&itemres, argv[3]);
	world = newsave(MAPBLOCKS);
	i = 0;
	for (block = 0; block < MAPBLOCKS; block++) {
		blockplace(block, &x, &y);
		for (; i < statics.first[block + 1]; i++) {
			s = &statics.item[i];
			if (isfruittree(s->type))
				puttree(s, x, y);
		}
	}
	writetext(world, stdout);
	flush();
	return 0;
}
