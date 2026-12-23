/*
 * itemres.c: read itemres.mul.
 *
 * It has, for each type, the number of its resources in 4 bytes and then the
 * resources. One has three amounts of 4 bytes, a byte for its kind, 16 unused
 * bytes, and its number in 4 bytes, of which the server takes 2. What it skips
 * is always 0.
 *
 * ouo d60481a8 load.c LoadItemRes, 0x004E1DB3
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "itemres.h"
#include "util.h"

enum { RECORD = 33 };

/*
 * readitemres reads the resources, or says why it cannot and exits.
 */
void
readitemres(Itemres *r, const char *path)
{
	static const uint8_t zeros[16];
	Resource *p;
	uint8_t *data;
	size_t i, n;
	uint32_t left;
	int nres, type;

	data = readfile(path, &n);
	r->resource = check(calloc(n / RECORD + 1, sizeof *p));
	nres = 0;
	i = 0;
	for (type = 0; type < NTYPE; type++) {
		r->first[type] = nres;
		if (n - i < 4 || (n - i - 4) / RECORD < get32(data + i))
			error("%s: the file is cut off", path);
		left = get32(data + i);
		for (i += 4; left > 0; left--) {
			p = &r->resource[nres++];
			p->max = (int32_t)get32(data + i);
			p->growth = (int32_t)get32(data + i + 4);
			p->value = (int32_t)get32(data + i + 8);
			p->kind = data[i + 12];
			p->id = (int)(get32(data + i + 29) & 0xFFFF);
			if (memcmp(data + i + 13, zeros, sizeof zeros) != 0 ||
			    get32(data + i + 29) > 0xFFFF)
				error("%s: type 0x%04X: want 0 in the bytes "
				    "that the server skips", path, type);
			i += RECORD;
		}
	}
	r->first[type] = nres;
	if (i != n)
		error("%s: %zu bytes after the last type", path, n - i);
	free(data);
}
