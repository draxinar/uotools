/*
 * decofill.c: place the decoration of RunUO.
 *
 * Its .cfg files have groups of lines, each with a blank line after it:
 *
 *	WoodenBench 0x0B2D (Hue=0x1BB)
 *	1497 1616 20
 *	1498 1616 20
 *
 * The first line has a type of RunUO, the type of the item, and parameters.
 * The others are places. Its source files have the pieces of what takes up more
 * than one tile.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../lib/cliloc.h"
#include "../lib/itemres.h"
#include "../lib/lines.h"
#include "../lib/map.h"
#include "../lib/region.h"
#include "../lib/save.h"
#include "../lib/tiledata.h"
#include "../lib/util.h"
#include "item.h"

/*
 * A group of the same items.
 */
typedef struct Group Group;
struct Group {
	int type;
	int hue;
	int hidden; /* nobody sees it */
	int single; /* it has one piece, or lists all of them */
	char *text; /* what players see when they look at it, or NULL */
};

/*
 * A piece of something that takes up more than one tile, and where it is.
 */
typedef struct Piece Piece;
struct Piece {
	int whole; /* the number of that thing */
	int type;
	int x;
	int y;
};

/*
 * The height of a door.
 */
enum { DOORHEIGHT = 16 };

const char progname[] = "decofill";

/*
 * The types of RunUO that nobody sees.
 */
static const char *const hidden[] = {
	"KeywordTeleporter", "SkillTeleporter", "Spawner", "Teleporter"
};

static Tiledata tiledata;
static Itemres itemres;
static Regions regions;
static Cliloc cliloc;

/*
 * The pieces of all things, those of one in a row, and the number of the last
 * thing.
 */
static Piece *pieces;
static size_t npiece;
static int nwhole;

/*
 * What decofill writes.
 */
static Save *world;

static void
usage(void)
{
	fprintf(stderr, "usage: decofill tiledata.mul itemres.mul regions.txt "
	    "cliloc.enu [addon.cs ...] file.cfg ...\n");
	exit(2);
}

/*
 * addpiece adds a piece to the last thing.
 */
static void
addpiece(int type, int x, int y)
{
	Piece *p;

	pieces = grow(pieces, npiece, sizeof *pieces);
	p = &pieces[npiece++];
	p->whole = nwhole;
	p->type = type;
	p->x = x;
	p->y = y;
}

/*
 * readoffset reads a comma and a distance in tiles, as readint does.
 */
static int
readoffset(char **s, int *n)
{
	return skip(s, ",") && readint(s, n) == 0 && *n > -MAPWIDTH &&
	    *n < MAPWIDTH ? 0 : -1;
}

/*
 * readpieces reads the classes in a source file of RunUO. One for a thing with
 * several pieces has a line for each:
 *
 *	AddComponent( new AddonComponent( 0xA7C ), 0, 1, 0 );
 *
 * The three numbers at the end are its place. Pieces with types in a row can
 * have a counter for them:
 *
 *	int itemID = 0x1731;
 *	AddComponent( new AddonComponent( itemID++ ), -2, +1, 0 );
 */
static void
readpieces(const char *path)
{
	Lines l;
	char *s;
	int next, type, x, y;

	next = 0;
	openlines(&l, path);
	while ((s = nextline(&l)) != NULL) {
		if (strstr(s, "class ") != NULL)
			nwhole++;
		if (skip(&s, "int itemID =") && readint(&s, &type) == 0 &&
		    type >= 0 && type < tiledata.n)
			next = type;
		if (!skip(&s, "AddComponent( new "))
			continue;
		s += strcspn(s, " ");
		if (skip(&s, " itemID++"))
			type = next++;
		else if (skip(&s, " ++itemID"))
			type = ++next;
		else if (readint(&s, &type) != 0)
			continue;
		if (type >= 0 && skip(&s, " )") && readoffset(&s, &x) == 0 &&
		    readoffset(&s, &y) == 0 && *s == ',')
			addpiece(type, x, y);
	}
}

/*
 * addothers adds what has two pieces, but no class of its own: a bloody ankh,
 * and a second kind of loom.
 */
static void
addothers(void)
{
	nwhole++;
	addpiece(0x1E5D, 0, 0);
	addpiece(0x1E5C, 1, 0);
	nwhole++;
	addpiece(0x1065, 0, 0);
	addpiece(0x1066, 1, 0);
}

/*
 * hasdoor reports whether a place has a door that something at height z would
 * block.
 */
static int
hasdoor(int x, int y, int z)
{
	const Object *o;
	int ox, oy, oz;

	for (o = world->block[blockat(x, y)].first; o != NULL; o = o->next) {
		if (getplace(o, &ox, &oy, &oz) == 0 && ox == x && oy == y &&
		    abs(oz - z) < DOORHEIGHT &&
		    tiledata.tile[getnumber(o, "type")].flags & DOOR)
			return 1;
	}
	return 0;
}

/*
 * putpiece puts one piece of a group at a place, if it is not there already,
 * perhaps as a lever in its other position, and does not block a door. The
 * client has nothing to show for a type whose record in tiledata.mul is blank.
 */
