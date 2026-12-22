/*
 * bytecode.c: read and write compiled scripts.
 *
 * Bytecode is a stream of tokens. Each is two bytes, the least significant
 * first, with one of five values. After T_STR and T_ID comes the index of
 * an entry of sdb.txt in two bytes, and after T_BYTE, T_WORD and T_DWORD a
 * number of one, two or four.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
get16(const char *p)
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

	if (end - p < 2 || get16(p) == 0)
		return -1;
	for (type = 0; type < NTOKEN; type++) {
		for (i = 0; i < 5; i++) {
			if (tokens[type].value[i] == get16(p))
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
 * readstring reads the T_STR tokens at p, which make one string, and
 * returns what follows them. The server drops the first byte of an entry,
 * and the last where another entry follows. It then drops a quote at the
 * end.
 */
static const char *
readstring(const char *p, const char *end, const Strings *db, Buf *text)
{
	const char *s;

	while (typeat(p, end) == T_STR) {
		s = getstring(db, get16(p + 2));
		p += 4;
		if (s != NULL && s[0] != '\0')
			bputs(text, s + 1);
		if (text->n > 0 &&
		    (typeat(p, end) == T_STR || text->p[text->n-1] == '"'))
			text->n--;
	}
	bputc(text, '\0');
	return p;
}

/*
 * readbytecode splits bytecode into tokens, up to a zero byte. It leaves
 * out T_OFFSET, which the server skips.
 *
 * ouo a281ab2c wombat_compile.c readToken, 0x004283E4
 */
void
readbytecode(const Buf *in, const Strings *db, Script *s)
{
	const char *p, *end;
	char unknown[16];
	Token *t;
	Buf text;
	int type;

	p = in->p;
	end = p + in->n;
	while (end - p >= 2 && *p != '\0') {
		type = typeat(p, end);
		if (type == T_OFFSET) {
			p += 2;
			continue;
		}
		t = addtoken(s, type);
		memset(&text, 0, sizeof text);
		switch (type) {
		case -1:
			snprintf(unknown, sizeof unknown, "??0x%04X", get16(p));
			bputs(&text, unknown);
			bputc(&text, '\0');
			t->type = T_ID;
			t->text = text.p;
			break;
		case T_STR:
			p = readstring(p, end, db, &text);
			t->text = text.p;
			continue;
		case T_ID:
			bputs(&text, getstring(db, get16(p + 2)));
			bputc(&text, '\0');
			t->text = text.p;
			break;
		case T_BYTE:
		case T_WORD:
		case T_DWORD:
			t->val = readnumber(p, type);
			break;
		}
		p += size(type);
	}
}

/*
 * writetype writes the first value of a type, or the value of the token at
 * the reference if it has that type. The reference then moves past it.
 */
static void
writetype(Buf *out, int type, Ref *ref)
{
	if (typeat(ref->p, ref->end) == type) {
		put16(out, get16(ref->p));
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
 * writestring writes a string as the T_STR tokens at the reference, if they
 * make the same string, and as one token otherwise.
 */
static void
writestring(Buf *out, const Token *t, Strings *db, Ref *ref)
{
	const char *start;
	Buf b;
	int index, value;

	value = tokens[T_STR].value[0];
	memset(&b, 0, sizeof b);
	if (typeat(ref->p, ref->end) == T_STR) {
		start = ref->p;
		value = get16(start);
		ref->p = readstring(start, ref->end, db, &b);
		if (strcmp(b.p, t->text) == 0) {
			bput(out, start, ref->p - start);
			free(b.p);
			return;
		}
	}
	index = findstring(db, t->text);
	if (index < 0) {
		b.n = 0;
		bputc(&b, '"');
		bputs(&b, t->text);
		bputs(&b, "\"");
		bputc(&b, '\0');
		index = addstring(db, b.p);
	}
	free(b.p);
	put16(out, value);
	put16(out, index);
}

/*
 * writebytecode writes a script, and adds its new names and strings to db.
 */
void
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
			writestring(out, t, db, &ref);
			break;
		case T_ID:
			index = findname(db, t->text);
			if (index < 0)
				index = addstring(db, t->text);
			writetype(out, T_ID, &ref);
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
}
