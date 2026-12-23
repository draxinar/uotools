/*
 * region.c: read regions.txt.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "lines.h"
#include "region.h"
#include "util.h"

/*
 * readshort is readint for a number of 16 bits.
 */
static int
readshort(char **s, int *n)
{
	if (readint(s, n) != 0 || *n < INT16_MIN || *n > INT16_MAX)
		return -1;
	return 0;
}

/*
 * parseregion reads a line such as
 *
 *	104 6 2224 210 176 -128 127 0 CITY_SKARA 5 0 0 0 0 Skara Brae
 *
 * which has a number, the place, flags, the name, five numbers for the
 * weather, the kind of region and the light, and what players see. Files up to
 * version 0xFACE have three in place of the five. It returns -1 if the line is
 * something else.
 *
 * ouo d60481a8 region.c RegionManager_ParseRegionLine, 0x004A4A71
 */
static int
parseregion(Region *r, char *line, int version)
{
	size_t len;
	int i, unused;

	if (readint(&line, &unused) != 0 || readshort(&line, &r->x) != 0 ||
	    readshort(&line, &r->y) != 0 || readshort(&line, &r->width) != 0 ||
	    readshort(&line, &r->height) != 0 ||
	    readshort(&line, &r->zmin) != 0 ||
	    readshort(&line, &r->zmax) != 0 || readint(&line, &unused) != 0)
		return -1;
	line += strspn(line, " \t");
	len = strcspn(line, " \t");
	if (len >= sizeof r->name)
		return -1;
	memmove(r->name, line, len);
	r->name[len] = '\0';
	line += len;
	for (i = version > 0xFACE ? 5 : 3; i > 0; i--) {
		if (readint(&line, &unused) != 0)
			return -1;
	}
	return 0;
}

/*
 * readregions reads the regions in the order of the file, or says why it
 * cannot and exits. Like the server it leaves out one of negative size.
 *
 * ouo d60481a8 region.c RegionManager_LoadRegions, 0x004A4EEC
 * ouo d60481a8 region.c RegionManager_ValidateAndInsert, 0x004A4C42
 */
void
readregions(Regions *r, const char *path)
{
	Lines l;
	Region *p;
	char *line;
	int version;

	r->region = NULL;
	r->n = 0;
	version = 0xFACE;
	openlines(&l, path);
	while ((line = nextline(&l)) != NULL) {
		if (*line == '\0')
			continue;
		if (l.lineno == 1 && strncmp(line, "version", 7) == 0) {
			line += 7;
			if (readint(&line, &version) != 0)
				badline(&l, "a number after version");
			continue;
		}
		r->region = grow(r->region, (size_t)r->n, sizeof *p);
		p = &r->region[r->n];
		if (parseregion(p, line, version) != 0)
			badline(&l, "a region");
		if (p->width >= 0 && p->height >= 0 && p->zmin <= p->zmax)
			r->n++;
	}
	if (r->n == 0)
		error("%s: no regions", path);
}

/*
 * isinregion reports whether a place is in a region, which its far edges
 * belong to as well.
 *
 * ouo d60481a8 region.c CRegion_isCoordInside, 0x004A3F8F
 */
static int
isinregion(const Region *r, int x, int y, int z)
{
	return x >= r->x && x <= r->x + r->width &&
	    y >= r->y && y <= r->y + r->height &&
	    z >= r->zmin && z <= r->zmax;
}

/*
 * isinarea reports whether a place is in a region whose name starts with a
 * prefix, in any case.
 *
 * ouo d60481a8 wombat_exec.c Script_isInArea, 0x004A53A8
 */
int
isinarea(const Regions *r, const char *prefix, int x, int y, int z)
{
	const Region *p;

	for (p = r->region; p < r->region + r->n; p++) {
		if (isinregion(p, x, y, z) &&
		    strncasecmp(p->name, prefix, strlen(prefix)) == 0)
			return 1;
	}
	return 0;
}
