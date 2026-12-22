/*
 * source.c: read and write the source text of scripts.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wombat.h"

/*
 * Where the reader is in its text.
 */
typedef struct Lexer Lexer;
struct Lexer {
	const char *p;
	const char *end;
};

/*
 * Where the writer is in its lines.
 */
typedef struct Layout Layout;
struct Layout {
	Buf *out;
	int brace; /* open braces */
	int paren; /* open parentheses */
	int prev;  /* type of the last token, or -1 */
	int start; /* nothing is on the line */
	int end;   /* what comes next goes on a line of its own */
};

static int
iskind(int type)
{
	switch (type) {
	case TK_INT:
	case TK_STRING:
	case TK_USTRING:
	case TK_LOC:
	case TK_OBJ:
	case TK_LIST:
	case TK_VOID:
		return 1;
	default:
		return 0;
	}
}

static int
isnumber(int type)
{
	return type == T_BYTE || type == T_WORD || type == T_DWORD;
}

/*
 * isdeclaration reports whether a token starts a part of a script, which a
 * blank line sets off.
 */
static int
isdeclaration(int type)
{
	switch (type) {
	case TK_FUNCTION:
	case TK_TRIGGER:
	case TK_MEMBER:
	case TK_INHERITS:
	case TK_FORWARD:
		return 1;
	default:
		return 0;
	}
}

/*
 * skipspace moves past blanks, and reports whether a line ended.
 */
static int
skipspace(Lexer *l)
{
	int nl;

	nl = 0;
	for (; l->p < l->end && isspace((unsigned char)*l->p); l->p++) {
		if (*l->p == '\n')
			nl = 1;
	}
	return nl;
}

/*
 * readcomment reads a comment, less the blanks at the end of a line.
 */
static void
readcomment(Lexer *l, Buf *text)
{
	const char *p, *end;

	p = l->p;
	l->p += 2;
	if (p[1] == '/') {
		while (l->p < l->end && *l->p != '\n')
			l->p++;
		for (end = l->p; isspace((unsigned char)end[-1]); end--)
			;
	} else {
		while (l->p < l->end && (l->p[0] != '*' || l->p[1] != '/'))
			l->p++;
		l->p = l->end - l->p < 2 ? l->end : l->p + 2;
		end = l->p;
	}
	for (; p < end; p++) {
		if (*p == '\n') {
			while (text->p[text->n-1] == '\r')
				text->n--;
		}
		bputc(text, *p);
	}
}

/*
 * readstring reads a string. A backslash stands before a quote or a
 * backslash in it.
 */
static void
readstring(Lexer *l, Buf *text)
{
	for (l->p++; l->p < l->end && *l->p != '"'; l->p++) {
		if (*l->p == '\\' && l->end - l->p > 1)
			l->p++;
		bputc(text, *l->p);
	}
	if (l->p < l->end)
		l->p++;
}

/*
 * readnumber reads a number. Four hexadecimal digits make it a T_WORD and
 * eight a T_DWORD, whatever its value.
 */
static void
readnumber(Lexer *l, Token *t)
{
	const char *start;
	char *end;
	int digits;

	start = l->p;
	digits = 0;
	if (start[0] == '0' && tolower((unsigned char)start[1]) == 'x') {
		t->val = (uint32_t)strtoul(start, &end, 16);
		digits = (int)(end - start - 2);
	} else {
		t->val = (uint32_t)strtoul(start, &end, 10);
	}
	l->p = end;
	if (digits >= 8 || t->val > 0xFFFF)
		t->type = T_DWORD;
	else if (digits >= 4 || t->val > 0xFF)
		t->type = T_WORD;
	else
		t->type = T_BYTE;
}

/*
 * readword reads a keyword or a name.
 */
static void
readword(Lexer *l, Token *t, Buf *text)
{
	const char *start;

	start = l->p;
	while (isalnum((unsigned char)*l->p) || *l->p == '_')
		l->p++;
	t->type = tokentype(start, l->p - start);
	if (t->type < 0) {
		t->type = T_ID;
		bput(text, start, l->p - start);
	}
}

