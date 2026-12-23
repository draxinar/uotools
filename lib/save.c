/*
 * save.c: read and write what save.h describes.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "map.h"
#include "save.h"
#include "util.h"

/*
 * The size of an entry of the index.
 */
enum { ENTRY = 12 };

/*
 * newsave returns a save of nblock blocks, all without objects.
 */
Save *
newsave(int nblock)
{
	Save *s;

	s = check(calloc(1, sizeof *s));
	s->nblock = nblock;
	s->block = check(calloc((size_t)nblock, sizeof s->block[0]));
	return s;
}

/*
 * freeobject frees an object.
 */
void
freeobject(Object *o)
{
	int i;

	for (i = 0; i < o->nstr; i++)
		free(o->str[i]);
	free(o->str);
	free(o);
}

/*
 * freesave frees a save with its objects.
 */
void
freesave(Save *s)
{
	Object *next, *o;
	int i;

	if (s == NULL)
		return;
	for (i = 0; i < s->nblock; i++) {
		for (o = s->block[i].first; o != NULL; o = next) {
			next = o->next;
			freeobject(o);
		}
	}
	free(s->block);
	free(s);
}

/*
 * countobjects returns the number of objects in a save.
 */
size_t
countobjects(const Save *s)
{
	const Object *o;
	size_t n;
	int i;

	n = 0;
	for (i = 0; i < s->nblock; i++) {
		for (o = s->block[i].first; o != NULL; o = o->next)
			n++;
	}
	return n;
}

/*
 * insertstring puts a string, which malloc made, in front of string i of an
 * object. It is freed with the object.
 */
void
insertstring(Object *o, int i, char *s)
{
	int j;

	o->str = grow(o->str, (size_t)o->nstr, sizeof o->str[0]);
	for (j = o->nstr++; j > i; j--)
		o->str[j] = o->str[j - 1];
	o->str[i] = s;
}

/*
 * addstring puts a string behind those of an object, as insertstring does.
 */
void
addstring(Object *o, char *s)
{
	insertstring(o, o->nstr, s);
}

/*
 * addtext gives an object the text that players see when they look at it.
 *
 * ouo a281ab2c objvar.c ObjVar_EscapeStr, 0x004C45D6
 */
void
addtext(Object *o, const char *text)
{
	char *p, *s;

	s = check(malloc(2 * strlen(text) + 1));
	for (p = s; *text != '\0'; text++) {
		if (*text == ' ' || *text == '\\')
			*p++ = '\\';
		*p++ = *text;
	}
	*p = '\0';
	addstring(o, format("wom_var=str lookAtText %s", s));
	free(s);
}

/*
 * putobject puts an object at the end of a block.
 */
void
putobject(Save *s, int block, Object *o)
{
	Block *b;

	b = &s->block[block];
	if (b->first == NULL)
		b->first = o;
	else
		b->last->next = o;
	b->last = o;
	b->saved = 1;
	o->next = NULL;
}

/*
 * addobject adds an object without properties to a block and returns it.
 */
static Object *
addobject(Save *s, int block, const char *kind)
{
	Object *o;

	o = check(calloc(1, sizeof *o));
	addstring(o, format("%s", kind));
	putobject(s, block, o);
	return o;
}

/*
 * additem adds an item of a kind and type at a place on the map. It gets the
 * number after that of the one before it.
 */
Object *
additem(Save *s, const char *kind, int type, int x, int y, int z)
{
	Object *o;
	int block;

	block = blockat(x, y);
	if (block < 0)
		error("%d %d is not on the map", x, y);
	o = addobject(s, block, kind);
	addstring(o, format("id=%d", ITEM | ++s->nitem));
	addstring(o, format("type=%d", type));
	addstring(o, format("cloc=%d %d %d", x, y, z));
	addstring(o, format("loc=%d %d %d", x, y, z));
	return o;
}

/*
 * getvalue returns the value of a property, or NULL if the object lacks it.
 */
