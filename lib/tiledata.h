/*
 * tiledata.h: the types of items, from tiledata.mul.
 */

/*
 * Flags of a type.
 */
enum {
	IMPASSABLE = 0x40,
	SURFACE = 0x200,
	BRIDGE = 0x400, /* stairs, on which one stands halfway up */
	CONTAINER = 0x200000,
	DOOR = 0x20000000
};

typedef struct Tile Tile;
struct Tile {
	uint32_t flags;
	int weight;
	int height;
	char name[21];
};

/*
 * All types, which are at least 0x4000. A type is an index of tile.
 */
typedef struct Tiledata Tiledata;
struct Tiledata {
	Tile *tile;
	int n;
};

void readtiledata(Tiledata *t, const char *path);
