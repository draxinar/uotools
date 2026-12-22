/*
 * dynstrip.c: remove objects from a saved world.
 *
 * Objects belong to others: a player has a backpack with all that is in it,
 * pets, houses with what stands in them, and corpses. dynstrip finds for each
 * object those that belong to it, and goes on from there to what belongs to
 * them.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../lib/ref.h"
#include "../lib/save.h"
#include "../lib/util.h"

/*
 * An object of the save.
 */
typedef struct Thing Thing;
struct Thing {
	Object *o;
	uint32_t id;
	int kind; /* a letter */
	int part; /* it is a part of a house or ship */
	int loose; /* it lies on the map, at x and y */
	int x;
	int y;
	Thing *in; /* its container */
	Thing **own; /* what belongs to it */
	int nown;
	Thing **holder; /* who built this house or ship, and its keys */
	int nholder;
	int mark;
	Thing *nextid; /* in the lists of byid and follow */
	Thing *nexttodo;
};

/*
 * A house or ship on the map.
 */
typedef struct House House;
struct House {
	Thing *first; /* the part whose number the others have */
	int left; /* the tiles that its parts cover */
	int right;
	int top;
	int bottom;
};

/*
 * What becomes of an object.
 */
enum { KEEP = 1, REMOVE };

/*
 * A character of an account.
 */
typedef struct Player Player;
struct Player {
	Thing *thing;
	uint32_t account;
	int slot;
	long long age; /* the time that it has played */
	const char *why; /* it goes, or NULL if it stays */
};

/*
 * The size of the hash table, a prime.
 */
enum { NHASH = 65521 };

/*
 * How many characters the client shows for an account.
 */
enum { SLOTS = 5 };

/*
 * The number of the first house in multi.txt. Those of the ships are smaller.
 */
enum { FIRSTHOUSE = 100 };

/*
 * The lengths of a salt and a hash in access.list, and of the longest name that
 * an account can have in the chat.
 */
enum { SALTLEN = 16, HASHLEN = 64, MAXCHATNAME = 31 };

const char progname[] = "dynstrip";

static Thing *thing; /* the objects in the order of the save */
static int nthing;
static Thing *byid[NHASH]; /* the first of each number */
static House *house;
static int nhouse;

static void
usage(void)
{
	fprintf(stderr, "usage: dynstrip -e kinds [in.txt]\n"
	    "       dynstrip -p [in.txt]\n"
	    "       dynstrip -c access.list [-v] [-m max] [in.txt]\n");
	exit(2);
}

/*
 * find returns the object with a number, or NULL. 0 is the number of none.
 */
static Thing *
find(uint32_t id)
{
	Thing *t;

	if (id == 0)
		return NULL;
	for (t = byid[id % NHASH]; t != NULL && t->id != id; t = t->nextid)
		;
	return t;
}

/*
 * addthing makes the thing of an object.
 */
static void
addthing(Thing *t, Object *o)
{
	Thing **list;
	int z;

	t->o = o;
	t->kind = getkind(o);
	t->part = getvalue(o, "multislave") != NULL;
	t->id = (uint32_t)getnumber(o, "id");
	/* the server keeps the first of two with one number */
	if (find(t->id) == NULL) {
		list = &byid[t->id % NHASH];
		t->nextid = *list;
		*list = t;
	}
	t->loose = getplace(o, &t->x, &t->y, &z) == 0;
}

/*
 * load makes the things of a save.
 */
static void
load(const Save *s)
{
	Object *o;
	int i;

	thing = check(calloc(countobjects(s) + 1, sizeof thing[0]));
	for (i = 0; i < s->nblock; i++) {
		for (o = s->block[i].first; o != NULL; o = o->next)
			addthing(&thing[nthing++], o);
	}
}

/*
 * give notes that one object belongs to another. Either can be NULL. A
 * character belongs to nobody.
 */
static void
give(Thing *owner, Thing *t)
{
	if (owner == NULL || t == NULL || t->kind == 'P')
		return;
	owner->own = grow(owner->own, (size_t)owner->nown, sizeof *owner->own);
	owner->own[owner->nown++] = t;
}