const char *
getvalue(const Object *o, const char *key)
{
	size_t len;
	int i;

	len = strlen(key);
	for (i = 1; i < o->nstr; i++) {
		if (strncmp(o->str[i], key, len) == 0 && o->str[i][len] == '=')
			return o->str[i] + len + 1;
	}
	return NULL;
}

/*
 * getkind returns the letter of the kind of an object.
 */
int
getkind(const Object *o)
{
	return toupper((unsigned char)o->str[0][2]);
}

/*
 * iskinds reports whether a string has letters of kinds and nothing else.
 */
int
iskinds(const char *s)
{
	return *s != '\0' && s[strspn(s, "BCDEGMNPSWXZ")] == '\0';
}

/*
 * isitem reports whether an object is an item. The others are people, animals
 * and eggs.
 */
int
isitem(const Object *o)
{
	return strchr("BCDWXZ", getkind(o)) != NULL;
}

/*
 * getnumber returns the value of a property that is a number, or 0 if the
 * object lacks it.
 */
long long
getnumber(const Object *o, const char *key)
{
	const char *v;

	v = getvalue(o, key);
	return v != NULL ? strtoll(v, NULL, 10) : 0;
}

/*
 * getplace sets x, y and z to the place of an object, whose numbers have 16
 * bits on the server. It returns -1 if the object is in a container.
 *
 * ouo a281ab2c dynamic.c LoadDynamic0_ParseBlock, 0x004C9184
 */
int
getplace(const Object *o, int *x, int *y, int *z)
{
	const char *loc;
	char *end;

	loc = getvalue(o, "loc");
	if (loc == NULL || getnumber(o, "cont") != 0)
		return -1;
	*x = (uint16_t)strtol(loc, &end, 10);
	*y = (uint16_t)strtol(end, &end, 10);
	*z = (int16_t)strtol(end, NULL, 10);
	return 0;
}

/*
 * iskind reports whether a string is the kind of an object.
 */
static int
iskind(const char *s)
{
	return strncmp(s, "@=", 2) == 0 && isalpha((unsigned char)s[2]) &&
	    s[3] == '\0';
}

/*
 * isproperty reports whether a string is a property. Its name is on the first
 * line.
 */
static int
isproperty(const char *s)
{
	return isalpha((unsigned char)s[0]) && s[strcspn(s, "=\n")] == '=';
}

/*
 * parseblock adds the objects in the n bytes at p to a block. It returns
 * what is wrong with them, or NULL.
 */
static const char *
parseblock(Save *s, int block, const char *p, size_t n)
{
	Object *o;
	const char *end, *q;

	o = NULL;
	end = p + n;
	for (; (q = memchr(p, '\0', (size_t)(end - p))) != NULL; p = q + 1) {
		if (*p == '\0') {
			o = NULL;
		} else if (o != NULL) {
			if (!isproperty(p))
				return "want a property, key=value";
			addstring(o, format("%s", p));
		} else if (strcmp(p, "end") == 0) {
			s->block[block].saved = 1;
			while (q < end && *q == '\0')
				q++;
			return q < end ? "more after the end" : NULL;
		} else if (!iskind(p)) {
			return "want an object, such as @=D";
		} else {
			o = addobject(s, block, p);
		}
	}
	return "no end";
}

/*
 * islength reports whether what comes after the first used of n bytes is only
 * their number, behind zeros up to a multiple of four. The files of rundir's
 * worlds ended so until June 2026.
 */
static int
islength(const uint8_t *p, size_t used, size_t n)
{
	size_t i, len;

	len = (used + 3) / 4 * 4;
	if (n != len + 4 || get32(p + len) != used)
		return 0;
	for (i = used; i < len; i++) {
		if (p[i] != 0)
			return 0;
	}
	return 1;
}

/*
 * parsesave returns the save in an index and its data, which have a name for
 * messages. If they are damaged, it says where and returns NULL.
 */
