/*
 * runuo2reg.c: convert the regions of RunUO.
 *
 * RunUO keeps them in Data/Regions.xml, map by map:
 *
 *	<Facet name="Felucca">
 *		<region type="TownRegion" priority="50" name="Yew">
 *			<rect x="92" y="656" width="349" height="225" />
 *			<zrange min="0" max="39" />
 *			<region>
 *				<rect x="600" y="808" width="24" height="24" />
 *				<logoutDelay active="false" />
 *			</region>
 *		</region>
 *	</Facet>
 *
 * A region of the server is a rectangle, and the start of its name tells what
 * it is. Its regions.txt starts with the version 64207, which is 0xFACF.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "../lib/lines.h"
#include "../lib/map.h"
#include "../lib/util.h"

#define SPACE " \t\r\n"

/*
 * How the name of a region starts on the server by its type in RunUO, and its
 * light. The server has guards in CITY and JUSTICE. It keeps houses out of
 * these, DUNGN, HOUSING_NO and TOWN, and spells out of NOSPELL. A light of 30
 * is full darkness, and 0 is that of the hour.
 *
 * ouo d60481a8 region.c RegionManager_inJusticeRegion, 0x004A5762
 * ouo d60481a8 region.c RegionManager_isHousingOkay, 0x004A5BBA
 * ouo d60481a8 region.c RegionManager_areSpellsOkay, 0x004A5DF4
 * ouo d60481a8 time.c LightTables_Init
 */
static const struct {
	const char *type;
	const char *prefix;
	int light;
} types[] = {
	{ "", "", 0 },
	{ "DungeonRegion", "DUNGN_", 30 },
	{ "GreenAcres", "HOUSING_NO_", 0 },
	{ "GuardedRegion", "JUSTICE_", 0 },
	{ "Jail", "NOSPELL_", 0 },
	{ "NoHousingRegion", "HOUSING_NO_", 0 },
	{ "TownRegion", "CITY_", 0 }
};

/*
 * How names start in RunUO and on the server, where the crops and the animals
 * of a field depend on it.
 *
 * ouo d60481a8 resbank.c FinalizeClassification, 0x004B241C
 */
static const char *const names[][2] = {
	{ "A Cabbage Field in ", "CABBAGE_" },
	{ "A Carrot Field in ", "CARROT_" },
	{ "A Cotton Field in ", "COTTON_" },
	{ "A Farm in ", "LIVESTK_" },
	{ "A Field of Sheep in ", "SHEEP_" },
	{ "A Turnip Field in ", "TURNIP_" },
	{ "A Wheatfield in ", "WHEAT_" },
	{ "An Onion Field in ", "ONION_" },
	{ "Buccaneer's Den", "BUCDEN" },
	{ "Serpent's Hold", "SERPHOLD" }
};

/*
 * What RunUO calls the music of the client, by its numbers.
 */
static const char *const tunes[] = {
	"OldUlt01", "Create1", "DragFlit", "OldUlt02", "OldUlt03", "OldUlt04",
	"OldUlt05", "OldUlt06", "Stones2", "Britain1", "Britain2", "Bucsden",
	"Jhelom", "LBCastle", "Linelle", "Magincia", "Minoc", "Ocllo",
	"Samlethe", "Serpents", "Skarabra", "Trinsic", "Vesper", "Wind", "Yew",
	"Cave01", "Dungeon9", "Forest_a", "InTown01", "Jungle_a", "Mountn_a",
	"Plains_a", "Sailing", "Swamp_a", "Tavern01", "Tavern02", "Tavern03",
	"Tavern04", "Combat1", "Combat2", "Combat3", "Approach", "Death",
	"Victory", "BTCastle", "Nujelm", "Dungeon2", "Cove", "Moonglow",
	"Zento", "TokunoDungeon", "Taiko", "DreadHornArea", "ElfCity",
	"GrizzleDungeon", "MelisandesLair", "ParoxysmusLair",
	"GwennoConversation", "GoodEndGame", "GoodVsEvil", "GreatEarthSerpents",
	"Humanoids_U9", "MinocNegative", "Paws", "SelimsBar",
	"SerpentIsleCombat_U7", "ValoriaShips"
};

