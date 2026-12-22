/*
 * catalog.h: the patches of the client and their order.
 *
 * The client has components, such as Win32_UO_Gold, and the patches of a
 * component are numbered. The file verinfo of a client has the number of the
 * last patch of each component. The .pat file beside a patch has the numbers
 * that the patch leaves there.
 */

typedef struct Component Component;
struct Component {
	char name[64];
	int number; /* of its last patch */
};

/*
 * What a verinfo or a .pat file says.
 */
typedef struct Verinfo Verinfo;
struct Verinfo {
	Component *comps;
	int ncomps;
	const char *err; /* why the last call failed */
};

int verinfo_read(Verinfo *v, const char *path);
int verinfo_write(const Verinfo *v, const char *path);
int verinfo_get(const Verinfo *v, const char *name);
int verinfo_set(Verinfo *v, const char *name, int number);
void verinfo_remove(Verinfo *v, const char *name);
void verinfo_free(Verinfo *v);

typedef struct Patch Patch;
struct Patch {
	char *path;    /* of the .rtp file, which may be missing */
	char *patpath; /* of the .pat file */
	char *version; /* that it makes, such as 2.0.0g */
	Verinfo pat;
};

char *patch_version(const char *name);

typedef struct Catalog Catalog;
struct Catalog {
	Patch *patches;
	int npatches;
	int cappatches;
	char err[1024]; /* why the last call failed */
};

int catalog_add(Catalog *c, const char *dir);
int catalog_next(const Catalog *c, const char *name, int number);
void catalog_free(Catalog *c);
