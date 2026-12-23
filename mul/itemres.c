/*
 * itemres.c: convert itemres.mul to text and back.
 *
 * The text has a line for each resource of a type of item,
 *
 *	0x0C95 20 3 50 5 50
 *
 * with the type, the number of the resource, its kind and three amounts: the
 * most, what grows again, and what counts for the price of the item. The file
 * has the resources of a type in the order of their lines.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../lib/itemres.h"
#include "../lib/lines.h"
#include "../lib/util.h"

const char progname[] = "itemres";

/*
 * How many resources the server has a place for. It uses their numbers without
 * a check.
 *
 * ouo d60481a8 resbank.c ProcessDynamicItemForSpawn, 0x004B91B2
 */
enum { NRESOURCE = 102 };

/*
 * A line of the text, and the next one of the same type.
 */
typedef struct Row Row;
struct Row {
	Resource resource;
	Row *next;
};

static void
usage(void)
{
	fprintf(stderr, "usage: itemres -d itemres.mul\n"
	    "       itemres -e [in.txt]\n");
	exit(2);
}

/*
 * decode prints the resources in a file.
 */
static void
decode(const char *path)
{
	static Itemres r;
	const Resource *p;
	int i, type;

	readitemres(&r, path);
	for (type = 0; type < NTYPE; type++) {
		for (i = r.first[type]; i < r.first[type + 1]; i++) {
			p = &r.resource[i];
			printf("0x%04X %d %d %d %d %d\n", type, p->id, p->kind,
			    p->max, p->growth, p->value);
		}
	}
}

/*
 * readrow reads a line and adds it to those of its type.
 */
static void
readrow(const Lines *l, char *s, Row *rows[NTYPE])
{
	Resource r;
	Row **p;
	int type;

	if (readint(&s, &type) != 0 || type < 0 || type >= NTYPE ||
	    readint(&s, &r.id) != 0 || r.id < 0 || r.id >= NRESOURCE ||
	    readint(&s, &r.kind) != 0 || r.kind < 0 || r.kind > 0xFF ||
	    readint(&s, &r.max) != 0 || readint(&s, &r.growth) != 0 ||
	    readint(&s, &r.value) != 0 || *s != '\0')
		badline(l, "a type, a resource, its kind and three amounts");
	for (p = &rows[type]; *p != NULL; p = &(*p)->next)
		;
	*p = check(malloc(sizeof **p));
	(*p)->resource = r;
	(*p)->next = NULL;
}

/*
 * writerows writes the resources of a type as itemres.mul has them.
 */
static void
writerows(const Row *rows)
{
	const Row *p;
	uint32_t n;
	int i;

	n = 0;
	for (p = rows; p != NULL; p = p->next)
		n++;
	put32(n, stdout);
	for (p = rows; p != NULL; p = p->next) {
		put32((uint32_t)p->resource.max, stdout);
		put32((uint32_t)p->resource.growth, stdout);
		put32((uint32_t)p->resource.value, stdout);
		putchar(p->resource.kind);
		for (i = 0; i < 16; i++)
			putchar(0);
		put32((uint32_t)p->resource.id, stdout);
	}
}

/*
 * encode writes the file for a text.
 */
static void
encode(const char *path)
{
	static Row *rows[NTYPE];
	Lines l;
	char *s;
	int type;

	openlines(&l, path);
	while ((s = nextline(&l)) != NULL) {
		if (*s != '\0' && *s != '#')
			readrow(&l, s, rows);
	}
	for (type = 0; type < NTYPE; type++)
		writerows(rows[type]);
}

int
main(int argc, char *argv[])
{
	int c, mode;

	mode = 0;
	while ((c = getopt(argc, argv, "de")) != -1) {
		if (c == '?' || mode != 0)
			usage();
		mode = c;
	}
	argc -= optind;
	argv += optind;
	if (mode == 'd' && argc == 1)
		decode(argv[0]);
	else if (mode == 'e' && argc <= 1)
		encode(argv[0]);
	else
		usage();
	flush();
	return 0;
}