static void
putpiece(const Group *g, int type, int x, int y, int z)
{
	const Tile *tile;
	Object *o;

	if (type >= tiledata.n || blockat(x, y) < 0 ||
	    isthere(world, type, x, y, z) ||
	    isthere(world, turned(type), x, y, z))
		return;
	tile = &tiledata.tile[type];
	if (tile->name[0] == '\0' && tile->flags == 0)
		return;
	if ((tile->flags & (IMPASSABLE | DOOR)) == IMPASSABLE &&
	    hasdoor(x, y, z))
		return;
	o = additem(world, kindof(&tiledata, type), type, x, y, z);
	if (g->hue != 0)
		addstring(o, format("hue=%d", g->hue));
	if (g->text != NULL)
		addtext(o, g->text);
	if (isfruittree(type))
		addresources(o, &itemres, type);
	addtrap(o, type, x, y, z);
	if (!isfilled(&regions, type, x, y, z)) {
		if (getkind(o) == 'D')
			addhome(o, x, y, z);
		fasten(o, tile->weight);
		return;
	}
	addfilled(o, x, y, z);
	if (isinarea(&regions, "CITY_", x, y, z) ||
	    isinarea(&regions, "JUSTICE_", x, y, z))
		addscript(o, "needsteal 0");
}

/*
 * put puts what a group has at a place. If RunUO builds it from pieces, the one
 * of the group's type is at that place, and the others are around it.
 */
static void
put(const Group *g, int x, int y, int z)
{
	const Piece *p;
	size_t i;

	putpiece(g, g->type, x, y, z);
	if (g->single)
		return;
	for (i = 0; i < npiece && pieces[i].type != g->type; i++)
		;
	if (i == npiece)
		return;
	x -= pieces[i].x;
	y -= pieces[i].y;
	for (p = pieces; p < pieces + npiece; p++) {
		if (p->whole == pieces[i].whole && p != &pieces[i])
			putpiece(g, p->type, x + p->x, y + p->y, z);
	}
}

/*
 * readhead reads the first line of a group.
 */
static void
readhead(Group *g, const Lines *l, char *line)
{
	const char *text;
	char *p;
	size_t i, n;
	int number;

	n = strcspn(line, " ");
	p = line + n;
	g->type = -1;
	if (isalpha((unsigned char)*line))
		readint(&p, &g->type);
	if (g->type < 0)
		badline(l, "a type of RunUO and the type of an item");
	line[n] = '\0';
	g->hidden = g->type <= 1;
	for (i = 0; i < NELEM(hidden); i++) {
		if (strcmp(line, hidden[i]) == 0)
			g->hidden = 1;
	}
	g->single = strstr(line, "Addon") == NULL &&
	    strstr(line, "Ankh") == NULL;
	g->hue = 0;
	free(g->text);
	g->text = NULL;
	text = NULL;
	for (p = strtok(p, "(;)"); p != NULL; p = strtok(NULL, "(;)")) {
		p += strspn(p, " ");
		if (skip(&p, "Hue=")) {
			if (readint(&p, &g->hue) != 0 || g->hue < 0 ||
			    g->hue > 0xFFFF)
				badline(l, "a number up to 65535 after Hue=");
		} else if (skip(&p, "LabelNumber=")) {
			if (readint(&p, &number) == 0)
				text = getmessage(&cliloc, number);
			if (text == NULL)
				badline(l, "the number of a message after "
				    "LabelNumber=");
		} else if (skip(&p, "Name=")) {
			text = p;
		}
	}
	if (text != NULL)
		g->text = check(strdup(text));
}

/*
 * decorate puts what is in a file into the world.
 */
static void
decorate(const char *path)
{
	Group g;
	Lines l;
	char *line;
	int inside, x, y, z;

	g.text = NULL;
	inside = 0;
	openlines(&l, path);
	while ((line = nextline(&l)) != NULL) {
		if (*line == '#')
			continue;
		if (*line == '\0') {
			inside = 0;
		} else if (!inside) {
			inside = 1;
			readhead(&g, &l, line);
		} else if (readplace(&line, &x, &y, &z) != 0) {
			badline(&l, "a place on the map");
		} else if (!g.hidden) {
			put(&g, x, y, z);
		}
	}
	free(g.text);
}

/*
 * issource reports whether a file is a source file, by its name.
 */
static int
issource(const char *path)
{
	const char *p;

	p = strrchr(path, '.');
	return p != NULL && strcmp(p, ".cs") == 0;
}

int
main(int argc, char *argv[])
{
	int i;

	if (getopt(argc, argv, "") != -1 || argc - optind < 5)
		usage();
	argv += optind;
	readtiledata(&tiledata, argv[0]);
	readitemres(&itemres, argv[1]);
	readregions(&regions, argv[2]);
	readcliloc(&cliloc, argv[3]);
	for (i = 4; argv[i] != NULL; i++) {
		if (issource(argv[i]))
			readpieces(argv[i]);
	}
	addothers();
	world = newsave(MAPBLOCKS);
	for (i = 4; argv[i] != NULL; i++) {
		if (!issource(argv[i]))
			decorate(argv[i]);
	}
	writetext(world, stdout);
	flush();
	return 0;
}
