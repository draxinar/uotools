/*
 * item.c: the kind of an item, what keeps it at its place, and what makes the
 * server's scripts work on it.
 *
 * The server attaches the script of a type itself, for the types in the
 * objscr.txt of draxinar/rundir. That repository has the scripts too.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../lib/itemres.h"
#include "../lib/map.h"
#include "../lib/region.h"
#include "../lib/save.h"
#include "../lib/tiledata.h"
#include "../lib/util.h"
#include "item.h"

/*
 * An item of this weight is too heavy for anyone to take.
 *
 * ouo d60481a8 item.c CItem_IsMoveable_VT, 0x0048A1B3
 */
enum { TOOHEAVY = 91 };

/*
 * The types whose script fills an empty container. The first NSHELF have
 * fillbookshelves.m, which does it anywhere, and the others fillcontainer.m
 * or fillcontainerwithfurniture.m.
 */
static const int containers[] = {
	0x0A97, 0x0A98, 0x0A99, 0x0A9A, 0x0A9B, 0x0A9C,
	0x09A8, 0x09A9, 0x09AA, 0x09AB, 0x09AC, 0x0E3C, 0x0E3D, 0x0E40, 0x0E41,
	0x0E42, 0x0E43, 0x0E76, 0x0E77, 0x0E79, 0x0E7C, 0x0E7D, 0x0E7E, 0x0E7F,
	0x0E80
};
enum { NSHELF = 6 };

/*
 * How the names of the regions start in which the two scripts have something
 * to put into a container.
 */
static const char *const areas[] = {
	"alchemist", "armorer", "artisanguild", "baker", "bard", "blacksmith",
	"butcher", "carpenter", "cemetery", "clothier", "cobbler", "customs",
	"docks", "dungn", "farm", "fighterguild", "guard", "healer",
	"herbalist", "inn", "jeweler", "library", "mag", "merchant", "mill",
	"mine", "mountain", "observatory", "painter", "paladin", "provisioner",
	"ranger", "stables", "tailor", "tanner", "tavern", "thievesguild",
	"tinker", "vet", "weapon", "woodworker"
};

/*
 * Switches and levers, in pairs. Using one turns it into the other of its pair.
 */
static const int switches[] = {
	0x108C, 0x108E, 0x108F, 0x1090, 0x1091, 0x1092, 0x1093, 0x1095
};

/*
 * kindof returns the kind of object that a type is. The server has kinds for
 * weapons and maps too. As decoration they are plain items, since it drops a
 * weapon that it loads if the type has no template.
 *
 * ouo 90991e3e world.c CWorld_CreateItem, 0x0048E39F
 */
const char *
kindof(const Tiledata *t, int type)
{
	if (type == 0x1E5E || type == 0x1E5F)
		return "@=B";
	if (t->tile[type].flags & CONTAINER)
		return "@=C";
	return "@=D";
}

/*
 * isthere reports whether a world has an item of a type at a place. Some files
 * name one twice.
 */
int
isthere(const Save *s, int type, int x, int y, int z)
{
	const Object *o;
	int ox, oy, oz;

	for (o = s->block[blockat(x, y)].first; o != NULL; o = o->next) {
		if (getnumber(o, "type") == type &&
		    getplace(o, &ox, &oy, &oz) == 0 &&
		    ox == x && oy == y && oz == z)
			return 1;
	}
	return 0;
}

/*
 * turned returns the type that an item has after its use: a switch or lever is
 * in its other position then, and any other item stays as it is.
 */
int
turned(int type)
{
	size_t i;

	for (i = 0; i < NELEM(switches); i++) {
		if (switches[i] == type)
			return switches[i ^ 1];
	}
	return type;
}

/*
 * addhome gives an item a home at its place. In a town, the item then belongs
 * to someone: the server lets nobody take it or what is in it, and scripts such
 * as eat.m and ore.m let nobody use it up.
 *
 * ouo d60481a8 item.c CEntity_IsAtHome, 0x0048783D
 */
void
addhome(Object *o, int x, int y, int z)
{
	addstring(o, format("home=%d %d %d", x, y, z));
}

/*
 * fasten keeps an item at its place for good: it stays out of decay, and one
 * that is light by its type gets a weight of its own.
 */
void
fasten(Object *o, int weight)
{
	addstring(o, format("decayCount=255"));
	if (weight < TOOHEAVY)
		addstring(o, format("wom_var=int overloadedWeight 254"));
}

/*
 * isfilled reports whether the server fills a container of a type at a place.
 */
int
isfilled(const Regions *r, int type, int x, int y, int z)
{
	size_t i, j;

	for (i = 0; i < NELEM(containers) && containers[i] != type; i++)
		;
	if (i < NSHELF)
		return 1;
	if (i == NELEM(containers))
		return 0;
	for (j = 0; j < NELEM(areas); j++) {
		if (isinarea(r, areas[j], x, y, z))
			return 1;
	}
	return 0;
}

/*
 * addscript gives an item a script, which is a name, the number of variables
 * and these. It goes right behind the scripts that the item has, since the
 * server keeps the order of scripts only where nothing stands between them.
 *
 * ouo a7b82243 dynamic.c Dynamic_LoadQueuedWomScripts
 */
void
addscript(Object *o, const char *script)
{
	int i;

	for (i = o->nstr; i > 0; i--) {
		if (strncmp(o->str[i - 1], "wom_scr=", 8) == 0)
			break;
	}
	insertstring(o, i > 0 ? i : o->nstr, format("wom_scr=%s", script));
}

/*
 * addfilled adds to a container what it needs to be filled at its place. Its
 * script fills it in the event for decay, which an item of weight 255 goes
 * without, and nodecay.m then keeps it from decaying.
 */
void
addfilled(Object *o, int x, int y, int z)
{
	addhome(o, x, y, z);
	addscript(o, "nodecay 0");
	addstring(o, format("wom_var=int overloadedWeight 254"));
}

/*
 * addtrap gives spikes and saws what their scripts set in new ones: the mark
 * by which the spell Magic Untrap finds a trap, and for spikes their place,
 * around which they hurt.
 */
void
addtrap(Object *o, int type, int x, int y, int z)
{
	int spikes, saw;

	spikes = type == 0x111B || type == 0x11A0;
	saw = type == 0x11AC || type == 0x11B1;
	if (spikes)
		addstring(o, format("wom_scr=%d 1 loc Q4VS %d %d %d", type, x,
		    y, z));
	if (spikes || saw)
		addstring(o, format("wom_var=int isTrapped 1"));
}

/*
 * isfruittree reports whether a type has the script fruittree.m.
 */
int
isfruittree(int type)
{
	return (type >= 0x0D94 && type <= 0x0DAB) || type == 0x0C95 ||
	    type == 0x0C96 || type == 0x0CA8 || type == 0x0CAA ||
	    type == 0x0CAB;
}

/*
 * addresources gives an item the resources that a new one of its type has.
 *
 * ouo d60481a8 resource_entity.c CResourceEntity_CopyNodeScaled, 0x004860F5
 */
void
addresources(Object *o, const Itemres *r, int type)
{
	const Resource *p;
	int i;

	for (i = r->first[type]; i < r->first[type + 1]; i++) {
		p = &r->resource[i];
		addstring(o, format("r=%d %d %d %d %d", p->id, p->kind, p->max,
		    p->growth, p->max));
	}
}
