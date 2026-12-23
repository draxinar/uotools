/*
 * region.h: the regions of a server, from regions.txt.
 */

typedef struct Region Region;
struct Region {
	int x;
	int y;
	int width;
	int height;
	int zmin;
	int zmax;
	char name[40];
};

typedef struct Regions Regions;
struct Regions {
	Region *region;
	int n;
};

void readregions(Regions *r, const char *path);
int isinarea(const Regions *r, const char *prefix, int x, int y, int z);