Save *
parsesave(const uint8_t *idx, size_t nidx, const uint8_t *dat, size_t ndat,
    const char *name)
{
	Save *s;
	const char *err;
	size_t len, start, used;
	int i, nblock;

	if (islength(idx, nidx / ENTRY * ENTRY, nidx))
		nidx -= 4;
	if (nidx == 0 || nidx % ENTRY != 0 || nidx / ENTRY > MAXBLOCK) {
		warn("%s: not an index of blocks: %zu bytes", name, nidx);
		return NULL;
	}
	nblock = (int)(nidx / ENTRY);
	s = newsave(nblock);
	s->next = get32(idx + 8);
	used = 0;
	for (i = 0; i < nblock; i++, idx += ENTRY) {
		start = get32(idx);
		len = get32(idx + 4);
		if (start == UINT32_MAX || len == 0)
			continue;
		if (start > ndat || len > ndat - start)
			err = "past the end of the data";
		else
			err = parseblock(s, i, (const char *)dat + start, len);
		if (err != NULL) {
			warn("%s: block %d: %s", name, i, err);
			freesave(s);
			return NULL;
		}
		used += len;
	}
	if (used != ndat && !islength(dat, used, ndat)) {
		warn("%s: its blocks have %zu bytes, but the data has %zu",
		    name, used, ndat);
		freesave(s);
		return NULL;
	}
	return s;
}

/*
 * readsave returns the save in two files, or says why it cannot and exits.
 */
Save *
readsave(const char *idxpath, const char *datpath)
{
	Save *s;
	uint8_t *dat, *idx;
	size_t ndat, nidx;

	idx = readfile(idxpath, &nidx);
	dat = readfile(datpath, &ndat);
	s = parsesave(idx, nidx, dat, ndat, idxpath);
	free(idx);
	free(dat);
	if (s == NULL)
		exit(1);
	return s;
}

/*
 * writestring writes a string with its zero byte, and returns their number.
 */
static size_t
writestring(const char *str, FILE *f)
{
	return fwrite(str, 1, strlen(str) + 1, f);
}

/*
 * writesave writes a save to its two files. It returns -1 if it cannot, or if
 * the server could not count the bytes.
 */
int
writesave(const Save *s, FILE *idx, FILE *dat)
{
	const Object *o;
	size_t len, start;
	uint32_t next;
	int i, j;

	start = 0;
	for (i = 0; i < s->nblock; i++) {
		next = i == 0 ? s->next : 0;
		if (!s->block[i].saved) {
			put32(UINT32_MAX, idx);
			put32(UINT32_MAX, idx);
			put32(next, idx);
			continue;
		}
		len = 0;
		for (o = s->block[i].first; o != NULL; o = o->next) {
			for (j = 0; j < o->nstr; j++)
				len += writestring(o->str[j], dat);
			len += writestring("", dat);
		}
		len += writestring("end", dat);
		put32((uint32_t)start, idx);
		put32((uint32_t)len, idx);
		put32(next, idx);
		start += len;
	}
	if (start > INT32_MAX) {
		errno = EFBIG;
		return -1;
	}
	return ferror(idx) || ferror(dat) ? -1 : 0;
}

/*
 * Where a line can be if it is in no block: behind the total, or further down.
 */
enum { TOP = -2, BETWEEN = -1 };

/*
 * What parsetext has read so far.
 */
typedef struct Text Text;
struct Text {
	Save *save;
	int block; /* the one that the line is in, or TOP or BETWEEN */
	Object *object;
	int whole; /* it has its end */
};

/*
 * numberafter returns the number that a line has after a word, or -1 if the
 * line is anything else or the number is more than max.
 */
static long long
numberafter(const char *line, const char *word, long long max)
{
	char *end;
	size_t len;
	long long n;

	len = strlen(word);
	if (strncmp(line, word, len) != 0 || !isdigit((unsigned char)line[len]))
		return -1;
	n = strtoll(line + len, &end, 10);
	return *end == '\0' && n <= max ? n : -1;
}

/*
 * parseline takes in a line of text. It returns what is wrong with the line,
 * or NULL. An empty line ends an object, as an empty string does in the data.
 */