/*
 * hasscript reports whether an object has a script.
 */
static int
hasscript(const Object *o, const char *name)
{
	size_t len;
	int i;

	len = strlen(name);
	for (i = 1; i < o->nstr; i++) {
		if (strncmp(o->str[i], "wom_scr=", 8) == 0 &&
		    strncmp(o->str[i] + 8, name, len) == 0 &&
		    (o->str[i][8 + len] == ' ' || o->str[i][8 + len] == '\0'))
			return 1;
	}
	return 0;
}

/*
 * getfirst returns the first part of the house or ship of a part, or the part
 * itself if the save lacks that.
 */
static Thing *
getfirst(Thing *part)
{
	Thing *first;

	first = find((uint32_t)getnumber(part->o, "multislave"));
	return first != NULL && first->part ? first : part;
}

/*
 * hold notes that the house or ship of a part has one more holder.
 */
static void
hold(Thing *part, Thing *holder)
{
	Thing *first;

	first = getfirst(part);
	first->holder = grow(first->holder, (size_t)first->nholder,
	    sizeof *first->holder);
	first->holder[first->nholder++] = holder;
}

/*
 * giveref looks at the number of an object that another one has, and gives one
 * of the two to the other if it says who owns whom.
 */
static void
giveref(Thing *t, const Ref *r)
{
	Thing *other;

	other = find(r->id);
	if (other == NULL)
		return;
	if (isref(r, "myBoss") || /* a pet or a hired hand */
	    isref(r, "recipient") || /* messages for a player who is away */
	    (isref(r, "controller") && t->kind == 'X') || /* a dead player */
	    (isref(r, "subject") && /* the bounty on a murderer */
	    hasscript(t->o, "bountyinfo"))) {
		give(other, t);
	} else if (isref(r, "vendors")) { /* a house */
		give(t, other);
	} else if (isref(r, "creatorId") && t->part) { /* a sign, a tillerman */
		hold(t, other);
	} else if (isref(r, "whatIUnlock") && other->part) { /* a key */
		hold(other, t);
	} else if (isref(r, "multislave") || isref(r, "multicomponent")) {
		give(t, other);
		give(other, t);
	}
}

/*
 * givecontents gives each container what is in it.
 */
static void
givecontents(void)
{
	Thing *t;

	for (t = thing; t < thing + nthing; t++) {
		t->in = find((uint32_t)getnumber(t->o, "cont"));
		give(t->in, t);
	}
}

/*
 * addhouse adds the house or ship of a first part, to which all others have
 * been given.
 */
static void
addhouse(Thing *first)
{
	House *h;
	Thing *t;
	int i;

	house = grow(house, (size_t)nhouse, sizeof house[0]);
	h = &house[nhouse++];
	h->first = first;
	h->left = h->right = first->x;
	h->top = h->bottom = first->y;
	for (i = 0; i < first->nown; i++) {
		t = first->own[i];
		if (!t->loose || getfirst(t) != first)
			continue;
		if (t->x < h->left)
			h->left = t->x;
		if (t->x > h->right)
			h->right = t->x;
		if (t->y < h->top)
			h->top = t->y;
		if (t->y > h->bottom)
			h->bottom = t->y;
	}
}

/*
 * isship tells a ship from a house.
 */
static int
isship(const House *h)
{
	return getnumber(h->first->o, "mtypeid") < FIRSTHOUSE;
}

/*
 * isat reports whether an item lies in a house, or at most margin tiles beside
 * it. The height does not matter: a tent is a roof alone, and a castle has a
 * yard.
 */
static int
isat(const House *h, const Thing *t, int margin)
{
	return t->x >= h->left - margin && t->x <= h->right + margin &&
	    t->y >= h->top - margin && t->y <= h->bottom + margin;
}

/*
 * between returns how many tiles two objects on the map are apart.
 */
