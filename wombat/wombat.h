/*
 * wombat.h: scripts as tokens, and their strings.
 *
 * Some of this program comes from the demo server, UoDemo.exe, as the ouo
 * project decompiled it. A comment line that starts with "ouo" names the
 * commit, file and definition that the code was checked against, and the
 * address in UoDemo.exe. scripts/sync.sh lists what ouo has changed since.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/*
 * A growing buffer. Its bytes stay where they are until the next one that
 * is put in it.
 */
typedef struct Buf Buf;
struct Buf {
	char *p;
	size_t n;
	size_t cap;
};

void warn(const char *fmt, ...);
int isdevice(const char *path);
int issame(const char *a, const char *b);
void *erealloc(void *p, size_t n);
void bput(Buf *b, const void *p, size_t n);
void bputc(Buf *b, int c);
void bputs(Buf *b, const char *s);

/*
 * Token types. Those of bytecode have the server's numbers.
 */
enum {
	/* Punctuation / symbols */
	SM_LPAREN = 0x02,   /* ( */
	SM_RPAREN = 0x03,   /* ) */
	SM_COMMA = 0x04,    /* , */
	SM_SEMI = 0x06,     /* ; */
	SM_LBRACE = 0x07,   /* { */
	SM_RBRACE = 0x08,   /* } */
	SM_LBRACKET = 0x09, /* [ */
	SM_RBRACKET = 0x0A, /* ] */

	/* Operators */
	OP_NOT = 0x0B,    /* ! */
	OP_ADD = 0x0C,    /* + */
	OP_SUB = 0x0D,    /* - */
	OP_MUL = 0x0E,    /* * */
	OP_DIV = 0x0F,    /* / */
	OP_MOD = 0x10,    /* % */
	OP_ISEQ = 0x11,   /* == */
	OP_ISNEQ = 0x12,  /* != */
	OP_LT = 0x13,     /* < */
	OP_GT = 0x14,     /* > */
	OP_LTEQ = 0x15,   /* <= */
	OP_GTEQ = 0x16,   /* >= */
	OP_ASSIGN = 0x17, /* = */
	OP_LOGAND = 0x18, /* && */
	OP_LOGOR = 0x19,  /* || */
	OP_XOR = 0x1A,    /* ^ */
	OP_INC = 0x1B,    /* ++ */
	OP_DEC = 0x1C,    /* -- */

	/* Type keywords */
	TK_INT = 0x1D,
	TK_STRING = 0x1E,
	TK_USTRING = 0x1F, /* unsigned string */
	TK_LOC = 0x20,
	TK_OBJ = 0x21,
	TK_LIST = 0x22,
	TK_VOID = 0x23,

	/* Misc */
	T_OFFSET = 0x24,

	/* Control flow */
	TK_IF = 0x25,
	TK_ELSE = 0x26,
	TK_ENDIF = 0x27,
	TK_WHILE = 0x28,
	TK_ENDWHILE = 0x29,
	TK_FOR = 0x2A,
	TK_ENDFOR = 0x2B,
	TK_CONTINUE = 0x2C,
	TK_BREAK = 0x2D,
	TK_GOTO = 0x2E,
	TK_SWITCH = 0x2F,
	TK_ENDSWITCH = 0x30,
	TK_CASE = 0x31,
	TK_DEFAULT = 0x32,
	TK_RETURN = 0x33,

	/* Top-level declarations */
	TK_FUNCTION = 0x34,
	TK_TRIGGER = 0x35,
	TK_MEMBER = 0x36,
	TK_INHERITS = 0x37,
	TK_FORWARD = 0x38,

	/* Data tokens */
	T_STR = 0x3A,   /* string, the index of its entry follows */
	T_BYTE = 0x3C,  /* 3 bytes inline data follows */
	T_WORD = 0x3D,  /* 4 bytes inline data follows */
	T_DWORD = 0x3E, /* 6 bytes inline data follows */
	T_ID = 0x41,    /* identifier: 2-byte sdb index follows */

	/* Source text alone has these */
	T_COMMENT = 0x42,

	NTOKEN
};

/*
 * What stands for a type of token in source text, and the five values that
 * stand for it in bytecode, any of which the server takes.
 */
typedef struct Tokeninfo Tokeninfo;
struct Tokeninfo {
	const char *text;
	uint16_t value[5];
};

extern const Tokeninfo tokens[NTOKEN];

int isword(int c);
int isdecimal(const char *s);
int tokentype(const char *s, size_t n);

/*
 * A token of a script.
 */
typedef struct Token Token;
struct Token {
	int type;
	uint32_t val; /* of T_BYTE, T_WORD and T_DWORD */
	char *text;   /* of T_ID, T_STR without its quotes, and T_COMMENT */
	int line;     /* in the source */
	int nl;       /* the source has a line end before the token */
};

typedef struct Script Script;
struct Script {
	const char *file; /* for messages */
	Token *tok;
	int ntok;
	int captok;
};

Token *addtoken(Script *s, int type);
void freescript(Script *s);

/*
 * The string database, sdb.txt.
 */
enum {
	MAXENTRY = 0x10000, /* an index has 16 bits */
	MAXNAME = 127,      /* the server's buffer for a name has one more */
	MAXLINE = 1024,     /* the server's buffer for a line */
	MAXTEXT = MAXLINE - sizeof "\"\"\r\n",
};

typedef struct Strings Strings;
struct Strings {
	char **str;
	int nstr;
	int capstr;
	int nsaved; /* entries in the file */
	int crlf;   /* its lines end in \r\n */
	int noeol;  /* its last line has no end */
	int copied; /* a line of it stands there twice in a row */
	int error;  /* why it cannot grow, or 0 */
	FILE *file;
};

int loadstrings(Strings *db, const char *path, int add);
const char *getstring(const Strings *db, int index);
int findname(const Strings *db, const char *s);
int findstring(const Strings *db, const char *s);
int addstring(Strings *db, const char *s);
int savestrings(const Strings *db, const char *path);
void freestrings(Strings *db);

/*
 * The two forms of a script.
 */
int readbytecode(const Buf *in, const Strings *db, Script *s);
int writebytecode(const Script *s, Strings *db, const Buf *ref, Buf *out);
int readsource(const Buf *in, Script *s);
int checkbrackets(const Script *s);
void writesource(const Script *s, Buf *out);
