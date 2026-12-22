/*
 * verinfo.c: read and write the numbers of the last patches.
 *
 * A verinfo or a .pat file has a line for each component, with its name, a
 * blank and the number. The comments give the address of the function that
 * does the same in uopatch.exe, the updater of The Second Age.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "catalog.h"
#include "rtp.h"

/*
 * parseline reads the name and the number in a line. It returns 1 if they
 * are there, 0 if the line is blank, and else -1. A name has no control
 * characters.
 */
static int
parseline(char *line, char **name, int *number)
{
	static const char blank[] = " \t\r\n";
	char *end, *s;
	long long n;

	*name = strtok_r(line, blank, &s);
	if (*name == NULL)
		return 0;
	line = strtok_r(NULL, blank, &s);
	if (line == NULL || strtok_r(NULL, blank, &s) != NULL)
		return -1;
	n = strtoll(line, &end, 10);
	if (*end != '\0' || n < 0 || n > INT_MAX)
		return -1;
	for (s = *name; *s != '\0'; s++) {
		if (rtp_iscontrol(s))
			return -1;
	}
	*number = (int)n;
	return 1;
}

/*
 * verinfo_read reads a verinfo or a .pat file. It returns -1 if it cannot.
 *
 * uopatch.exe 0x404ff4
 *
 * Custom: the original reads word by word, whatever the lines, and also
 * accepts an older kind of file, which starts with a 0.
 */
int
verinfo_read(Verinfo *v, const char *path)
{
	char line[256], *name;
	const char *err;
	FILE *f;
	int number, status;

	memset(v, 0, sizeof *v);
	f = fopen(path, "r");
	if (f == NULL) {
		v->err = strerror(errno);
		return -1;
	}
	err = NULL;
	while (err == NULL && fgets(line, sizeof line, f) != NULL) {
		status = parseline(line, &name, &number);
		if (status < 0)
			err = "a line is not a name and a number";
		else if (status > 0 && verinfo_set(v, name, number) != 0)
			err = strerror(errno);
	}
	if (err == NULL && ferror(f))
		err = strerror(errno);
	fclose(f);
	if (err == NULL)
		return 0;
	verinfo_free(v);
	v->err = err;
	return -1;
}

/*
 * verinfo_write writes a verinfo file, with the line ends of Windows. It
 * returns -1 if it cannot.
 *
 * uopatch.exe 0x4059c7
 */
int
verinfo_write(const Verinfo *v, const char *path)
{
	char *p;
	size_t max, n;
	int i, status;

	max = (size_t)v->ncomps * (sizeof v->comps->name + 16) + 1;
	p = malloc(max);
	if (p == NULL)
		return -1;
	n = 0;
	for (i = 0; i < v->ncomps; i++)
		n += (size_t)snprintf(p + n, max - n, "%s %d\r\n",
		    v->comps[i].name, v->comps[i].number);
	status = rtp_writefile(path, (uint8_t *)p, n, -1);
	free(p);
	return status;
}

/*
 * find returns the component called name, or NULL.
 */
static Component *
find(const Verinfo *v, const char *name)
{
	int i;

	for (i = 0; i < v->ncomps; i++) {
		if (strcmp(v->comps[i].name, name) == 0)
			return &v->comps[i];
	}
	return NULL;
}

/*
 * verinfo_get returns the number of a component, or -1 if it is not there.
 */
int
verinfo_get(const Verinfo *v, const char *name)
{
	const Component *c;

	c = find(v, name);
	return c != NULL ? c->number : -1;
}

/*
 * verinfo_set sets the number of a component, which it adds if needed. It
 * returns -1 if it cannot.
 */
int
verinfo_set(Verinfo *v, const char *name, int number)
{
	Component *c;

	c = find(v, name);
	if (c == NULL) {
		if (strlen(name) >= sizeof c->name) {
			errno = ENAMETOOLONG;
			return -1;
		}
		c = realloc(v->comps, ((size_t)v->ncomps + 1) * sizeof *c);
		if (c == NULL)
			return -1;
		v->comps = c;
		c = &v->comps[v->ncomps++];
		snprintf(c->name, sizeof c->name, "%s", name);
	}
	c->number = number;
	return 0;
}

/*
 * verinfo_remove removes a component if it is there.
 */
void
verinfo_remove(Verinfo *v, const char *name)
{
	Component *c;

	c = find(v, name);
	if (c != NULL) {
		v->ncomps--;
		memmove(c, c + 1,
		    (size_t)(&v->comps[v->ncomps] - c) * sizeof *c);
	}
}

/*
 * verinfo_free frees what the other functions made.
 */
void
verinfo_free(Verinfo *v)
{
	free(v->comps);
	memset(v, 0, sizeof *v);
}
