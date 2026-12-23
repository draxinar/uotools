/*
 * doorfill.c: hang the doors of a list, and doors in the other openings of
 * walls.
 *
 * The list is that of UOX3, with a type and a place in each line:
 *
 *	1709|#|0|12|2029|2791|30|0|0|2|0|0|0|400000|125|0|0|0|0|0|0|0|0|0
 *
 * A few of its doors stand on open ground. They are left out.
 *
 * An opening is one or two tiles wide and has a floor. The pieces of wall on
 * its two sides are at the height of the floor, and of types that can be the
 * frame of a door. The rule is that of RunUO, and so are its lists of types and
 * places, which are in a source file.
 *
 * In the demo's part of the map, both find the places of all 68 doors that the
 * demo has. The list has the hinges of all on the right side, and the rule those
 * of 57.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../lib/ground.h"
#include "../lib/itemres.h"
#include "../lib/lines.h"
#include "../lib/map.h"
#include "../lib/region.h"
#include "../lib/save.h"
#include "../lib/statics.h"
#include "../lib/tiledata.h"
#include "../lib/util.h"
#include "item.h"

/*
 * The types of doors, named after the side with the hinges. The server finds
 * the side in tiledata.mul, where these have layers 0, 1, 4 and 5.
 *
 * ouo d60481a8 packet_handler.c DoorOpen, 0x004DB2C1
 */
enum { WEST = 0x06A5, EAST = 0x06A7, SOUTH = 0x06AD, NORTH = 0x06AF };

/*
 * The height of a door.
 */
enum { HEIGHT = 16 };

/*
 * The sides of an opening.
 */
enum { W = 1, E = 2, N = 4, S = 8 };

const char progname[] = "doorfill";

/*
 * The lists of RunUO with the types of wall that can be on each side.
 */
static const struct {
	const char *name;
	int side;
} lists[] = {
	{ "m_WestFrames ", W },
	{ "m_EastFrames ", E },
	{ "m_NorthFrames ", N },
	{ "m_SouthFrames ", S }
};

/*
 * Some areas of the map.
 */
typedef struct Areas Areas;
struct Areas {
	Area *area;
	size_t n;
};

/*
 * The sides of an opening that each type of wall can be on, the areas with
 * towns, and openings that stay open.
 */
static unsigned char frame[0x10000];
static Areas towns;
static Areas passages;

/*
 * What is there already, and the doors.
 */
static uint8_t *ground;
static Statics statics;
static Tiledata tiledata;
static Save *world;
static Save *doors;

static void
usage(void)
{
	fprintf(stderr, "usage: doorfill map0.mul staidx0.mul statics0.mul "
	    "tiledata.mul doors.jsdata DoorGenerator.cs [world.txt]\n");
	exit(2);
}

/*
 * addarea adds an area from x0, y0 up to x1, y1, which is outside.
 */
static void
addarea(Areas *a, int x0, int y0, int x1, int y1)
{
	Area *p;

	a->area = grow(a->area, a->n, sizeof *a->area);
	p = &a->area[a->n++];
	p->x = x0;
	p->y = y0;
	p->width = x1 - x0;
	p->height = y1 - y0;
}

/*
 * isinany reports whether a tile is in one of some areas.
 */
static int
isinany(const Areas *a, int x, int y)
{
	size_t i;

	for (i = 0; i < a->n; i++) {
		if (inarea(&a->area[i], x, y))
			return 1;
	}
	return 0;
}

/*
 * hasnumbers reports whether a line has n numbers of 16 bits, and reads them.
 */
static int
hasnumbers(char *s, int *v, int n)
{
	int i;

	for (i = 0; i < n; i++) {
		if (nextnumber(&s, &v[i]) != 0 || v[i] < 0 || v[i] > 0xFFFF)
			return 0;
	}
	return 1;
}

/*
 * readrules reads the lists in RunUO's DoorGenerator.cs. Each has a head, lines
 * with an area or a type, and an end:
 *
 *	private static Rectangle2D[] m_BritRegions = new Rectangle2D[]
 *	new Rectangle2D( new Point2D( 250, 750 ), new Point2D( 775, 1330 ) ),
 *	};
 *	private static int[] m_SouthFrames = new int[]
 *	0x0006,
 *	};
 *
 * A condition has the openings that stay open:
 *
 *	if ( y == 1743 && x >= 1343 && x <= 1344 )
 */
