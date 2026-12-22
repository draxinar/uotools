/*
 * util.c: buffers and tokens.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../lib/util.h"
#include "wombat.h"

/*
 * isdevice reports whether path is something other than a regular file, such
 * as /dev/null or a pipe.
 */
int
isdevice(const char *path)
{
	struct stat st;

	return stat(path, &st) == 0 && !S_ISREG(st.st_mode);
}

/*
 * bput appends the n bytes at p.
 */
void
bput(Buf *b, const void *p, size_t n)
{
	if (n == 0)
		return;
	if (n > b->cap - b->n) {
		while (n > b->cap - b->n)
			b->cap = b->cap > 0 ? 2 * b->cap : 1024;
		b->p = check(realloc(b->p, b->cap));
	}
	memmove(b->p + b->n, p, n);
	b->n += n;
}

/*
 * bputc appends the byte c.
 */
void
bputc(Buf *b, int c)
{
	char ch;

	ch = (char)c;
	bput(b, &ch, 1);
}

/*
 * bputs appends the string s.
 */
void
bputs(Buf *b, const char *s)
{
	bput(b, s, strlen(s));
}

/*
 * addtoken appends a token to a script and returns it.
 */
Token *
addtoken(Script *s, int type)
{
	Token *t;

	s->tok = grow(s->tok, (size_t)s->ntok, sizeof s->tok[0]);
	t = &s->tok[s->ntok++];
	memset(t, 0, sizeof *t);
	t->type = type;
	return t;
}

/*
 * freescript frees the tokens of a script.
 */
void
freescript(Script *s)
{
	int i;

	for (i = 0; i < s->ntok; i++)
		free(s->tok[i].text);
	free(s->tok);
}
