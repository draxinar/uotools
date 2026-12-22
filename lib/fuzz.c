/*
 * fuzz.c: a libFuzzer target for the readers. A save that a reader accepts
 * has to stay the same from text to the files of the server and back, and the
 * references in its strings have to be inside them.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ref.h"
#include "save.h"
#include "util.h"

/*
 * The most blocks to try, since each one costs time.
 */
enum { MAXTRY = 100 };

const char progname[] = "fuzz";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

/*
 * astext returns a save as text.
 */
static char *
astext(const Save *s)
{
	FILE *f;
	char *text;
	size_t n;

	f = check(open_memstream(&text, &n));
	writetext(s, f);
	fclose(f);
	return text;
}

/*
 * throughtext returns the save that a text of a save gives.
 */
static Save *
throughtext(const char *text)
{
	FILE *f;
	Save *s;

	f = check(fmemopen((char *)text, strlen(text), "r"));
	s = parsetext(f, "text");
	fclose(f);
	if (s == NULL)
		abort();
	return s;
}

/*
 * throughfiles returns the save that the files of a save give.
 */
static Save *
throughfiles(const Save *s)
{
	FILE *dat, *idx;
	Save *t;
	char *d, *i;
	size_t nd, ni;

	idx = check(open_memstream(&i, &ni));
	dat = check(open_memstream(&d, &nd));
	if (writesave(s, idx, dat) != 0)
		abort();
	fclose(idx);
	fclose(dat);
	t = parsesave((uint8_t *)i, ni, (uint8_t *)d, nd, "files");
	if (t == NULL)
		abort();
	free(i);
	free(d);
	return t;
}

/*
 * testrefs checks the references of an object.
 */
static void
testrefs(const Object *o)
{
	Ref *p;
	Refs r;
	int i;

	r.ref = NULL;
	for (i = 0; i < o->nstr; i++) {
		findrefs(&r, o->str[i]);
		for (p = r.ref; p < r.ref + r.n; p++) {
			if (p->id == 0 || p->at < o->str[i] || p->len == 0 ||
			    p->len > strlen(p->at) ||
			    p->name < o->str[i] ||
			    p->namelen > strlen(p->name))
				abort();
		}
	}
	free(r.ref);
}

/*
 * testsave checks that a save stays the same, and frees it.
 */
static void
testsave(Save *s)
{
	Save *t, *u;
	Object *o;
	char *again, *text;
	int i;

	if (s != NULL && s->nblock <= MAXTRY) {
		for (i = 0; i < s->nblock; i++) {
			for (o = s->block[i].first; o != NULL; o = o->next)
				testrefs(o);
		}
		text = astext(s);
		t = throughtext(text);
		u = throughfiles(t);
		again = astext(u);
		if (strcmp(text, again) != 0)
			abort();
		free(text);
		free(again);
		freesave(t);
		freesave(u);
	}
	freesave(s);
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	FILE *f;
	size_t nidx;

	if (size == 0)
		return 0;
	f = check(fmemopen((uint8_t *)data, size, "r"));
	testsave(parsetext(f, "text"));
	fclose(f);

	/* the first byte tells how much is the index */
	nidx = (size_t)data[0] % 4 * 12;
	if (nidx <= size - 1)
		testsave(parsesave(data + 1, nidx, data + 1 + nidx,
		    size - 1 - nidx, "files"));
	return 0;
}
