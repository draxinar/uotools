/*
 * cliloc.c: print the messages of a client's cliloc file.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../lib/cliloc.h"
#include "../lib/util.h"

const char progname[] = "cliloc";

static void
usage(void)
{
	fprintf(stderr, "usage: cliloc file.enu\n");
	exit(2);
}

int
main(int argc, char *argv[])
{
	static Cliloc c;
	int i;

	if (getopt(argc, argv, "") != -1 || argc - optind != 1)
		usage();
	readcliloc(&c, argv[optind]);
	for (i = 0; i < c.n; i++)
		printf("%d\t%s\n", c.message[i].number, c.message[i].text);
	flush();
	return 0;
}
