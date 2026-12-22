/*
 * dynmerge.c: join saved worlds.
 *
 * The first file counts most. An object of a later one is left out where an
 * earlier one has the same thing. So is an item where an earlier file has a
 * visible one with a script, such as a switch that the later file has in
 * another position. All that stays is numbered anew.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../lib/map.h"
#include "../lib/ref.h"
#include "../lib/save.h"
#include "../lib/util.h"

/*
 * An object of the file at hand, which is joined to those before it.
 */
typedef struct Thing Thing;
struct Thing {
	Object *o;
	int block;
	uint32_t id;
	uint32_t newid; /* that of the twin if it is left out, or 0 */
	int out; /* it is left out */
	const Object *twin; /* what takes its place then, or NULL */
};

/*
 * What lies where on the map.
 */
typedef struct Place Place;
struct Place {
	int x;
	int y;
	int z;
	const Object *o;
};

const char progname[] = "dynmerge";

/*
 * The objects of the file at hand, and the same sorted by number. The first of
 * several with one number is the one that the server keeps.
 */
static Thing *thing;
static Thing **byid;
static int nthing;

/*
 * The places of the objects in the files before it, sorted.
 */
static Place *place;
static int nplace;

static void
usage(void)
{
	fprintf(stderr, "usage: dynmerge [-e x,y,WxH] in.txt ...\n");
	exit(2);
}

static int
cmpthing(const void *a, const void *b)
{
	const Thing *p, *q;

	p = *(const Thing *const *)a;
	q = *(const Thing *const *)b;
	if (p->id != q->id)
		return p->id < q->id ? -1 : 1;
	return p < q ? -1 : p > q;
}

static int
cmpplace(const void *a, const void *b)
{
	const Place *p, *q;

	p = a;
	q = b;
	if (p->x != q->x)
		return p->x < q->x ? -1 : 1;
	if (p->y != q->y)
		return p->y < q->y ? -1 : 1;
	return p->z < q->z ? -1 : p->z > q->z;
}

/*
 * cmpnumber orders like cmpplace, and those at one place by their numbers,
 * which count up as they come in. So the first one is found first.
 */
static int
cmpnumber(const void *a, const void *b)
{
	const Place *p, *q;
	long long m, n;
	int c;

	c = cmpplace(a, b);
	if (c != 0)
		return c;
	p = a;
	q = b;
	m = getnumber(p->o, "id");
	n = getnumber(q->o, "id");
	return m < n ? -1 : m > n;
}

/*
 * findthing returns the first object of the file that has a number, or NULL.
 */
static Thing *
findthing(uint32_t id)
{
	int hi, lo, mid;

	lo = 0;
	hi = nthing;
	while (lo < hi) {
		mid = lo + (hi - lo) / 2;
		if (byid[mid]->id < id)
			lo = mid + 1;
		else
			hi = mid;
	}
	return id != 0 && lo < nthing && byid[lo]->id == id ? byid[lo] : NULL;
}

/*
 * setplace sets p to an object and its place. It returns -1 if the object is
 * in a container.
 */
static int
setplace(Place *p, const Object *o)
{
	p->o = o;
	return getplace(o, &p->x, &p->y, &p->z);
}

/*
 * agree reports whether two objects have the same value of a property, or both
 * lack it.
 */
static int
agree(const Object *a, const Object *b, const char *key)
{
	const char *p, *q;

	p = getvalue(a, key);
	q = getvalue(b, key);
	return p == NULL || q == NULL ? p == q : strcmp(p, q) == 0;
}

/*
 * isunseen reports whether an item is of type 1, which the client does not
 * draw. Its scripts are all that there is to it.
 */
static int
isunseen(const Object *o)
{
	return getnumber(o, "type") == 1;
}

/*
 * hasscripts reports whether an object has all scripts of another one.
 */
static int
hasscripts(const Object *a, const Object *b)
{
	const char *s;
	size_t len;
	int i, j;

	for (i = 1; i < b->nstr; i++) {
		s = b->str[i];
		if (strncmp(s, "wom_scr=", 8) != 0)
			continue;
		len = strcspn(s, " ");
		for (j = 1; j < a->nstr; j++) {
			if (strncmp(a->str[j], s, len) == 0 &&
			    (a->str[j][len] == ' ' || a->str[j][len] == '\0'))
				break;
		}
		if (j == a->nstr)
			return 0;
	}
	return 1;
}

/*
 * issame reports whether an object is the same thing as an earlier one at its
 * place. Several can stand at one place that no one sees, and so can people. So
 * those have to agree in more than their types.
 */
static int
issame(const Object *earlier, const Object *o)
{
	if (isitem(earlier) != isitem(o) || !agree(earlier, o, "type"))
		return 0;
	if (isitem(o))
		return !isunseen(o) || hasscripts(earlier, o);
	return agree(earlier, o, "name") && agree(earlier, o, "acct");
}

/*
 * isactive reports whether an object is an item with a script, which one can
 * see and which stays, as a corpse does not.
 */
static int
isactive(const Object *o)
{
	return isitem(o) && getkind(o) != 'X' &&
	    getvalue(o, "wom_scr") != NULL && !isunseen(o);
}

/*
 * findtwin returns the object of an earlier file that takes the place of an
 * object, or NULL.
 */
