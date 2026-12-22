/*
 * dynremap.c: move the world of the demo onto the map of all Britannia.
 *
 * The map of the demo is a part of Britannia. Its objects have their places
 * on the whole map, but its blocks have numbers of their own.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../lib/map.h"
#include "../lib/save.h"
#include "../lib/util.h"

/*
 * The part that the demo has, in tiles.
 */
enum { DEMOX = 3328, DEMOY = 2304, DEMOWIDTH = 512, DEMOHEIGHT = 768 };

enum { DEMOBLOCKS = DEMOWIDTH / 8 * (DEMOHEIGHT / 8) };

const char progname[] = "dynremap";

static void
usage(void)
{
	fprintf(stderr, "usage: dynremap [in.txt]\n");
	exit(2);
}

int
main(int argc, char *argv[])
{
	Save *from, *to;
	int i, x, y;

	if (getopt(argc, argv, "") != -1 || argc - optind > 1)
		usage();
	from = readtext(argv[optind]);
	if (from->nblock != DEMOBLOCKS)
		error("%s: %d blocks, but the demo has %d",
		    argc > optind ? argv[optind] : "standard input",
		    from->nblock, DEMOBLOCKS);
	to = newsave(MAPBLOCKS);
	to->next = from->next;
	for (i = 0; i < DEMOBLOCKS; i++) {
		x = DEMOX + i / (DEMOHEIGHT / 8) * 8;
		y = DEMOY + i % (DEMOHEIGHT / 8) * 8;
		to->block[blockat(x, y)] = from->block[i];
	}
	from->nblock = 0;
	writetext(to, stdout);
	freesave(from);
	freesave(to);
	flush();
	return 0;
}