/*
 * The longest name that the server has room for, and the value of a number that
 * is missing. The numbers of the server have 16 bits.
 */
enum { MAXNAME = 39, MAXNUM = 0x7FFF, NONE };

/*
 * A rectangle of a region. The region has the heights that are NONE.
 */
typedef struct Rect Rect;
struct Rect {
	int x;
	int y;
	int width;
	int height;
	int zmin;
	int zmax;
};

typedef struct Region Region;
struct Region {
	Region *outer;
	const char *prefix;
	char *name; /* or NULL */
	char *rune; /* what runes call it, or NULL */
	int music;
	int light;
	Rect *rect;
	int nrect;
	int zmin;
	int zmax;
	int inn; /* whoever logs out there is gone at once */
};

const char progname[] = "runuo2reg";

/*
 * The file, what is left of its text, and the line where that starts.
 */
static const char *path;
static char *text;
static int lineno = 1;

/*
 * The region that the program is in, or NULL.
 */
static Region *region;

static void
usage(void)
{
	fprintf(stderr, "usage: runuo2reg Regions.xml\n");
	exit(2);
}

/*
 * bad says what should have been in the last line that was read, and exits.
 */
static void
bad(const char *want)
{
	error("%s:%d: want %s", path, lineno, want);
}

/*
 * find returns the next place of a mark in a text and counts the lines up to
 * it, or returns NULL.
 */
static char *
find(char *s, const char *mark)
{
	int n;

	for (n = 0; strncmp(s, mark, strlen(mark)) != 0; s++) {
		if (*s == '\0')
			return NULL;
		n += *s == '\n';
	}
	lineno += n;
	return s;
}

/*
 * nexttag returns the next tag without its angle brackets, and NULL after the
 * last one.
 */
static char *
nexttag(void)
{
	char *p, *tag;

	tag = find(text, "<");
	while (tag != NULL && strncmp(tag, "<!--", 4) == 0) {
		tag = find(tag + strlen("<!--"), "-->");
		if (tag == NULL)
			bad("the end of the comment");
		tag = find(tag, "<");
	}
	if (tag == NULL)
		return NULL;
	for (p = ++tag; *p != '>'; p++) {
		if (*p == '"' || *p == '\'')
			p = find(p + 1, *p == '"' ? "\"" : "'");
		if (p == NULL || *p == '\0')
			bad("the end of the tag");
		lineno += *p == '\n';
	}
	*p = '\0';
	text = p + 1;
	return tag;
}

/*
 * isnamed reports whether a tag has a name. The name of one that ends an
 * element starts with a slash.
 */
static int
isnamed(const char *tag, const char *name)
{
	size_t n;

	n = strlen(name);
	return strncmp(tag, name, n) == 0 && strchr(SPACE "/", tag[n]) != NULL;
}

/*
 * isempty reports whether a tag is an element without anything in it.
 */
static int
isempty(const char *tag)
{
	return tag[strlen(tag) - 1] == '/';
}

/*
 * attribute returns the value of an attribute, for the caller to free, or NULL
 * if the tag has none of that name.
 */
static char *
attribute(const char *tag, const char *name)
{
	const char *end, *p, *value;
	size_t n;

	p = tag + strcspn(tag, SPACE);
	for (;;) {
		p += strspn(p, SPACE "/");
		if (*p == '\0')
			return NULL;
		n = strcspn(p, SPACE "=");
		value = p + n + strspn(p + n, SPACE "=");
		end = NULL;
		if (*value == '"' || *value == '\'')
			end = strchr(value + 1, *value);
		if (end == NULL)
			bad("an attribute");
		value++;
		if (n == strlen(name) && strncmp(p, name, n) == 0)
			break;
		p = end + 1;
	}
	if (value + strcspn(value, "&\n") < end)
		bad("a value without & on one line");
	return format("%.*s", (int)(end - value), value);
}

