/*
 * source.c: read and write the source text of scripts.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wombat.h"

/*
 * Where the reader is in its text, which ends at a zero byte.
 */
typedef struct Lexer Lexer;
struct Lexer {
	const char *file;
	const char *p;
	int line;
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

static void
skipspace(Lexer *l)
{
	for (; isspace((unsigned char)*l->p); l->p++) {
		if (*l->p == '\n')
			l->line++;
	}
}

/*
 * readcomment reads a comment, less the blanks at the end of a line.
 */
static int
readcomment(Lexer *l, Buf *text)
{
	const char *p, *end;
	int line;

	p = l->p;
	l->p += 2;
	if (p[1] == '/') {
		while (*l->p != '\0' && *l->p != '\n')
			l->p++;
		for (end = l->p; isspace((unsigned char)end[-1]); end--)
			;
	} else {
		line = l->line;
		for (; *l->p != '\0'; l->p++) {
			if (l->p[0] == '*' && l->p[1] == '/')
				break;
			if (*l->p == '\n')
				l->line++;
		}
		if (*l->p == '\0') {
			warn("%s:%d: comment has no end", l->file, line);
			return -1;
		}
		l->p += 2;
		end = l->p;
	}
	for (; p < end; p++) {
		if (*p == '\n') {
			while (text->p[text->n-1] == '\r')
				text->n--;
		}
		bputc(text, *p);
	}
	return 0;
}

/*
 * readstring reads a string. A backslash stands before a quote or a
 * backslash in it.
 */
static int
readstring(Lexer *l, Buf *text)
{
	for (l->p++; *l->p != '"'; l->p++) {
		if (*l->p == '\0' || *l->p == '\n') {
			warn("%s:%d: string has no end", l->file, l->line);
			return -1;
		}
		if (*l->p == '\\') {
			l->p++;
			if (*l->p != '"' && *l->p != '\\') {
				warn("%s:%d: unknown escape in string",
				    l->file, l->line);
				return -1;
			}
		}
		bputc(text, *l->p);
	}
	l->p++;
	return 0;
}

/*
 * readnumber reads a number. Four hexadecimal digits make it a T_WORD and
 * eight a T_DWORD, whatever its value.
 */
static int
readnumber(Lexer *l, Token *t)
{
	const char *start;
	char *end;
	unsigned long long v;
	int digits;

	start = l->p;
	while (isword((unsigned char)*l->p))
		l->p++;
	digits = 0;
	if (start[0] == '0' && (start[1] == 'x' || start[1] == 'X')) {
		v = strtoull(start, &end, 16);
		digits = (int)(end - start - 2);
	} else {
		v = strtoull(start, &end, 10);
	}
	if (end != l->p || v > 0xFFFFFFFF) {
		warn("%s:%d: bad number %.*s", l->file, l->line,
		    (int)(l->p - start), start);
		return -1;
	}
	t->val = (uint32_t)v;
	if (digits >= 8 || v > 0xFFFF)
		t->type = T_DWORD;
	else if (digits >= 4 || v > 0xFF)
		t->type = T_WORD;
	else
		t->type = T_BYTE;
	return 0;
}

/*
 * readword reads a keyword or a name.
 */
static void
readword(Lexer *l, Token *t, Buf *text)
{
	const char *start;

	start = l->p;
	while (isword((unsigned char)*l->p))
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
static int
readsymbol(Lexer *l, Token *t)
{
	int n, c;

	n = 2;
	t->type = tokentype(l->p, n);
	if (t->type < 0) {
		n = 1;
		t->type = tokentype(l->p, n);
	}
	if (t->type < 0) {
		c = (unsigned char)*l->p;
		warn(isprint(c) ? "%s:%d: unexpected character %c" :
		    "%s:%d: unexpected character 0x%02X", l->file, l->line, c);
		return -1;
	}
	l->p += n;
	return 0;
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
 * follows the text in its buffer. It returns -1 if there is a mistake in
 * the text.
 */
int
readsource(const Buf *in, Script *s)
{
	Lexer l;
	Token *t;
	Buf text;
	int last, line, status;

	if (strlen(in->p) != in->n) {
		warn("%s: not a text file", s->file);
		return -1;
	}
	l.file = s->file;
	l.p = in->p;
	l.line = 1;
	last = -1;
	status = 0;
	while (status == 0) {
		line = l.line;
		skipspace(&l);
		if (*l.p == '\0')
			break;
		t = addtoken(s, -1);
		t->line = l.line;
		t->nl = l.line > line;
		memset(&text, 0, sizeof text);
		if (l.p[0] == '/' && (l.p[1] == '/' || l.p[1] == '*')) {
			t->type = T_COMMENT;
			status = readcomment(&l, &text);
		} else if (*l.p == '"') {
			t->type = T_STR;
			status = readstring(&l, &text);
		} else if (isdigit((unsigned char)*l.p) &&
		    (last != TK_INHERITS || !isdecimal(l.p))) {
			status = readnumber(&l, t);
		} else if (isword((unsigned char)*l.p)) {
			readword(&l, t, &text);
		} else {
			status = readsymbol(&l, t);
		}
		if (t->type == T_COMMENT || t->type == T_STR ||
		    t->type == T_ID) {
			bputc(&text, '\0');
			t->text = text.p;
		}
		if (t->type != T_COMMENT)
			last = t->type;
	}
	namedefaults(s);
	return status;
}

/*
 * nexttoken returns the index of the token after i that is not a comment, or
 * ntok if there is none.
 */
static int
nexttoken(const Script *s, int i)
{
	do
		i++;
	while (i < s->ntok && s->tok[i].type == T_COMMENT);
	return i;
}

/*
 * typeafter returns the type of the token after i that is not a comment, or -1
 * if there is none.
 */
static int
typeafter(const Script *s, int i)
{
	i = nexttoken(s, i);
	return i < s->ntok ? s->tok[i].type : -1;
}

/*
 * partner returns the bracket that pairs up with another, or -1.
 */
static int
partner(int type)
{
	switch (type) {
	case SM_LPAREN:
		return SM_RPAREN;
	case SM_RPAREN:
		return SM_LPAREN;
	case SM_LBRACE:
		return SM_RBRACE;
	case SM_RBRACE:
		return SM_LBRACE;
	case SM_LBRACKET:
		return SM_RBRACKET;
	case SM_RBRACKET:
		return SM_LBRACKET;
	default:
		return -1;
	}
}

/*
 * lonebracket returns a bracket without a partner, or NULL. It keeps the
 * brackets that are still open in open, which has room for every token. A )
 * too many before a semicolon passes: the server skips it, and 13 scripts of
 * the demo have one.
 */
static const Token *
lonebracket(const Script *s, const Token **open)
{
	const Token *t;
	int i, j, n;

	n = 0;
	for (i = 0; i < s->ntok; i++) {
		t = &s->tok[i];
		switch (t->type) {
		case SM_LPAREN:
		case SM_LBRACE:
		case SM_LBRACKET:
			open[n++] = t;
			break;
		case SM_RPAREN:
		case SM_RBRACE:
		case SM_RBRACKET:
			if (n > 0 && open[n-1]->type == partner(t->type)) {
				n--;
				break;
			}
			for (j = n - 1; j > 0; j--) {
				if (open[j-1]->type == partner(t->type))
					return open[n-1];
			}
			if (t->type == SM_RPAREN && typeafter(s, i) == SM_SEMI)
				break;
			return t;
		}
	}
	return n > 0 ? open[n-1] : NULL;
}

/*
 * closingparen returns the index of the partner of the ( at i.
 */
static int
closingparen(const Script *s, int i)
{
	int depth;

	depth = 1;
	while (depth > 0) {
		i++;
		if (s->tok[i].type == SM_LPAREN)
			depth++;
		else if (s->tok[i].type == SM_RPAREN)
			depth--;
	}
	return i;
}

/*
 * lacksbracket returns the bracket that the statement at i lacks, or -1.
 */
static int
lacksbracket(const Script *s, int i)
{
	switch (s->tok[i].type) {
	case TK_IF:
	case TK_WHILE:
	case TK_FOR:
	case TK_SWITCH:
		if (typeafter(s, i) != SM_LPAREN)
			return SM_LPAREN;
		i = closingparen(s, nexttoken(s, i));
		break;
	case TK_ELSE:
		break;
	default:
		return -1;
	}
	return typeafter(s, i) == SM_LBRACE ? -1 : SM_LBRACE;
}

/*
 * checkbrackets returns -1 if a bracket has no partner, or if a statement
 * lacks its brackets. The server hangs on one that stays open, and drops the
 * rest of a function after a } too many. It takes whatever stands in the place
 * of a { for one, so it reads else if as else.
 */
int
checkbrackets(const Script *s)
{
	const Token *lone, **open;
	int i, type;

	open = erealloc(NULL, (s->ntok + 1) * sizeof open[0]);
	lone = lonebracket(s, open);
	free(open);
	if (lone != NULL) {
		warn("%s:%d: %s has no %s", s->file, lone->line,
		    tokens[lone->type].text, tokens[partner(lone->type)].text);
		return -1;
	}
	for (i = 0; i < s->ntok; i++) {
		type = lacksbracket(s, i);
		if (type >= 0) {
			warn("%s:%d: %s has no %s", s->file, s->tok[i].line,
			    tokens[s->tok[i].type].text, tokens[type].text);
			return -1;
		}
	}
	return 0;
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
		return 0;
	case OP_INC:
	case OP_DEC:
		if (prev == T_ID || prev == SM_RBRACKET)
			return 0;
		break;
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
	int i, next;

	memset(&l, 0, sizeof l);
	l.out = out;
	l.prev = -1;
	l.start = 1;
	for (i = 0; i < s->ntok; i++) {
		next = typeafter(s, i);
		if (s->tok[i].type == T_COMMENT)
			writecomment(&l, &s->tok[i], next,
			    i + 1 == s->ntok || s->tok[i+1].nl);
		else
			writetoken(&l, &s->tok[i], next);
	}
	if (!l.start)
		bputc(out, '\n');
}
