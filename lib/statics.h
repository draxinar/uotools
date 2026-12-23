/*
 * statics.h: the items that are part of the map, from staidx0.mul and
 * statics0.mul.
 */

typedef struct Static Static;
struct Static {
	uint16_t type;
	uint16_t hue;
	uint8_t x; /* in its block */
	uint8_t y;
	int8_t z;
};

/*
 * All of them, block after block. Those of a block start at item[first[block]]
 * and end before item[first[block + 1]].
 */
typedef struct Statics Statics;
struct Statics {
	Static *item;
	int *first;
};

void readstatics(Statics *s, const char *idxpath, const char *path, int nblock);
