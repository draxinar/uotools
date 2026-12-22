#ifndef WOMBAT_H
#define WOMBAT_H

/*
 * wombat.h - public interface for the Wombat bytecode codec.
 */

#include <stdint.h>

/*
 * Bytecode token types, with the server's numbers. Its table also has a row
 * for the name of each trigger, 0x42 to 0x88, but bytecode holds those
 * names as T_ID.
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
	T_STR = 0x3A,   /* string literal: 2-byte sdb index follows */
	T_BYTE = 0x3C,  /* 3 bytes inline data follows */
	T_WORD = 0x3D,  /* 4 bytes inline data follows */
	T_DWORD = 0x3E, /* 6 bytes inline data follows */
	T_ID = 0x41,    /* identifier: 2-byte sdb index follows */

	TOKEN_TYPE_COUNT = 0x8A, /* g_MaxTokenType + 1 */
};

/*
 * CScriptStringDB - string database loaded from sdb.txt.
 *
 * The UoDemo.exe binary stores entries as a CSdbStr vector; the tool
 * uses a flat char** + count/capacity since it only needs read/write
 * semantics for the codec. Load and Get are direct ports of the binary
 * decompilation; Save/Find/Add/Free are tool-only helpers.
 */
typedef struct CScriptStringDB CScriptStringDB;
struct CScriptStringDB {
	char **strings;
	int count;
	int capacity;
	int crlf; /* nonzero if source file used \r\n line endings */
};

/* 0x0040107D - CScriptStringDB::Load */
int CScriptStringDB_Load(CScriptStringDB *db, const char *path);

/* 0x00401381 - CScriptStringDB::Get */
const char *CScriptStringDB_Get(CScriptStringDB *db, int index);

/* Tool-only - no binary equivalent */
int CScriptStringDB_Save(CScriptStringDB *db, const char *path);
int CScriptStringDB_Find(const CScriptStringDB *db, const char *s);
int CScriptStringDB_Add(CScriptStringDB *db, const char *s);
void CScriptStringDB_Free(CScriptStringDB *db);

/*
 * Decode compiled .m bytecode to human-readable Wombat source text.
 * Tool-only - no binary equivalent.
 *
 * The binary's ScriptTokenizer_ReadToken (0x004283E4) produces token
 * buffers for the parser; this function additionally formats the stream
 * as readable source. The match loop mirrors ScriptTokenizer_ReadToken;
 * stream matching uses ScriptTokenizer_MatchToken verbatim.
 *
 * Returns 0 on success, non-zero on error.
 */
int wombat_decode(const char *inpath, const char *outpath, CScriptStringDB *db);

/*
 * Format Wombat source text into the decoder's canonical layout while
 * preserving comments. Tool-only - no binary equivalent.
 *
 * Source-to-source: no bytecode is produced and the SDB is not modified.
 * The non-comment output matches wombat_decode, so the formatter is
 * idempotent. Returns 0 on success, non-zero on error.
 */
int wombat_format(const char *inpath, const char *outpath, CScriptStringDB *db);

/*
 * Encode Wombat source text to compiled .m bytecode.
 * Tool-only - no binary equivalent.
 *
 * If refpath is non-NULL, variant encodings and token structure are
 * copied from the reference binary to produce a byte-identical output.
 *
 * Returns 0 on success, non-zero on error.
 */
int wombat_encode(const char *inpath, const char *outpath, CScriptStringDB *db,
        const char *refpath);

#endif /* WOMBAT_H */
