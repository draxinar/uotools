/*
 * scriptfill.c: place the objects that scripts bring to life: teleporters,
 * moongates, bounty boards, and the doors, switches and traps of the dungeons.
 *
 * A line of a table has the place of an object, its type and its scripts:
 *
 *	5425 1875 13 0x1092 cov1_gas_trap_switch
 *	512 1559 0 - teleporter @loc dest 5394 127 0
 *	5493,200,3x8 0x1092 sha_teler_switch + sha_switch_hint
 *
 * The server keeps an object of the type "-" to itself. An area in the place of
 * a place stands for the places of all items of the type that the world has
 * there. Each script has the values of its variables behind it:
 *
 *	int Q468 1
 *	str keyword om\ om\ om
 *	loc Q4N2 5570 198 0
 *	obj Q5GO dec_orbmaster
 *	lis Q5GL 2 str one int 2
 *
 * A backslash goes before a space in a string. The value of an obj is a
 * script, and means the last object above that has it. With @ before the kind,
 * the variable belongs to the object.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../lib/itemres.h"
#include "../lib/lines.h"
#include "../lib/map.h"
#include "../lib/region.h"
#include "../lib/save.h"
#include "../lib/tiledata.h"
#include "../lib/util.h"
#include "item.h"

/*
 * The type of an object that is not drawn, and the flag of one that the server
 * keeps to itself.
 *
 * ouo d60481a8 item.h CItem_IsServerOnly, 0x00486AB7
 */
enum { NODRAW = 1, SERVERONLY = 16 };

const char progname[] = "scriptfill";

/*
 * A script, and the number of an object that has it.
 */
typedef struct Holder Holder;
struct Holder {
	char *script;
	long long id;
};

/*
 * The scripts so far, in the order of the tables.
 */
static Holder *holders;
static size_t nholder;

static Tiledata tiledata;
static Regions regions;

/*
 * The world so far, and what scriptfill adds to it.
 */
static Save *world;
static Save *added;

static void
usage(void)
{
	fprintf(stderr, "usage: scriptfill tiledata.mul regions.txt world.txt "
	    "file.cfg ...\n");
	exit(2);
}

/*
 * word returns the next word of a line, with its backslashes, and moves *s
 * behind it. It returns NULL if there is none, or if a backslash ends it.
 */
static char *
word(char **s)
{
	char *p, *start;

	start = *s + strspn(*s, " \t");
	for (p = start; *p != '\0' && *p != ' ' && *p != '\t'; p++) {
		if (*p != '\\')
			continue;
		p++;
		if (*p == '\0')
			return NULL;
	}
	if (p == start)
		return NULL;
	*s = p;
	if (*p != '\0') {
		*p = '\0';
		(*s)++;
	}
	return start;
}

/*
 * holderof returns the number of the last object above that has a script.
 */
static long long
holderof(const Lines *l, const char *script)
{
	size_t i;

	for (i = nholder; i > 0; i--) {
		if (strcmp(holders[i - 1].script, script) == 0)
			return holders[i - 1].id;
	}
	error("%s:%d: no object above has the script %s", l->path, l->lineno,
	    script);
	return 0;
}

static char *readlist(const Lines *l, char **s, int n);

/*
 * readvalue reads the value of a variable, and returns it as it is in a save.
 */
static char *
readvalue(const Lines *l, char **s, const char *kind)
{
	char *w;
	int n, x, y, z;

	if (strcmp(kind, "int") == 0) {
		if (readint(s, &n) == 0)
			return format("%d", n);
		badline(l, "a number");
	}
	if (strcmp(kind, "str") == 0) {
		w = word(s);
		if (w != NULL)
			return format("%s", w);
		badline(l, "a string");
	}
	if (strcmp(kind, "loc") == 0) {
		if (readplace(s, &x, &y, &z) == 0)
			return format("%d %d %d", x, y, z);
		badline(l, "a place on the map");
	}
	if (strcmp(kind, "obj") == 0) {
		w = word(s);
		if (w != NULL)
			return format("%lld", holderof(l, w));
		badline(l, "the script of an object");
	}
	if (strcmp(kind, "lis") == 0) {
		if (readint(s, &n) == 0 && n >= 0)
			return readlist(l, s, n);
		badline(l, "the length of a list");
	}
	badline(l, "int, str, loc, obj or lis");
	return NULL;
}

/*
 * readlist reads the n items of a list, each with its kind.
 */
static char *
readlist(const Lines *l, char **s, int n)
{
	const char *kind;
	char *item, *list, *t;
	int i;

	list = format("%d", n);
	for (i = 0; i < n; i++) {
		kind = word(s);
		if (kind == NULL) {
			badline(l, "another item of the list");
			break;
		}
		item = readvalue(l, s, kind);
		t = format("%s %s %s", list, kind, item);
		free(item);
		free(list);
		list = t;
	}
	return list;
}

/*
 * readscript reads a script and its variables, up to a + or the end of the
 * line, and gives them to an object. It reports whether there was a +.
 */
