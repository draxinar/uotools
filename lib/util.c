/*
 * util.c: messages, memory and files.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "util.h"

/*
 * message prints a message on standard error, with the program's name. What the
 * program has printed so far goes out first, as the two can share a terminal.
 */
static void
message(const char *fmt, va_list ap)
{
	fflush(stdout);
	fprintf(stderr, "%s: ", progname);
	vfprintf(stderr, fmt, ap);
	fprintf(stderr, "\n");
}

/*
 * warn prints a message.
 */
void
warn(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	message(fmt, ap);
	va_end(ap);
}

/*
 * error prints a message and exits.
 */
void
error(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	message(fmt, ap);
	va_end(ap);
	exit(1);
}

/*
 * check returns p, which a function that allocates memory gave, unless it is
 * NULL.
 */
void *
check(void *p)
{
	if (p == NULL)
		error("cannot go on: %s", strerror(errno));
	return p;
}

/*
 * grow returns an array of n elements with room for one more. It doubles the
 * array each time that n is a power of two.
 */
void *
grow(void *p, size_t n, size_t size)
{
	if ((n & (n - 1)) != 0)
		return p;
	return check(realloc(p, (n > 0 ? 2 * n : 1) * size));
}

/*
 * format returns the string that printf would print, for the caller to free.
 */
char *
format(const char *fmt, ...)
{
	va_list ap;
	char *s;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (n < 0)
		error("cannot go on: %s", strerror(errno));
	s = check(malloc((size_t)n + 1));
	va_start(ap, fmt);
	vsnprintf(s, (size_t)n + 1, fmt, ap);
	va_end(ap);
	return s;
}

/*
 * differ exits with a message if two paths are those of one file.
 */
void
differ(const char *a, const char *b)
{
	struct stat sa, sb;
	int same;

	if (stat(a, &sa) == 0 && stat(b, &sb) == 0)
		same = sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
	else
		same = strcmp(a, b) == 0;
	if (same)
		error("%s and %s are the same file", a, b);
}

/*
 * readfile returns the n bytes of a file and a zero behind them, for the caller
 * to free. If it cannot, it says why and exits.
 */
uint8_t *
readfile(const char *path, size_t *n)
{
	FILE *f;
	uint8_t *p;
	size_t cap;

	f = fopen(path, "rb");
	if (f == NULL)
		error("cannot open %s: %s", path, strerror(errno));
	cap = BUFSIZ;
	p = check(malloc(cap));
	*n = 0;
	while ((*n += fread(p + *n, 1, cap - *n, f)) == cap) {
		cap *= 2;
		p = check(realloc(p, cap));
	}
	if (ferror(f)) {
		warn("cannot read %s: %s", path, strerror(errno));
		free(p);
		exit(1);
	}
	fclose(f);
	p[*n] = 0;
	return p;
}

/*
 * readstring returns a text file as a string, for the caller to free. If it
 * cannot, or if there is a zero byte in the text, it says why and exits.
 */
char *
readstring(const char *path)
{
	char *s;
	size_t n;

	s = (char *)readfile(path, &n);
	if (strlen(s) != n)
		error("%s: a zero byte", path);
	return s;
}

/*
 * flush writes what is left of standard output. If anything could not be
 * written, it says why and exits.
 */
void
flush(void)
{
	if (fflush(stdout) != 0 || ferror(stdout))
		error("cannot write standard output: %s", strerror(errno));
}

/*
 * get16 returns the number in the two bytes at p, the low one first.
 */
uint16_t
get16(const uint8_t *p)
{
	return (uint16_t)(p[1] << 8 | p[0]);
}

/*
 * get32 returns the number in the four bytes at p, the low one first.
 */
uint32_t
get32(const uint8_t *p)
{
	return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 |
	    (uint32_t)p[1] << 8 | p[0];
}

/*
 * put32 writes a number in four bytes, the low one first.
 */
void
put32(uint32_t n, FILE *f)
{
	putc((int)(n & 0xFF), f);
	putc((int)(n >> 8 & 0xFF), f);
	putc((int)(n >> 16 & 0xFF), f);
	putc((int)(n >> 24), f);
}
