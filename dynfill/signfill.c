/*
 * signfill.c: place signs from lists such as RunUO's signs.cfg.
 *
 * A line of a list has a map, the type of a sign, its place and its text, which
 * is a message of the client by its number, or the text itself:
 *
 *	0 3007 1640 1688 32 #1016045
 *	0 3084 2732 2192 0 A place fer yer stuff
 *	0 3083 2232 1199 0 -
 *	0 2978 3778 2256 20
 *
 * The first line for a type at a place counts. With the text -, there is no
 * such sign. A post has no text.
 */

#define _POSIX_C_SOURCE 200809L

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
 * The maps of RunUO start with Britannia, where 0 is both of its facets and 1
 * is Felucca. From 2 on they are Trammel and the later worlds.
 */
enum { FELUCCA = 1 };

/*
 * The highest type of an item.
 */
enum { MAXTYPE = 0x3FFF };

const char progname[] = "signfill";

static Cliloc cliloc;

/*
 * The signs, and those that are left out.
 */
static Save *world;
static Save *without;

static void
usage(void)
{
	fprintf(stderr, "usage: signfill cliloc.enu signs.cfg ...\n");
	exit(2);
}

/*
 * textof returns the text at the end of a line, or the message that it names.
 * It returns NULL if there is none.
 */
static const char *
textof(const Lines *l, char *s)
{
	const char *text;
	int n;

	s += strspn(s, " \t");
	if (*s == '\0')
		return NULL;
	if (*s != '#')
		return s;
	s++;
	text = NULL;
	if (readint(&s, &n) == 0 && *s == '\0')
		text = getmessage(&cliloc, n);
	if (text == NULL)
		badline(l, "the number of a message after #");
	return text;
}

/*
 * putsign places a sign or a post of a type, whose place and text end the line
 * at s. All of these types have the weight 255.
 */
static void
putsign(const Lines *l, char *s, int type)
{
	const char *text;
	Object *o;
	int x, y, z;

	if (readplace(&s, &x, &y, &z) != 0)
		badline(l, "a place on the map");
	text = textof(l, s);
	if (isthere(world, type, x, y, z) || isthere(without, type, x, y, z))
		return;
	if (text != NULL && strcmp(text, "-") == 0) {
		additem(without, "@=D", type, x, y, z);
		return;
	}
	o = additem(world, "@=D", type, x, y, z);
	if (text != NULL)
		addtext(o, text);
	fasten(o, 255);
}

/*
 * readsign places the sign of a line, if it is in Britannia.
 */
static void
readsign(const Lines *l, char *s)
{
	int map, type;

	if (readint(&s, &map) != 0 || map < 0 || readint(&s, &type) != 0 ||
	    type <= 0 || type > MAXTYPE)
		badline(l, "a map and the type of a sign");
	else if (map <= FELUCCA)
		putsign(l, s, type);
}

/*
 * readsigns places the signs of a list.
 */
static void
readsigns(const char *path)
{
	Lines l;
	char *s;

	openlines(&l, path);
	while ((s = nextline(&l)) != NULL) {
		if (*s != '\0' && *s != '#')
			readsign(&l, s);
	}
}

int
main(int argc, char *argv[])
{
	int i;

	if (getopt(argc, argv, "") != -1 || argc - optind < 2)
		usage();
	argv += optind;
	readcliloc(&cliloc, argv[0]);
	world = newsave(MAPBLOCKS);
	without = newsave(MAPBLOCKS);
	for (i = 1; argv[i] != NULL; i++)
		readsigns(argv[i]);
	writetext(world, stdout);
	flush();
	return 0;
}