static void
readrules(const char *path)
{
	Lines l;
	char *s;
	int istown, side, v[4];
	size_t i;

	istown = 0;
	side = 0;
	openlines(&l, path);
	while ((s = nextline(&l)) != NULL) {
		if (strstr(s, "[] m_") != NULL) {
			istown = strstr(s, "m_BritRegions ") != NULL;
			side = 0;
			for (i = 0; i < NELEM(lists); i++) {
				if (strstr(s, lists[i].name) != NULL)
					side = lists[i].side;
			}
		} else if (strcmp(s, "};") == 0) {
			istown = 0;
			side = 0;
		} else if (side != 0 && hasnumbers(s, v, 1)) {
			frame[v[0]] |= side;
		} else if (istown && hasnumbers(s, v, 4)) {
			addarea(&towns, v[0], v[1], v[2], v[3]);
		} else if (skip(&s, "if ( y == ") && hasnumbers(s, v, 3)) {
			addarea(&passages, v[1], v[0], v[2] + 1, v[0] + 1);
		} else if (skip(&s, "if ( x == ") && hasnumbers(s, v, 3)) {
			addarea(&passages, v[0], v[1], v[0] + 1, v[2] + 1);
		}
	}
	if (towns.n == 0)
		error("%s: want the list m_BritRegions of RunUO", path);
}

/*
 * hasframe reports whether a place has a piece of wall that can be on a side
 * of an opening.
 */
static int
hasframe(int x, int y, int z, int side)
{
	const Static *p;
	int block, i;

	block = blockat(x, y);
	if (block < 0)
		return 0;
	for (i = statics.first[block]; i < statics.first[block + 1]; i++) {
		p = &statics.item[i];
		if (p->x == x % 8 && p->y == y % 8 && p->z == z &&
		    (frame[p->type] & side) != 0)
			return 1;
	}
	return 0;
}

/*
 * leavesroom reports whether an item of a type at height itemz leaves room for
 * a door at height z. If one can stand on the item at z, it sets floor.
 */
static int
leavesroom(long long type, int itemz, int z, int *floor)
{
	const Tile *t;
	int top;

	if (type < 0 || type >= tiledata.n)
		return 1;
	t = &tiledata.tile[type];
	top = itemz + (t->flags & BRIDGE ? t->height / 2 : t->height);
	if ((t->flags & (IMPASSABLE | SURFACE)) == SURFACE && top == z)
		*floor = 1;
	return (t->flags & (IMPASSABLE | SURFACE | DOOR)) == 0 || top <= z ||
	    itemz >= z + HEIGHT;
}

/*
 * allleaveroom is leavesroom for all items of a save at a place.
 */
static int
allleaveroom(const Save *s, int x, int y, int z, int *floor)
{
	const Object *o;
	int ox, oy, oz;

	for (o = s->block[blockat(x, y)].first; o != NULL; o = o->next) {
		if (isitem(o) && getplace(o, &ox, &oy, &oz) == 0 && ox == x &&
		    oy == y && !leavesroom(getnumber(o, "type"), oz, z, floor))
			return 0;
	}
	return 1;
}

/*
 * isclear reports whether nothing at a place is in the way of a door at height
 * z. If one can stand on something there at z, it sets floor.
 */
static int
isclear(int x, int y, int z, int *floor)
{
	const Static *p;
	int block, i;

	block = blockat(x, y);
	if (block < 0)
		return 1;
	for (i = statics.first[block]; i < statics.first[block + 1]; i++) {
		p = &statics.item[i];
		if (p->x == x % 8 && p->y == y % 8 &&
		    !leavesroom(p->type, p->z, z, floor))
			return 0;
	}
	return allleaveroom(world, x, y, z, floor) &&
	    allleaveroom(doors, x, y, z, floor);
}

/*
 * fits reports whether a door can hang at a place: there is a floor, and
 * nothing in the way.
 */
static int
fits(int x, int y, int z)
{
	int floor;

	floor = landat(ground, blockat(x, y), x, y).z == z;
	return isclear(x, y, z, &floor) && floor && !isinany(&passages, x, y);
}