static const char *
parseline(Text *t, const char *line)
{
	char **str, *s;
	long long n;

	if (*line == '\0') {
		t->object = NULL;
	} else if (t->whole) {
		return "more after the end";
	} else if (t->save == NULL) {
		n = numberafter(line, "total ", MAXBLOCK);
		if (n <= 0)
			return "want the total number of blocks";
		t->save = newsave((int)n);
	} else if (t->block == TOP && strncmp(line, "next ", 5) == 0) {
		n = numberafter(line, "next ", UINT32_MAX);
		if (n < 0)
			return "want the number of the next object";
		t->save->next = (uint32_t)n;
		t->block = BETWEEN;
	} else if (t->block < 0 && strcmp(line, "end") == 0) {
		t->whole = 1;
	} else if (t->block < 0) {
		n = numberafter(line, "block ", t->save->nblock - 1);
		if (n < 0)
			return "want a block below the total";
		if (t->save->block[n].saved)
			return "the block is there twice";
		t->save->block[n].saved = 1;
		t->block = (int)n;
		t->object = NULL;
	} else if (strcmp(line, "end") == 0) {
		t->block = BETWEEN;
	} else if (iskind(line)) {
		t->object = addobject(t->save, t->block, line);
	} else if (t->object == NULL) {
		return "want an object, such as @=D";
	} else if (*line == '\t' && t->object->nstr > 1) {
		str = &t->object->str[t->object->nstr - 1];
		s = format("%s\n%s", *str, line + 1);
		free(*str);
		*str = s;
	} else if (!isproperty(line)) {
		return "want a property, key=value";
	} else {
		addstring(t->object, format("%s", line));
	}
	return NULL;
}

/*
 * parsetext returns the save in a text, which has a name for messages. If it
 * cannot, it says why and returns NULL.
 */
Save *
parsetext(FILE *f, const char *name)
{
	Text t;
	const char *err;
	char *line;
	size_t cap;
	ssize_t n;
	int lineno, ok;

	t.save = NULL;
	t.block = TOP;
	t.object = NULL;
	t.whole = 0;
	err = NULL;
	line = NULL;
	cap = 0;
	lineno = 0;
	ok = 0;
	while (err == NULL && (n = getline(&line, &cap, f)) > 0) {
		lineno++;
		if (line[n - 1] == '\n')
			line[--n] = '\0';
		if (strlen(line) != (size_t)n)
			err = "a zero byte";
		else
			err = parseline(&t, line);
	}
	if (err != NULL)
		warn("%s:%d: %s", name, lineno, err);
	else if (!feof(f))
		warn("cannot read %s: %s", name, strerror(errno));
	else if (!t.whole)
		warn("%s: the text is cut off", name);
	else
		ok = 1;
	free(line);
	if (!ok) {
		freesave(t.save);
		return NULL;
	}
	return t.save;
}

/*
 * readtext returns the save in a text file, or in standard input if path is
 * NULL. If it cannot, it says why and exits.
 */
Save *
readtext(const char *path)
{
	FILE *f;
	Save *s;

	f = stdin;
	if (path != NULL) {
		f = fopen(path, "r");
		if (f == NULL)
			error("cannot open %s: %s", path, strerror(errno));
	}
	s = parsetext(f, path != NULL ? path : "standard input");
	if (path != NULL)
		fclose(f);
	if (s == NULL)
		exit(1);
	return s;
}

/*
 * writetext writes a save as text.
 */
void
writetext(const Save *s, FILE *f)
{
	const Object *o;
	const char *p;
	int i, j;

	fprintf(f, "total %d\n", s->nblock);
	if (s->next != 0)
		fprintf(f, "next %lu\n", (unsigned long)s->next);
	for (i = 0; i < s->nblock; i++) {
		if (!s->block[i].saved)
			continue;
		fprintf(f, "block %d\n", i);
		for (o = s->block[i].first; o != NULL; o = o->next) {
			for (j = 0; j < o->nstr; j++) {
				for (p = o->str[j]; *p != '\0'; p++) {
					putc(*p, f);
					if (*p == '\n')
						putc('\t', f);
				}
				putc('\n', f);
			}
		}
		fprintf(f, "end\n\n");
	}
	fprintf(f, "end\n");
}