/*
 * number returns an attribute that is a number, or NONE.
 */
static int
number(const char *tag, const char *name)
{
	char *s, *value;
	int n;

	value = attribute(tag, name);
	if (value == NULL)
		return NONE;
	s = value;
	if (readint(&s, &n) != 0 || *s != '\0' || n < -MAXNUM || n > MAXNUM)
		bad("a number of 16 bits");
	free(value);
	return n;
}

/*
 * flag returns an attribute that is true or false, or missing if the tag has
 * none of that name.
 */
static int
flag(const char *tag, const char *name, int missing)
{
	char *value;
	int on;

	value = attribute(tag, name);
	if (value == NULL)
		return missing;
	on = strcmp(value, "true") == 0;
	if (!on && strcmp(value, "false") != 0)
		bad("true or false");
	free(value);
	return on;
}

/*
 * tune returns the number of the music that a tag names.
 */
static int
tune(const char *tag)
{
	char *name;
	size_t i;

	name = attribute(tag, "name");
	for (i = 0; i < NELEM(tunes); i++) {
		if (name != NULL && strcasecmp(name, tunes[i]) == 0)
			break;
	}
	if (i == NELEM(tunes))
		bad("the name of a known tune");
	free(name);
	return (int)i;
}

/*
 * is reports whether an attribute has a value.
 */
static int
is(const char *tag, const char *name, const char *want)
{
	char *value;
	int same;

	value = attribute(tag, name);
	same = value != NULL && strcmp(value, want) == 0;
	free(value);
	return same;
}

/*
 * openregion starts a region inside the one that the program is in.
 */
static void
openregion(const char *tag)
{
	Region *r;
	char *type;
	size_t i;

	r = check(calloc(1, sizeof *r));
	r->outer = region;
	r->name = attribute(tag, "name");
	r->zmin = -127;
	r->zmax = 127;
	type = attribute(tag, "type");
	for (i = 0; i < NELEM(types); i++) {
		if (strcmp(type != NULL ? type : "", types[i].type) == 0) {
			r->prefix = types[i].prefix;
			r->light = types[i].light;
		}
	}
	if (r->prefix == NULL)
		bad("a known type of region");
	free(type);
	region = r;
}

/*
 * addrect adds a rectangle to the region. The rectangles of RunUO end before
 * their far edges, and those of the server with them. The sizes stay the same
 * even so, because RunUO has them from the server: Minoc is 135 x 241 at
 * 2411,366 in both.
 */
static void
addrect(const char *tag)
{
	Rect *p;

	region->rect = grow(region->rect, (size_t)region->nrect, sizeof *p);
	p = &region->rect[region->nrect++];
	p->x = number(tag, "x");
	if (p->x != NONE) {
		p->y = number(tag, "y");
		p->width = number(tag, "width");
		p->height = number(tag, "height");
	} else {
		p->x = number(tag, "x1");
		p->y = number(tag, "y1");
		p->width = number(tag, "x2") - p->x;
		p->height = number(tag, "y2") - p->y;
	}
	if (p->x < 0 || p->y < 0 || p->width < 0 || p->height < 0 ||
	    p->x + p->width > MAXNUM || p->y + p->height > MAXNUM)
		bad("a rectangle");
	p->zmin = number(tag, "zmin");
	p->zmax = number(tag, "zmax");
}

/*
 * servername returns the name of a region on the server, which has capitals,
 * digits and underscores, for the caller to free.
 */
static char *
servername(const char *prefix, const char *name)
{
	const char *start;
	char *p, *q, *s;
	size_t i, n;

	start = "";
	for (i = 0; i < NELEM(names); i++) {
		n = strlen(names[i][0]);
		if (strncmp(name, names[i][0], n) == 0) {
			start = names[i][1];
			name += n;
			break;
		}
	}
	s = format("%s%s%s", prefix, start, name);
	q = s;
	for (p = s; *p != '\0'; p++) {
		if (*p == ' ')
			*q++ = '_';
		else if (isalnum((unsigned char)*p) || *p == '_')
			*q++ = (char)toupper((unsigned char)*p);
	}
	*q = '\0';
	return s;
}

