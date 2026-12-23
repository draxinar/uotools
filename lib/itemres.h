/*
 * itemres.h: the resources of each type of item, from itemres.mul.
 */

typedef struct Resource Resource;
struct Resource {
	int id;
	int kind; /* 3 for what one can take from the item */
	int max;
	int growth;
	int value; /* what counts for the price of the item */
};

/*
 * The number of types in itemres.mul.
 */
enum { NTYPE = 0x4000 };

/*
 * All resources. Those of a type are resource[first[type]] and what follows,
 * up to resource[first[type + 1]].
 */
typedef struct Itemres Itemres;
struct Itemres {
	Resource *resource;
	int first[NTYPE + 1];
};

void readitemres(Itemres *r, const char *path);