static int
between(const Thing *a, const Thing *b)
{
	int dx, dy;

	dx = abs(a->x - b->x);
	dy = abs(a->y - b->y);
	return dx > dy ? dx : dy;
}

/*
 * distance returns how many tiles an item and the nearest part of a house are
 * apart.
 */
static int
distance(const House *h, const Thing *t)
{
	Thing *part;
	int d, i, least;

	least = between(h->first, t);
	for (i = 0; i < h->first->nown; i++) {
		part = h->first->own[i];
		if (!part->loose || getfirst(part) != h->first)
			continue;
		d = between(part, t);
		if (d < least)
			least = d;
	}
	return least;
}

/*
 * reach returns the distance of an item that a house or ship can have, or
 * INT_MAX for any other item. A ship has what lies on its deck. A house has
 * what its outline holds, and what is locked down right beside that.
 */
static int
reach(const House *h, const Thing *t)
{
	int d;

	if (!isat(h, t, 0) &&
	    !(isat(h, t, 1) && hasscript(t->o, "lockdown")))
		return INT_MAX;
	d = distance(h, t);
	return isship(h) && d > 0 ? INT_MAX : d;
}

/*
 * givehouse gives an item to the house or ship that it is in. Between two, it
 * belongs to the nearer one, or to both if they are equally near.
 */
static void
givehouse(Thing *t)
{
	House *h;
	int least;

	least = INT_MAX;
	for (h = house; h < house + nhouse; h++) {
		if (reach(h, t) < least)
			least = reach(h, t);
	}
	if (least == INT_MAX)
		return;
	for (h = house; h < house + nhouse; h++) {
		if (reach(h, t) == least)
			give(h->first, t);
	}
}

/*
 * giveall gives each object all that belongs to it.
 */
static void
giveall(void)
{
	Refs r;
	Thing *t;
	int i, j;

	givecontents();
	r.ref = NULL;
	for (t = thing; t < thing + nthing; t++) {
		for (i = 1; i < t->o->nstr; i++) {
			findrefs(&r, t->o->str[i]);
			for (j = 0; j < r.n; j++)
				giveref(t, &r.ref[j]);
		}
	}
	free(r.ref);
	for (t = thing; t < thing + nthing; t++) {
		if (t->part && t->loose && getfirst(t) == t)
			addhouse(t);
	}
	for (t = thing; t < thing + nthing; t++) {
		if (!t->part && t->loose && isitem(t->o))
			givehouse(t);
	}
}

/*
 * follow marks an object and all that belongs to it. An object that is marked
 * to stay goes only when its container goes.
 */
static void
follow(Thing *t, int mark)
{
	Thing *todo, *u;
	int i;

	t->mark = mark;
	t->nexttodo = NULL;
	for (todo = t; todo != NULL;) {
		t = todo;
		todo = t->nexttodo;
		for (i = 0; i < t->nown; i++) {
			u = t->own[i];
			if (u->mark == mark ||
			    (u->mark == KEEP && u->in != t))
				continue;
			u->mark = mark;
			u->nexttodo = todo;
			todo = u;
		}
	}
}

/*
 * countholders returns how many holders of a house or ship have a mark.
 */
static int
countholders(const Thing *first, int mark)
{
	int i, n;

	n = 0;
	for (i = 0; i < first->nholder; i++) {
		if (first->holder[i]->mark == mark)
			n++;
	}
	return n;
}

/*
 * followholders marks the houses and ships on the map by their holders: one
 * stays with any of them, and goes with the last. The key to one can lie in
 * another.
 */
static void
followholders(int mark)
{
	House *h;
	int again, n;

	do {
		again = 0;
		for (h = house; h < house + nhouse; h++) {
			n = countholders(h->first, mark);
			if (h->first->mark != 0 || n == 0 ||
			    (mark == REMOVE && n < h->first->nholder))
				continue;
			follow(h->first, mark);
			again = 1;
		}
	} while (again);
}

/*
 * countremoved returns the number of objects that are to go.
 */