static int
readscript(const Lines *l, char **s, Object *o)
{
	const char *kind, *name, *script;
	char *t, *value, *vars;
	int isown, n;

	script = word(s);
	if (script == NULL || strcmp(script, "+") == 0)
		badline(l, "a script");
	n = 0;
	vars = format("");
	while ((kind = word(s)) != NULL && strcmp(kind, "+") != 0) {
		isown = kind[0] == '@';
		if (isown)
			kind++;
		name = word(s);
		if (name == NULL)
			badline(l, "the name of a variable");
		value = readvalue(l, s, kind);
		if (isown) {
			addstring(o, format("wom_var=%s %s %s", kind, name,
			    value));
		} else {
			t = format("%s %s %s %s", vars, kind, name, value);
			free(vars);
			vars = t;
			n++;
		}
		free(value);
	}
	if (kind == NULL && (*s)[strspn(*s, " \t")] != '\0')
		badline(l, "a variable or +");
	t = format("%s %d%s", script, n, vars);
	addscript(o, t);
	free(t);
	free(vars);

	holders = grow(holders, nholder, sizeof holders[0]);
	holders[nholder].script = format("%s", script);
	holders[nholder++].id = getnumber(o, "id");
	return kind != NULL;
}

/*
 * addlever gives a switch or lever the scripts of both its types, which turn
 * it. The server adds them itself, but in front of the others, and there they
 * keep the use of the switch to themselves.
 *
 * ouo a281ab2c wombat_compile.c ValidateInWorld, 0x00425FD2
 */
static void
addlever(Object *o, int type)
{
	char *s;

	if (turned(type) == type)
		return;
	s = format("%d 0", type);
	addscript(o, s);
	free(s);
	s = format("%d 0", turned(type));
	addscript(o, s);
	free(s);
}

/*
 * place places an object of a type, with the scripts that are left of a line. A
 * hidden one stays at its place as if it weighed 255.
 *
 * ouo d60481a8 item.c CItem_IsMoveable_VT, 0x0048A1B3
 */
static void
place(const Lines *l, char *s, int type, int ishidden, int x, int y, int z)
{
	Object *o;

	o = additem(added, kindof(&tiledata, type), type, x, y, z);
	while (readscript(l, &s, o))
		;
	addlever(o, type);
	if (ishidden)
		addstring(o, format("stat=%d", SERVERONLY));
	if (isfilled(&regions, type, x, y, z))
		addfilled(o, x, y, z);
	else
		fasten(o, ishidden ? 255 : tiledata.tile[type].weight);
}

/*
 * placeall places an object at each item of a type in an area, and returns how
 * many there are. A lever counts in both of its positions.
 */
static int
placeall(const Lines *l, const char *s, int type, const Area *a)
{
	const Object *o;
	char *t;
	int i, n, x, y, z;
	long long have;

	n = 0;
	for (i = 0; i < world->nblock; i++) {
		for (o = world->block[i].first; o != NULL; o = o->next) {
			have = getnumber(o, "type");
			if (!isitem(o) ||
			    (have != type && have != turned(type)) ||
			    getplace(o, &x, &y, &z) != 0 ||
			    blockat(x, y) < 0 || !inarea(a, x, y))
				continue;
			t = format("%s", s);
			place(l, t, type, 0, x, y, z);
			free(t);
			n++;
		}
	}
	return n;
}

/*
 * readobject reads an object from a line, or those of an area.
 */
static void
readobject(const Lines *l, char *s)
{
	Area area;
	char *w;
	int isarea, ishidden, type, x, y, z;

	isarea = s[strcspn(s, ", \t")] == ',';
	if (isarea) {
		w = word(&s);
		if (w == NULL || parsearea(&area, w) != 0)
			badline(l, "an area such as 5432,1848,48x80");
	} else if (readplace(&s, &x, &y, &z) != 0) {
		badline(l, "a place on the map");
	}
	w = word(&s);
	ishidden = !isarea && w != NULL && strcmp(w, "-") == 0;
	type = NODRAW;
	if (!ishidden && (w == NULL || readint(&w, &type) != 0 || *w != '\0' ||
	    type <= 0 || type >= tiledata.n))
		badline(l, isarea ? "a type" : "a type or -");
	if (!isarea)
		place(l, s, type, ishidden, x, y, z);
	else if (placeall(l, s, type, &area) == 0)
		badline(l, "an area with an item of the type");
}

/*
 * readtable places the objects of a table.
 */
static void
readtable(const char *path)
{
	Lines l;
	char *s;

	openlines(&l, path);
	while ((s = nextline(&l)) != NULL) {
		if (*s != '\0' && *s != '#')
			readobject(&l, s);
	}
}

int
main(int argc, char *argv[])
{
	int i;

	if (getopt(argc, argv, "") != -1 || argc - optind < 4)
		usage();
	argv += optind;
	readtiledata(&tiledata, argv[0]);
	readregions(&regions, argv[1]);
	world = readtext(argv[2]);
	added = newsave(MAPBLOCKS);
	for (i = 3; argv[i] != NULL; i++)
		readtable(argv[i]);
	writetext(added, stdout);
	flush();
	return 0;
}
