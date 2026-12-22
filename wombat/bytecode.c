/*
 * bytecode.c: read and write compiled scripts.
 *
 * Bytecode is a stream of tokens. Each is two bytes, the least significant
 * first, with one of five values. After T_STR and T_ID comes the index of
 * an entry of sdb.txt in two bytes, and after T_BYTE, T_WORD and T_DWORD a
 * number of one, two or four.
 */

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../lib/util.h"
#include "wombat.h"

/*
 * Bytecode that the encoder takes its choices from, from p on.
 */
typedef struct Ref Ref;
struct Ref {
	const char *p;
	const char *end;
};

static int
wordat(const char *p)
{
	return (unsigned char)p[0] | (unsigned char)p[1]<<8;
}

static void
put16(Buf *b, int v)
{
	bputc(b, v & 0xFF);
	bputc(b, v>>8 & 0xFF);
}

/*
 * size returns the length of a token with what follows it.
 */
static int
size(int type)
{
	switch (type) {
	case T_BYTE:
		return 3;
	case T_WORD:
	case T_STR:
	case T_ID:
		return 4;
	case T_DWORD:
		return 6;
	default:
		return 2;
	}
}

/*
 * typeat returns the type of the whole token at p, or -1.
 *
 * ouo b329347d wombat_compile.c ScriptTokenizer_MatchToken, 0x0042B1B0
 */
static int
typeat(const char *p, const char *end)
{
	int type, i;

	if (end - p < 2 || wordat(p) == 0)
		return -1;
	for (type = 0; type < NTOKEN; type++) {
		for (i = 0; i < 5; i++) {
			if (tokens[type].value[i] == wordat(p))
				return end - p < size(type) ? -1 : type;
		}
	}
	return -1;
}

/*
 * readnumber returns the number of a token.
 */
static uint32_t
readnumber(const char *p, int type)
{
	uint32_t v;
	int i;

	v = 0;
	for (i = size(type); i > 2; i--)
		v = v<<8 | (unsigned char)p[i-1];
	return v;
}

/*
 * isname reports whether an entry reads as a name in source text, behind a
 * token of type prev. The word default does in its place.
 */
static int
isname(const char *s, int prev)
{
	size_t n;
	int type;

	n = 0;
	while (isword((unsigned char)s[n]))
		n++;
	if (n == 0 || s[n] != '\0')
		return 0;
	if (isdigit((unsigned char)s[0]))
		return prev == TK_INHERITS && isdecimal(s);
	type = tokentype(s, n);
	return type < 0 || type == TK_DEFAULT;
}

/*
 * joinstrings reads the T_STR tokens at *pp, which make one string, and moves
 * *pp past them. It returns -1 if an entry is missing. The server drops the
 * first byte of an entry, and the last where another entry follows. It then
 * drops a quote at the end.
 */
static int
joinstrings(const char **pp, const char *end, const Strings *db, Buf *text)
{
	const char *s;
	int status;

	status = 0;
	while (typeat(*pp, end) == T_STR) {
		s = getstring(db, wordat(*pp + 2));
		*pp += 4;
		if (s == NULL)
			status = -1;
		else if (s[0] != '\0')
			bputs(text, s + 1);
		if (text->n > 0 &&
		    (typeat(*pp, end) == T_STR || text->p[text->n-1] == '"'))
			text->n--;
	}
	bputc(text, '\0');
	return status;
}

/*
 * readbytecode splits bytecode into tokens. It leaves out T_OFFSET, which
 * the server skips. It returns -1 if the bytecode is damaged or belongs to
 * another sdb.txt.
 *
 * ouo a281ab2c wombat_compile.c readToken, 0x004283E4
 */
int
readbytecode(const Buf *in, const Strings *db, Script *s)
{
	const char *p, *end, *next, *name;
	Token *t;
	Buf text;
	int type, status;

	status = 0;
	end = in->p + in->n;
	for (p = in->p; p < end; p = next) {
		type = typeat(p, end);
		if (type < 0) {
			warn("%s: byte %ld: bad token", s->file,
			    (long)(p - in->p));
			return -1;
		}
		next = p + size(type);
		if (type == T_OFFSET)
			continue;
		t = addtoken(s, type);
		memset(&text, 0, sizeof text);
		switch (type) {
		case T_STR:
			next = p;
			status = joinstrings(&next, end, db, &text);
			t->text = text.p;
			break;
		case T_ID:
			name = getstring(db, wordat(p + 2));
			if (name == NULL ||
			    !isname(name, s->ntok > 1 ? t[-1].type : -1)) {
				status = -1;
				break;
			}
			bputs(&text, name);
			bputc(&text, '\0');
			t->text = text.p;
			break;
		case T_BYTE:
		case T_WORD:
		case T_DWORD:
			t->val = readnumber(p, type);
			break;
		}
		if (status < 0) {
			warn("%s: byte %ld: sdb.txt has no such %s", s->file,
			    (long)(p - in->p),
			    type == T_ID ? "name" : "string");
			return -1;
		}
	}
	return 0;
}

