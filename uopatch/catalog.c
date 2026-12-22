/*
 * catalog.c: find the patches in directories and put them in order.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "catalog.h"
#include "rtp.h"

/*
 * patch_version returns the version in the name of a patch, for the caller
 * to free, or NULL. It is 2.0.0g for gold_win32_2-0-0g.rtp, and the name
 * itself where that has none.
 */
char *
patch_version(const char *name)
{
	const char *p;
	char *s, *version;

	for (p = name; *p != '\0'; p++) {
		if (isdigit((unsigned char)*p) &&
		    (p == name || !isalnum((unsigned char)p[-1])) &&
		    p[strspn(p, "0123456789")] == '-')
			break;
	}
	if (*p == '\0')
		return strndup(name, strcspn(name, "."));
	version = strndup(p, strcspn(p, "."));
	for (s = version; s != NULL && *s != '\0'; s++) {
		if (*s == '-')
			*s = '.';
	}
	return version;
}

/*
 * freepatch frees what a patch holds.
 */
static void
freepatch(Patch *p)
{
	free(p->path);
	free(p->patpath);
	free(p->version);
	verinfo_free(&p->pat);
}

/*
 * readpatch makes a patch of the .pat file name in dir. It returns -1 if it
 * cannot.
 */
static int
readpatch(Catalog *c, Patch *p, const char *dir, const char *name)
{
	char *file;

	memset(p, 0, sizeof *p);
	p->patpath = rtp_findfile(dir, name);
	p->version = patch_version(name);
	file = strdup(name);
	if (file != NULL) {
		memmove(strrchr(file, '.'), ".rtp", sizeof ".rtp");
		p->path = rtp_findfile(dir, file);
	}
	free(file);
	if (p->patpath == NULL || p->version == NULL || p->path == NULL)
		snprintf(c->err, sizeof c->err, "%s", strerror(errno));
	else if (verinfo_read(&p->pat, p->patpath) != 0 || p->pat.ncomps == 0)
		snprintf(c->err, sizeof c->err, "cannot read %s: %s",
		    p->patpath,
		    p->pat.err != NULL ? p->pat.err : "it is empty");
	else
		return 0;
	freepatch(p);
	return -1;
}

/*
 * cmppatch orders patches by the first component that they name.
 */
static int
cmppatch(const void *a, const void *b)
{
	const Component *c, *d;
	const Patch *p, *q;
	int cmp;

	p = a;
	q = b;
	c = &p->pat.comps[0];
	d = &q->pat.comps[0];
	cmp = strcmp(c->name, d->name);
	if (cmp != 0)
		return cmp;
	if (c->number != d->number)
		return c->number < d->number ? -1 : 1;
	return strcmp(p->path, q->path);
}

/*
 * unique drops the patches from first on that have the component and number
 * of one before them, or that one if it is missing.
 */
static void
unique(Catalog *c, int first)
{
	const Component *comp;
	int i, j, n;

	n = first;
	for (i = first; i < c->npatches; i++) {
		comp = &c->patches[i].pat.comps[0];
		for (j = 0; j < n; j++) {
			if (c->patches[j].pat.comps[0].number == comp->number &&
			    strcmp(c->patches[j].pat.comps[0].name,
			    comp->name) == 0)
				break;
		}
		if (j == n) {
			c->patches[n++] = c->patches[i];
		} else if (access(c->patches[j].path, R_OK) == 0) {
			freepatch(&c->patches[i]);
		} else {
			freepatch(&c->patches[j]);
			c->patches[j] = c->patches[i];
		}
	}
	c->npatches = n;
}

/*
 * catalog_add adds the patches in dir, in their order, to those of the
 * directories before it, except for those that it has already. It returns -1
 * if it cannot.
 */
int
catalog_add(Catalog *c, const char *dir)
{
	struct dirent *e;
	DIR *d;
	Patch *p;
	size_t cap;
	int first, status;

	d = opendir(dir);
	if (d == NULL) {
		snprintf(c->err, sizeof c->err, "cannot read %s: %s", dir,
		    strerror(errno));
		return -1;
	}
	first = c->npatches;
	status = 0;
	while (status == 0 && (e = readdir(d)) != NULL) {
		if (!rtp_hasext(e->d_name, ".pat"))
			continue;
		if (c->npatches == c->cappatches) {
			cap = 2 * (size_t)c->cappatches + 16;
			p = realloc(c->patches, cap * sizeof *p);
			if (p == NULL) {
				snprintf(c->err, sizeof c->err, "%s",
				    strerror(errno));
				status = -1;
				break;
			}
			c->patches = p;
			c->cappatches = (int)cap;
		}
		status = readpatch(c, &c->patches[c->npatches], dir, e->d_name);
		if (status == 0)
			c->npatches++;
	}
	closedir(d);
	if (status == 0 && c->npatches == first) {
		snprintf(c->err, sizeof c->err, "no .pat files in %s", dir);
		status = -1;
	}
	if (c->npatches > first) {
		qsort(c->patches + first, (size_t)(c->npatches - first),
		    sizeof *c->patches, cmppatch);
		unique(c, first);
	}
	return status;
}

/*
 * catalog_next returns the first patch of a component after the one with the
 * given number, or -1 if there is none.
 */
int
catalog_next(const Catalog *c, const char *name, int number)
{
	int best, i, n, next;

	best = -1;
	next = 0;
	for (i = 0; i < c->npatches; i++) {
		n = verinfo_get(&c->patches[i].pat, name);
		if (n > number && (best < 0 || n < next)) {
			best = i;
			next = n;
		}
	}
	return best;
}

/*
 * catalog_free frees the patches of a catalog.
 */
void
catalog_free(Catalog *c)
{
	int i;

	for (i = 0; i < c->npatches; i++)
		freepatch(&c->patches[i]);
	free(c->patches);
}