/*
 * isheld reports whether a place is in an opening one or two tiles wide that
 * goes east if dx is 1, or south if dy is 1.
 */
static int
isheld(int x, int y, int z, int dx, int dy)
{
	int before, after, floor;

	before = !isclear(x - dx, y - dy, z, &floor);
	after = !isclear(x + dx, y + dy, z, &floor);
	return (before && after) ||
	    (before && !isclear(x + 2 * dx, y + 2 * dy, z, &floor)) ||
	    (after && !isclear(x - 2 * dx, y - 2 * dy, z, &floor));
}

/*
 * hang hangs a door.
 */
static void
hang(int type, int x, int y, int z)
{
	fasten(additem(doors, "@=D", type, x, y, z),
	    tiledata.tile[type].weight);
}

/*
 * hanglist hangs the doors of a list that fit into an opening. Its first line
 * has only the version of its form.
 */
static void
hanglist(const char *path)
{
	Lines l;
	char *s;
	int hue, kind, type, x, y, z;

	openlines(&l, path);
	while ((s = nextline(&l)) != NULL) {
		if (strchr(s, '|') == NULL)
			continue;
		if (nextnumber(&s, &type) != 0 || nextnumber(&s, &hue) != 0 ||
		    nextnumber(&s, &kind) != 0 || nextnumber(&s, &x) != 0 ||
		    nextnumber(&s, &y) != 0 || nextnumber(&s, &z) != 0 ||
		    type < 0 || type >= tiledata.n || blockat(x, y) < 0)
			badline(&l, "the type and the place of a door");
		else if (tiledata.tile[type].flags & DOOR && fits(x, y, z) &&
		    (isheld(x, y, z, 1, 0) || isheld(x, y, z, 0, 1)))
			hang(type, x, y, z);
	}
}

/*
 * fill hangs one or two doors in the opening after a piece of wall at a place.
 * It goes east if dx is 1, or south if dy is 1.
 */
static void
fill(int x, int y, int z, int dx, int dy)
{
	int side;

	side = dx > 0 ? E : S;
	if (hasframe(x + 2 * dx, y + 2 * dy, z, side)) {
		if (fits(x + dx, y + dy, z))
			hang(dx > 0 ? WEST : SOUTH, x + dx, y + dy, z);
	} else if (hasframe(x + 3 * dx, y + 3 * dy, z, side) &&
	    fits(x + dx, y + dy, z) && fits(x + 2 * dx, y + 2 * dy, z)) {
		hang(dx > 0 ? WEST : NORTH, x + dx, y + dy, z);
		hang(dx > 0 ? EAST : SOUTH, x + 2 * dx, y + 2 * dy, z);
	}
}

/*
 * fillblock hangs the doors of the openings that start in a block.
 */
static void
fillblock(int block)
{
	const Static *p;
	int i, x, y;

	for (i = statics.first[block]; i < statics.first[block + 1]; i++) {
		p = &statics.item[i];
		blockplace(block, &x, &y);
		x += p->x;
		y += p->y;
		if (!isinany(&towns, x, y))
			continue;
		if (frame[p->type] & W)
			fill(x, y, p->z, 1, 0);
		if (frame[p->type] & N)
			fill(x, y, p->z, 0, 1);
	}
}

int
main(int argc, char *argv[])
{
	int i, n;

	if (getopt(argc, argv, "") != -1 || argc - optind < 6 ||
	    argc - optind > 7)
		usage();
	argv += optind;
	ground = readground(argv[0], &n);
	if (n < MAPBLOCKS)
		error("%s: %d blocks, want %d", argv[0], n, MAPBLOCKS);
	readstatics(&statics, argv[1], argv[2], MAPBLOCKS);
	readtiledata(&tiledata, argv[3]);
	readrules(argv[5]);
	world = readtext(argv[6]);
	if (world->nblock != MAPBLOCKS)
		error("%s: %d blocks, want %d",
		    argv[6] != NULL ? argv[6] : "standard input",
		    world->nblock, MAPBLOCKS);
	doors = newsave(MAPBLOCKS);
	hanglist(argv[4]);
	for (i = 0; i < MAPBLOCKS; i++)
		fillblock(i);
	writetext(doors, stdout);
	flush();
	return 0;
}
