/*
 * lines.c: read text files line by line.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lines.h"
#include "map.h"
#include "util.h"

/*
 * openlines opens a text file, or standard input if path is NULL. If it cannot,
 * it says why and exits.
 */
void
openlines(Lines *l, const char *path)
{
	l->path = path != NULL ? path : "standard input";
	l->f = path != NULL ? fopen(path, "r") : stdin;
	if (l->f == NULL)
		error("cannot open %s: %s", path, strerror(errno));
	l->line = NULL;
	l->size = 0;
	l->lineno = 0;
}

/*
 * nextline returns the next line without the space around it. After the last
 * one it closes the file and returns NULL. A line with a zero byte is an error.
 */
char *
nextline(Lines *l)
{
	char *p;
	ssize_t n;

	n = getline(&l->line, &l->size, l->f);
	if (n < 0) {
		if (!feof(l->f))
			error("cannot read %s: %s", l->path, strerror(errno));
		fclose(l->f);
		free(l->line);
		return NULL;
	}
	l->lineno++;
	if (strlen(l->line) != (size_t)n)
		error("%s:%d: a zero byte", l->path, l->lineno);
	while (n > 0 && isspace((unsigned char)l->line[n - 1]))
		l->line[--n] = '\0';
	for (p = l->line; isspace((unsigned char)*p); p++)
		;
	return p;
}

/*
 * badline says what the last line should have been and exits.
 */
void
badline(const Lines *l, const char *want)
{
	error("%s:%d: want %s", l->path, l->lineno, want);
}

/*
 * readint reads a number, which is hexadecimal if it starts with 0x, from what
 * is left of a line, and moves *s behind it. It returns -1 if there is none.
 */
int
readint(char **s, int *n)
{
	char *end, *p;
	long long v;

	p = *s + strspn(*s, " \t");
	v = strtoll(p, &end, strncmp(p, "0x", 2) == 0 ? 16 : 10);
	if (end == p || isalnum((unsigned char)*end) || v < INT_MIN ||
	    v > INT_MAX)
		return -1;
	*s = end;
	*n = (int)v;
	return 0;
}

/*
 * readplace reads a place on the map, such as 1497 1616 20, as readint does.
 */
int
readplace(char **s, int *x, int *y, int *z)
{
	if (readint(s, x) != 0 || readint(s, y) != 0 || readint(s, z) != 0 ||
	    blockat(*x, *y) < 0 || *z < -128 || *z > 127)
		return -1;
	return 0;
}

/*
 * skip moves *s behind text if it stands there, and reports whether it does.
 */
int
skip(char **s, const char *text)
{
	size_t n;

	n = strlen(text);
	if (strncmp(*s, text, n) != 0)
		return 0;
	*s += n;
	return 1;
}

/*
 * nextnumber reads the next number in what is left of a line, whatever stands
 * before it, as readint does. The digits in a name are part of the name.
 */
int
nextnumber(char **s, int *n)
{
	char *p;

	p = *s;
	while (*p != '\0' && !isdigit((unsigned char)*p)) {
		if (!isalpha((unsigned char)*p++))
			continue;
		while (isalnum((unsigned char)*p))
			p++;
	}
	if (p > *s && p[-1] == '-')
		p--;
	*s = p;
	return readint(s, n);
}
