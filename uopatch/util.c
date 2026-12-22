/*
 * util.c: messages, strings, names and locks for the programs.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>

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
 * isfilename reports whether a name is that of a file, without folders.
 */
int
isfilename(const char *name)
{
	return name[0] != '\0' && name[0] != '.' &&
	    strpbrk(name, "/\\") == NULL;
}

/*
 * lockdir keeps other programs from patching a directory until this one ends.
 * A file system without such locks lets them.
 */
void
lockdir(const char *dir)
{
	int fd;

	fd = open(dir, O_RDONLY);
	if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) != 0 &&
	    errno == EWOULDBLOCK)
		error("%s: another program is patching it", dir);
}
