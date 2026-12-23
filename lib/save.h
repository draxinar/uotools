/*
 * save.h: the objects of the world, as the server saves them.
 *
 * The map has blocks of 8 x 8 tiles. dynidx0.mul has three numbers for each:
 * where its objects start in dynamic0.mul, their length, and 0. Without
 * objects the first two are -1. A number has four bytes, the low one first.
 * The first block can have the number of the next new object in place of the 0.
 *
 * dynamic0.mul has strings, and a zero byte after each. An object is its
 * kind, such as "@=D", its properties, such as "type=3648", and an empty
 * string. "end" comes after the last object of a block. See
 *
 *	ouo d60481a8 dynamic.c CIndexedFileManager_WriteBlock, 0x00465C37
 *	ouo d60481a8 dynamic.c CIndexedFileManager_ReadBlock, 0x00465F39
 *	ouo a281ab2c dynamic.c LoadDynamic0_ParseBlock, 0x004C9184
 *
 * As text, a save is
 *
 *	total 6144
 *	next 1073778226
 *	block 22
 *	@=D
 *	id=1073745923
 *	type=3648
 *	end
 *	end
 *
 * with the number of blocks first, that of the next object if there is one, and
 * a line for each string. A string that goes on after a newline does so on the
 * next line, behind a tab. The second "end" comes after the last block, and
 * shows that the text is whole.
 */

/*
 * An object of the world.
 */
typedef struct Object Object;
struct Object {
	char **str; /* its kind, and then its properties */
	int nstr;
	Object *next; /* in the same block */
};

typedef struct Block Block;
struct Block {
	Object *first;
	Object *last;
	int saved; /* it has an "end", even without objects */
};

typedef struct Save Save;
struct Save {
	Block *block;
	int nblock;
	int nitem; /* how many items additem has added */
	uint32_t next; /* the number of the next new object, or 0 */
};

/*
 * The most blocks that a save can have, enough for 8192 x 8192 tiles.
 */
enum { MAXBLOCK = 1 << 20 };

/*
 * The bit that is set in the numbers of items and eggs, and clear in those of
 * people and animals. The server has one count for all of them, from 1 on, see
 *
 *	ouo c4de5ec7 world.c AllocNextSerial, 0x00485248
 */
enum { ITEM = 0x40000000 };

Save *newsave(int nblock);
void freesave(Save *s);
void freeobject(Object *o);
void putobject(Save *s, int block, Object *o);
size_t countobjects(const Save *s);
void insertstring(Object *o, int i, char *s);
void addstring(Object *o, char *s);
void addtext(Object *o, const char *text);
Object *additem(Save *s, const char *kind, int type, int x, int y, int z);
int getkind(const Object *o);
int iskinds(const char *s);
int isitem(const Object *o);
const char *getvalue(const Object *o, const char *key);
long long getnumber(const Object *o, const char *key);
int getplace(const Object *o, int *x, int *y, int *z);
Save *parsesave(const uint8_t *idx, size_t nidx, const uint8_t *dat,
    size_t ndat, const char *name);
Save *readsave(const char *idxpath, const char *datpath);
int writesave(const Save *s, FILE *idx, FILE *dat);
Save *parsetext(FILE *f, const char *name);
Save *readtext(const char *path);
void writetext(const Save *s, FILE *f);