static int
countremoved(void)
{
	Thing *t;
	int n;

	n = 0;
	for (t = thing; t < thing + nthing; t++) {
		if (t->mark == REMOVE)
			n++;
	}
	return n;
}

/*
 * dropremoved returns the number of an object, or 0 if the object is to go. The
 * server could give its number to a new one.
 */
static uint32_t
dropremoved(uint32_t id)
{
	Thing *t;

	t = find(id);
	return t != NULL && t->mark == REMOVE ? 0 : id;
}

/*
 * removemarked removes the objects that are to go from the save, and the
 * references to them.
 */
static void
removemarked(Save *s)
{
	Block *b;
	Object *o, *next;
	Thing *t;
	int i;

	t = thing;
	for (i = 0; i < s->nblock; i++) {
		b = &s->block[i];
		o = b->first;
		if (o == NULL)
			continue;
		b->first = NULL;
		for (; o != NULL; o = next, t++) {
			next = o->next;
			if (t->mark == REMOVE) {
				freeobject(o);
				continue;
			}
			changerefs(o, dropremoved);
			putobject(s, i, o);
		}
		b->saved = b->first != NULL;
	}
}

/*
 * removekinds removes the objects of some kinds with what is in them.
 */
static void
removekinds(const char *kinds)
{
	Thing *t;

	givecontents();
	for (t = thing; t < thing + nthing; t++) {
		if (strchr(kinds, t->kind) != NULL)
			follow(t, REMOVE);
	}
}

/*
 * keepplayers removes all but the players and what is theirs. All houses and
 * ships are, except for the tents and towers of the server's camps, which
 * poi_cleanup.m takes away.
 */
static void
keepplayers(void)
{
	Thing *t;

	giveall();
	/* a pet in a stable needs the stable master that holds it */
	for (t = thing; t < thing + nthing; t++)
		give(t, t->in);
	for (t = thing; t < thing + nthing; t++) {
		if (t->kind == 'P' || (t->part &&
		    !hasscript(getfirst(t)->o, "poi_cleanup")))
			follow(t, KEEP);
	}
	for (t = thing; t < thing + nthing; t++) {
		if (t->mark != KEEP)
			t->mark = REMOVE;
	}
}

/*
 * readfield returns the number that is the next field of a line, and moves *s
 * behind it. It returns -1 if the field is anything else, or more than max.
 */
static long long
readfield(char **s, long long max)
{
	char *p;
	long long n;

	p = *s + strspn(*s, " \t");
	if (!isdigit((unsigned char)*p))
		return -1;
	n = strtoll(p, s, 10);
	if (**s != '\0' && !isspace((unsigned char)**s))
		return -1;
	return n <= max ? n : -1;
}

/*
 * isremark reports whether a line of access.list is empty, or starts with a #.
 * With half of a salt or more before the first colon, the latter is an account
 * that somebody took out, perhaps for a while.
 *
 * ouo a281ab2c account.c hasSalt
 */
static int
isremark(const char *line)
{
	const char *p;
	int n;

	line += strspn(line, " \t\r\n");
	if (*line != '#')
		return *line == '\0';
	p = line + strcspn(line, ":\r\n");
	if (*p != ':')
		return 1;
	for (n = 0; isxdigit((unsigned char)p[-1 - n]); n++)
		;
	return n < SALTLEN / 2 || strchr(" \t", p[-1 - n]) == NULL;
}

/*
 * parseaccount returns the number of the account in a line of access.list,
 *
 *	login salt:hash account flags level chatname
 *
 * where the login can have spaces but no colon, and the last field can be
 * missing. It returns -1 for what is a part of such a line, or two in one.
 *
 * ouo a281ab2c account.c parseLine
 */