/*
 * entry returns the index in db of a name or a string, which it adds if it
 * has to. It returns -1 if there is no room for it.
 */
static int
entry(const Script *s, const Token *t, Strings *db)
{
	const char *quote;
	Buf b;
	int index, max;

	index = t->type == T_ID ? findname(db, t->text) :
	    findstring(db, t->text);
	if (index >= 0)
		return index;
	max = t->type == T_ID ? MAXNAME : MAXTEXT;
	if (strlen(t->text) > (size_t)max) {
		warn("%s:%d: more than %d characters", s->file, t->line, max);
		return -1;
	}
	quote = t->type == T_ID ? "" : "\"";
	memset(&b, 0, sizeof b);
	bputs(&b, quote);
	bputs(&b, t->text);
	bputs(&b, quote);
	bputc(&b, '\0');
	index = addstring(db, b.p);
	free(b.p);
	if (index < 0)
		warn("%s:%d: sdb.txt is full", s->file, t->line);
	return index;
}

/*
 * writetype writes the first value of a type, or the value of the token at
 * the reference if it has that type. The reference then moves past it.
 */
static void
writetype(Buf *out, int type, Ref *ref)
{
	if (typeat(ref->p, ref->end) == type) {
		put16(out, wordat(ref->p));
		ref->p += size(type);
	} else {
		put16(out, tokens[type].value[0]);
	}
}

/*
 * writeoffsets copies the T_OFFSET tokens at the reference, which source
 * text leaves out.
 */
static void
writeoffsets(Buf *out, Ref *ref)
{
	while (typeat(ref->p, ref->end) == T_OFFSET)
		writetype(out, T_OFFSET, ref);
}

/*
 * writenumber writes a number, whatever the size of the one at the
 * reference.
 */
static void
writenumber(Buf *out, const Token *t, Ref *ref)
{
	uint32_t v;
	int type, i;

	type = typeat(ref->p, ref->end);
	if (type != t->type &&
	    (type == T_BYTE || type == T_WORD || type == T_DWORD))
		ref->p += size(type);
	writetype(out, t->type, ref);
	v = t->val;
	for (i = 2; i < size(t->type); i++) {
		bputc(out, v & 0xFF);
		v >>= 8;
	}
}

/*
 * copystring moves the reference past its T_STR tokens. It copies them if
 * they make the string s, and reports whether they do.
 */
static int
copystring(Buf *out, const char *s, const Strings *db, Ref *ref)
{
	const char *start;
	Buf b;
	int same;

	start = ref->p;
	memset(&b, 0, sizeof b);
	same = joinstrings(&ref->p, ref->end, db, &b) == 0 &&
	    ref->p > start && strcmp(b.p, s) == 0;
	free(b.p);
	if (same)
		bput(out, start, ref->p - start);
	return same;
}

/*
 * writebytecode writes a script, and adds its new names and strings to db.
 * It returns -1 if there is no room for them.
 */
int
writebytecode(const Script *s, Strings *db, const Buf *refbuf, Buf *out)
{
	const Token *t;
	Ref ref;
	int i, index;

	ref.p = refbuf->p;
	ref.end = ref.p + refbuf->n;
	for (i = 0; i < s->ntok; i++) {
		t = &s->tok[i];
		if (t->type == T_COMMENT)
			continue;
		writeoffsets(out, &ref);
		switch (t->type) {
		case T_STR:
			if (copystring(out, t->text, db, &ref))
				break;
			/* fall through */
		case T_ID:
			index = entry(s, t, db);
			if (index < 0)
				return -1;
			writetype(out, t->type, &ref);
			put16(out, index);
			break;
		case T_BYTE:
		case T_WORD:
		case T_DWORD:
			writenumber(out, t, &ref);
			break;
		default:
			writetype(out, t->type, &ref);
			break;
		}
	}
	writeoffsets(out, &ref);
	return 0;
}