/*
 * readsymbol reads an operator or a punctuation mark.
 */
static void
readsymbol(Lexer *l, Token *t, Buf *text)
{
	int n;

	n = 2;
	t->type = tokentype(l->p, n);
	if (t->type < 0) {
		n = 1;
		t->type = tokentype(l->p, n);
	}
	if (t->type < 0) {
		t->type = T_ID;
		bputc(text, *l->p);
	}
	l->p += n;
}

/*
 * namedefaults makes a name of each word default that is not the one of a
 * switch. That one stands before a statement, a brace or the end of the
 * text, and a name stands before an operator or a mark.
 */
static void
namedefaults(Script *s)
{
	Token *t;
	int i, next;

	next = SM_RBRACE;
	for (i = s->ntok - 1; i >= 0; i--) {
		t = &s->tok[i];
		if (t->type == T_COMMENT)
			continue;
		if (t->type == TK_DEFAULT && next != T_ID &&
		    next != SM_LBRACE && next != SM_RBRACE &&
		    (next < TK_INT || next > TK_FORWARD)) {
			t->type = T_ID;
			t->text = erealloc(NULL, sizeof "default");
			memcpy(t->text, "default", sizeof "default");
		}
		next = t->type;
	}
}

/*
 * readsource splits source text into tokens and comments. A zero byte
 * follows the text in its buffer.
 */
void
readsource(const Buf *in, Script *s)
{
	Lexer l;
	Token *t;
	Buf text;
	int nl;

	l.p = in->p;
	l.end = l.p + in->n;
	for (;;) {
		nl = skipspace(&l);
		if (l.p >= l.end)
			break;
		t = addtoken(s, -1);
		t->nl = nl;
		memset(&text, 0, sizeof text);
		if (l.p[0] == '/' && (l.p[1] == '/' || l.p[1] == '*')) {
			t->type = T_COMMENT;
			readcomment(&l, &text);
		} else if (*l.p == '"') {
			t->type = T_STR;
			readstring(&l, &text);
		} else if (isdigit((unsigned char)*l.p)) {
			readnumber(&l, t);
		} else if (isalpha((unsigned char)*l.p) || *l.p == '_') {
			readword(&l, t, &text);
		} else {
			readsymbol(&l, t, &text);
		}
		if (t->type == T_COMMENT || t->type == T_STR ||
		    t->type == T_ID) {
			bputc(&text, '\0');
			t->text = text.p;
		}
	}
	namedefaults(s);
}

/*
 * isspaced reports whether a blank goes between two tokens on a line.
 */
static int
isspaced(int prev, int type)
{
	switch (type) {
	case SM_SEMI:
	case SM_RBRACE:
	case SM_LBRACKET:
	case SM_RBRACKET:
	case OP_INC:
	case OP_DEC:
		return 0;
	case SM_COMMA:
		return iskind(prev);
	case SM_RPAREN:
		return iskind(prev) || prev == SM_COMMA;
	case SM_LPAREN:
		if (prev == TK_SWITCH || prev == TK_RETURN || prev == T_ID)
			return 0;
		break;
	case SM_LBRACE:
	case OP_ADD:
	case OP_SUB:
	case OP_MUL:
	case OP_DIV:
	case OP_MOD:
	case OP_ISEQ:
	case OP_ISNEQ:
	case OP_LT:
	case OP_GT:
	case OP_LTEQ:
	case OP_GTEQ:
	case OP_ASSIGN:
	case OP_LOGAND:
	case OP_LOGOR:
	case OP_XOR:
		return 1;
	case T_STR:
		if (prev == T_ID)
			return 0;
		break;
	}
	switch (prev) {
	case SM_LPAREN:
	case SM_LBRACKET:
	case SM_RPAREN:
	case OP_NOT:
	case T_STR:
		return 0;
	default:
		return 1;
	}
}

/*
 * startline ends the line, if something is on it, and indents the next.
 */
