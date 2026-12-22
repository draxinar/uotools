/*
 * util.c: messages, memory and buffers.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "wombat.h"

/*
 * warn prints a message on standard error.
 */
void
warn(const char *fmt, ...)
{
	va_list ap;

	fprintf(stderr, "wombat: ");
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fprintf(stderr, "\n");
}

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
 * issame reports whether two paths are those of one regular file.
 */
int
issame(const char *a, const char *b)
{
	struct stat sa, sb;

	return stat(a, &sa) == 0 && stat(b, &sb) == 0 && S_ISREG(sa.st_mode) &&
	    sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

/*
 * erealloc changes the size of the memory at p, and exits if it cannot.
 */
void *
erealloc(void *p, size_t n)
{
	void *q;

	q = realloc(p, n);
	if (q == NULL) {
		warn("out of memory");
		exit(1);
	}
	return q;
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
		b->p = erealloc(b->p, b->cap);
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

	if (s->ntok == s->captok) {
		s->captok = s->captok > 0 ? 2 * s->captok : 256;
		s->tok = erealloc(s->tok, s->captok * sizeof s->tok[0]);
	}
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