static long long
parseaccount(char *line)
{
	static const char hex[] = "0123456789abcdefABCDEF";
	char *p;
	long long account;

	p = strchr(line, ':');
	if (line[strspn(line, " \t")] == '#' ||
	    p == NULL || p - line < SALTLEN + 2 ||
	    strchr(" \t", p[-SALTLEN - 1]) == NULL ||
	    strspn(p - SALTLEN, hex) != SALTLEN ||
	    strspn(p + 1, hex) != HASHLEN)
		return -1;
	p += 1 + HASHLEN;
	account = readfield(&p, UINT32_MAX);
	if (readfield(&p, UINT32_MAX) < 0 || readfield(&p, UINT8_MAX) < 0)
		return -1;
	p += strspn(p, " \t");
	return strcspn(p, "\r\n") <= MAXCHATNAME && strchr(p, '\n') != NULL ?
	    account : -1;
}

/*
 * readaccounts returns the numbers of the accounts in access.list. It stops at
 * a damaged line, since that can hide an account, whose characters would go.
 */
static uint32_t *
readaccounts(const char *path, int *n)
{
	FILE *f;
	uint32_t *account;
	char *line;
	size_t cap;
	ssize_t len;
	long long num;
	int i, lineno;

	f = fopen(path, "r");
	if (f == NULL)
		error("cannot open %s: %s", path, strerror(errno));
	account = NULL;
	*n = 0;
	line = NULL;
	cap = 0;
	for (lineno = 1; (len = getline(&line, &cap, f)) > 0; lineno++) {
		if (strlen(line) != (size_t)len)
			error("%s:%d: a zero byte", path, lineno);
		if (isremark(line))
			continue;
		num = parseaccount(line);
		if (num < 0)
			error("%s:%d: not an account", path, lineno);
		for (i = 0; i < *n; i++) {
			if (account[i] == num)
				error("%s:%d: account %lld is there twice",
				    path, lineno, num);
		}
		account = grow(account, (size_t)*n, sizeof account[0]);
		account[(*n)++] = (uint32_t)num;
	}
	if (!feof(f))
		error("cannot read %s: %s", path, strerror(errno));
	if (*n == 0)
		error("%s: no accounts", path);
	free(line);
	fclose(f);
	return account;
}

/*
 * cmpplayer orders characters by account, and those of an account by how
 * long they have played, or by their slot where that is the same.
 */
static int
cmpplayer(const void *a, const void *b)
{
	const Player *p, *q;

	p = a;
	q = b;
	if (p->account != q->account)
		return p->account < q->account ? -1 : 1;
	if (p->age != q->age)
		return p->age > q->age ? -1 : 1;
	return p->slot < q->slot ? -1 : p->slot > q->slot;
}

/*
 * getplayer fills in what the save has about a character.
 */
static void
getplayer(Player *p, Thing *t, const uint32_t *account, int naccount)
{
	const char *v;
	char *end;
	int i;

	p->thing = t;
	p->age = getnumber(t->o, "playage");
	v = getvalue(t->o, "acct");
	if (v != NULL) {
		p->account = (uint32_t)strtoul(v, &end, 10);
		p->slot = (int)strtol(end, NULL, 10);
	}
	p->why = "its account is gone";
	for (i = 0; i < naccount; i++) {
		if (account[i] == p->account)
			p->why = NULL;
	}
	v = getvalue(t->o, "name");
	if (p->why == NULL && v != NULL && *v == '\0')
		p->why = "it has no name";
}

/*
 * getname returns the name of an object, for a report. The next call overwrites
 * it.
 */
static const char *
getname(const Thing *t)
{
	static char name[64];
	const char *v;
	size_t i;

	v = getvalue(t->o, "name");
	snprintf(name, sizeof name, "%s", v != NULL ? v : "");
	for (i = 0; name[i] != '\0'; i++) {
		if (!isprint((unsigned char)name[i]))
			name[i] = '?';
	}
	return name;
}

/*
 * reportplayer tells which character goes, and why.
 */
static void
reportplayer(const Player *p)
{
	warn("character %lu \"%s\" of account %lu goes: %s",
	    (unsigned long)p->thing->id, getname(p->thing),
	    (unsigned long)p->account, p->why);
}

/*
 * reporthouse tells what becomes of a house or ship when nobody who stays has
 * it, and which vendors and guildstones go with it.
 */