static void
startline(Layout *l, int blank, int indent)
{
	if (!l->start) {
		bputc(l->out, '\n');
		if (blank)
			bputc(l->out, '\n');
	}
	while (indent-- > 0)
		bputc(l->out, '\t');
	l->start = 0;
	l->end = 0;
}

/*
 * writetext writes a token as it stands in source text.
 */
static void
writetext(Buf *out, const Token *t)
{
	char num[16];
	const char *p;
	int digits;

	switch (t->type) {
	case T_BYTE:
	case T_WORD:
	case T_DWORD:
		if (t->type == T_BYTE)
			digits = 2;
		else if (t->type == T_WORD)
			digits = 4;
		else
			digits = 8;
		snprintf(num, sizeof num, "0x%0*lX", digits,
		    (unsigned long)t->val);
		bputs(out, num);
		break;
	case T_STR:
		bputc(out, '"');
		for (p = t->text; *p != '\0'; p++) {
			if (*p == '"' || *p == '\\')
				bputc(out, '\\');
			bputc(out, *p);
		}
		bputc(out, '"');
		break;
	case T_ID:
		bputs(out, t->text);
		break;
	default:
		bputs(out, tokens[t->type].text);
		break;
	}
}

/*
 * writetoken lays out a token. next is the type of the token after it.
 */
static void
writetoken(Layout *l, const Token *t, int next)
{
	int indent;

	if (t->type == SM_RBRACE && l->brace > 0)
		l->brace--;
	indent = l->brace;
	if (t->type == TK_MEMBER)
		indent = 0;
	else if (indent > 0 && (t->type == TK_CASE ||
	    (t->type == TK_DEFAULT && !isnumber(l->prev))))
		indent--;

	if (l->start || l->end)
		startline(l, indent == 0 && isdeclaration(t->type), indent);
	else if (isspaced(l->prev, t->type))
		bputc(l->out, ' ');
	writetext(l->out, t);

	switch (t->type) {
	case SM_LPAREN:
		l->paren++;
		break;
	case SM_RPAREN:
		if (l->paren > 0)
			l->paren--;
		break;
	case SM_LBRACE:
		l->brace++;
		l->end = 1;
		break;
	case SM_RBRACE:
		l->end = next != TK_ELSE;
		break;
	case SM_SEMI:
		l->end = l->paren == 0;
		break;
	case TK_DEFAULT:
		l->end = 1;
		break;
	case T_BYTE:
	case T_WORD:
	case T_DWORD:
		l->end = l->prev == TK_CASE;
		break;
	}
	l->prev = t->type;
}

/*
 * writecomment lays out a comment. One that ends a line of the source ends
 * the line, and any other goes on a line of its own.
 */
static void
writecomment(Layout *l, const Token *t, int next, int last)
{
	if (!t->nl && last && !l->start) {
		bputc(l->out, ' ');
		bputs(l->out, t->text);
		l->end = 1;
		return;
	}
	startline(l, l->end && l->brace == 0 && isdeclaration(next), l->brace);
	bputs(l->out, t->text);
	bputc(l->out, '\n');
	l->start = 1;
}

/*
 * writesource writes a script with a statement on each line, a tab for
 * each open brace, and a blank line before each declaration.
 */
void
writesource(const Script *s, Buf *out)
{
	Layout l;
	int i, j;

	memset(&l, 0, sizeof l);
	l.out = out;
	l.prev = -1;
	l.start = 1;
	for (i = 0; i < s->ntok; i++) {
		for (j = i + 1; j < s->ntok && s->tok[j].type == T_COMMENT; j++)
			;
		if (s->tok[i].type == T_COMMENT)
			writecomment(&l, &s->tok[i],
			    j < s->ntok ? s->tok[j].type : -1,
			    i + 1 == s->ntok || s->tok[i+1].nl);
		else
			writetoken(&l, &s->tok[i],
			    j < s->ntok ? s->tok[j].type : -1);
	}
	if (!l.start)
		bputc(out, '\n');
}
