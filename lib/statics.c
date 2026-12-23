/*
 * statics.c: read staidx0.mul and statics0.mul.
 *
 * For each block of the map, the first has the offset of its items in the
 * second, their size in bytes, and an unused number, each in 4 bytes. An item
 * has its type in 2 bytes, its place in the block and its height in 3, and its
 * hue in 2.
 *
 * ouo d60481a8 dynamic.c CIndexedFileManager_ReadBlock, 0x00465F39
 * ouo d60481a8 terrain.c Terrain_LoadStaticsBlock, 0x004C4364
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "statics.h"
#include "util.h"

/*
 * Sizes in bytes.
 */
enum { ENTRY = 12, RECORD = 7 };

/*
 * readstatics reads the items of a map with nblock blocks, or says why it
 * cannot and exits.
 */
void
readstatics(Statics *s, const char *idxpath, const char *path, int nblock)
{
	Static *item;
	uint8_t *data, *idx, *p;
	size_t len, ndata, nidx, start;
	int i, n;

	idx = readfile(idxpath, &nidx);
	if (nidx / ENTRY < (size_t)nblock)
		error("%s: %zu blocks, want %d", idxpath, nidx / ENTRY,
		    nblock);
	data = readfile(path, &ndata);
	s->item = NULL;
	s->first = check(malloc(((size_t)nblock + 1) * sizeof s->first[0]));
	n = 0;
	for (i = 0; i < nblock; i++) {
		s->first[i] = n;
		start = get32(idx + (size_t)i * ENTRY);
		len = get32(idx + (size_t)i * ENTRY + 4);
		if (start == UINT32_MAX || len == 0 || len > INT32_MAX)
			continue;
		if (start > ndata || len > ndata - start)
			error("%s: block %d is past the end of %s", idxpath, i,
			    path);
		for (p = data + start; len >= RECORD; p += RECORD) {
			s->item = grow(s->item, (size_t)n, sizeof *item);
			item = &s->item[n++];
			item->type = get16(p);
			item->x = p[2];
			item->y = p[3];
			item->z = (int8_t)p[4];
			item->hue = get16(p + 5);
			if (item->x > 7 || item->y > 7)
				error("%s: an item of block %d is outside "
				    "of it", path, i);
			len -= RECORD;
		}
	}
	s->first[nblock] = n;
	free(idx);
	free(data);
}