static const Object *
findtwin(const Object *o)
{
	Place p;
	const Object *twin;
	const Place *q;

	if (setplace(&p, o) != 0)
		return NULL;
	q = bsearch(&p, place, (size_t)nplace, sizeof place[0], cmpplace);
	if (q == NULL)
		return NULL;
	while (q > place && cmpplace(q - 1, &p) == 0)
		q--;
	twin = NULL;
	for (; q < place + nplace && cmpplace(q, &p) == 0; q++) {
		if (issame(q->o, o))
			return q->o;
		if (isitem(o) && !isunseen(o) && isactive(q->o))
			twin = q->o;
	}
	return twin;
}

/*
 * isleft reports whether an object lies in the area that is left to the first
 * file. A player there stays.
 */
static int
isleft(const Object *o, const Area *area)
{
	Place p;

	return getkind(o) != 'P' && setplace(&p, o) == 0 &&
	    inarea(area, p.x, p.y);
}

/*
 * load makes the things of a file.
 */
static void
load(const Save *s, const Area *area)
{
	Object *o;
	Thing *t;
	int i;

	nthing = 0;
	for (i = 0; i < s->nblock; i++) {
		for (o = s->block[i].first; o != NULL; o = o->next) {
			t = &thing[nthing];
			t->o = o;
			t->block = i;
			t->id = (uint32_t)getnumber(o, "id");
			t->newid = 0;
			t->twin = findtwin(o);
			t->out = t->twin != NULL || isleft(o, area);
			byid[nthing++] = t;
		}
	}
	qsort(byid, (size_t)nthing, sizeof byid[0], cmpthing);
}

/*
 * empty leaves out what is in containers that are left out. So it does if the
 * file lacks the container, as the server would.
 *
 * ouo a281ab2c dynamic.c LoadDynamic0_ParseBlock, 0x004C9184
 */
static void
empty(void)
{
	Thing *in, *t;
	uint32_t cont;
	int more;

	do {
		more = 0;
		for (t = thing; t < thing + nthing; t++) {
			cont = (uint32_t)getnumber(t->o, "cont");
			in = findthing(cont);
			if (!t->out && cont != 0 && (in == NULL || in->out)) {
				t->out = 1;
				more = 1;
			}
		}
	} while (more);
}

/*
 * renumber gives each object that stays the next number, and one with a twin
 * the number of that.
 */
static void
renumber(void)
{
	static uint32_t last;
	Thing *t;

	for (t = thing; t < thing + nthing; t++) {
		if (t->twin != NULL) {
			t->newid = (uint32_t)getnumber(t->twin, "id");
		} else if (!t->out) {
			t->newid = ++last;
			if (isitem(t->o) || getkind(t->o) == 'E')
				t->newid |= ITEM;
		}
	}
}

/*
 * setid gives an object its number. An object without one gets it as its first
 * property, since the server needs it for the variables and scripts.
 *
 * ouo a281ab2c dynamic.c LoadDynamic0_ParseBlock, 0x004C9184
 */
static void
setid(Object *o, uint32_t id)
{
	char *s;
	int i;

	s = format("id=%lu", (unsigned long)id);
	for (i = 1; i < o->nstr; i++) {
		if (strncmp(o->str[i], "id=", 3) == 0) {
			free(o->str[i]);
			o->str[i] = s;
			return;
		}
	}
	insertstring(o, 1, s);
}

/*
 * newid returns the new number of an object of the file, or 0 if the file lacks
 * it.
 */
static uint32_t
newid(uint32_t id)
{
	Thing *t;

	t = findthing(id);
	return t != NULL ? t->newid : 0;
}

/*
 * join moves the objects of a file to the save of those before it.
 */
static void
join(Save *to, Save *from, const Area *area)
{
	Thing *t;

	load(from, area);
	empty();
	renumber();
	for (t = thing; t < thing + nthing; t++) {
		if (t->out) {
			freeobject(t->o);
			continue;
		}
		setid(t->o, t->newid);
		changerefs(t->o, newid);
		putobject(to, t->block, t->o);
		if (setplace(&place[nplace], t->o) == 0)
			nplace++;
	}
	qsort(place, (size_t)nplace, sizeof place[0], cmpnumber);
	from->nblock = 0;
	freesave(from);
}

int
main(int argc, char *argv[])
{
	static const Area nowhere;
	Area area;
	Save **in, *out;
	size_t n;
	int c, i;

	area = nowhere;
	while ((c = getopt(argc, argv, "e:")) != -1) {
		if (c != 'e' || parsearea(&area, optarg) != 0)
			usage();
	}
	argc -= optind;
	argv += optind;
	if (argc < 1)
		usage();
	in = check(calloc((size_t)argc, sizeof in[0]));
	n = 1;
	for (i = 0; i < argc; i++) {
		in[i] = readtext(argv[i]);
		if (in[i]->nblock != in[0]->nblock)
			error("%s: %d blocks, but %s has %d", argv[i],
			    in[i]->nblock, argv[0], in[0]->nblock);
		n += countobjects(in[i]);
	}
	thing = check(calloc(n, sizeof thing[0]));
	byid = check(calloc(n, sizeof byid[0]));
	place = check(calloc(n, sizeof place[0]));
	out = newsave(in[0]->nblock);
	for (i = 0; i < argc; i++)
		join(out, in[i], i == 0 ? &nowhere : &area);
	free(in);
	writetext(out, stdout);
	freesave(out);
	flush();
	return 0;
}