/*
 * putrows writes a line for each rectangle of the region that is on the map of
 * the server. The zeros behind the music are sounds and an entrance.
 *
 * ouo d60481a8 region.c RegionManager_SaveRegionLine, 0x004A46E5
 */
static void
putrows(const char *prefix, const char *name, const char *about)
{
	static int n;
	const Rect *p;
	char *s;
	int i, zmax, zmin;

	s = servername(prefix, name);
	if (*s == '\0' || strlen(s) > MAXNAME || strlen(about) > MAXNAME)
		bad("a name of 1 to 39 letters");
	for (i = 0; i < region->nrect; i++) {
		p = &region->rect[i];
		zmin = p->zmin != NONE ? p->zmin : region->zmin;
		zmax = p->zmax != NONE ? p->zmax : region->zmax;
		if (zmin > zmax)
			bad("the lower height first");
		if (blockat(p->x, p->y) < 0)
			continue;
		printf("%5d %5d %5d %5d %5d %5d %5d %12d %s %d 0 0 0 %d%s%s\n",
		    ++n, p->x, p->y, p->width, p->height, zmin, zmax, 0, s,
		    region->music, region->light, *about != '\0' ? " " : "",
		    about);
	}
	free(s);
}

/*
 * closeregion writes the region and goes back to the one around it. A region
 * without a name gets the one of the nearest region around it that has one.
 *
 * ouo d60481a8 region.c RegionManager_IsInSpecialArea, 0x004A5EA0
 */
static void
closeregion(void)
{
	const Region *named;
	const char *name;
	Region *r;

	r = region;
	named = r;
	while (named->name == NULL && named->outer != NULL)
		named = named->outer;
	name = named->name != NULL ? named->name : "";
	if (r->name != NULL || *r->prefix != '\0')
		putrows(r->prefix, name, r->rune != NULL ? r->rune : name);
	if (r->inn)
		putrows("SAFELO_", name, "");
	region = r->outer;
	free(r->name);
	free(r->rune);
	free(r->rect);
	free(r);
}

/*
 * readtag reads a tag inside a region.
 */
static void
readtag(const char *tag)
{
	int n;

	if (isnamed(tag, "/region")) {
		closeregion();
	} else if (isnamed(tag, "rect")) {
		addrect(tag);
	} else if (isnamed(tag, "zrange")) {
		n = number(tag, "min");
		if (n != NONE)
			region->zmin = n;
		n = number(tag, "max");
		if (n != NONE)
			region->zmax = n;
	} else if (isnamed(tag, "rune") && region->rune == NULL) {
		region->rune = attribute(tag, "name");
	} else if (isnamed(tag, "music")) {
		region->music = tune(tag);
	} else if (isnamed(tag, "guards") && flag(tag, "disabled", 0)) {
		region->prefix = "TOWN_";
	} else if (isnamed(tag, "logoutDelay") && !flag(tag, "active", 1)) {
		region->inn = 1;
	}
}

/*
 * readfacet reads the regions of a facet.
 */
static void
readfacet(void)
{
	const char *tag;

	while ((tag = nexttag()) != NULL && !isnamed(tag, "/Facet")) {
		if (isnamed(tag, "region")) {
			openregion(tag);
			if (isempty(tag))
				closeregion();
		} else if (region != NULL)
			readtag(tag);
	}
	if (region != NULL)
		bad("the end of the region");
	if (tag == NULL)
		bad("the end of the facet");
}

int
main(int argc, char *argv[])
{
	const char *tag;

	if (getopt(argc, argv, "") != -1 || argc - optind != 1)
		usage();
	path = argv[optind];
	text = readstring(path);
	while ((tag = nexttag()) != NULL) {
		if (isnamed(tag, "Facet") && is(tag, "name", "Felucca"))
			break;
	}
	if (tag == NULL)
		error("%s: there is no facet Felucca", path);
	puts("version 64207");
	if (!isempty(tag))
		readfacet();
	flush();
	return 0;
}
