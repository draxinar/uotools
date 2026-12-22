/*
 * ref.h: the references of an object, which are numbers of other objects.
 *
 * They are in properties such as "cont=7", and in the variables of its scripts,
 * on their own or in lists:
 *
 *	wom_var=obj creatorId 7
 *	wom_var=lis myBoss 2 obj 7 obj 8
 *	wom_scr=dec_orbslave 1 obj Q5GO 7
 *
 * The pieces of a game have the one of their board, as an int:
 *
 *	wom_var=int lockedContainer 7
 *
 * See
 *
 *	ouo a281ab2c dynamic.c LoadDynamic0_ParseBlock, 0x004C9184
 *	ouo d60481a8 objvar.c ObjVar_LoadFromLine, 0x004CCBEA
 *	ouo d60481a8 objvar.c List_DeserializeFromBuf, 0x004C520C
 *	ouo a281ab2c taglist.c WomScr_LoadFromLine, 0x004CC33B
 *	ouo d60481a8 packet_handler.c UseSpellbook, 0x004DBE7B
 */

typedef struct Ref Ref;
struct Ref {
	uint32_t id;
	const char *name; /* of the property or variable */
	size_t namelen;
	const char *at; /* where the number is in the string */
	size_t len;
};

/*
 * The references in a string.
 */
typedef struct Refs Refs;
struct Refs {
	Ref *ref;
	int n;
};

struct Object;

void findrefs(Refs *r, const char *str);
int isref(const Ref *r, const char *name);
void changerefs(struct Object *o, uint32_t (*newid)(uint32_t));
