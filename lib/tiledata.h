/*
 * tiledata.h: the types of ground and of items, from tiledata.mul.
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
 * All types. A type of item is an index of tile, which has at least 0x4000.
 */
typedef struct Tiledata Tiledata;
struct Tiledata {
	Tile *tile;
	int n;
	uint16_t texture[0x4000]; /* of each type of ground, or 0 */
};

void readtiledata(Tiledata *t, const char *path);
