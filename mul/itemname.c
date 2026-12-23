/*
 * itemname.c: print the name of each type of item in tiledata.mul.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../lib/tiledata.h"
#include "../lib/util.h"

const char progname[] = "itemname";

static void
usage(void)
{
	fprintf(stderr, "usage: itemname tiledata.mul\n");
	exit(2);
}

int
main(int argc, char *argv[])
{
	static Tiledata t;
	int i;

	if (getopt(argc, argv, "") != -1 || argc - optind != 1)
		usage();
	readtiledata(&t, argv[optind]);
	for (i = 0; i < t.n; i++) {
		if (t.tile[i].name[0] != '\0')
			printf("0x%04X\t%s\n", i, t.tile[i].name);
	}
	flush();
	return 0;
}
