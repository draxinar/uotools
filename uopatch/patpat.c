/*
 * patpat.c: do what a patch leaves to the client.
 *
 * The original patcher cannot replace itself. A patch brings the new one as
 * uopatch.bin, and the file patpat.def with what the client has to do when it
 * starts the next time:
 *
 *	moveandreplacefile uopatch.exe uopatch.bin
 *	changepatchnumber Win32_ML 31
 *
 * No patch has the number 31. A server ends its list with patch 30, and the
 * rest is for clients with that number, which have the new patcher.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "catalog.h"
#include "rtp.h"

#include "patpat.h"
#include "util.h"

static const char filename[] = "patpat.def";

/*
 * replace puts the file from in the place of the file to.
 *
 * Custom: the original deletes the file to in any case, and it leaves the
 * other one alone if there was nothing to delete.
 */
static void
replace(const char *dir, const char *to, const char *from, int verbose)
{
	char *new, *old, *path;

	if (!isfilename(to) || !isfilename(from))
		error("%s/%s: it has a bad file name", dir, filename);
	new = check(rtp_findfile(dir, from));
	old = check(rtp_findfile(dir, to));
	path = format("%s/%s", dir, to);
	if (access(new, F_OK) == 0) {
		if (rename(new, old) != 0 || rename(old, path) != 0)
			error("%s: %s", path, strerror(errno));
		if (verbose)
			printf("  %-14s [update] from %s\n", to, from);
	}
	free(new);
	free(old);
	free(path);
}

/*
 * renumber sets the number of a component that v has.
 */
static void
renumber(Verinfo *v, const char *name, const char *number)
{
	char *end;
	long long n;

	n = strtoll(number, &end, 10);
	if (*end == '\0' && n >= 0 && n <= INT_MAX && verinfo_get(v, name) >= 0)
		verinfo_set(v, name, (int)n);
}

/*
 * run does what the n bytes of a patpat.def file say. It changes the numbers
 * in v, and replaces files in dir unless that is NULL. Like the original, it
 * passes over a line that it does not know.
 *
 * client.exe 5.0.9.1 0x51d870
 */
static void
run(const uint8_t *p, size_t n, Verinfo *v, const char *dir, int verbose)
{
	char command[256], first[256], second[256];
	char *line, *s, *text;

	text = check(malloc(n + 1));
	memcpy(text, p, n);
	text[n] = '\0';
	for (line = strtok_r(text, "\r\n", &s); line != NULL;
	    line = strtok_r(NULL, "\r\n", &s)) {
		if (sscanf(line, "%255s %255s %255s", command, first,
		    second) != 3)
			continue;
		if (strcasecmp(command, "changepatchnumber") == 0)
			renumber(v, first, second);
		else if (strcasecmp(command, "moveandreplacefile") == 0 &&
		    dir != NULL)
			replace(dir, first, second, verbose);
	}
	free(text);
}

/*
 * patpat_entry returns entry i of a patch in the order to apply them. The one
 * for patpat.def comes last, since a client that finds the file takes the
 * patch for done.
 */
const RtpEntry *
patpat_entry(const Rtp *r, int i)
{
	int def;

	for (def = 0; def < r->nentries; def++) {
		if (strcasecmp(rtp_entry(r, def)->path, filename) == 0)
			break;
	}
	if (i == r->nentries - 1 && def < r->nentries)
		return rtp_entry(r, def);
	return rtp_entry(r, i < def ? i : i + 1);
}

/*
 * patpat_peek changes the numbers in v as the client will do after a patch,
 * if that brings patpat.def. It returns why it cannot read the patch, or NULL.
 */
const char *
patpat_peek(Verinfo *v, const char *patch)
{
	Rtp r;
	const RtpEntry *e;
	const char *err;
	uint8_t *p;
	int i;

	if (rtp_open(&r, patch) < 0)
		return r.err;
	err = NULL;
	for (i = 0; err == NULL && i < r.nentries; i++) {
		e = rtp_entry(&r, i);
		if (e->type != RTP_ADD || strcasecmp(e->path, filename) != 0)
			continue;
		p = rtp_make(&r, e, NULL);
		if (p != NULL)
			run(p, e->new.size, v, NULL, 0);
		else
			err = r.err;
		free(p);
	}
	rtp_close(&r);
	return err;
}

/*
 * patpat_peekdir changes the numbers in v as the client in dir will do when it
 * starts the next time, if patpat.def is there.
 */
void
patpat_peekdir(Verinfo *v, const char *dir)
{
	char *path;
	uint8_t *p;
	size_t n;

	path = check(rtp_findfile(dir, filename));
	p = rtp_readfile(path, &n);
	if (p != NULL)
		run(p, n, v, NULL, 0);
	else if (errno != ENOENT)
		error("%s: %s", path, strerror(errno));
	free(p);
	free(path);
}

/*
 * patpat_number returns the number that a client has in a component once it
 * has started after a patch, or -1 if the patch gives it none. For a patch that
 * cannot be read it is the one in the .pat file.
 */
int
patpat_number(const Patch *p, const char *name)
{
	Verinfo v;
	int number;

	number = verinfo_get(&p->pat, name);
	if (number < 0)
		return -1;
	memset(&v, 0, sizeof v);
	if (verinfo_set(&v, name, number) != 0)
		check(NULL);
	patpat_peek(&v, p->path);
	number = verinfo_get(&v, name);
	verinfo_free(&v);
	return number;
}

/*
 * patpat_finish does what the file patpat.def in dir says, if there is one:
 * it replaces files, writes the new numbers of v to verpath, and removes
 * patpat.def, so that an interrupted run can start again.
 */
void
patpat_finish(Verinfo *v, const char *verpath, const char *dir, int verbose)
{
	char *path;
	uint8_t *p;
	size_t n;

	path = check(rtp_findfile(dir, filename));
	p = rtp_readfile(path, &n);
	if (p != NULL) {
		run(p, n, v, dir, verbose);
		if (verinfo_write(v, verpath) != 0)
			error("%s: %s", verpath, strerror(errno));
		if (remove(path) != 0)
			error("%s: %s", path, strerror(errno));
	} else if (errno != ENOENT)
		error("%s: %s", path, strerror(errno));
	free(p);
	free(path);
}