static void
reporthouse(const House *h)
{
	const Thing *t;
	int i;

	t = h->first;
	if (t->mark == KEEP || countholders(t, REMOVE) == 0)
		return;
	warn("the %s %lu at %d %d %s",
	    isship(h) ? "ship" : "house",
	    (unsigned long)t->id, t->x, t->y, t->mark == REMOVE ? "goes" :
	    "stays: a key to it lies somewhere");
	if (t->mark != REMOVE)
		return;
	for (i = 0; i < h->first->nown; i++) {
		t = h->first->own[i];
		if (!isitem(t->o))
			warn("its vendor %lu \"%s\" goes",
			    (unsigned long)t->id, getname(t));
		else if (hasscript(t->o, "guildstone"))
			warn("its guildstone %lu goes", (unsigned long)t->id);
	}
}

/*
 * cull removes the characters of accounts that are not in access.list, those
 * without a name, and those past the first max of an account. What they own
 * goes with them, unless it belongs to a character that stays, too. A house or
 * ship stays as long as one of its keys or its builder. In one that goes, the
 * vendors go as well, whoever hired them.
 */
static void
cull(const char *path, int max, int verbose)
{
	House *h;
	Player *p, *player;
	Thing *t;
	uint32_t *account;
	int n, naccount, nplayer;

	account = readaccounts(path, &naccount);
	player = check(calloc((size_t)nthing + 1, sizeof player[0]));
	nplayer = 0;
	for (t = thing; t < thing + nthing; t++) {
		if (t->kind == 'P')
			getplayer(&player[nplayer++], t, account, naccount);
	}
	qsort(player, (size_t)nplayer, sizeof player[0], cmpplayer);
	n = 0;
	for (p = player; p < player + nplayer; p++) {
		if (p > player && p->account != p[-1].account)
			n = 0;
		if (p->why == NULL && ++n > max)
			p->why = "its account has enough others";
	}

	giveall();
	for (p = player; p < player + nplayer; p++) {
		if (p->why == NULL)
			follow(p->thing, KEEP);
	}
	n = 0;
	for (p = player; p < player + nplayer; p++) {
		if (p->why == NULL)
			continue;
		follow(p->thing, REMOVE);
		n++;
		if (verbose)
			reportplayer(p);
	}
	followholders(KEEP);
	followholders(REMOVE);
	if (verbose) {
		for (h = house; h < house + nhouse; h++)
			reporthouse(h);
		warn("%d of %d characters go, and %d objects with them",
		    n, nplayer, countremoved() - n);
	}
	free(account);
	free(player);
}

/*
 * parsemax returns the number in s, or exits if it is not one.
 */
static int
parsemax(const char *s)
{
	char *end;
	long long n;

	n = strtoll(s, &end, 10);
	if (!isdigit((unsigned char)*s) || *end != '\0' || n < 1 || n > INT_MAX)
		usage();
	return (int)n;
}

int
main(int argc, char *argv[])
{
	Save *s;
	const char *arg;
	int c, max, mode, verbose;

	arg = NULL;
	mode = 0;
	max = 0;
	verbose = 0;
	while ((c = getopt(argc, argv, "c:e:m:pv")) != -1) {
		switch (c) {
		case 'c':
		case 'e':
		case 'p':
			if (mode != 0)
				usage();
			mode = c;
			arg = optarg;
			break;
		case 'm':
			max = parsemax(optarg);
			break;
		case 'v':
			verbose = 1;
			break;
		default:
			usage();
			break;
		}
	}
	if (mode == 0 || (mode != 'c' && (max != 0 || verbose)) ||
	    (mode == 'e' && !iskinds(arg)) ||
	    argc - optind > 1)
		usage();
	s = readtext(argv[optind]);
	load(s);
	if (mode == 'c')
		cull(arg, max != 0 ? max : SLOTS, verbose);
	else if (mode == 'e')
		removekinds(arg);
	else
		keepplayers();
	removemarked(s);
	writetext(s, stdout);
	freesave(s);
	flush();
	return 0;
}
